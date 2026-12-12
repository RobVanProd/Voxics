#!/usr/bin/env python3
"""R2C: fixed one-patch choices and their sensitivity to response order."""
import argparse
from itertools import permutations
import json
import math
from pathlib import Path

import numpy as np

import patch_forward_sets as matrix
import patch_sets
import peak_ledger as peak
from verify import REPORTS, require

RHO = .05*.1


def hull(points):
    """Projected hull; points are (world x, world z) relative to the COM."""
    def cross(a, b, c):
        return (b[0]-a[0])*(c[1]-a[1])-(b[1]-a[1])*(c[0]-a[0])
    def chain(sequence):
        out = []
        for x in sequence:
            while len(out) >= 2 and cross(out[-2], out[-1], x) <= 1e-14:
                out.pop()
            out.append(x)
        return out[:-1]
    vertices = chain(sorted(points))+chain(sorted(points, reverse=True))
    edges = list(zip(vertices, vertices[1:]+vertices[:1]))
    area = abs(sum(a[0]*b[1]-b[0]*a[1] for a, b in edges))*.5
    length = sum(math.dist(a, b) for a, b in edges)
    return area, length, len(vertices)


def geometry(row, states, bodies):
    """Use discovery data only (not any terminal velocity, I/P/Q or future)."""
    n, gap = row[9:12], row[2]
    spatial = []
    velocities = []
    inverse_mass = 0.
    for side, (b, g) in enumerate(zip(bodies, states, strict=True)):
        rot = peak.rotation(g)
        arm = rot @ (np.array(row[3+3*side:6+3*side])-b["local_com"])
        ia = rot @ np.linalg.inv(np.array(b["inertia_local"]).reshape(3, 3)) @ rot.T
        require(b["mass_kg"] == g[1], "mass")
        spatial.append((arm[0], arm[2]))
        velocities.append(np.array(g[5:8])+np.cross(g[8:11], arm))
        ax = np.cross(arm, n)
        inverse_mass += 1/g[1]+ax @ ia @ ax
    close = -np.dot(velocities[0]-velocities[1], n)
    residual = max(0., close-gap/peak.H)
    arrival = min(1., gap/(close*peak.H)) if close > 0 else 1.
    return spatial, dict(nearest=-gap, earliest=-arrival, violation=residual,
                         effort=.5*residual**2/inverse_mass)


def select(choices, pool, states, bodies):
    """Select without trial output. Preserves the represented priority class."""
    stock = choices[0]
    points, scores = {}, {}
    for r in pool:
        require(0 < r[2] <= RHO and r[10] < -.98, "positive near and -Y")
        points[r[0]], scores[r[0]] = geometry(r[:12], states, bodies)
    coverage = {k: [hull([points[i][s] for i in k]) for s in (0, 1)] for k in choices}
    reference, perimeter, _ = coverage[stock][0]
    budget = perimeter*RHO+math.pi*RHO**2
    require(reference > budget, "degenerate patch")
    allowed = [k for k, ((area, _, n), _) in coverage.items()
               if area > 1e-14 and n >= 3 and reference-area <= budget]
    def width(k):
        return min(h[0] for h in coverage[k])
    out = {"stock": stock}
    counts = {}
    for kmax in (1, 3):
        group = [k for k in allowed if len(set(stock)-set(k)) <= kmax]
        counts[kmax] = len(group)
        # Fixed comparisons, no weights from observed outcomes; on equality
        # favor the larger two-body width, then stable feature order.
        for label in ("nearest", "earliest", "violation", "effort", "two_body"):
            def rank(k):
                value = width(k) if label == "two_body" else sum(scores[i][label] for i in k)
                return -value, -width(k), k
            out[f"{label}_{kmax}"] = min(group, key=rank)
    return out, dict(area_cm2=round(reference*1e4, 6), allowed_loss_cm2=round(budget*1e4, 6),
                     count=counts), coverage


def case(name, ids, args, detail, geo, bodies):
    trial, blocks = peak.capture(args.probe.resolve(), name)
    choices, pool = matrix.matrix(detail, name, 2)
    selected, stats, coverage = select(choices, pool, [blocks[34, 2]["G"][i-1] for i in ids], bodies)
    groups = list(dict.fromkeys(selected.values()))
    require(groups[0] == choices[0], "native first")
    orders = [p for k in groups for p in permutations(k)]
    require(len(set(orders)) == 24*len(groups), "permutation coverage")
    ref, direct = matrix.evaluate(args.forward.resolve(), trial, blocks, ids, 2, groups, pool, geo)
    audit, permuted = matrix.evaluate(args.ordered.resolve(), trial, blocks, ids, 2, orders, pool, geo)
    reports = []
    for k in groups:
        require(ref[k] == audit[k], "altered unpermuted trial")
        group = [audit[p] for p in permutations(k)]
        require(all(r["warm_candidates"] == 0 for r in group), "cache conflict")
        for r in group:
            d = geo.at(r["poses"])["depth"]
            require((r["pair"] != list(ids) or abs(d-r["depth"]) < 1e-12)
                    and d <= r["depth"]+1e-12, "independent projection")
        reports.append(dict(features=list(map(str, k)),
                            area_a_b_cm2=[round(h[0]*1e4, 6) for h in coverage[k]],
                            stable_order_mm=peak.mm(ref[k]["depth"]),
                            other_half_loaded=sum(r["loaded_z"] > .25 for r in group),
                            pass_count=sum(r["depth"] <= .025 for r in group),
                            interval_mm=[peak.mm(op(r["depth"] for r in group)) for op in (min, max)]))
    return dict(footprint=stats, selector_indices={label: groups.index(k) for label, k in selected.items()},
                groups=reports, stable_receipt=direct, order_receipt=permuted)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    for arg in ("probe", "forward", "ordered", "detail"):
        parser.add_argument(arg, type=Path)
    args = parser.parse_args()
    detail, geo = patch_sets.corpus(args.detail)
    bodies = json.loads((REPORTS/"cycle6-attempt2-t1-peak-sat.json").read_bytes())["bodies"]
    out = {name: case(name, ids, args, detail, geo, bodies) for name, ids in peak.PAIR.items()}
    print(json.dumps(out, indent=2, allow_nan=False))


if __name__ == "__main__":
    main()
