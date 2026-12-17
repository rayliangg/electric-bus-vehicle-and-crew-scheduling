"""Run the original Python NGS and write the same JSON and trace as the C++ version (first 6 trace columns).
"""
import json
import os
import sys
import time

sys.dont_write_bytecode = True

if __name__ == '__main__':
    args = sys.argv[1:]
    max_iter, trace_path = None, None
    if '--max-iter' in args:
        k = args.index('--max-iter'); max_iter = int(args[k + 1]); del args[k:k + 2]
    if '--trace' in args:
        k = args.index('--trace'); trace_path = os.path.abspath(args[k + 1]); del args[k:k + 2]
    src, workdir, size, number, limit, out = args
    sys.path.insert(0, os.path.abspath(src))
    out = os.path.abspath(out)
    os.chdir(workdir)
    try:
        import numpy  # noqa: F401
    except ImportError:
        # The original imports numpy but never uses it, so an empty module is enough.
        import types
        sys.modules['numpy'] = types.ModuleType('numpy')
    import config as conf
    from data import Instance
    from algorithm import ConstructionAlgorithm, TabuSearch
    if max_iter is None:
        max_iter = conf.MAX_ITER

    inst = Instance.read_data(size, number)

    def duties(sol):
        return [[leg.id for leg in e.bus_legs] for e in sol.employees.values() if len(e.bus_legs)]

    def owners(sol):
        return {leg.id: eid for eid, e in sol.employees.items() for leg in e.bus_legs}

    t0 = time.time()
    init = ConstructionAlgorithm(inst).apply()
    init.evaluate(inst)
    res = dict(construct_value=init.value, construct_sec=time.time() - t0, construct_duties=duties(init))
    print('construction', init.value, len(res['construct_duties']), 'duties', flush=True)

    trace = []
    state = dict(prev=owners(init), best=init.value)

    class TimedTabu(TabuSearch):
        iters = 0

        def stopping_criteria(self, iteration):
            TimedTabu.iters = iteration
            if iteration >= 2:          # the move of iteration-1 has just been applied to `init`
                cur = owners(init)
                moved = [(l, state['prev'][l], cur[l]) for l in cur if cur[l] != state['prev'][l]]
                assert len(moved) == 1, moved
                state['best'] = min(state['best'], init.value)
                trace.append((iteration - 1, init.value, state['best']) + moved[0])
                state['prev'] = cur
            return iteration < conf.MAX_ITER and iteration < max_iter and time.time() - t1 < float(limit)

    t1 = time.time()
    try:
        best_value, best = TimedTabu(inst).apply(init)
        res.update(tabu_value=best_value, tabu_duties=duties(best))
    except Exception as e:
        res.update(tabu_error=repr(e))
    res.update(tabu_sec=time.time() - t1, tabu_iters=TimedTabu.iters)
    json.dump(res, open(out, 'w'))
    if trace_path:
        with open(trace_path, 'w') as f:
            for row in trace:
                f.write(' '.join(map(str, row)) + '\n')
    print('tabu', res.get('tabu_value'), 'iters', res['tabu_iters'], 'sec', round(res['tabu_sec'], 1))
