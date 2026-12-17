"""Write the input file for evsp_highs (format: see EVSPLoader.cpp).

Unit is one deadhead minute (1 km = 3). The matrix is used as time, energy and cost.
Battery 300 kWh, minimum 45, 1.5 kWh per km, 2.505 kWh charged per minute. Every stop can charge.
"""
import os
import ga_instances

HERE = os.path.dirname(os.path.abspath(__file__))
UNITS_PER_KM = 60 / ga_instances.DEADHEAD_SPEED
MAXC, MINC, PER_KM, PER_MIN = 300.0, 45.0, 1.5, 2.505     # capacity, minimum (kWh), use per km, charge per minute (kWh)
CAPACITY_KM = (MAXC - MINC) / PER_KM
FAR = 100000
HORIZON = 1700


def real_km(info):
    """Deadhead distance between stops (km). 0 is the depot; route li ends at 1+2li and 2+2li."""
    idx = [2 * ga_instances.LINES.index(l) + cp for l in info['lines'] for cp in (0, 1)]
    depot = ga_instances.DEPOT_DIST[info['depot']]
    return [[0] + [depot[i] for i in idx]] + [[depot[a]] + [ga_instances.CP_DIST[a][b] for b in idx] for a in idx]


def convert(level, route=None):
    """Return name, level, path, ids (level-wide trip index of the k-th trip) and stations (stop of each charging vertex)."""
    trips, info = ga_instances.build(level)
    km, name = real_km(info), f'GA_{level}'
    stations = list(range(len(km)))
    if route is not None:
        li = info['lines'].index(route)
        trips = [t for t in trips if (t.sloc - 1) // 2 == li]
        stations = [0, 1 + 2 * li, 2 + 2 * li]
        name += f'_route_{route}'
    units = [[x * UNITS_PER_KM for x in row] for row in km]
    n, first_trip = len(trips), 1 + len(stations)
    leave = [0] + stations + [t.eloc for t in trips]      # stop where the vehicle leaves this vertex
    reach = [0] + stations + [t.sloc for t in trips]      # stop to reach to enter this vertex
    folder = os.path.join(HERE, '..', 'parmentier_highs', 'instances', 'ga')
    os.makedirs(folder, exist_ok=True)
    path = os.path.join(folder, f'{name}.txt')
    with open(path, 'w') as f:
        f.write(f"1\n{len(stations)}\n{n}\n{n}\n1\n\n")
        f.write(f"0 {HORIZON} 0 0\n" * (1 + len(stations)))
        for t in trips:
            f.write(f"{t.start} {t.end} {t.end - t.start} {t.dist * UNITS_PER_KM:g}\n")
        for v, a in enumerate(leave):
            row = []
            for w, b in enumerate(reach):
                far = v >= first_trip and w >= first_trip and km[a][b] > ga_instances.MAX_DIRECT_KM
                row.append('0' if v == w else str(FAR) if far else f"{units[a][b]:g}")
            f.write(' '.join(row) + '\n')
        f.write(f"{CAPACITY_KM * UNITS_PER_KM:g}\n{PER_KM / UNITS_PER_KM / PER_MIN:.9f}\n")
    return dict(name=name, level=level, path=os.path.abspath(path), trips=n, ids=[t.id for t in trips], stations=stations)
