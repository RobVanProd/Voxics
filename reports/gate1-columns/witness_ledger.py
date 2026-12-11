#!/usr/bin/env python3
"""Trace only the indicated frozen body pairs. No fresh simulation."""
import argparse
import json
import math
from pathlib import Path
import subprocess

import joint_lift as jl
from verify import require

# Each link is named by its lower original body ID.
CASES = [
    ('stack', 'slip', 133, 0, 97),
    ('stack', 'slip', 137, 2, 97),
    ('stack', 'slip', 140, 3, 97),
    ('stack', 'stock', 133, 0, 97),
    ('five', 'stock', 133, 0, 97),
    ('five', 'slip', 137, 2, 97),
    ('stack', 'hold115', 115, 0, 97),
    ('five', 'hold115', 115, 0, 97),
    ('stack', 'hold115', 115, 0, 169),
    ('stack', 'slip', 133, 0, 25),
]
EPS = 1e-12


# SHA-256 of repr(selected tuples) from joint_lift's original pairs.csv,
# in CASES then sweep order, (native, joint, native_retained, joint_retained).
PRIOR_PAIRS = '62a4ec3f25bcc33b3d6321a7cf5bcb38e6685b4887255dbc4762ede0bcfba8c4'


def read(proc, tag):
    line = proc.stdout.readline().split()
    require(line[:1] == [tag], 'expected '+tag)
    return line[1:]


def inspect(proc, sample, d, trial):
    name, label, tick, step, lower = sample
    prefix = dict(case=name, branch=label, tick=tick, substep=step, a=lower, b=lower+36)
    proc.stdin.write(jl.request(d))
    proc.stdin.flush()
    for k in range(2):
        jl.project(proc, d, k)
    i = trial.ids.index(lower)+1
    values = [i]
    for idx in (i-1, i):
        b = d['B'][idx]
        values.extend((*b[2:5], *b[14:], *b[5:11], d['Y'][idx][3]))
    for f, j in zip(d['F'], d['J']):
        if f[:2] == (i, i+1):
            values.extend((f[2], j[2]))
    proc.stdin.write(' '.join(map(str, values))+'\n')
    proc.stdin.flush()
    count, duplicates, margin, attempts = read(proc, 'R')
    proposals = [[], []]
    for _ in range(int(attempts)):
        side, *x = read(proc, 'T')
        proposals[int(side)].append(tuple(map(float, x)))
    candidates = []
    for _ in range(int(count)):
        code, kept, *data = read(proc, 'F')
        fields = 'separation ax ay az bx by bz nx ny nz'.split()
        candidates.append(dict(feature=int(code), kept=int(kept), **dict(zip(fields, map(float, data)))))
    require(sum(x['kept'] for x in candidates) == 4, 'retained membership')
    traces = {}
    for tag in 'BIPQUV':
        phase, depth, gap, axis, axis_gap, *v = read(proc, 'S')
        require(phase == tag, 'observation order')
        edge = None
        if int(axis) >= 6:
            a, b, error, *coords = read(proc, 'E')
            edge = dict(neighbors=(int(a), int(b)), closure=float(error),
                        local_a=tuple(map(float, coords[:3])), local_b=tuple(map(float, coords[3:])))
        links = []
        for entry in candidates:
            fields = 'frozen da db normal_error support_gap tangent_gap'.split()
            links.append(dict(**entry, **dict(zip(fields, map(float, read(proc, 'C'))))))
        require(all(math.isfinite(x) for link in links for x in link.values()), 'finite witnesses')
        traces[phase] = dict(sat=float(depth), runner_gap=float(gap), axis=int(axis),
                             axis_gap=float(axis_gap), voxel_a=tuple(map(int, v[:3])),
                             voxel_b=tuple(map(int, v[3:6])), normal=tuple(map(float, v[6:])), rows=links, edge=edge)
    prior_pairs = []
    for k, (u, v) in enumerate([('P', 'U'), ('Q', 'V')]):
        data = list(map(float, read(proc, 'A')))[len(jl.STATS):]
        n = len(trial.ids)
        require(len(data) == n*(n+1)*2, 'all pairs')
        offset = 2*((i+1)*i//2+i)
        half = len(data)//2
        row = (data[offset], data[half+offset], data[offset+1], data[half+offset+1])
        for idx, phase in enumerate((u, v)):
            t = traces[phase]
            require(t['sat'] == row[idx] and max(r['frozen'] for r in t['rows'] if r['kept']) == row[2+idx],
                    'SAT / retained cross-check')
        prior_pairs.append(row)
    return dict(**prefix, count=int(count), duplicates=int(duplicates), margin=float(margin), proposals=proposals,
                phases=traces), prior_pairs


def collect(records, observer):
    samples = {key: (data, trial) for case in jl.previous.RECEIPTS
               for key, data, trial in jl.inputs(records, case)}
    data, pairs = [], []
    with subprocess.Popen([observer.resolve()], stdin=subprocess.PIPE,
                          stdout=subprocess.PIPE, text=True) as proc:
        try:
            proc.stdin.write(str(len(CASES))+'\n')
            for sample in CASES:
                trial, results = inspect(proc, sample, *samples[sample[:4]])
                data.append(trial)
                pairs.extend(results)
        finally:
            proc.stdin.close()
        require(proc.wait() == 0, 'geometry observer')
    require(jl.live.digest(repr(pairs).encode()) == PRIOR_PAIRS, 'prior projection receipts')
    return data


def summarize(t):
    phases = t['phases']
    start = phases['B']
    top = []
    for p in phases.values():
        require(min(p['runner_gap'], p['axis_gap']) > EPS, 'nonunique SAT witness')
        rows = p['rows']
        top.append(dict(sat=p['sat'], raw=max(x['frozen'] for x in rows),
                        kept=max(x['frozen'] for x in rows if x['kept'])))
    ident = {(p['voxel_a'], p['voxel_b'], p['axis']) for p in phases.values()}
    # Closed cubes deliberately count aliases and contacts on shared faces.
    # Mere incidence is not a witness of the limiting separation direction.
    geometry = 'ax ay az bx by bz nx ny nz separation'.split()
    rows = start['rows']
    unique = lambda subset: len({tuple(x[k] for k in geometry) for x in subset})
    require(unique(rows) == t['count']-t['duplicates'], 'pre-cap geometry aliases')
    hit = [r for r in rows if max(r['da'], r['db']) <= EPS]
    exact = [r for r in hit if max(abs(r['support_gap']), r['normal_error'],
                                    r['tangent_gap'], abs(r['frozen']-start['sat'])) <= EPS]
    kept = [r for r in hit if r['kept']]
    edge, nearest = start['edge'], None
    if edge:
        nearest = [min(math.dist(v, edge['local_'+a]) for v in points)
                   for a, points in zip('ab', t['proposals'])]
        require(all(p['edge']['neighbors'] == (0, 0) for p in phases.values()), 'nonexposed edge')
    if len(ident) != 1:
        finding = 'limiting pair or axis family changed'
    elif exact:
        finding = 'retained' if any(r['kept'] for r in exact) else 'lost in reduction'
    elif nearest and min(nearest) > EPS:
        finding = 'not proposed for emission'
    else:
        finding = 'no exact raw witness; generation stage unresolved'
    return dict(
        sample=(t['case'], t['branch'], t['tick'], t['substep'], t['a'], t['b']),
        voxel_a=start['voxel_a'], voxel_b=start['voxel_b'], axis=start['axis'],
        min_pair_gap=min(p['runner_gap'] for p in phases.values()),
        min_axis_gap=min(p['axis_gap'] for p in phases.values()),
        edge=edge, proposals=list(map(len, t['proposals'])), nearest_source=nearest,
        raw=len(rows), unique=unique(rows), incident=len(hit), incident_unique=unique(hit),
        incident_kept=[r['feature'] for r in kept], exact_raw=[r['feature'] for r in exact],
        best_incident=max((r['frozen'] for r in hit), default=None),
        best_kept=max((r for r in rows if r['kept']), key=lambda r:r['frozen'])['feature'],
        max_reduction_loss=max(p['raw']-p['kept'] for p in top),
        depths=dict(zip(phases, top)), finding=finding)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('records', type=Path, help='original joint_lift.py observations')
    parser.add_argument('observer', type=Path, help='external witness observer executable')
    parser.add_argument('--detail', type=Path, help='optional new JSON with every row and pose measurement')
    args = parser.parse_args()
    raw = collect(args.records, args.observer)
    report = [summarize(t) for t in raw]
    if args.detail:
        with args.detail.open('x') as out:
            json.dump(raw, out, allow_nan=False)
    print(json.dumps(report, indent=2, allow_nan=False))


if __name__ == '__main__':
    main()
