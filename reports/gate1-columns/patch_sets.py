#!/usr/bin/env python3
"""R2: exhaustive detached last-step row choices, retaining deepest contact."""
import argparse
from hashlib import sha256
from itertools import combinations
import json
import math
from pathlib import Path
import subprocess

import peak_ledger as peak
from peak_lead import vertex_check
from verify import REPORTS, require


def corpus(detail):
    raw = detail.read_bytes()
    require(sha256(raw).hexdigest() == "82af84d45fa59093bb2a76f1681859fee0807120180a7d02624e1d90f78b3930",
            "detail SHA")
    doc = (REPORTS/"cycle6-attempt2-t1-peak-sat.json").read_bytes()
    require(sha256(doc).hexdigest() == "0489a5cfc7e0e4430f1488479c69ca257a2d4408e1abbe8362cf7fbdebd31dd6",
            "geometry SHA")
    return json.loads(raw), peak.Geometry(json.loads(doc)["bodies"])


def canonical(raw):
    result = {}
    for r in sorted(raw):
        result.setdefault(tuple(r[2:12]), r)
    require({r[0] for r in result.values() if r[1]} == {r[0] for r in raw if r[1]}, "geometric aliases")
    return list(result.values())


def encode(trial, blocks, ids, substep, choices, pool):
    # Stock must be the first trial; native impulses, endpoint V, I and both
    # pose sweeps must all agree exactly. Other inputs use real warm matching.
    data = blocks[34, substep]
    prior = [(f, j, anchor) for f, j, anchor in peak.native(blocks[34, substep-1], ids)
             if j[2] <= .05*.1]
    fields = [len(trial.ids), *ids, substep, len(data["J"]), len(prior), len(pool), *trial.ids]
    for index, motion in enumerate(data["Y"]):
        fields.extend([data["G"][index][1], motion[1], motion[3]])
        for tag in "GVIPQ":
            state = data[tag][index]
            fields.extend(state[2:11]+state[14:])
    for f, j, anchor in zip(data["F"], data["J"], data["L"], strict=True):
        require(f[:2] == j[:2] == anchor[:2], "pair")
        fields.extend((*f, j[2], *anchor[2:], *j[12:16]))
    for f, j, anchor in prior:
        fields.extend((f[2], *f[3:6], *j[12:16], *anchor[3:]))
    for r in pool:
        fields.extend((r[0], *r[2:12]))
    fields.append(len(choices))
    for choice in choices:
        fields.extend((len(choice), *choice))
    return " ".join(map(str, fields))+"\n"


def evaluate(exe, trial, blocks, ids, substep, choices, pool):
    payload = encode(trial, blocks, ids, substep, choices, pool)
    text = subprocess.check_output([exe], input=payload, text=True)
    result = {}
    for line, choice in zip(text.splitlines(), choices, strict=True):
        values = list(map(float, line.split()))
        require(len(values) == 32 and all(map(math.isfinite, values)), "finite output")
        a, b = map(int, values[1:3])
        states = []
        for i, k in zip(ids, (6, 19)):
            base = blocks[34, substep]["G"][i-1]
            states.append(base[:2]+tuple(values[k:k+9])+base[11:14]+tuple(values[k+9:k+13]))
        result[choice] = dict(depth=values[0], pair=sorted((a, b)), max_surface=values[3],
                              max_ratio=values[4], direct=int(values[5]), poses=states)
    require(len(result) == len(choices), "trial count")
    return result, sha256(text.encode()).hexdigest()


def summary(results, geometry):
    ordered = sorted(results, key=lambda k: results[k]["depth"])
    require(len(ordered) > 0, "empty class")
    lo, hi = ordered[0], ordered[-1]
    for key in (lo, hi):
        r = results[key]
        vertex_check(geometry, r["poses"], r["depth"])
    return dict(choices=len(ordered), passes=sum(r["depth"] <= .025 for r in results.values()),
                range_mm=[peak.mm(results[k]["depth"]) for k in (lo, hi)],
                min_features=list(map(str, lo)), max_features=list(map(str, hi)))


def run(exe, name, trial, blocks, detail, geometry):
    ids = peak.PAIR[name]
    rows = canonical(detail[f"{name} 34.3"]["raw"])
    require(all(r[10] < -.999 for r in rows), "expected one normal cluster")
    pool = [r for r in rows if r[2] < 0]
    deepest = min(pool, key=lambda r: (r[2], r[0]))[0]
    stock = tuple(r[0] for r in pool if r[1])
    loaded = {f[2] for f, j, a in peak.native(blocks[34, 3], ids) if j[15] > 0}
    combinations4 = [tuple(sorted((deepest, *other))) for other in
                     combinations([r[0] for r in pool if r[0] != deepest], 3)]
    require(stock in combinations4 and loaded.issubset(stock), "stock selection")
    choices = [stock]+[k for k in combinations4 if k != stock]
    results, receipt = evaluate(exe, trial, blocks, ids, 3, choices, pool)
    require(results[stock]["depth"] == trial.steps[34].oracle_max_overlap_m, "exact stock overlap")
    require(all(r["pair"] == list(ids) for r in results.values()), "different global winner")
    vertex_check(geometry, results[stock]["poses"], results[stock]["depth"])
    return dict(stock_features=list(map(str, stock)), stock_mm=peak.mm(results[stock]["depth"]),
                deepest=str(deepest), active_stock_features=list(map(str, sorted(loaded))),
                penetrating=len(pool), sha256=receipt,
                max_position_surface_mm=peak.mm(max(r["max_surface"] for r in results.values())),
                max_path_to_allocation=max(r["max_ratio"] for r in results.values()),
                stock_path_to_allocation=results[stock]["max_ratio"],
                trials_over_allocation=sum(r["max_ratio"] > 1+1e-12 for r in results.values()),
                trials_with_direct_correction=sum(r["direct"] > 0 for r in results.values()),
                all=summary(results, geometry),
                preserve_loaded=summary({k: r for k, r in results.items() if loaded.issubset(k)}, geometry))


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("probe", type=Path)
    parser.add_argument("patch_sets", type=Path)
    parser.add_argument("detail", type=Path)
    args = parser.parse_args()
    detail, geometry = corpus(args.detail)
    results = {}
    for name in peak.PAIR:
        trial, blocks = peak.capture(args.probe.resolve(), name)
        results[name] = run(args.patch_sets.resolve(), name, trial, blocks, detail, geometry)
    print(json.dumps(results, indent=2, allow_nan=False))


if __name__ == "__main__":
    main()
