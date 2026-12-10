"""Print exact-contract checks plus P50/P95 and paired ratios in milliseconds."""
import csv
import math
import statistics
import sys
from pathlib import Path


def load(path):
    with Path(path).open(newline="") as stream:
        return {
            (int(r["round"]), int(r["mode"]), int(r["policy"])): {k: int(v) for k, v in r.items()}
            for r in csv.DictReader(stream)
        }


def p95(samples):
    return sorted(samples)[math.ceil(len(samples) * .95)-1]


plain, phases = map(load, sys.argv[1:])
assert plain.keys() == phases.keys()
assert len(plain) >= 24*3*2
state_keys=("pre_hash","end_hash","bodies","releases","stock_substeps")
invariant=lambda row: tuple(row[k] for k in state_keys)
read=lambda r,m,c: plain[r,m,c]
print("mode,ref_p50_ms,reuse_p50_ms,ref_p95_ms,reuse_p95_ms,paired_median_savings_pct,"
      "ref_distance_evals,reuse_distance_evals,stored_nodes,shape_builds")
for mode in range(3):
    rounds=sorted(r for r,m,c in plain if m==mode and c==0)
    first=read(rounds[0],mode,0)
    for r in rounds:
        for c in (0,1):
            row=plain[r,mode,c]; measured=phases[r,mode,c]
            assert invariant(row)==invariant(measured)==invariant(first)
            assert measured["shape_calls"]==2*mode and measured["stock_calls"]==1
            assert measured["outer_calls"]==1 and measured["inner_calls"]==mode
            assert measured["releases"]==mode and measured["stock_substeps"]==4
    base=[plain[r,mode,0]["elapsed_ns"] for r in rounds]
    reuse=[plain[r,mode,1]["elapsed_ns"] for r in rounds]
    ratios=[1-y/x for x,y in zip(base,reuse)]
    p0,p1=(phases[rounds[0],mode,c] for c in (0,1))
    assert p0["field_nodes"]==p1["field_nodes"] and p0["sdf_bricks"]==p1["sdf_bricks"]
    assert p0["distance_evals"]==p0["field_nodes"]
    assert all(phases[r,mode,c]["distance_evals"]==p["distance_evals"]
               for r in rounds for c,p in enumerate((p0,p1)))
    if mode:
        assert p1["distance_evals"]<p0["distance_evals"] and statistics.median(ratios)>.10
    totals=[statistics.median(base),statistics.median(reuse),p95(base),p95(reuse)]
    print(f"{mode},"+",".join(f"{v/1e6:.6f}" for v in totals)+
          f",{100*statistics.median(ratios):.3f},{p0['distance_evals']},{p1['distance_evals']},"
          f"{p0['field_nodes']},{p0['shape_calls']}")
