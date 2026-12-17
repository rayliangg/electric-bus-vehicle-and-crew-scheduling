"""Fill data/results/ into template.html and write index.html (Chinese) and index_en.html (English)."""
import json
import os
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.dirname(HERE)
sys.path.insert(0, os.path.join(ROOT, 'common'))
import crew_common  # noqa: E402
import ga_instances  # noqa: E402


def minutes(text):
    h, m = text.split(':')
    return int(h) * 60 + int(m)


def check_duties(raw, names, summary):
    """Per driver: [minutes from depot to depot, 1 if over 4 hours without a 30-minute gap].

    Exits when the totals differ from summary.json.
    """
    checks = []
    for d in raw:
        pieces = [crew_common.Piece(i, p['vehicle'], minutes(p['start']), minutes(p['end']),
                                    names.index(p['from_stop']), names.index(p['to_stop']))
                  for i, p in enumerate(d['pieces'])]
        ev = crew_common.duty_eval(pieces, [[p.id for p in pieces]])
        checks.append([ev['span_total'], ev['over4h']])
    over_span = sum(span > ga_instances.instance.MAXDUTY for span, _ in checks)
    over4h = sum(flag for _, flag in checks)
    if (over_span, over4h) != (summary['over_span'], summary['over4h']):
        sys.exit(f'driver checks do not match summary.json: {over_span}, {over4h}')
    return checks


def main():
    data = {}
    for level in ga_instances.LEVELS:
        trips, info = ga_instances.build(level)
        names = [info['depot']] + [f"{l}-CP{c}" for l in info['lines'] for c in (1, 2)]
        entry = dict(
            # start, end, from, to, route
            trips=[[t.start, t.end, names[t.sloc], names[t.eloc],
                    ga_instances.LINES.index(info['lines'][(t.sloc - 1) // 2])] for t in trips],
            modes={})
        for vehicle in ('free', 'fixed'):
            for driver in ('free', 'fixed'):
                folder = os.path.join(ROOT, 'data', 'results', f'GA_{level}', f'vehicle_{vehicle}_driver_{driver}')
                if not os.path.exists(os.path.join(folder, 'summary.json')):
                    sys.exit(f'missing results: {folder}; run run.py --all-combinations first')
                full = json.load(open(os.path.join(folder, 'summary.json')))
                summary = dict(vehicle={k: full['vehicle'][k] for k in ('vehicles', 'km')},
                               driver={k: full['driver'][k] for k in ('duties', 'over_span', 'over4h')})
                blocks = [[int(x) - 1 for x in line.split()[2:]]
                          for line in open(os.path.join(folder, 'vehicles.txt')) if not line.startswith('#')]
                raw = json.load(open(os.path.join(folder, 'drivers.json')))
                duties = [[[minutes(p['start']), minutes(p['end']), p['from_stop'], p['to_stop'],
                            ga_instances.LINES.index(p['route']), p['vehicle'], [t - 1 for t in p['trips']]]
                           for p in d['pieces']]
                          for d in raw]
                entry['modes'][f'{vehicle}_{driver}'] = dict(
                    summary=summary, blocks=blocks, duties=duties, checks=check_duties(raw, names, summary['driver']))
        data[level] = entry
    page = open(os.path.join(HERE, 'template.html'), encoding='utf-8').read()
    payload = json.dumps(dict(lines=ga_instances.LINES, levels=data),
                         ensure_ascii=False, separators=(',', ':'))
    page = page.replace('/*DATA*/null', payload.replace('</', '<\\/'))
    for language, name in (('zh', 'index.html'), ('en', 'index_en.html')):
        out = os.path.join(HERE, name)
        with open(out, 'w', encoding='utf-8') as f:
            f.write(page.replace("/*LANG*/'zh'", repr(language)))
        print(out, f'{os.path.getsize(out) // 1024} KB')


if __name__ == '__main__':
    main()
