"""Usage: python gen_ga.py <level> <output folder>

Cuts the bus schedule in data/results/GA_<level>/vehicle_free_driver_free/vehicles.txt into pieces of work
and writes them as NGS input files.
"""
import os
import sys

sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', '..', 'common'))
import crew_common as cc   # noqa: E402
import ga_instances        # noqa: E402
import instance            # noqa: E402

level, outdir = sys.argv[1], sys.argv[2]
trips, _ = ga_instances.build(level)
blocks = cc.load_blocks(level)
pieces = cc.make_pieces(trips, blocks, level)
d = os.path.join(outdir, 'busdriver_instances')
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
print(level, len(pieces), 'pieces ->', d)
