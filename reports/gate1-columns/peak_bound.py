#!/usr/bin/env python3
"""Verify a separating certificate on frozen 34.3 velocities, not a solver."""
import argparse
from fractions import Fraction as F
from hashlib import sha256
import json
import math
from pathlib import Path
import subprocess

import numpy as np

import peak_ledger as peak
from verify import REPORTS, require
from work_ledger import H, add, sub, mul, dot, cross, rotate

# One dual covector for both fixtures. The proof checks these decimals
# directly, with no optimizer or inferred convergence in the trust boundary.
Q = tuple(F(k, 10000) for k in (7591, -9564, 4629, 591, -131, -1197,
                               -2984, 11258, -3004, -1893, -213, 2925))
# Extra outward slack only in the proof. Never applied to simulation or SAT.
EPS = F(1, 10**10)


def vec(xs):
    return tuple(map(F, xs))


def sqrt_up(x):
    # Round toward +infinity at 15 decimal places using only integers.
    require(x >= 0, 'negative squared norm')
    n = math.isqrt(x.numerator*10**30//x.denominator)
    return F(n+1, 10**15) if x else F(0)


def L(x):
    return sqrt_up(dot(x, x))


def columns(a):
    return tuple(zip(*a))


def matrix(values):
    return tuple(vec(values[k:k+3]) for k in (0, 3, 6))


def mv(a, x):
    return tuple(dot(row, x) for row in a)


def inertia(m):
    # Only the symmetric part enters the scalar kinetic energy. Do not
    # assume the stored floating-point inverse exactly inverts that part.
    a = matrix(m[2:11])
    i = tuple(mul(add(row, col), F(1, 2)) for row, col in zip(a, columns(a)))
    x, y, z = i
    adj = (cross(y, z), cross(z, x), cross(x, y))
    det = dot(x, adj[0])
    require(x[0] > 0 and adj[2][2] > 0 and det > 0, 'indefinite inertia')
    return i, tuple(mul(row, 1/det) for row in adj)


def kinetic(data, tag):
    total = F(0)
    for b, m in zip(data[tag], data['M'][1:]):
        i, _ = inertia(m)
        v, w = vec(b[5:8]), vec(b[8:11])
        total += F(b[1])*dot(v, v)+dot(w, mv(i, w))
    return total/2


def arm(state, local, com):
    # Native rotate(q, local - com), preserving its arithmetic order.
    w, u = state[14], state[15:]
    v = sub(local, com)
    t = mul(cross(u, v), 2.)
    return vec(add(add(v, mul(t, w)), cross(u, t)))


def end_speed(data, pair, tag):
    return vec(x for k in pair for x in data[tag][k-1][5:11])


def functional(row, arms):
    n = vec(row[9:12])
    return n+cross(arms[0], n)+mul(n, -1)+mul(cross(arms[1], n), -1)


def coefficient(y, data, pair, ends):
    # a = A^T y in world impulse coordinates. A maps the single equal/opposite
    # impulse to the pair's generalized velocity change. The lower neighboring
    # contact has only one endpoint among the two bodies of interest.
    out = (F(0),)*3
    for i, sign, r in ends:
        m = data['M'][pair[i]]
        v = mul(y[6*i:6*i+3], F(m[1]))
        w = mv(columns(matrix(m[11:])), y[6*i+3:6*i+6])
        out = add(out, mul(add(v, cross(w, r)), sign))
    return out


def gamma(a, n, mu):
    # Upper bound on a·p per unit of nonnegative normal impulse, over
    # the entire Coulomb disk. Outward slack also covers warm-start roundoff.
    norm2, an = dot(n, n), dot(a, n)
    transverse = dot(a, a)-an*an/norm2
    return an+(mu+EPS)*sqrt_up(transverse)+EPS*L(a)


def limits(z, data, pair):
    envelope = dual_energy = F(0)
    for i, k in enumerate(pair):
        _, radius, _, budget = data['Y'][k-1]
        v, w = z[6*i:6*i+3], z[6*i+3:6*i+6]
        envelope += (F(budget)/F(H)+EPS)*max(L(v), L(w)/F(radius))
        _, inv = inertia(data['M'][k])
        dual_energy += dot(v, v)/F(data['B'][k-1][1])+dot(w, mv(inv, w))
    return envelope, dual_energy


def recorded(data, pair, arms, mu):
    # All other reactions can affect this velocity *directly* only through
    # one of these recorded incident interfaces. Check the actual linkage.
    stock, lower = [], []
    for f, j in zip(data['F'], data['J']):
        links = [(pair.index(k), sign, vec(j[o:o+3]))
                 for k, sign, o in ((f[0], 1, 3), (f[1], -1, 6)) if k in pair]
        if not links:
            continue
        n, tangent, lam = vec(f[3:6]), vec(j[12:15]), F(j[15])
        require(lam >= 0 and dot(tangent, tangent) <= ((mu+EPS)*lam)**2 and
                dot(n, tangent)**2 <= dot(n, n)*(EPS*lam)**2, 'stock friction')
        impulse = add(vec(j[9:12]), tangent)
        if f[:2] == pair:
            require(tuple(r for _, _, r in links) == arms[f[2]], 'arm reproduction')
        else:
            require(len(links) == 1 and links[0][:2] == (0, -1), 'unexpected neighbor')
            lower.append((links, n, impulse))
        stock.append((links, n, impulse))
    require(len(lower) == 4 and len(stock) == 8, 'incident count')
    return stock, lower


def compare(data, pair, snap, shapes, holdout, trial):
    geo = peak.Geometry(shapes)
    sats = {tag: geo.at([data[tag][k-1] for k in pair]) for tag in peak.PHASES}
    if not holdout:
        require(abs(sats['Q']['depth']-trial.steps[34].oracle_max_overlap_m) < 1e-12, 'Q SAT')
    # Independent map of the actual solved velocity to the pre-correction pose.
    mapped = []
    for k in pair:
        v, ref = (data[t][k-1] for t in 'VI')
        q = rotate(v[14:], mul(v[8:11], H))
        q = mul(q, 1/math.sqrt(dot(q, q)))
        p = add(v[2:5], mul(v[5:8], H))
        require(p == ref[2:5] and max(map(abs, sub(q, ref[14:]))) < 1e-14, 'integrated pose')
        mapped.append(v[:2]+p+v[5:14]+q)
    require(abs(geo.at(mapped)['depth']-sats['I']['depth']) < 1e-12, 'mapped SAT')
    unique, arms = {}, {}
    for r in sorted(snap['raw']):
        unique.setdefault(r[2:12], r)
        arms[r[0]] = tuple(arm(data['B'][k-1], r[3+3*i:6+3*i], shapes[i]['local_com'])
                           for i, k in enumerate(pair))
    pen = [r for r in unique.values() if r[2] < 0]
    require(len(pen) > 8 and all(r[10] < -.999 and (not r[1] or r[2] < 0)
                                 for r in unique.values()), 'priority or bucket')
    center = (np.array(sats['Q']['cells']).ravel()+.5)*peak.VOXEL
    incident = [r for r in unique.values() if np.max(np.abs(r[3:9]-center)) <= peak.VOXEL/2+1e-12]
    patch = [r for r in incident if not r[1] and r[2] > 0]
    mu = F(data['K'][0][1])
    stock, lower = recorded(data, pair, arms, mu)
    below = {trial.ids[f[0]-1] for f in data['F'] if f[1] == pair[0] and f[0]}
    require(below == ({95} if holdout else {101}), 'lower interface')
    generators = [([(0, 1, a), (1, -1, b)], vec(r[9:12]))
                  for r in pen for a, b in [arms[r[0]]]]
    coupled = generators+[(links, n) for links, n, _ in lower]
    free, terminal = (end_speed(data, pair, t) for t in 'GV')
    energy, final_energy = (kinetic(data, t) for t in 'GV')
    require(energy >= final_energy, 'stock kinetic increase')

    def value(y, reactions):
        return dot(y, free)+sum(dot(coefficient(y, data, pair, links), p) for links, _, p in reactions)

    def support(y, contacts):
        return max(gamma(coefficient(y, data, pair, links), n, mu) for links, n in contacts)

    require(abs(value(Q, stock)-dot(Q, terminal)) < EPS, 'dual velocity replay')
    sup = support(Q, coupled)
    stats = dict(occupied_mm=[peak.mm(sats[t]['depth']) for t in peak.PHASES],
                 allowed=len(pen), incident=len(incident), incident_kept=sum(int(r[1]) for r in incident),
                 incident_speculative=len(patch), free_J=float(energy), stock_J=float(final_energy),
                 coupled_max_gamma=float(sup), q_free=float(dot(Q, free)))
    if holdout:
        # No replacement if the prespecified control lacks the event.
        far = [r for r in unique.values() if r[2] > 0]
        require(not patch and sup > 0 and len(far) == 2 and all(r[12] >= -r[2]/H for r in far),
                'neighbor control')
        stats.update(control='nontrigger', positive_gaps=len(far),
                     minimum_target_margin=min(r[12]+r[2]/H for r in far))
        return stats
    require(len(patch) == len(incident) == 5 and sup < 0, 'no separating certificate')
    require(all(path <= budget for path, budget in peak.path_bounds(data, pair)), 'stock travel')
    rows = []
    fixed_blocked = passive_blocked = False
    for r in patch:
        j = functional(r, arms[r[0]])
        require(abs(value(j, stock)-dot(j, terminal)) < EPS and
                abs(dot(j, terminal)-F(r[12])) < EPS, 'patch velocity replay')
        target = -F(r[2])/F(H)
        max_slope = support(j, generators)
        fixed = value(j, lower)
        radius, energy_norm = limits(sub(j, Q), data, pair)
        base = dot(Q, free)
        require(base+radius < target and target > base, 'discovery envelope certificate')
        passive = base+sqrt_up(2*energy*energy_norm)
        fixed_blocked |= max_slope <= 0 and fixed < target
        passive_blocked |= passive < target
        rows.append(dict(feature=str(r[0]), stock=float(dot(j, terminal)), target=float(target),
                         fixed_max_gamma=float(max_slope), fixed_optimum=float(fixed) if max_slope <= 0 else None,
                         coupled_envelope_upper=float(base+radius),
                         coupled_passive_upper=float(passive),
                         necessary_J=float((target-base)**2/(2*energy_norm))))
    require(fixed_blocked and passive_blocked, 'fixed-neighbor or passive obstruction')
    return dict(**stats, rows=rows)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('probe', type=Path)
    parser.add_argument('geometry', type=Path)
    args = parser.parse_args()
    tests = {name: peak.capture(args.probe.resolve(), name) for name in peak.PAIR}
    archive = (REPORTS/'cycle6-attempt2-t1-peak-sat.json').read_bytes()
    require(sha256(archive).hexdigest() == '0489a5cfc7e0e4430f1488479c69ca257a2d4408e1abbe8362cf7fbdebd31dd6',
            'archive')
    result = {}
    for name, pair in (*peak.PAIR.items(), ('neighbor', (7, 9))):
        holdout = name == 'neighbor'
        trial, blocks = tests['peak' if holdout else name]
        data = blocks[34, 3]
        ids = tuple(trial.ids[k-1] for k in pair)
        require(ids == ((131, 167) if holdout else (137, 173)), 'original IDs')
        inp = '1\n'+peak.discovery_input(blocks, pair, 3)+'\n'
        cmd = [args.geometry.resolve()]+(['--neighbor'] if holdout else [])
        output = subprocess.check_output(cmd, input=inp, text=True)
        if holdout:
            require(sha256(output.encode()).hexdigest() ==
                    '791dc8235a1a604dc388cb5d51a58c1ac32c96e4d55fd925c676b51ab5035f1a', 'neighbor capture')
            body_line, _, output = output.partition('\n')
            shapes = json.loads(body_line)
        else:
            shapes = json.loads(archive)['bodies']
        require(output.startswith('R ') and len(shapes) == 2 and all(shape['voxel_size_m'] == .1 and
                shape['material_1_density_kg_m3'] == 2400 and shape['mass_kg'] == data['B'][k-1][1]
                for shape, k in zip(shapes, pair)), 'frozen geometry')
        snap, checks = peak.read_discovery(output[2:], data, pair)
        require(any(u[-1] for u in checks) == holdout, 'direct correction control')
        result[name] = compare(data, pair, snap, shapes, holdout, trial)
    print(json.dumps(result, indent=2, allow_nan=False))


if __name__ == '__main__':
    main()
