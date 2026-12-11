#!/usr/bin/env python3
"""Offline coupled normal/slip diagnostic. Only recorded stock states are inputs."""
import argparse
import csv
import hashlib
import json
import math
from pathlib import Path

import numpy as np

import coupled_normals as cn
import frozen_sweeps as fs
from verify import require

EXTENDED = {
    'stack': '781098f16ccdb550fbde7a4fe51074370d536325aa6fffd45bb78915420cd735',
    'five': 'a36ca669b1f41407ace0ff9d53d0a1e90c09e5e7b2ef3970c77969692611e5ad',
}


def inputs(directory, name):
    raw = cn.captures(directory, name)
    require(hashlib.sha256(raw).hexdigest() == EXTENDED[name], name+' extended row digest')
    lines = raw.splitlines(keepends=True)
    half = len(lines)//2
    require(lines[:half] == lines[half:], name+' reset')
    old = cn.through_135(b''.join(r for r in lines if r.split(b',', 2)[1] != b'136'), name)
    extra = (r for r in lines[:half] if r.split(b',', 2)[1] == b'136')
    return old | fs.samples_from_rows(extra, 136, 136)


def problem(bodies, rows, data):
    # Assemble a simultaneous three-axis response from the original free
    # velocities. Stock impulses are only a Newton seed, not a second kick.
    free = np.zeros(6*len(bodies))
    for j, values in enumerate(data['M']):
        b = fs.Body(values, data)
        free[6*j:6*j+6] = b.v+b.w
    jac = np.zeros((3*len(rows), len(free)))
    seed = []
    for i, r in enumerate(rows):
        for body, arm, sign in [(r.a, r.ra, 1), (r.b, r.rb, -1)]:
            j = bodies.index(body)
            for k, axis in enumerate((r.n, r.t1, r.t2)):
                jac[3*i+k, 6*j:6*j+6] = sign*np.array(axis+fs.cross(arm, axis))
        seed.extend((r.lam, fs.dot(r.t1, r.t), fs.dot(r.t2, r.t)))
    response = jac @ cn.inverse_mass(bodies) @ jac.T
    offset = jac @ free
    offset[::3] -= [r.target for r in rows]
    require(np.max(abs(response-response.T)) < 1e-12, 'response symmetry')
    return response, offset, np.array(seed)


def projection(y, mu):
    # Normal positive part followed by Euclidean tangent disk projection.
    # Both use THIS iterate's normal. Also return a generalized Jacobian
    # with respect to each 3-vector, including the change in disk radius.
    normal = np.maximum(y[::3], 0.)
    t = y.reshape(-1, 3)[:, 1:]
    radius = mu*normal
    length = np.hypot(t[:, 0], t[:, 1])
    outside = length > radius
    value = np.column_stack((normal, t))
    deriv = np.zeros((len(normal), 3, 3))
    deriv[:, 0, 0] = normal > 0
    deriv[~outside, 1:, 1:] = np.eye(2)
    unit = t[outside]/length[outside, None]
    value[outside, 1:] = unit*radius[outside, None]
    deriv[outside, 1:, 0] = unit*(mu*deriv[outside, 0, 0])[:, None]
    deriv[outside, 1:, 1:] = ((radius[outside]/length[outside])[:, None, None] *
                               (np.eye(2)-unit[:, :, None]*unit[:, None, :]))
    deriv[normal == 0] = 0.
    return value.ravel(), deriv


def solve(w, offset, seed, mu):
    # F(x) = x - projection(x - rho * (W x + offset)). Solve all rows
    # together. Each tangent plane has a SCALAR rho so the disk is isotropic.
    size = len(seed)
    rho = 1/w.diagonal()
    i = np.arange(1, size, 3)
    a, b, c = w[i, i], w[i+1, i+1], w[i, i+1]
    rho[i] = rho[i+1] = 2/(a+b+np.hypot(a-b, 2*c))
    eye = np.eye(size)
    q, bias = eye-rho[:, None]*w, -rho*offset
    x, sigma = seed, 1.
    for attempt in range(1, 257):
        # A proximal Newton step solves F(y) + sigma*(y-x) = 0. This
        # stabilizes the search when flat patches have redundant impulses.
        # Never accept based on that shifted equation alone.
        y = x
        for _ in range(16):
            p, dp = projection(q@y+bias, mu)
            residual = y-p+sigma*(y-x)
            if max(abs(residual)) < 1e-12:
                break
            jac = (1+sigma)*eye - (dp @ q.reshape(-1, 3, size)).reshape(size, size)
            try:
                y = y-np.linalg.solve(jac, residual)
            except np.linalg.LinAlgError:
                break
        p, _ = projection(q@y+bias, mu)
        if not np.all(np.isfinite(y)) or max(abs(y-p+sigma*(y-x))) > 1e-11:
            sigma *= 2
            continue
        x = y
        if max(abs(y-p)) < 1e-11:
            return p, attempt, True
        sigma = max(.3*sigma, 1e-12)
    return projection(q@x+bias, mu)[0], attempt, False


def observations(bodies, rows, mu, attempts=0, converged=True):
    # Recheck physical relative velocities independently, in world 3-space,
    # without the solver's matrices, basis coordinates or projection code.
    result = fs.measure(bodies, rows, mu)
    slip_error = worst_work = dissipation_gap = 0.
    sliding = 0
    for r in rows:
        v = r.relative()
        u = fs.sub(v, fs.mul(r.n, fs.dot(v, r.n)))
        rho = 2/(r.k11+r.k22+math.hypot(r.k11-r.k22, 2*r.k12))
        candidate = fs.sub(r.t, fs.mul(u, rho))
        length, cap = fs.norm(candidate), mu*r.lam
        if length > cap:
            candidate = fs.mul(candidate, cap/length)
        slip_error = max(slip_error, fs.norm(fs.sub(candidate, r.t))/rho)
        work = fs.dot(r.t, u)
        worst_work = max(worst_work, work)
        dissipation_gap = max(dissipation_gap, abs(work+cap*fs.norm(u)))
        sliding += int(r.lam > 0 and fs.norm(u) >= 1e-8)
    return dict(result, slip_error=slip_error, positive_row_T=worst_work,
                dissipation_gap=dissipation_gap, sliding=sliding, attempts=attempts,
                converged=converged, tip_breach=result['tip_speed'] >= .05)


def compare(data):
    bodies, stock, mu, _ = fs.replay_stock(data)
    result = {'stock': observations(bodies, stock, mu)}
    require(all(r.target == 0 for r in stock), 'nonzero target: re-audit energy test')
    w, offset, seed = problem(bodies, stock, data)
    solution, attempts, converged = solve(w, offset, seed, mu)
    # Negative control: simultaneous normals with stock tangent directions,
    # only clipping to the cone. The published comparator, not stale geometry.
    a, b, cap, initial, gap = cn.response(bodies, stock, mu)
    lam, _, _ = cn.solve(a, b, cap, initial, gap)
    for label in ('stale', 'slip'):
        fresh = [fs.Body(m, data) for m in data['M']]
        rows = [fs.Row(f, j, fresh) for f, j in zip(data['F'], data['J'])]
        for i, r in enumerate(rows):
            if label == 'stale':
                r.lam = float(lam[i])
                r.t = fs.mul(stock[i].t, min(1., float(lam[i]/cap[i]))) if cap[i] else fs.ZERO
            else:
                r.lam, tx, ty = map(float, solution[3*i:3*i+3])
                r.t = fs.add(fs.mul(r.t1, tx), fs.mul(r.t2, ty))
            r.push(fs.add(fs.mul(r.n, r.lam), r.t))
        if label == 'slip':
            actual = [fs.dot(r.relative(), axis) for r in rows for axis in (r.n, r.t1, r.t2)]
            require(max(abs(w@solution+offset-actual)) < 1e-10, 'full body replay')
            result[label] = observations(fresh, rows, mu, attempts, converged)
        else:
            result[label] = observations(fresh, rows, mu)
            require(result[label]['max_velocity_error'] < 1e-8, 'negative control normal error')
    return result


def physical(row):
    return (row['converged'] and row['max_velocity_error'] < 1e-8 and row['slip_error'] < 1e-8 and
            row['cone_error'] < 1e-9 and row['energy_error'] < 1e-9 and row['D'] <= 1e-9 and
            row['positive_row_T'] <= 1e-9)


def summarize(trials, first, last):
    cases = [v for (t, _), v in trials.items() if first <= t <= last]
    totals = {}
    for name in cases[0]:
        rows = [x[name] for x in cases]
        total = {k: sum(r[k] for r in rows) for k in
                 ('abs_residual', 'N', 'T', 'cost', 'D', 'positive_D', 'loaded', 'sliding', 'tip_breach')}
        total['last_tip_speed'] = rows[-1]['tip_speed']
        total['max_slip_error'] = max(r['slip_error'] for r in rows)
        totals[name] = total
    a, b = totals['stock'], totals['slip']
    totals['residual_target'] = b['abs_residual'] <= .1*a['abs_residual']
    totals['energy_guard'] = (b['positive_D'] <= a['positive_D']+1e-9 and
                              max(0., b['D']) <= max(0., a['D'])+1e-9)
    totals['no_new_breaches'] = not any(x['slip']['tip_breach'] and not x['stock']['tip_breach']
                                         for x in cases)
    totals['control_detected'] = all(x['stale']['slip_error'] >= 1e-8 for x in cases)
    return totals


def analyze(samples):
    trials = {key: compare(data) for key, data in samples.items()}
    report = {key: summarize(trials, a, b) for key, a, b in
              [('context', 116, 135), ('reset_window', 132, 133), ('holdout', 136, 136)]}
    report['exact_stock'] = dict(substeps=len(samples), bodies=sum(len(d['V']) for d in samples.values()),
                                 rows=sum(len(d['J']) for d in samples.values()))
    report['failed_physical'] = [k for k, case in trials.items() if not physical(case['slip'])]
    report['maxima'] = {k: max(x['slip'][k] for x in trials.values()) for k in
                        ('max_velocity_error', 'slip_error', 'cone_error', 'energy_error', 'D',
                         'positive_row_T', 'dissipation_gap', 'attempts')}
    report['tip_133'] = {name: [trials[133, s][name]['tip_speed'] for s in range(4)]
                         for name in ('stock', 'stale', 'slip')}
    return report, trials


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('directory', type=Path, help='stock recordings through tick 136')
    parser.add_argument('--csv', type=Path, help='create a new detailed table')
    args = parser.parse_args()
    report, records = {}, []
    for name in EXTENDED:
        report[name], trials = analyze(inputs(args.directory, name))
        records.extend(dict(case=name, tick=t, substep=s, method=method, **row)
                       for (t, s), trial in trials.items() for method, row in trial.items())
    report['meets_prediction'] = (
        max(report['stack']['tip_133']['slip']) < .05 and
        all(not case['failed_physical'] and case['context']['control_detected'] and
            all(case[k][test] for k in ('reset_window', 'holdout')
                for test in ('residual_target', 'energy_guard', 'no_new_breaches', 'control_detected'))
            for case in report.values()))
    if args.csv:
        with args.csv.open('x', newline='') as f:
            writer = csv.DictWriter(f, fieldnames=list(records[0]))
            writer.writeheader()
            writer.writerows(records)
    print(json.dumps(report, indent=2, allow_nan=False))


if __name__ == '__main__':
    main()
