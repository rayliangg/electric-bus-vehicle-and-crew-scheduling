"""跑排車和排人。

  python run.py 400 800 [--fixed-vehicle-route] [--fixed-driver-route]
  python run.py --all-combinations

輸出在 data/results/GA_<等級>/<組合>/：vehicles.txt（班次編號從 1 起）、drivers.json、summary.json。
執行過程的檔案在 data/results/GA_<等級>/vehicle_<free|fixed>/、<組合>/ngs/ 和 parmentier_highs/instances/ga/。
"""
import argparse
import json
import os
import sys

sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), 'pipeline'))
import paths     # noqa: E402
import vehicle   # noqa: E402
import driver    # noqa: E402
import ga_instances  # noqa: E402

LEVELS = ['100', '200', '400', '800']


def hhmm(t):
    return f"{t // 60:02d}:{t % 60:02d}"


def mode_name(fixed_vehicle, fixed_driver):
    return f"vehicle_{'fixed' if fixed_vehicle else 'free'}_driver_{'fixed' if fixed_driver else 'free'}"


def write_outputs(out, level, trips, info, v, d):
    os.makedirs(out, exist_ok=True)
    route = lambda i: info['lines'][(trips[i].sloc - 1) // 2]   # noqa: E731
    with open(os.path.join(out, 'vehicles.txt'), 'w') as f:
        f.write('# vehicle routes trips... (trip numbers start at 1)\n')
        for k, b in enumerate(v['blocks'], start=1):
            routes = '/'.join(sorted({route(i) for i in b}))
            f.write(f"{k} {routes} " + ' '.join(str(i + 1) for i in b) + '\n')
    names = [info['depot']] + [f"{l}-CP{c}" for l in info['lines'] for c in (1, 2)]
    by = {p.id: p for p in d['pieces']}
    drivers = []
    for k, duty in enumerate(d['duties'], start=1):
        ps = sorted((by[x] for x in duty), key=lambda p: p.start)
        drivers.append(dict(driver=k, pieces=[dict(
            vehicle=p.veh + 1, trips=[i + 1 for i in p.trips], start=hhmm(p.start), end=hhmm(p.end),
            from_stop=names[p.sloc], to_stop=names[p.eloc], route=info['lines'][p.line]) for p in ps]))
    json.dump(drivers, open(os.path.join(out, 'drivers.json'), 'w'), ensure_ascii=False, indent=1)
    summary = dict(level=level,
                   vehicle={k: x for k, x in v.items() if k != 'blocks'},
                   driver=d['eval'])
    json.dump(summary, open(os.path.join(out, 'summary.json'), 'w'), ensure_ascii=False, indent=1)
    return summary


def describe(level, fixed_vehicle, fixed_driver, s):
    v, e = s['vehicle'], s['driver']
    print(f"GA_{level}｜車輛{'固定' if fixed_vehicle else '不限'}路線、司機{'固定' if fixed_driver else '不限'}路線")
    print(f"  車輛：{v['vehicles']} 台，{v['km']} 公里，用到的充電站 {len(v['stations'])} 座（{'、'.join(v['stations'])}），"
          f"目標值 {v['total_cost']:,.0f}，跨路線的車 {v['mixed_route_vehicles']} 台，"
          f"班次涵蓋 {v['covered']}/{v['trips']}")
    print(f"  司機：{e['duties']} 位，工作段 {e['pieces']} 段，上班到下班超過 540 分鐘 {e['over_span']} 位，"
          f"超過 4 小時沒有 30 分鐘空檔 {e['over4h']} 位，換站來不及 {e['move_late']} 次，"
          f"跨路線的司機 {e['mixed_route_duties']} 位，工作段涵蓋 {e['covered']}/{e['pieces']}，目標值 {e['cost']:,.0f}", flush=True)


def main():
    ap = argparse.ArgumentParser(add_help=False)
    ap.add_argument('levels', nargs='*', default=LEVELS, metavar='等級')
    ap.add_argument('--fixed-vehicle-route', action='store_true')
    ap.add_argument('--fixed-driver-route', action='store_true')
    ap.add_argument('--all-combinations', action='store_true')
    ap.add_argument('--threads', type=int, default=os.cpu_count(), metavar='N')
    ap.add_argument('--output', default=os.path.join(paths.ROOT, 'data', 'results'), metavar='資料夾')
    a = ap.parse_args()
    bad = [lv for lv in a.levels if lv not in LEVELS]
    if bad:
        ap.error(f"沒有這個等級：{'、'.join(bad)}（只有 {'、'.join(LEVELS)}）")

    combos = ([(fv, fd) for fv in (False, True) for fd in (False, True)] if a.all_combinations
              else [(a.fixed_vehicle_route, a.fixed_driver_route)])
    table = []
    for lv in a.levels:
        trips, info = ga_instances.build(lv)
        vehicles = {}
        for fv, fd in combos:
            if fv not in vehicles:      # 排車結果共用
                vehicles[fv] = vehicle.schedule(lv, fv, a.threads, os.path.join(
                    a.output, f'GA_{lv}', f"vehicle_{'fixed' if fv else 'free'}"))
            v = vehicles[fv]
            out = os.path.join(a.output, f'GA_{lv}', mode_name(fv, fd))
            d = driver.schedule(lv, trips, v['blocks'], fd, a.threads, os.path.join(out, 'ngs'), info['lines'])
            s = write_outputs(out, lv, trips, info, v, d)
            describe(lv, fv, fd, s)
            table.append((lv, fv, fd, s))
    if a.all_combinations:
        print('\n等級｜車輛｜司機｜車數｜車公里｜充電站｜司機數｜超過 540 分鐘｜超過 4 小時沒空檔｜跨路線的司機｜車輛成本｜司機成本')
        for lv, fv, fd, s in table:
            v, e = s['vehicle'], s['driver']
            print(f"{lv}｜{'固定' if fv else '不限'}｜{'固定' if fd else '不限'}｜{v['vehicles']}｜{v['km']}｜"
                  f"{len(v['stations'])}｜{e['duties']}｜{e['over_span']}｜{e['over4h']}｜{e['mixed_route_duties']}｜"
                  f"{v['total_cost']:,.0f}｜{e['cost']:,.0f}")


if __name__ == '__main__':
    main()
