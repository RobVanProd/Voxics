#!/usr/bin/env python3
"""A detached, bounded 4 vs 12 sweep calculation. Never writes any state back."""
import argparse
import csv
import hashlib
import json
import math
import struct
from collections import defaultdict
from pathlib import Path

from verify import require
from work_ledger import G, H, NATIVE, ZERO, add, sub, cross, mul

# Before adding the extra row fields and tick 134, both halves of the 116–133
# traces had already been captured by the independent work observer.
LEDGER = {
    "stack": "d685f771d848bf7497e460e75d67e42efa0b832d39c748d71f75398f64781de3",
    "five": "6ba0b7775c706c584604f8131aac321c70b7b04c11f44007c6739db3da86eb4a",
}
FROZEN = {
    "stack": "77f2f317c47c0c7b8f1e095ea97bad7e0cbd4c898344c19eb502f1712e06a9ff",
    "five": "7c031fec54466beb3f73372b58360649d0a7aedcb23aeff6c14f39283d44af34",
}


def dot(a, b):
    # Match the native order, including on Python with compensated sum().
    return a[0]*b[0] + a[1]*b[1] + a[2]*b[2]


def mat(m, v): return dot(m[:3], v), dot(m[3:6], v), dot(m[6:9], v)
def norm(v): return math.sqrt(dot(v, v))
def bits(v): return struct.pack('<'+'d'*len(v), *v)


class Body:
    def __init__(self, m, data):
        self.im, self.I, self.inverse = m[1], m[2:11], m[11:20]
        if not m[0]:
            self.v = self.w = ZERO  # Infinite static plane.
            return
        i = int(m[0])-1
        b, g, v = (data[k][i] for k in "BGV")
        require(b[0] == g[0] == v[0] == m[0] and g[5:8] == add(b[5:8], (0, -G*H, 0)),
                "body order / gravity")
        self.mass, self.v0, self.w0 = b[1], b[5:8], b[8:11]
        self.v, self.w = g[5:8], g[8:11]
        self.native = v[5:11]

    def push(self, arm, j):
        if self.im:
            self.v = add(self.v, mul(j, self.im))
            self.w = add(self.w, mat(self.inverse, cross(arm, j)))


class Row:
    def __init__(self, f, j, bodies):
        require(f[:2] == j[:2], "pair mismatch")
        self.a, self.b = (bodies[int(i)] for i in f[:2])
        self.lower = int(f[0])
        self.n, self.t, self.lam = f[3:6], f[6:9], f[9]
        self.ra, self.rb = j[3:6], j[6:9]
        self.target = -j[2]/H if j[2] > 0 else f[10]
        self.native = j[12:16]  # tangent and scalar normal impulse
        require(self.target == j[16] and mul(self.n, j[15]) == j[9:12], "target / direction")
        axis = (1, 0, 0) if abs(self.n[0]) < .5773502691896258 else (0, 1, 0)
        u = cross(self.n, axis)
        self.t1 = mul(u, 1./norm(u))  # Vec3::operator/= multiplies by the reciprocal.
        self.t2 = cross(self.n, self.t1)
        self.kn = self.entry(self.n, self.n)
        self.k11 = self.entry(self.t1, self.t1)
        self.k22 = self.entry(self.t2, self.t2)
        self.k12 = self.entry(self.t1, self.t2, diagonal=False)
        self.det = self.k11*self.k22-self.k12*self.k12
        require(self.kn > 0 and self.det > 0, "degenerate row")

    def entry(self, x, y, diagonal=True):
        value = self.a.im+self.b.im if diagonal else 0.
        for body, r in [(self.a, self.ra), (self.b, self.rb)]:
            value += dot(cross(r, x), mat(body.inverse, cross(r, y)))
        return value

    def relative(self):
        return sub(sub(add(self.a.v, cross(self.a.w, self.ra)), self.b.v), cross(self.b.w, self.rb))

    def push(self, j):
        self.a.push(self.ra, j)
        self.b.push(self.rb, mul(j, -1.))

    def update(self, mu):
        lam = max(0., self.lam+(self.target-dot(self.relative(), self.n))/self.kn)
        self.push(mul(self.n, lam-self.lam))
        self.lam = lam
        rel = self.relative()
        x, y = dot(rel, self.t1), dot(rel, self.t2)
        u = (-self.k22*x+self.k12*y)/self.det
        v = (self.k12*x-self.k11*y)/self.det
        t = add(add(self.t, mul(self.t1, u)), mul(self.t2, v))
        if norm(t) > mu*lam:
            t = mul(t, mu*lam/norm(t))
        self.push(sub(t, self.t))
        self.t = t


def measure(bodies, rows, mu):
    normal = tangent = absolute = max_speed_error = cone = 0.
    bottom_two = 0.
    for r in rows:
        v = r.relative()
        vn = dot(v, r.n)
        normal += r.lam*vn
        tangent += dot(v, r.t)
        term = abs(r.lam*(vn-r.target))
        absolute += term
        if r.lower < 2:
            bottom_two += term
        error = abs(vn-r.target) if r.lam else max(0., r.target-vn)
        max_speed_error = max(max_speed_error, error)
        cone = max(cone, norm(r.t)-mu*r.lam, abs(dot(r.t, r.n)))
        require(r.lam >= 0 and cone < 1e-9, "invalid contact impulse")
    cost = direct = 0.
    for b in bodies[1:]:
        dv, dw = sub(b.v, b.v0), sub(b.w, b.w0)
        cost += (b.mass*dot(dv, dv)+dot(dw, mat(b.I, dw)))/2
        direct += (b.mass*(dot(b.v, b.v)-dot(b.v0, b.v0)) +
                   dot(b.w, mat(b.I, b.w))-dot(b.w0, mat(b.I, b.w0)))/2 + b.mass*G*H*b.v[1]
    # Fixed inertia and free translation only. Reusing the stock position
    # correction as a candidate correction would contaminate the comparison.
    defect = normal+tangent-cost
    require(abs(defect-direct) < 1e-9, "energy identity")
    return dict(abs_residual=absolute, bottom_two=bottom_two, N=normal, T=tangent, cost=cost, D=defect,
                positive_D=max(defect, 0.), max_velocity_error=max_speed_error,
                tip_speed=norm(bodies[-1].v), tip_spin=norm(bodies[-1].w),
                cone_error=cone, energy_error=abs(defect-direct),
                loaded=sum(r.lam > 0 for r in rows))


def replay_stock(data):
    # A new object graph for every recorded substep. No feedback, integration,
    # contact discovery, support edits, new warm start or position projection.
    require(data['K'] == [(H, .7, 4.)] and len(data['F']) == len(data['J']), "frozen settings")
    require([f[:3] for f in data['F']] == sorted(f[:3] for f in data['F']), "row order")
    mu = data['K'][0][1]
    bodies = [Body(m, data) for m in data['M']]
    rows = [Row(f, j, bodies) for f, j in zip(data['F'], data['J'])]
    for r in rows:
        r.push(add(mul(r.n, r.lam), r.t))
    for _ in range(4):
        for r in rows:
            r.update(mu)
    require(all(bits(b.v+b.w) == bits(b.native) for b in bodies[1:]), "stock velocity replay")
    require(all(bits(r.t+(r.lam,)) == bits(r.native) for r in rows), "stock impulse replay")
    stock = measure(bodies, rows, mu)
    require(abs(stock['N']-data['W'][-1][1]) < 1e-9 and
            abs(stock['T']-data['W'][-1][2]) < 1e-9, "native work replay")
    return bodies, rows, mu, stock


def compare(data):
    bodies, rows, mu, stock = replay_stock(data)
    for _ in range(8):
        for r in rows:
            r.update(mu)
    return {4: stock, 12: measure(bodies, rows, mu)}


def recordings(raw, name):
    require(hashlib.sha256(raw).hexdigest() == FROZEN[name], name+" frozen row digest")
    lines = raw.splitlines(keepends=True)
    half = len(lines)//2
    require(lines[:half] == lines[half:], name+" row reset")
    old = b''.join(r for r in lines if r[:1] not in (b'M', b'K', b'F') and r.split(b',', 2)[1] != b'134')
    require(hashlib.sha256(old).hexdigest() == LEDGER[name], name+" published ledger")
    return samples_from_rows(lines[:half], 116, 134)


def samples_from_rows(lines, first, last):
    samples = defaultdict(lambda: defaultdict(list))
    for tag, t, s, *values in csv.reader(r.decode('ascii') for r in lines):
        if tag in ('M', 'K', 'F', 'B', 'G', 'V', 'J', 'W'):
            # Keep the 64-bit feature IDs exact. They are used to certify
            # ordering, not as artificial persistence hints.
            row = (tuple(map(int, values[:3])) + tuple(map(float, values[3:]))
                   if tag == 'F' else tuple(map(float, values)))
            samples[int(t), int(s)][tag].append(row)
    require(list(samples) == [(t, s) for t in range(first, last+1) for s in range(4)], "substep coverage")
    return samples


def summarize(trials, first, last):
    frames = [trial for (tick, _), trial in trials.items() if first <= tick <= last]
    totals = {}
    for n in (4, 12):
        cases = [x[n] for x in frames]
        totals[n] = {k: sum(row[k] for row in cases) for k in
                     ("abs_residual", "bottom_two", "N", "T", "cost", "D", "positive_D", "loaded")}
        totals[n]['max_velocity_error'] = max(row['max_velocity_error'] for row in cases)
        totals[n]['last_tip_speed'] = cases[-1]['tip_speed']
    a, b = totals[4], totals[12]
    return dict(stock=a, extra=b, reduction=1-b['abs_residual']/a['abs_residual'],
                residual_target=b['abs_residual'] <= .75*a['abs_residual'],
                energy_guard=(max(0., b['D']) <= max(0., a['D']) and b['positive_D'] <= a['positive_D']),
                worse_substeps=sum(x[12]['abs_residual'] > x[4]['abs_residual'] for x in frames))


def analyze(raw, name):
    samples = recordings(raw, name)
    # No alternative solution is ever used as a subsequent initial state.
    trials = {key: compare(data) for key, data in samples.items()}
    metrics = {label: summarize(trials, a, b) for label, a, b in [
        ('context', 116, 133), ('reset_window', 132, 133), ('reset_tick', 133, 133), ('holdout', 134, 134)]}
    metrics['exact_stock'] = dict(substeps=len(samples), bodies=sum(len(d['V']) for d in samples.values()),
                                  rows=sum(len(d['J']) for d in samples.values()))
    metrics['max_errors'] = {k: max(row[k] for x in trials.values() for row in x.values())
                             for k in ('cone_error', 'energy_error')}
    metrics['crossings_133'] = {n: [s for s in range(4) if trials[133, s][n]['tip_speed'] >= .05]
                                for n in (4, 12)}
    return metrics, trials


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('directory', type=Path, help='frozen observer captures; no engine is run')
    parser.add_argument('--csv', type=Path, help='write a new detailed table')
    args = parser.parse_args()
    report, records = {}, []
    for name in LEDGER:
        raw = (args.directory / f"{name}-1.frozen").read_bytes()
        for threads in (1, 4):
            trace = (args.directory / f"{name}-{threads}.trace").read_bytes()
            require(hashlib.sha256(trace).hexdigest() == NATIVE[name], name+" native world trace")
        require(raw == (args.directory / f"{name}-4.frozen").read_bytes(), name+" worker trace")
        report[name], cases = analyze(raw, name)
        records.extend(dict(case=name, tick=t, substep=s, sweeps=n, **row)
                       for (t, s), trial in cases.items() for n, row in trial.items())
    report['meets_prediction'] = all(report[name][key]['residual_target'] and
                                     report['stack'][key]['energy_guard']
                                     for name in LEDGER for key in ('reset_window', 'holdout'))
    if args.csv:
        with args.csv.open('x', newline='') as f:
            writer = csv.DictWriter(f, fieldnames=list(records[0]))
            writer.writeheader()
            writer.writerows(records)
    print(json.dumps(report, indent=2, allow_nan=False))


if __name__ == '__main__':
    main()
