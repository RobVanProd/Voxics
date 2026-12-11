#!/usr/bin/env python3
"""Detached complementarity experiment on recorded inputs. No engine calls."""
import argparse
import csv
import hashlib
import json
from pathlib import Path

import numpy as np

import frozen_sweeps as fs
from verify import require

EXTENDED = {
    'stack': 'bbbdbe3515d6aaddedc7cbe7c4d7c0560156c93f347ec665e00489977e281946',
    'five': 'f1634bc81bd998ecf6e693206505d811571d7cff65e4b1b096a1cd7b27d91b35',
}


def captures(directory, name):
    raw = (directory / f'{name}-1.frozen').read_bytes()
    for threads in (1, 4):
        trace = (directory / f'{name}-{threads}.trace').read_bytes()
        require(hashlib.sha256(trace).hexdigest() == fs.NATIVE[name], name+' native world trace')
    require(raw == (directory / f'{name}-4.frozen').read_bytes(), name+' worker trace')
    return raw


def through_135(raw, name):
    require(hashlib.sha256(raw).hexdigest() == EXTENDED[name], name+' extended row digest')
    lines = raw.splitlines(keepends=True)
    half = len(lines)//2
    require(lines[:half] == lines[half:], name+' reset')
    old = fs.recordings(b''.join(r for r in lines if r.split(b',', 2)[1] != b'135'), name)
    extra = (r for r in lines[:half] if r.split(b',', 2)[1] == b'135')
    return old | fs.samples_from_rows(extra, 135, 135)


def inputs(directory, name):
    return through_135(captures(directory, name), name)


def inverse_mass(bodies):
    p = np.zeros((6*len(bodies), 6*len(bodies)))
    for j, b in enumerate(bodies):
        p[6*j:6*j+3, 6*j:6*j+3] = np.eye(3)*b.im
        p[6*j+3:6*j+6, 6*j+3:6*j+6] = np.reshape(b.inverse, (3, 3))
    return p


def response(bodies, rows, mu):
    # A maps normal increments to normal speeds; B maps changes along
    # the retained tangent directions, scaled by mu. Use full world tensors.
    p = inverse_mass(bodies)
    normal = np.zeros((len(rows), len(p)))
    tangent = np.zeros_like(normal)
    cap = np.array([fs.norm(r.t)/mu for r in rows])
    for i, r in enumerate(rows):
        t = fs.mul(r.t, 1/cap[i]) if cap[i] else fs.ZERO
        for b, arm, sign in [(r.a, r.ra, 1), (r.b, r.rb, -1)]:
            j = bodies.index(b)
            for jac, axis in [(normal, r.n), (tangent, t)]:
                jac[i, 6*j:6*j+6] = sign*np.array(axis+fs.cross(arm, axis))
    a = normal @ p @ normal.T
    b = normal @ p @ tangent.T
    require(np.max(abs(a-a.T)) < 1e-12 and
            np.max(abs(np.diag(a)-[r.kn for r in rows])) < 1e-12, 'normal response')
    return (a, b, cap, np.array([r.lam for r in rows]),
            np.array([fs.dot(r.relative(), r.n)-r.target for r in rows]))


def lemke(matrix, offset):
    """One bounded complementary pivot path; no regularization or sweep fallback."""
    n = len(offset)
    if min(offset) >= 0:
        return np.zeros(n), 0
    # w - M z - 1 theta = q. Initially theta = -min(q). Drive theta out.
    columns = np.column_stack([np.eye(n), -matrix, -np.ones(n)])
    basis = np.arange(n)
    i = offset.argmin()
    basis[i] = 2*n
    entering = n+i
    for count in range(1, 301):
        values, slope = np.linalg.solve(columns[:, basis],
                                        np.column_stack([offset, columns[:, entering]])).T
        # Flat four-point patches can have dependent rows. Ignore vanishing
        # pivots; verify the result against the ORIGINAL, unscaled equations.
        possible = np.flatnonzero(slope > 1e-8)
        require(len(possible), 'no admissible pivot')
        ratios = np.maximum(0., values[possible])/slope[possible]
        slot = possible[ratios.argmin()]
        leaving = basis[slot]
        basis[slot] = entering
        if leaving == 2*n:
            x = np.zeros(2*n)
            x[basis] = np.linalg.solve(columns[:, basis], offset)
            require(np.all(np.isfinite(x)) and min(x) > -1e-9, 'infeasible basis')
            return np.maximum(0., x[n:]), count
        entering = (leaving+n) % (2*n)
    raise SystemExit('pivot limit exceeded')


def solve(a, b, cap, initial, gap):
    # lambda >= 0 perpendicular to gap + A (lambda-initial) - B y >= 0
    # y >= 0 perpendicular to y + lambda - cap >= 0. Thus y is the
    # removed tangent magnitude / mu, NOT an additional contact impulse.
    size = len(cap)
    s = 1/np.diag(a)  # positive row scaling; no compliance
    matrix = np.block([[a*s[:, None], -b*s[:, None]], [np.eye(size), np.eye(size)]])
    solution, pivots = lemke(matrix, np.r_[s*(gap-a@initial), -cap])
    lam, y = np.split(solution, 2)
    cut = np.maximum(0., cap-lam)
    v = gap+a@(lam-initial)-b@cut
    require(max(abs(cut-y)) < 1e-9 and max(np.where(lam > 0, abs(v), -v)) < 1e-8,
            'unscaled normal / cone complementarity')
    return lam, cut, pivots


def details(metrics, rows, clipped=0, pivots=0):
    work = [fs.dot(r.relative(), r.t) for r in rows]
    return dict(metrics, clipped=clipped, pivots=pivots,
                floor_T=sum(w for r, w in zip(rows, work) if not r.lower),
                positive_T_rows=sum(w > 1e-9 for w in work),
                min_gap=min(fs.dot(r.relative(), r.n)-r.target for r in rows))


def compare(data):
    bodies, stock, mu, metrics = fs.replay_stock(data)
    result = {'stock': details(metrics, stock)}
    a, b, cap, initial, gap = response(bodies, stock, mu)
    group = np.array([r.lower for r in stock])
    same_pair = group[:, None] == group[None, :]
    for label, mask in [('coupled', 1.), ('pair_only', same_pair)]:
        # The negative control suppresses only cross-pair CHANGES in the
        # equations, not the original stock loads or the physical replay.
        lam, cut, pivots = solve(a*mask, b*mask, cap, initial, gap)
        fresh = [fs.Body(m, data) for m in data['M']]
        rows = [fs.Row(f, j, fresh) for f, j in zip(data['F'], data['J'])]
        for i, r in enumerate(rows):
            r.lam = float(lam[i])
            r.t = fs.mul(stock[i].t, min(1., float(lam[i]/cap[i]))) if cap[i] else fs.ZERO
            r.push(fs.add(fs.mul(r.n, r.lam), r.t))
        # Apply final impulses once to fresh post-gravity bodies, not warm
        # impulses plus totals. Recheck all rows, including unloaded contacts.
        actual = np.array([fs.dot(r.relative(), r.n)-r.target for r in rows])
        expected = gap+a@(lam-initial)-b@cut
        require(max(abs(expected-actual)) < 1e-10, 'body replay vs full response')
        trial = fs.measure(fresh, rows, mu)
        if label == 'coupled':
            require(trial['max_velocity_error'] < 1e-8, 'physical complementarity')
        result[label] = details(trial, rows, int(sum(cut > 1e-9)), pivots)
    return result


def summarize(trials, first, last):
    frames = [x for (t, _), x in trials.items() if first <= t <= last]
    summary = {}
    for label in frames[0]:
        rows = [x[label] for x in frames]
        totals = {k: sum(row[k] for row in rows) for k in
                  ('abs_residual', 'N', 'T', 'floor_T', 'cost', 'D', 'positive_D',
                   'loaded', 'clipped', 'positive_T_rows')}
        totals['max_velocity_error'] = max(row['max_velocity_error'] for row in rows)
        totals['min_gap'] = min(row['min_gap'] for row in rows)
        totals['last_tip_speed'] = rows[-1]['tip_speed']
        summary[label] = totals
    baseline, test, negative = (summary[k] for k in ('stock', 'coupled', 'pair_only'))
    summary['residual_target'] = test['abs_residual'] <= .1*baseline['abs_residual']
    summary['energy_guard'] = (max(0., test['D']) <= max(0., baseline['D'])+1e-9 and
                               test['positive_D'] <= baseline['positive_D']+1e-9)
    require(negative['max_velocity_error'] > 1e-8 and
            negative['abs_residual'] > test['abs_residual']+1e-9, 'negative control ineffective')
    return summary


def analyze(samples):
    trials = {key: compare(data) for key, data in samples.items()}
    report = {key: summarize(trials, first, last) for key, first, last in
              [('context', 116, 134), ('reset_window', 132, 133), ('holdout', 135, 135)]}
    report['exact_stock'] = dict(substeps=len(samples), bodies=sum(len(d['V']) for d in samples.values()),
                                 rows=sum(len(d['J']) for d in samples.values()))
    report['crossings_133'] = {name: [s for s in range(4) if trials[133, s][name]['tip_speed'] >= .05]
                               for name in ('stock', 'coupled')}
    report['maxima'] = {k: max(x[k] for trial in trials.values() for x in trial.values())
                        for k in ('cone_error', 'energy_error', 'pivots')}
    return report, trials


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('directory', type=Path, help='recordings through 135; no engine is run')
    parser.add_argument('--csv', type=Path, help='write a new detailed table')
    args = parser.parse_args()
    report, records = {}, []
    for name in EXTENDED:
        report[name], trials = analyze(inputs(args.directory, name))
        records.extend(dict(case=name, tick=t, substep=s, method=method, **metrics)
                       for (t, s), trial in trials.items() for method, metrics in trial.items())
    report['meets_prediction'] = (report['stack']['reset_window']['coupled']['D'] <= 1e-9 and
                                  all(report[name][k]['residual_target'] and report[name][k]['energy_guard']
                                      for name in EXTENDED for k in ('reset_window', 'holdout')))
    if args.csv:
        with args.csv.open('x', newline='') as f:
            writer = csv.DictWriter(f, fieldnames=list(records[0]))
            writer.writeheader()
            writer.writerows(records)
    print(json.dumps(report, indent=2, allow_nan=False))


if __name__ == '__main__':
    main()
