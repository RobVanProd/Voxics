#!/usr/bin/env python3
"""Replay stored candidates with the stock reducer, excluding selected classes for diagnosis only."""
from pathlib import Path
import argparse
import json
import subprocess
from pair_capture import require, FLAGS, HERE, ROOT
from pair_report import sha,PINS

LABELS="sample_corner sample_center patch_corner patch_edge patch_center patch_interior".split()
COUNT="dynamic_pairs with_rows with_penetration raw rows aliases".split()
LOSS=("changed_calls geometry_changed_calls lost_reference_rows changed_class_counts lost_penetrating_buckets "
      "shallower_surviving_buckets reduced_deepest_calls depth_loss_ge_1mm_calls lost_all_penetration_calls").split()

def result(tape,d):
    for name,digest in PINS.items():
        require(sha(tape/(name+".bin"))==digest,"tape")
    require(sha(ROOT/"src/manifold.cpp")=="0139f5ab92baf7a75e4ec85e800e82267a4b9c73b7ea7ae09d98a64101f0ea2e",
            "reducer")
    d.mkdir(parents=True,exist_ok=True)
    binary=d/"role_replay"
    subprocess.run([*FLAGS, HERE/"role_replay.cpp","-o",binary],cwd=ROOT,check=True)
    raw=subprocess.check_output([binary,tape],text=True)
    lines=iter(raw.splitlines())
    records={}
    for label in ("all","t01_35","t36_65","t66_360"):
        scope,*counts=next(lines).split()
        require(scope==label and len(counts)==24,"counts")
        z=records[scope]=dict(zip(COUNT,map(int,counts[:6]),strict=True))
        for i,kind in enumerate(("raw_roles","selected_roles","penetrating_roles"),1):
            z[kind]=dict(zip(LABELS,map(int,counts[6*i:6*i+6]),strict=True))
        require(sum(z["raw_roles"].values())==z["raw"] and sum(z["selected_roles"].values())==z["rows"],
                "totals")
        for name in ("without_patches","without_samples"):
            mode,*w=next(lines).split()
            require(mode==name and len(w)==20,"loss size")
            loss=z[name]=dict(zip(LOSS,map(int,w[:9]),strict=True))
            loss["greatest_loss_mm"],loss["before_mm"],loss["after_mm"]=map(float,w[9:12])
            loss["first_change"]=list(map(int,w[12:16]))
            loss["greatest_loss_at"]=list(map(int,w[16:20]))
            require(loss["changed_calls"]<=z["dynamic_pairs"] and
                    loss["depth_loss_ge_1mm_calls"]<=loss["reduced_deepest_calls"]<=z["with_penetration"],
                    "subset")
    require(not list(lines),"extra lines")
    for k in COUNT:
        require(records["all"][k]==sum(records[s][k] for s in list(records)[1:]),"partition")
    print(json.dumps(dict(trajectory="Frozen R4B, dynamic contacts only. No new trajectory.",
              coordinate_bins="Within 1e-10 voxels for descriptive bins only. Not a branch predicate.",
              locator=["tick","zero-based substep","a","b"],sha256=PINS,records=records),indent=2,allow_nan=False))

if __name__=="__main__":
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument("tape",type=Path)
    p.add_argument("d",type=Path)
    args=p.parse_args()
    result(args.tape.resolve(),args.d.resolve())
