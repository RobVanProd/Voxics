#!/usr/bin/env python3
"""Which 34.x stock discoveries give warning? Passive, no runtime changes.

All future geometry is computed outside the stock runs and cannot affect them.
A depth after the next impulse/correction is never treated as a prediction.
"""

import argparse
from hashlib import sha256
from itertools import product
import json
import math
from pathlib import Path
import subprocess

import numpy as np

import peak_ledger as peak
from verify import REPORTS, require
from work_ledger import add, mul, rotate, dot, H

LIMIT = .025
PAD = 1e-10   # engineering roundoff allowance, not interval arithmetic
TIGHT = 5e-5  # up to 0.05 mm uncertainty in peak positive overlap
CORNERS = np.array(list(product((0., .1), repeat=3)))


def move(body, f, spin=True):
    """Extend the COM and space-angular velocity as held by the integrator."""
    q = rotate(body[14:], mul(body[8:11], H*f if spin else 0))
    q = mul(q, 1/math.sqrt(dot(q, q)))
    return body[:2] + add(body[2:5], mul(body[5:8], H*f)) + body[5:14] + q


def vertex_score(a, b):
    """Independent full corner projections, no inverse pose or box radius formula."""
    # World edges from corners in product order. Also handles parallel faces.
    edges = [v[0, [1, 2, 4], :] - v[0, 0, :] for v in (a, b)]
    axes = [np.cross(e, np.roll(e, 1, axis=0)) for e in edges]
    axes = np.vstack((*axes, np.cross(edges[0][:, None], edges[1]).reshape(-1, 3)))
    norms = np.linalg.norm(axes, axis=1)
    axes = axes[norms > 1e-12]/norms[norms > 1e-12, None]
    aa, bb = (v@axes.T for v in (a, b))
    # Use signed directional escapes, *not* the interval-intersection
    # length (which can understate the escape distance under containment).
    forward = aa.max(axis=1)[:, None, :] - bb.min(axis=1)[None, :, :]
    backward = bb.max(axis=1)[None, :, :] - aa.min(axis=1)[:, None, :]
    return float(np.minimum(forward, backward).min(axis=2).max())


def vertex_check(geo, states, expected):
    def world(cells, com, state):
        rel = .1*cells[:, None, :] + CORNERS - com
        q = np.array(state[15:])
        v = np.cross(q, rel)
        return state[2:5] + rel + 2*(state[14]*v + np.cross(q, v))
    actual = vertex_score(*(world(*parts) for parts in zip(geo.cells, geo.com, states)))
    require(abs(actual-expected) < 1e-12, "independent vertex oracle")
    return actual


def sweep(geo, bodies):
    """Bound peak *positive* depth on one held-twist integration (V to I).

    At a sample each voxel pair has a witness axis. Freeze that direction
    in space until the next sample. For overlapping boxes the minimum
    translational escape distance is at most the escape along ANY fixed
    direction. Their combined projected supports change no faster than
    relative COM speed + both angular-radius bounds. The same inequality
    certifies separation while the upper bound remains negative. All
    lengths are SI; f is a fraction of one substep.
    """
    travel = H*np.linalg.norm(np.subtract(bodies[0][5:8], bodies[1][5:8]))
    for body, cells, com in zip(bodies, geo.cells, geo.com):
        radius = np.max(np.linalg.norm(.1*cells[:, None, :] + CORNERS - com, axis=2))
        travel += H*radius*np.linalg.norm(body[8:11])
    scores = {}

    def at(f):
        if f not in scores:
            scores[f] = float(geo.at([move(b, f) for b in bodies])["depth"])
        return scores[f]

    best = max(0., at(0), at(1))
    first = min((f for f, d in scores.items() if d > LIMIT+PAD), default=math.inf)
    todo = [(0., 1.)]
    upper, possible = best, math.inf
    while todo:
        left, right = todo.pop()
        mid = (left+right)/2
        seen = at(mid)
        best = max(best, seen)
        if seen > LIMIT+PAD:
            first = min(mid, first)
        bound = max(0., seen + travel*(right-left)/2 + PAD)
        near = bound > LIMIT and left < first and right-left > 1/2**15
        if bound > best + TIGHT or near:
            # Depth-first, earlier interval first; do not assume monotonicity.
            todo.extend(((mid, right), (left, mid)))
        else:
            upper = max(upper, bound)
            if bound > LIMIT:
                possible = min(possible, left)
    require(0 <= upper-best <= TIGHT+PAD, "continuous bound width")
    require((first == possible == math.inf) or 0 <= first-possible < .001,
            "unresolved first crossing")
    return dict(samples=len(scores), max_mm=[1000*best, 1000*upper],
                first_breach_fraction=None if first == math.inf else [possible, first])


def forecast(geo, pair, rows):
    def projected(r):
        velocity = []
        for i, (b, com) in enumerate(zip(pair, geo.com)):
            arm = peak.rotation(b)@(np.array(r[3+3*i:6+3*i])-com)
            velocity.append(b[5:8]+np.cross(b[8:11], arm))
        return np.dot(r[9:12], velocity[0]-velocity[1])

    speeds = {r[0]: projected(r) for r in rows}
    output = {}
    for k in (1, 2):
        sat = geo.at([move(b, k) for b in pair])
        def prediction(r):
            return -r[2]-k*H*speeds[r[0]]

        result = dict(signed_SAT_mm=peak.mm(sat["depth"]))
        if rows:
            r = max(rows, key=lambda row: (prediction(row), -row[0]))
            result.update(all_linear_mm=peak.mm(prediction(r)),
                          kept_linear_mm=peak.mm(max(prediction(row) for row in rows if row[1])),
                          raw_winner=dict(feature=str(r[0]), kept=bool(r[1]), gap_mm=peak.mm(r[2]),
                                          speed_m_s=round(speeds[r[0]], 6),
                                          stock_speed_margin_m_s=round(r[12]+max(0, r[2])/H, 6),
                                          stock_I_mm=peak.mm(r[13])))
        output[k] = result
    return output


def check_case(geo, blocks, pair, name, s, rows):
    data = blocks[34, s]
    def state(tag):
        return [data[tag][i-1] for i in pair]
    begin, gravity, solved, integrated = map(state, "BGVI")
    require(all(b[2:5]+b[14:] == g[2:5]+g[14:] == v[2:5]+v[14:]
                for b, g, v in zip(begin, gravity, solved)), "phase order")
    predicted = [move(b, 1) for b in solved]
    for a, b in zip(integrated, predicted):
        require(np.max(np.abs(np.subtract(a[2:5]+a[14:], b[2:5]+b[14:]))) < 1e-12,
                "integrated endpoint")
    samples = {}
    for tag in "BIPQ":
        signed = geo.at(state(tag))["depth"]
        vertex_check(geo, state(tag), signed)
        samples[tag] = peak.mm(signed)
    if (name, s) == ("peak", 3):
        wrong = [move(b, 1, False) for b in solved]
        try:
            vertex_check(geo, wrong, geo.at(integrated)["depth"])
        except SystemExit as err:
            require(str(err) == "MISMATCH: independent vertex oracle", "wrong transform rejection")
        else:
            raise AssertionError("zero-spin transform accepted")
    g = forecast(geo, gravity, rows)
    v = forecast(geo, solved, rows)
    require(v[1]["signed_SAT_mm"] == samples["I"], "endpoint agreement")
    sweep_v = sweep(geo, solved)
    require((sweep_v["first_breach_fraction"] is not None) == ((name, s) == ("peak", 3)),
            "unexpected swept breach")
    if rows and s == 2:
        require(g[1]["all_linear_mm"] == g[1]["kept_linear_mm"], "first-horizon coverage")
    result = dict(actual_mm=samples, V_to_I=sweep_v, G=g, V=v,
                  budget_excursion=[a > b for a, b in peak.path_bounds(data, pair)])
    if rows:
        result["raw_penetrating_kept"] = [len(rows), sum(r[2] <= 0 for r in rows),
                                           sum(bool(r[1]) for r in rows)]
        result["min_gap_mm"] = peak.mm(min(r[2] for r in rows))
    return result


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("probe", type=Path)
    parser.add_argument("geometry", type=Path)
    parser.add_argument("detail", type=Path)
    args = parser.parse_args()
    buf = args.detail.read_bytes()
    require(sha256(buf).hexdigest() == "82af84d45fa59093bb2a76f1681859fee0807120180a7d02624e1d90f78b3930",
            "stock detail")
    detail = json.loads(buf)
    buf = (REPORTS/"cycle6-attempt2-t1-peak-sat.json").read_bytes()
    require(sha256(buf).hexdigest() == "0489a5cfc7e0e4430f1488479c69ca257a2d4408e1abbe8362cf7fbdebd31dd6",
            "archived geometry")
    primary = peak.Geometry(json.loads(buf)["bodies"])
    controls = [vertex_score(CORNERS[None], CORNERS[None]+[.1-d, 0., 0.])
                for d in (.026, .024, -.002)]
    require(np.allclose(controls, (.026, .024, -.002), rtol=0, atol=1e-14), "analytic controls")

    tests = {name: peak.capture(args.probe.resolve(), name) for name in peak.PAIR}
    pair = (7, 9)
    trial, blocks = tests["peak"]
    require(tuple(trial.ids[i-1] for i in pair) == (131, 167), "neighbor IDs")
    text = "1\n"+peak.discovery_input(blocks, pair, 3)+"\n"
    out = subprocess.check_output([args.geometry.resolve(), "--neighbor"], input=text, text=True)
    require(sha256(out.encode()).hexdigest() ==
            "791dc8235a1a604dc388cb5d51a58c1ac32c96e4d55fd925c676b51ab5035f1a", "neighbor capture")
    neighbor = peak.Geometry(json.loads(out.partition("\n")[0]))

    results = {}
    for name, ids in (*peak.PAIR.items(), ("neighbor", pair)):
        side = name == "neighbor"
        trial, blocks = tests["peak" if side else name]
        geo = neighbor if side else primary
        for s in range(4):
            key = f"{name} 34.{s}"
            rows = [] if side else detail[key]["raw"]
            results[key] = check_case(geo, blocks, ids, name, s, rows)
            if not side and s == 3:
                require(peak.mm(trial.steps[34].oracle_max_overlap_m) == results[key]["actual_mm"]["Q"],
                        "native SAT")
    print(json.dumps(dict(strict_gate="FAIL", controls_mm=list(map(peak.mm, controls)),
                          wrong_transform="rejected", results=results), indent=2, allow_nan=False))


if __name__ == "__main__":
    main()
