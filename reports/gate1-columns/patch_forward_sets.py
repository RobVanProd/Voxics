#!/usr/bin/env python3
"""What if one discovery earlier had retained a different admissible near patch?"""
import argparse
from collections import Counter
from hashlib import sha256
from itertools import combinations
import json
import math
from pathlib import Path
import subprocess

import patch_sets
import peak_ledger as peak
from peak_lead import move, vertex_check
from verify import require


def area(rows, endpoint):
    # Area in local XZ for this nearly horizontal patch. Use all triangles
    # and both quadrilateral diagonals, not an assumption of convexity.
    base = 3+3*endpoint
    points = [(r[base], r[base+2]) for r in rows]
    def triangle(i, j, k):
        (x, y), (u, v), (w, z) = points[i], points[j], points[k]
        return abs((x-u)*(z-v)-(y-v)*(w-u))/2
    # Max cyclic polygon area over the possible orders equals hull area
    # when all four are extreme. Include three-point hulls explicitly.
    scores = [triangle(*order) for order in combinations(range(4), 3)]
    for x, y, z in ((1,2,3), (2,1,3), (1,3,2)):
        a, b, c, d = (points[i] for i in (0, x, y, z))
        scores.append(abs((a[0]-c[0])*(b[1]-d[1])-(a[1]-c[1])*(b[0]-d[0]))/2)
    return max(scores)


def matrix(detail, name, substep):
    rows = patch_sets.canonical(detail[f"{name} 34.{substep}"]["raw"])
    require(all(r[2] > 0 and r[10] < -.98 for r in rows), "one speculative cluster")
    closest = min(rows, key=lambda r: (r[2], r[0]))[0]
    stock = tuple(r[0] for r in rows if r[1])
    near = [r[0] for r in rows if r[2] <= .05*.1]
    pool = [r for r in rows if len(near) < 4 or r[0] in near]
    mandatory = set(near if len(near) < 4 else []) | {closest}
    choices = [tuple(sorted((*mandatory, *group))) for group in
               combinations([r[0] for r in pool if r[0] not in mandatory], 4-len(mandatory))]
    require(stock in choices, "absent stock")
    return [stock]+[group for group in choices if group != stock], pool


def record(line, index, trial, data, stock):
    tag, i, sat, a, b, *fields = line.split()
    require(tag == "S" and int(i) == index, "follow-up framing")
    states, contacts = {}, {}
    depth = float(sat)
    for k in range(1, len(trial.ids)+1):
        base = data["Q"][k-1]
        pose = tuple(map(float, fields[:13]))
        states[k] = base[:2]+pose[:9]+base[11:14]+pose[9:]
        fields = fields[13:]
        require(all(map(math.isfinite, pose)), "nonfinite pose")
        if stock:
            require(states[k] == base, "successor stock Q mismatch")
    require(1+14*int(fields[0]) == len(fields), "impulse count")
    for j in range(1, len(fields), 14):
        pair = tuple(map(int, fields[j:j+3]))
        response = tuple(map(float, fields[j+3:j+14]))
        require(pair not in contacts and all(map(math.isfinite, response)), "solved row")
        contacts[pair] = response
    if stock:
        reference = {f[:3]: (j[2], j[15], *j[12:15], *a[3:])
                     for f, j, a in zip(data["F"], data["J"], data["L"], strict=True)}
        require(contacts == reference, "successor stock gap / impulse mismatch")
    return dict(depth=depth, pair=sorted((int(a), int(b))), poses=states, contacts=contacts)


def evaluate(exe, trial, blocks, ids, substep, choices, pool, geo):
    payload = patch_sets.encode(trial, blocks, ids, substep, choices, pool)
    text = subprocess.check_output([exe], input=payload, text=True)
    receipts = iter(text.splitlines())
    results = {}
    source = {r[0]: r for r in pool}
    warm = [(f, j, a) for f, j, a in peak.native(blocks[34, substep-1], ids)
            if j[2] <= .05*.1 and j[15] > 0]
    # A repeated feature ID is not sufficient: both anchors must match.
    def reusable(r):
        return r[2] <= .05*.1 and any(
            math.dist(a[3:6], r[3:6]) <= .05*.1 and math.dist(a[6:9], r[6:9]) <= .05*.1
            and sum(l*m for l, m in zip(f[3:6], r[9:12], strict=True)) > .98
            for f, j, a in warm)
    for order, choice in enumerate(choices):
        row = list(map(float, next(receipts).split()))
        require(len(row) == 32 and all(map(math.isfinite, row)), "instant receipt")
        predicted = []
        for i, k in zip(ids, (6, 19)):
            base = blocks[34, substep]["Q"][i-1]
            state = base[:2]+tuple(row[k:k+9])+base[11:14]+tuple(row[k+9:k+13])
            predicted.append(move(state, 1))
        future = [record(next(receipts), j, trial, blocks[34, substep+j+1], order == 0)
                  for j in range(3-substep)]
        if order == 0:
            require(future[-1]["depth"] == trial.steps[34].oracle_max_overlap_m, "native SAT")
        final = future[-1]
        points = [v for k, v in final["contacts"].items() if k[:2] == ids]
        require(0 < len(points) <= 8, "successor patch cap")
        coverage = min(area([source[i] for i in choice], side) for side in (0, 1))
        results[choice] = dict(depth=final["depth"], pair=final["pair"],
                               poses=[final["poses"][i] for i in ids],
                               instant_depth=row[0], forecast=geo.at(predicted)["depth"],
                               near=sum(x[0] > 0 for x in points), patch=len(points),
                               positive_loaded=sum(x[0] > 0 and x[1] > 0 for x in points),
                               loaded_z=max((x[7] for x in points if x[1] > 0), default=0.),
                               z=max((x[7] for x in points), default=0.),
                               warm_candidates=sum(reusable(source[i]) for i in choice),
                               warm_prior=len(warm),
                               area=coverage, envelope=row[4])
    require(next(receipts, None) is None and len(choices) == len(results), "output count")
    return results, sha256(text.encode()).hexdigest()


def report(results, cases, geo, ids):
    # 137 is five 0.1 m cells across; a Z-coordinate beyond 0.25 m
    # reaches the half of that body away from the original cluster.
    require(max(geo.cells[0][:, 2]) == 4, "opposite-half convention")
    def point(k):
        r = results[k]
        check = geo.at(r["poses"])["depth"]
        vertex_check(geo, r["poses"], check)
        require((r["pair"] != list(ids) or abs(r["depth"]-check) < 1e-12)
                and check <= r["depth"]+1e-12, "independent projection")
        return dict(features=list(map(str, k)), final_mm=peak.mm(r["depth"]),
                    pair_mm=peak.mm(check), forecast_mm=peak.mm(r["forecast"]),
                    patch_area_cm2=round(1e4*r["area"], 6), positive=r["near"],
                    positive_loaded=r["positive_loaded"], end_compact_ids=r["pair"],
                    envelope_ratio=r["envelope"],
                    max_a_z_mm=peak.mm(r["z"]), loaded_max_a_z_mm=peak.mm(r["loaded_z"]))
    keys = ("depth", "forecast", "area")
    extrema = {key: [point(op(cases, key=lambda k: (results[k][key], k))) for op in (min, max)]
               for key in keys}
    tally = Counter()
    accepted = Counter()
    for key in cases:
        r = results[key]
        check = geo.at(r["poses"])["depth"]
        require((r["pair"] != list(ids) or abs(r["depth"]-check) < 1e-12)
                and check <= r["depth"]+1e-12, "matrix SAT mismatch")
        passed = r["depth"] <= .025
        for label in (f"opposite_half={r['z']>.25}", f"loaded_opposite_half={r['loaded_z']>.25}",
                      f"positive_rows={r['near']}", f"positive_loads={r['positive_loaded']}",
                      f"predict_over={r['forecast']>.025}", f"changed={4-len(set(cases[0]) & set(key))}"):
            tally[label] += 1
            accepted[label] += int(passed)
    return dict(count=len(cases), final_passes=sum(r["depth"] <= .025 for r in results.values()),
                instant_passes=sum(r["instant_depth"] <= .025 for r in results.values()),
                max_envelope_ratio=max(r["envelope"] for r in results.values()),
                prior_loaded_near=results[cases[0]]["warm_prior"],
                max_load_reusable_rows=max(r["warm_candidates"] for r in results.values()),
                largest_passing_patch=point(max((k for k in cases if results[k]["depth"]<=.025),
                                                key=lambda k: (results[k]["area"], k))),
                stock=point(cases[0]), extrema=extrema,
                classes_pass_total={k: [accepted[k], tally[k]] for k in sorted(tally)})


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("probe", type=Path)
    parser.add_argument("forward", type=Path)
    parser.add_argument("detail", type=Path)
    parser.add_argument("--substep", type=int, choices=(1, 2), default=2)
    args = parser.parse_args()
    detail, geometry = patch_sets.corpus(args.detail)
    out = {}
    for name, ids in peak.PAIR.items():
        trial, blocks = peak.capture(args.probe.resolve(), name)
        choices, pool = matrix(detail, name, args.substep)
        entries, digest = evaluate(args.forward.resolve(), trial, blocks, ids,
                                   args.substep, choices, pool, geometry)
        out[name] = dict(receipt=digest, trial_substep=args.substep,
                         ids=list(trial.ids), **report(entries, choices, geometry, ids))
    print(json.dumps(out, indent=2, allow_nan=False))


if __name__ == "__main__":
    main()
