"""Cut pieces of work and compute the indicators.

Cut when the vehicle waits CUT_GAP minutes or more, the piece would exceed MAX_SPAN, the route changes,
or the bus would reach the next trip late.
A deadhead at a cut belongs to the earlier piece, which can then exceed MAX_SPAN.
"""
import os
from dataclasses import dataclass, field

import instance

HERE = os.path.dirname(os.path.abspath(__file__))
FAR = 10 ** 5
CUT_GAP = 30
MAX_SPAN = {'100': 0, '200': 150, '400': 240, '800': 240}     # 0 = one trip per piece


def travel(a, b):
    """Go through the depot when too far."""
    TT = instance.TT
    return TT[a][b] if TT[a][b] < FAR else TT[a][0] + TT[0][b]


def load_blocks(level):
    """Trip numbers become 0-based."""
    path = os.path.join(HERE, '..', 'data', 'results', f'GA_{level}', 'vehicle_free_driver_free', 'vehicles.txt')
    blocks = []
    for line in open(path):
        if not line.startswith('#'):
            blocks.append([int(x) - 1 for x in line.split()[2:]])
    return blocks


def vehicle_eval(trips, blocks):
    seen, late = [], 0
    for blk in blocks:
        blk = sorted(blk, key=lambda i: trips[i].start)
        for i, j in zip(blk, blk[1:]):
            a, b = trips[i], trips[j]
            if a.end + travel(a.eloc, b.sloc) > b.start:
                late += 1
        seen += blk
    return dict(covered=len(set(seen)), duplicated=len(seen) - len(set(seen)), late=late)


@dataclass
class Piece:
    id: int
    veh: int
    start: int
    end: int
    sloc: int
    eloc: int
    trips: list = field(default_factory=list)

    @property
    def line(self):
        return (self.sloc - 1) // 2


def make_pieces(trips, blocks, level):
    max_span = MAX_SPAN[level]
    out = []
    for v, blk in enumerate(blocks):
        blk = sorted(blk, key=lambda i: trips[i].start)
        cur = None
        for i in blk:
            t = trips[i]
            if cur is not None:
                arrive = cur.end + travel(cur.eloc, t.sloc)
                same_line = (t.sloc - 1) // 2 == cur.line
                if max_span and same_line and t.start - arrive < CUT_GAP and t.end - cur.start <= max_span \
                        and arrive <= t.start:
                    cur.end, cur.eloc = t.end, t.eloc
                    cur.trips.append(i)
                    continue
                if travel(cur.eloc, t.sloc) > 0:      # the earlier driver takes the bus there
                    cur.end, cur.eloc = arrive, t.sloc
                out.append(cur)
            cur = Piece(0, v, t.start, t.end, t.sloc, t.eloc, [i])
        out.append(cur)
    out.sort(key=lambda p: (p.start, p.end, p.veh))
    for k, p in enumerate(out):
        p.id = k + 1
    return out


def duty_eval(pieces, duties):
    """
    span: leaving the depot until back at the depot
    over4h: more than 4 hours without a 30-minute gap (not pure driving time)
    over_span: span longer than MAXDUTY
    """
    by = {p.id: p for p in pieces}
    used = [x for d in duties for x in d]
    spans, move_late, over4h, drive = [], 0, 0, 0
    for d in duties:
        ps = sorted((by[x] for x in d), key=lambda p: p.start)
        spans.append(ps[-1].end + travel(ps[-1].eloc, 0) - (ps[0].start - travel(0, ps[0].sloc)))
        run, worst = ps[0].end - ps[0].start, 0
        for a, b in zip(ps, ps[1:]):
            if not (a.veh == b.veh and a.eloc == b.sloc) and a.end + travel(a.eloc, b.sloc) > b.start:
                move_late += 1
            worst = max(worst, run)
            run = (b.end - b.start) if b.start - a.end >= 30 else run + (b.end - a.end)
        worst = max(worst, run)
        over4h += worst > 240
        drive += sum(p.end - p.start for p in ps)
    return dict(duties=len(duties), span_total=sum(spans), span_max=max(spans) if spans else 0,
                drive_total=drive, over_span=sum(s > instance.MAXDUTY for s in spans), over4h=int(over4h),
                move_late=move_late, covered=len(set(used)), duplicated=len(used) - len(set(used)),
                pieces=len(pieces))

