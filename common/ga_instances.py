"""Qingdao instances: timetables from the xlsx, distances copied from Tables 6 and 7 of the parameter docx.

Not given by the data: a trip is as long as the CP1-CP2 deadhead; there is one depot (smallest total distance);
a direct deadhead between two stops longer than MAX_DIRECT_KM is not allowed (a bus or driver can still go
through the depot or a charging stop).
"""
import datetime
import os
import openpyxl
import instance
from instance import Trip, D

HERE = os.path.dirname(os.path.abspath(__file__))
XLSX = os.path.join(HERE, '..', 'data', 'qingdao', 'extracted', 'Timetables of the 7 problem instances.xlsx')
DEADHEAD_SPEED = 20          # km/h, from the data description
MAX_DIRECT_KM = 10
FAR = 10 ** 6

LINES = ['4', '59', '60', '803', 'k1']
TRAVEL = {'4': 70, '59': 35, '60': 50, '803': 41, 'k1': 65}     # CP1-CP2 running time (minutes)
# Table 6: stop-to-stop deadhead km, order 4-CP1, 4-CP2, 59-CP1, 59-CP2, 60-CP1, 60-CP2, 803-CP1, 803-CP2, k1-CP1, k1-CP2
CP_DIST = [
    [0, 24, 6, 19, 6, 26, 0, 15, 6, 42],
    [24, 0, 17, 4, 17, 3, 24, 10, 17, 18],
    [6, 17, 0, 11, 0, 19, 6, 9, 0, 29],
    [19, 4, 11, 0, 11, 7, 19, 8, 11, 23],
    [6, 17, 0, 11, 0, 19, 6, 9, 0, 29],
    [26, 3, 19, 7, 19, 0, 26, 14, 19, 15],
    [0, 24, 6, 19, 6, 26, 0, 15, 6, 42],
    [15, 10, 9, 8, 9, 14, 15, 0, 9, 27],
    [6, 17, 0, 11, 0, 19, 6, 9, 0, 29],
    [42, 18, 29, 23, 29, 15, 42, 27, 29, 0],
]
# Table 7: depot-to-stop deadhead km
DEPOT_DIST = {
    'Ea': [16, 8, 10, 4, 10, 11, 16, 9, 10, 27],
    'Eb': [14, 10, 8, 5, 8, 13, 14, 9, 8, 29],
    'Ec': [17, 13, 11, 12, 11, 17, 17, 4, 11, 29],
    'Ed': [17, 6, 11, 1, 11, 9, 17, 7, 11, 25],
    'Ee': [24, 2, 18, 5, 18, 1, 24, 12, 18, 17],
    'Ef': [12, 10, 29, 6, 29, 14, 12, 6, 29, 6],
    'Eg': [13, 12, 7, 9, 7, 16, 13, 2, 7, 29],
}

LEVELS = {            # level -> routes
    '100': ['59'],
    '200': ['4'],
    '400': ['4', '59', '60'],
    '800': ['4', '59', '60', '803', 'k1'],
}


def _timetables():
    ws = openpyxl.load_workbook(XLSX, data_only=True)['Timetables of real-2']
    rows = list(ws.iter_rows(min_row=4, values_only=True))
    tt = {}
    for li, line in enumerate(LINES):
        for cp in (0, 1):
            col = [r[2 * li + cp] for r in rows]
            tt[line, cp] = [v.hour * 60 + v.minute for v in col if isinstance(v, datetime.time)]
    return tt


def build(level):
    """Return (trips, info) and fill instance.TT for this level."""
    lines = LEVELS[level]
    tts = _timetables()
    idx = [2 * LINES.index(l) + cp for l in lines for cp in (0, 1)]     # stops in use
    depot = min(DEPOT_DIST, key=lambda e: sum(DEPOT_DIST[e][i] for i in idx))
    k = len(idx) + 1
    tt = [[0] * k for _ in range(k)]
    for a, ia in enumerate(idx, start=1):
        tt[D][a] = tt[a][D] = round(DEPOT_DIST[depot][ia] / DEADHEAD_SPEED * 60)
        for b, ib in enumerate(idx, start=1):
            km = CP_DIST[ia][ib]
            if km > MAX_DIRECT_KM:
                tt[a][b] = FAR
            else:
                tt[a][b] = round(km / DEADHEAD_SPEED * 60)
    raw = []
    for li, line in enumerate(lines):
        c1, c2 = 1 + 2 * li, 2 + 2 * li
        km = CP_DIST[2 * LINES.index(line)][2 * LINES.index(line) + 1]
        for st in tts[line, 0]:
            raw.append((st, st + TRAVEL[line], c1, c2, km))
        for st in tts[line, 1]:
            raw.append((st, st + TRAVEL[line], c2, c1, km))
    raw.sort()
    instance.TT[:] = tt
    trips = [Trip(i, *t) for i, t in enumerate(raw)]
    return trips, dict(lines=lines, depot=depot)
