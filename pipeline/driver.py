"""切工作段，再呼叫 ngs_cpp/bin/ngs_bdsp 排人。

固定路線就是各路線分組各自解，結果加起來。
"""
import json
import os
import subprocess
from concurrent.futures import ThreadPoolExecutor

import paths
import crew_common as cc
import instance

NGS = os.path.join(paths.ROOT, 'ngs_cpp', 'bin', 'ngs_bdsp')


def _write_instance(pieces, run):
    """NGS 要的三個 CSV。"""
    d = os.path.join(run, 'busdriver_instances')
    os.makedirs(d, exist_ok=True)
    k = len(instance.TT)
    with open(os.path.join(d, 'realistic_ga_0.csv'), 'w') as f:
        f.write('tour,start,end,startPos,endPos\n')
        for p in pieces:
            f.write(f"{p.veh + 1},{p.start},{p.end},{p.sloc},{p.eloc}\n")
    with open(os.path.join(d, 'realistic_ga_0_dist.csv'), 'w') as f:
        for a in range(k):
            f.write(','.join(str(cc.travel(a, b)) for b in range(k)) + '\n')
    with open(os.path.join(d, 'realistic_ga_0_extra.csv'), 'w') as f:
        f.write(','.join(str(cc.travel(0, a)) for a in range(k)) + '\n')
        f.write(','.join(str(cc.travel(a, 0)) for a in range(k)) + '\n')


def _solve(pieces, run):
    """NGS 的工作段編號是 CSV 列號（從 1 起）。"""
    _write_instance(pieces, run)
    out = os.path.join(run, 'ngs.json')
    subprocess.run([NGS, run, 'ga', '0', '600', out, '--quiet'],
                   check=True, stdout=subprocess.DEVNULL)
    res = json.load(open(out))
    stage = 'tabu' if res.get('tabu_duties') else 'construct'
    return [[pieces[i - 1].id for i in d] for d in res[f'{stage}_duties']], res[f'{stage}_value']


def schedule(level, trips, blocks, fixed_route, threads, workdir, route_names):
    pieces = cc.make_pieces(trips, blocks, level)
    groups = {}
    for p in pieces:
        name = f'route_{route_names[p.line]}' if fixed_route else 'all'
        groups.setdefault(name, []).append(p)
    with ThreadPoolExecutor(max_workers=max(1, min(threads, len(groups)))) as pool:
        solved = list(pool.map(lambda g: _solve(g[1], os.path.join(workdir, g[0])), groups.items()))
    duties = [duty for d, _ in solved for duty in d]
    cost = sum(c for _, c in solved)
    line_of = {p.id: p.line for p in pieces}
    ev = cc.duty_eval(pieces, duties)
    ev['cost'] = cost
    ev['mixed_route_duties'] = sum(len({line_of[x] for x in d}) > 1 for d in duties)
    return dict(pieces=pieces, duties=duties, eval=ev)
