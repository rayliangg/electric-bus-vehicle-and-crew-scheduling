"""Check that bin/ngs_bdsp gives the same result as the original Python in ../python_orig.
"""
import json
import os
import subprocess
import sys
import time

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.dirname(HERE)
BIN = os.path.join(ROOT, 'bin', 'ngs_bdsp')
PY = os.path.join(ROOT, '..', 'environment', 'venv', 'bin', 'python')
SRC = os.path.join(ROOT, 'python_orig')
INST = os.path.join(HERE, 'instances')

# (name, run_dir, size, number, max_iter)
CASES = [('ga_100', os.path.join(INST, 'ga_100'), 'ga', '0', 300)]
for lv in ('200', '400', '800'):
    CASES.append((f'ga_{lv}', os.path.join(INST, f'ga_{lv}'), 'ga', '0', 50))
    CASES.append((f'ga_{lv}_full', os.path.join(INST, f'ga_{lv}'), 'ga', '0', 300))


def run(cmd):
    r = subprocess.run(cmd, capture_output=True, text=True)
    if r.returncode:
        print(r.stdout[-2000:], r.stderr[-2000:])
        raise SystemExit(f'failed: {cmd}')


def read_trace(p):
    # first 6 columns: iter value best leg from to
    return [tuple(int(x) for x in line.split()[:6]) for line in open(p) if line.strip()]


def main():
    args = sys.argv[1:]
    py = 'orig'          # part of the cached result file names
    only = args[args.index('--only') + 1:] if '--only' in args else None
    cases = [c for c in CASES if only is None or c[0] in only]
    resdir = os.path.join(HERE, 'results')
    os.makedirs(resdir, exist_ok=True)
    lines = []
    all_ok = True
    for name, rd, size, num, it in cases:
        tag = f'{name}_it{it}_{py}'
        pj, pt = os.path.join(resdir, tag + '.py.json'), os.path.join(resdir, tag + '.py.trace')
        cj, ct = os.path.join(resdir, tag + '.cpp.json'), os.path.join(resdir, tag + '.cpp.trace')
        if not (os.path.exists(pj) and os.path.exists(pt)):
            run([PY, os.path.join(HERE, 'py_run.py'), SRC, rd, size, num, '1e9', pj + '.tmp',
                 '--max-iter', str(it), '--trace', pt])
            os.replace(pj + '.tmp', pj)
        run([BIN, rd, size, num, '1e9', cj, '--max-iter', str(it), '--trace', ct, '--quiet'])
        a, b = json.load(open(pj)), json.load(open(cj))
        diffs = [k for k in ('construct_value', 'construct_duties', 'tabu_value', 'tabu_duties',
                             'tabu_iters', 'tabu_error') if a.get(k) != b.get(k)]
        ta, tb = read_trace(pt), read_trace(ct)
        if ta != tb:
            first = next((k for k in range(min(len(ta), len(tb))) if ta[k] != tb[k]), min(len(ta), len(tb)))
            diffs.append(f'trace (first diff at row {first}: py {ta[first:first+1]} cpp {tb[first:first+1]})')
        ok = not diffs
        all_ok &= ok
        legs = sum(len(d) for d in a['construct_duties'])
        line = (f"{name:14s} legs={legs:4d} iters={it:3d} construct={a['construct_value']} "
                f"tabu={a.get('tabu_value', a.get('tabu_error'))} duties={len(a.get('tabu_duties', []))} "
                f"py_tabu_sec={a['tabu_sec']:.1f} cpp_tabu_sec={b['tabu_sec']:.3f} "
                f"{'SAME' if ok else 'DIFF ' + '; '.join(diffs)}")
        print(line, flush=True)
        lines.append(line)
    with open(os.path.join(resdir, f'summary_{py}.txt'), 'a') as f:
        f.write(time.strftime('# %Y-%m-%d %H:%M:%S\n') + '\n'.join(lines) + '\n')
    print('ALL SAME' if all_ok else 'SOME DIFFER')
    sys.exit(0 if all_ok else 1)


if __name__ == '__main__':
    main()
