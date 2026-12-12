#!/usr/bin/env python3
"""Isolated locality screen; exclude runtime and never generate a new step."""
import argparse
import json
from pathlib import Path
import subprocess
from pair_capture import FLAGS,HERE,ROOT,require
from pair_report import PINS,sha

WINDOWS=("all","ticks_1_35","ticks_36_65","ticks_66_360")
LABELS=("remove_min","current_ids","previous_ids","radius_0p5","radius_1","radius_1p5",
        "radius_2","radius_3","radius_5","copy")
TOTALS=("calls raw cold_calls cold_raw selected penetrating_calls penetrating_buckets "
        "new_id_on_warm_pair warm_calls").split()
DETAILS=("kept changed geometry_changed lost_buckets shallower_buckets lowered_max "
         "lost_ge_mm lost_all missing_selected_geometry not_present_in_input "
         "with_perfect_fallback work_reduced_on_exact_calls permutation_only unordered_with_fallback").split()


def parse(text):
    lines=iter(text.splitlines())
    result={}
    for label in WINDOWS:
        r=result[label]=dict(zip(TOTALS,map(int,next(lines).split()),strict=True))
        require(r["calls"]==r["cold_calls"]+r["warm_calls"],"warm partition")
        tests=r["trials"]={}
        for name in LABELS:
            row=next(lines).split()
            require(len(row)==len(DETAILS)+5,"width")
            a=tests[name]=dict(zip(DETAILS,map(int,row[:-5]),strict=True))
            a["largest_loss_mm"]=float(row[-5])
            a["at"]=list(map(int,row[-4:]))
            require(0<=a["kept"]<=a["with_perfect_fallback"]<=r["raw"],"work range")
            require(a["not_present_in_input"]<=a["missing_selected_geometry"]<=r["selected"],"coverage")
            require(a["lost_ge_mm"]<=a["lowered_max"]<=a["geometry_changed"]<=a["changed"]<=r["calls"],"loss")
            require(a["lost_buckets"]+a["shallower_buckets"]<=r["penetrating_buckets"],"bucket range")
            require(a["kept"]<=a["unordered_with_fallback"]<=a["with_perfect_fallback"],"unordered work")
            require(a["permutation_only"]+a["geometry_changed"]<=a["changed"],"permutation")
            a["unordered_fallback_fraction"]=round(a["unordered_with_fallback"]/r["raw"],8)
            a["perfect_fallback_fraction"]=round(a["with_perfect_fallback"]/r["raw"],8)
        require(tests["copy"]["kept"]==r["raw"] and tests["copy"]["changed"]==0,"copy")
        require(tests["remove_min"]["changed"]==r["penetrating_calls"],"negative")
        require(tests["current_ids"]["not_present_in_input"]==0,"oracle omissions")
        counts=[tests[k]["kept"] for k in LABELS if k.startswith("radius")]
        require(counts==sorted(counts),"neighborhood nesting")
    require(not list(lines),"trailing data")
    for k in TOTALS:
        require(result["all"][k]==sum(result[label][k] for label in WINDOWS[1:]),"total partition")
    for name in LABELS:
        data=[r["trials"][name] for r in result.values()]
        for k in DETAILS:
            require(data[0][k]==sum(q[k] for q in data[1:]),"trial partition")
        require(data[0]["largest_loss_mm"]==max(q["largest_loss_mm"] for q in data[1:]),"worst loss")
    return result


def main():
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument("tape",type=Path)
    p.add_argument("directory",type=Path)
    p.add_argument("--report-only",action="store_true")
    opt=p.parse_args()
    for name,digest in PINS.items():
        require(sha(opt.tape/(name+".bin"))==digest,"wrong inputs")
    ref=ROOT/"src/manifold.cpp"
    require(sha(ref)=="0139f5ab92baf7a75e4ec85e800e82267a4b9c73b7ea7ae09d98a64101f0ea2e","reducer source")
    trial=HERE/"support_hint.cpp"
    directory=opt.directory.resolve()
    out=directory/"result.txt"
    if not opt.report_only:
        directory.mkdir(parents=True,exist_ok=True)
        exe=directory/"support_hint"
        subprocess.run([*FLAGS,trial,"-o",exe],cwd=ROOT,check=True)
        with out.open("x") as stream:subprocess.run([exe,opt.tape],stdout=stream,check=True)
    print(json.dumps(dict(scope="R4B dynamic pairs only, detached raw-pool ablation, no rollout or timing.",
                          units="Chebyshev radius in source voxels. At = tick, zero-based substep, A, B.",
                          SHA256=PINS|{"reference":sha(ref),"study":sha(trial),"result":sha(out)},
                          results=parse(out.read_text())),allow_nan=False,indent=2))


if __name__=="__main__":main()
