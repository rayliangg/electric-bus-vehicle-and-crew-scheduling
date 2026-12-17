"""排車，呼叫 parmentier_highs/bin/evsp_highs。

目標值 = 車數 * 10000 + 空駛分鐘。自己從路線算，因為程式印的值只有 6 位有效數字。
固定路線時每條路線分開解。
"""
import glob
import os
import re
import subprocess
from concurrent.futures import ThreadPoolExecutor

import paths
import crew_common as cc
import ga_instances
import ga_to_parmentier

PROGRAM = os.path.join(paths.ROOT, 'parmentier_highs', 'bin', 'evsp_highs')
BATCH_TRIPS = 35          # 每批大約班次數
PARTITIONS = 6            # -batch-nbp
CHECKER_ERRORS = ('Impossible to reach', 'Charge exceeded', 'Negative recharge', 'was not visited',
                  'Different stations in a row')


def _solve(level, route, workdir):
    r = ga_to_parmentier.convert(level, route=route)
    run = os.path.join(workdir, r['name'])
    os.makedirs(os.path.join(run, 'out'), exist_ok=True)
    for old in glob.glob(os.path.join(run, 'out', '*')):
        os.remove(old)
    clusters = max(2, round(r['trips'] / BATCH_TRIPS))
    with open(os.path.join(run, 'log.txt'), 'w') as log:
        subprocess.run([PROGRAM, r['path'], '-evsp', '-bp', '-cg-rf', '-cg-pr', 'mo', '-spar',
                        '-batch-nbc', str(clusters), '-batch-nbp', str(PARTITIONS), '-bb-d', '-s'],
                       cwd=run, check=True, stdout=log, stderr=subprocess.STDOUT)
    files = glob.glob(os.path.join(run, 'out', f"{r['name']}-*.txt"))
    if not files:
        raise RuntimeError(f"{r['name']}：排車程式沒有產生解，請看 {run}/log.txt")
    text = open(max(files, key=lambda f: int(re.search(r'-(\d+)\.txt$', f).group(1)))).read()
    for message in CHECKER_ERRORS:
        if message in text:
            raise RuntimeError(f"{r['name']}：排車程式自己的檢查沒過（{message}）")
    return _read(r, text)


def _read(r, text):
    """頂點順序：場站、充電站、班次。"""
    trips, info = ga_instances.build(r['level'])
    dist = ga_to_parmentier.real_km(info)
    first_trip = 1 + len(r['stations'])
    deadhead, service = 0, 0
    blocks, used = [], set()
    for vertices in re.findall(r'Route \d+ \([\d.e+-]+\):((?: \d+)+)', text):
        ids = [int(x) for x in vertices.split()]
        blocks.append([r['ids'][v - first_trip] for v in ids if v >= first_trip])
        used |= {r['stations'][v - 1] for v in ids if 1 <= v < first_trip}
        leave, reach = 0, 0
        for v in ids[1:]:
            if v >= first_trip:
                trip = trips[r['ids'][v - first_trip]]
                reach, service = trip.sloc, service + trip.dist
                deadhead += dist[leave][reach]
                leave = trip.eloc
            else:
                reach = r['stations'][v - 1] if v else 0
                deadhead += dist[leave][reach]
                leave = reach
    cost = 10000 * len(blocks) + deadhead * ga_to_parmentier.UNITS_PER_KM
    return blocks, used, cost, service + deadhead


def schedule(level, fixed_route, threads, workdir):
    trips, info = ga_instances.build(level)
    names = [info['depot']] + [f"{l}-CP{c}" for l in info['lines'] for c in (1, 2)]
    routes = info['lines'] if fixed_route else [None]
    with ThreadPoolExecutor(max_workers=max(1, min(threads, len(routes)))) as pool:
        solved = list(pool.map(lambda route: _solve(level, route, workdir), routes))
    blocks, stations, cost, km, per_route = [], set(), 0.0, 0, {}
    for route, (b, used, c, distance) in zip(routes, solved):
        blocks += b
        stations |= used
        cost += c
        km += distance
        if route is not None:
            per_route[route] = dict(trips=sum(len(x) for x in b), vehicles=len(b),
                                    stations=[names[s] for s in sorted(used)], total_cost=c)
    blocks = [sorted(b, key=lambda i: trips[i].start) for b in blocks]
    ev = cc.vehicle_eval(trips, blocks)
    return dict(blocks=blocks, vehicles=len(blocks), km=round(km), covered=ev['covered'], trips=len(trips),
                duplicated=ev['duplicated'], late=ev['late'],
                stations=[names[s] for s in sorted(stations)], total_cost=round(cost, 2),
                mixed_route_vehicles=sum(len({(trips[i].sloc - 1) // 2 for i in b}) > 1 for b in blocks),
                per_route=per_route)
