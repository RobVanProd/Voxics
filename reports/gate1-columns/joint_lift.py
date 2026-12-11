#!/usr/bin/env python3
"""One detached position comparison; neither projected pose feeds a World."""
import argparse
from collections import defaultdict
import csv
from fractions import Fraction
import json
import math
from pathlib import Path
import subprocess

import numpy as np
from scipy.optimize import linprog

import coupled_normals as cn
import floor_lift as previous
import frozen_sweeps as fs
import live_slip as live
from verify import Trial, require

EPS = 1e-12
STATS = ('native_lift', 'joint_lift', 'native_work', 'joint_work', 'residual',
         'row_scalar', 'row_surface', 'sweep_surface', 'envelope', 'motion')


def inputs(directory, name):
    def read(t, ext):
        return (directory/f'{name}-{t}.{ext}').read_bytes()
    native, raw = read(1, 'trace'), read(1, 'rows')
    require(native == read(4, 'trace') and raw == read(4, 'rows'), 'worker replay')
    old = b''.join(line for line in raw.splitlines(keepends=True)
                   if line[:1] not in (b'L', b'Y') and line.split(b',', 2)[1] != b'115')
    require((live.digest(native), live.digest(old)) == previous.RECEIPTS[name],
            'prior live fork receipts')
    fork, traces = live.split(native)
    check, records = live.split(raw)
    require(fork == check, 'fork')
    for label, index in [('stock', 1), ('slip', 3), ('hold115', 0)]:
        trial = Trial((traces[0]+traces[index or 1]).decode('ascii'))
        blocks = defaultdict(list)
        for line in records[index].splitlines():
            tag, t, s, _ = line.split(b',', 3)
            if tag not in (b'T', b'S'):
                blocks[int(t), int(s)].append(line)
        ticks = [115] if not index else live.TICKS
        require(list(blocks) == [(t, s) for t in ticks for s in range(4)], 'window')
        for (t, s), lines in blocks.items():
            d = live.parse(lines)
            if d['F']:
                fs.replay_stock(d)
            require(not d['X'] and len(d['F']) == len(d['L']) and
                    (d['F'] or d['?'][0][1] == len(trial.ids)), 'rows / scaling')
            for i, body in enumerate(trial.ids):
                if not s:
                    start = d['B'][i]
                    prior = tuple(map(float, trial.bodies[t-1, body].split(',')))
                    require((*start[2:5], *start[14:], *start[5:11], start[1]) == prior[4:], 'start')
                else:
                    require(d['B'][i] == last[i], 'substep continuity')
                if s == 3:
                    end = tuple(map(float, trial.bodies[t, body].split(',')))
                    require((*d['Q'][i][2:5], *d['Q'][i][14:]) == end[4:11], 'end pose')
            last = d['Q']
            yield (name, label, t, s), d, trial


def request(d):
    n = len(d['B'])
    values = [n, len(d['F'])]
    for i in range(n):
        require(d['Y'][i][0] == i+1, 'motion record')
        values.extend((d['I'][i][1], *d['Y'][i][1:], *d['I'][i][8:11]))
        for tag in 'IPQ':
            row = d[tag][i]
            values.extend((*row[2:5], *row[14:]))
    for i, (row, anchor) in enumerate(zip(d['F'], d['L'])):
        require(row[:2] == anchor[:2] == (i//4, i//4+1), 'support coverage')
        values.extend((*row[:2], *anchor[2:], *row[3:6]))
    return ' '.join(map(str, values))+'\n'


def lower_bound(k, target, weight):
    # A certificate ONLY: no output of this LP is used to move a body.
    # For y>=0 and Kx>=b-eps, c.x >= (b-eps).y - (K^T y-c)_+ . xmax.
    # Use exact rational arithmetic on recorded doubles, incl. solver defect.
    c = np.zeros(len(k))
    c[:4] = weight
    result = linprog(-1e6*target, A_ub=k.T, b_ub=c, method='highs')
    require(result.success, 'dual certificate unavailable: '+result.message)
    y = [Fraction(max(0., v)) for v in result.x]
    bound = sum((Fraction(v)-Fraction(EPS))*a for v, a in zip(target, y))
    for i, col in enumerate(k.T):
        error = sum(Fraction(v)*a for v, a in zip(col, y))-Fraction(c[i])
        if error > 0:
            bound -= error*Fraction(.005)/Fraction(k[i, i])
    return max(0., float(bound))


def project(proc, d, phase):
    record = proc.stdout.readline().split()
    require(record[:2] == ['K', str(len(d['F']))], 'response header')
    count = len(d['F'])
    if not count:
        return 0., 0
    values = np.array(record[2:], dtype=float)
    target = values[:count]
    k = values[count:].reshape(count, count).T
    require(np.max(abs(k-k.T)) < 1e-12 and min(k.diagonal()) > 0, 'mobility')
    scale = 1/k.diagonal()
    x, pivots = cn.lemke(k*scale[:, None], -scale*target)
    residual = k@x-target
    require(min(x) >= 0 and max(np.where(x > 0, abs(residual), -residual)) <= EPS, 'row conditions')
    proc.stdin.write(' '.join(map(str, map(float, x)))+'\n')
    proc.stdin.flush()
    weight = 9.81*d['B'][0][1]*d['M'][1][1]
    return (lower_bound(k, target, weight) if not phase else 0.), pivots


def compare(proc, key, d, trial, pairs):
    name, label, tick, substep = key
    proc.stdin.write(request(d))
    proc.stdin.flush()
    certificates = [project(proc, d, i) for i in range(2)]
    result = []
    ids = [0, *trial.ids]
    links = [(ids[i], ids[j]) for j in range(1, len(ids)) for i in range(j)]
    for phase, (bound, pivots) in enumerate(certificates):
        line = proc.stdout.readline().split()
        require(line[:1] == ['A'], 'missing post-projection receipt')
        data = list(map(float, line[1:]))
        require(all(map(math.isfinite, data)), 'nonfinite observation')
        row = dict(case=name, branch=label, tick=tick, substep=substep, sweep=phase,
                   bound=bound, pivots=pivots, **dict(zip(STATS, data)))
        expected = sum(9.81*d['I'][0][1]*x[7] for x in d['D'] if x[0] == phase and not x[1])
        require(abs(row['native_lift']-expected) < 1e-9 and bound <= row['joint_lift']+1e-9,
                'floor ledger or bound')
        geom = np.array(data[len(STATS):]).reshape(2, len(links), 2)
        if phase and substep == 3:
            sat = max(a[0] for a, link in zip(geom[0], links) if link[0])
            require(abs(trial.steps[tick].oracle_max_overlap_m-sat) <= EPS, 'prior SAT')
        for i, (a, b) in enumerate(links):
            before, after = geom[:, i]
            pairs.append(dict(case=name, branch=label, tick=tick, substep=substep, sweep=phase,
                              a=a, b=b, native=before[0], joint=after[0],
                              native_retained=before[1], joint_retained=after[1]))
        result.append(row)
    return result


def summarize(steps, pairs, case, label):
    def selected(data):
        return [r for r in data if r['case'] == case and r['branch'] == label]
    states, links = selected(steps), selected(pairs)
    totals = {k: math.fsum(r[k] for r in states) for k in (*STATS[:4], 'bound')}
    maxima = {k: max(r[k] for r in states) for k in (*STATS[4:], 'pivots')}
    target = totals['native_lift']*(.9 if case == 'stack' else 1.)
    active = case == 'five' or totals['native_lift'] > 1e-9
    test = dict(sweeps=len(states), **totals, target=target, maxima=maxima,
                lift_pass=active and totals['joint_lift'] <= target+1e-9,
                excluded_by_first_sweep=totals['bound'] > target+1e-9)
    geometry = True
    for name, field, rows in [('floor', '', [x for x in links if not x['a']]),
                              ('sat', '', [x for x in links if x['a']]),
                              ('retained', '_retained', links)]:
        def diff(r):
            return r['joint'+field]-r['native'+field]
        worst = max(rows, key=diff)
        count = sum(diff(r) > EPS for r in rows)
        peak = max(r['joint'+field] for r in rows)
        geometry &= not count and peak <= .025
        test[name] = dict(samples=len(rows), worse=count, peak=peak, max_delta=diff(worst),
                          worst_at=[worst[k] for k in ('tick', 'substep', 'sweep', 'a', 'b')])
    test['pass'] = bool(test['lift_pass'] and geometry)
    return test


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('directory', type=Path)
    parser.add_argument('observer', type=Path)
    parser.add_argument('--capture', type=Path, help='reproduce prior inputs with added observations')
    parser.add_argument('--tables', type=Path)
    args = parser.parse_args()
    if args.capture:
        args.directory.mkdir()
        for name in previous.RECEIPTS:
            for workers in (1, 4):
                live.capture(args.capture.resolve(), name, workers, args.directory)
    groups = [list(inputs(args.directory, name)) for name in previous.RECEIPTS]
    samples = sorted((v for group in groups for v in group), key=lambda v: v[0][1]=='hold115')
    pairs, steps = [], []
    with subprocess.Popen([args.observer.resolve()], stdin=subprocess.PIPE,
                          stdout=subprocess.PIPE, text=True) as proc:
        try:
            proc.stdin.write(str(len(samples))+'\n')
            for key, d, trial in samples:
                steps.extend(compare(proc, key, d, trial, pairs))
        finally:
            proc.stdin.close()
        require(proc.wait() == 0, 'projection audit')
    result = {name: {label: summarize(steps, pairs, name, label)
                     for label in ('stock', 'slip', 'hold115')} for name in previous.RECEIPTS}
    result['passes'] = all(r['pass'] for cases in result.values() for r in cases.values())
    if args.tables:
        args.tables.mkdir()
        for name, data in [('sweeps', steps), ('pairs', pairs)]:
            with (args.tables/f'{name}.csv').open('x', newline='') as f:
                writer = csv.DictWriter(f, fieldnames=data[0].keys())
                writer.writeheader()
                writer.writerows(data)
    print(json.dumps(result, indent=2, allow_nan=False, default=lambda x: x.item()))


if __name__ == '__main__':
    main()
