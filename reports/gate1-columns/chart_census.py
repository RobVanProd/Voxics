#!/usr/bin/env python3
"""Census identical field charts, descent work and stencil support on original poses."""
import argparse
import json
from pathlib import Path
import subprocess
from pair_capture import ROOT,FLAGS,HERE,require,replace
from pair_matrix import parse
from pair_report import sha,PINS,FIELDS
from join_front import PIN

WINDOWS=("ticks_1_35","ticks_36_65","ticks_66_360")
METRICS=("patches common_chart one_owner_cell clear_edge_signals rejected_flips "
         "backtrack_same_as_previous trial_same_as_current_slope repeated_backtrack_point "
         "candidate_probe_count rejected_trials corner_winner no_trial same_axis common_for_trajectory").split()
HIST=("queries zero_nodes sparse sparse_one_amplitude axial axial_y other_affine unique_patterns "
      "top1 top4 top8 top16 top32 top64").split()


def instrument(text):
    before="            auto seed=field.scalar(best_point,stats,scalar_query);"
    text=replace(text,before,"            chart_census::Monitor trace(field.reciprocal,edge_u,edge_v);\n"
                       +before+"\n            trace.record(best_point,seed);")
    anchor="const auto q=field.scalar(point,stats,scalar_query);"
    i=text.index(anchor)+len(anchor);j=text.index(anchor,i)+len(anchor)
    text=text[:i]+"\n                trace.record(point,q);"+text[i:j]+"\n                    trace.line(point,q,backtrack);"+text[j:]
    anchor="            auto best=field.slope(best_point,seed,stats,query);"
    text=replace(text,anchor,"            trace.first(best_point,seed,best_u,best_v);\n"+anchor)
    anchor="                        best=field.slope(point,q,stats,query);"
    text=replace(text,anchor,"                        trace.accepted(point,q);\n"+anchor)
    anchor="            const Vec3 position=patch.origin+patch.edge_u*best_u+patch.edge_v*best_v;"
    return replace(text,anchor,"            trace.end(best_u,best_v);\n"+anchor)


def build(d,tape,base):
    for filename,pin in PIN.items():
        require(sha(base/filename)==pin,"kernel mismatch")
    d.mkdir(parents=True)
    body=instrument((base/"collision.cpp").read_text())
    main=(HERE/"pair_replay.cpp").read_text()
    mark="        auto& row=rows[call.tick];"
    main=replace(main,mark,mark+"\n        chart_census::set(call.tick);")
    mark="    run(batch,raw);"
    main=replace(main,mark,mark+"\n    chart_census::finish();")
    (d/"main.cpp").write_text('#include "chart_census.hpp"\n'+body+"\n"+main)
    objs=["build/"+k+".o" for k in ("brickmap","plane","world","narrowphase_executor")]
    subprocess.run([*FLAGS,"-DPRP_ALTERNATIVE_WORK",d/"main.cpp",base/"manifold.o",*objs,
                    "-o",d/"check"],cwd=ROOT,check=True)
    with (d/"raw.out").open("x") as f:
        subprocess.run([d/"check",tape,"raw"],cwd=ROOT,stdout=f,check=True)


def report(d,base):
    original=parse(base/"raw.out")
    raw=(d/"raw.out").read_text().splitlines()
    for i,ref in enumerate(original):
        key,*values=raw[i].split()
        row=dict(zip(FIELDS,map(int,values),strict=True))
        require(key=="F" and all(v==ref[k] for k,v in row.items() if k not in ("sdf_ns","plane_ns")),
                "probe counts or sequence diverged")
    require(len(raw)==372,"extra data")
    records={}
    for j,(label,(first,last)) in enumerate(zip(WINDOWS,[(0,35),(35,65),(65,360)],strict=True)):
        key,*values=raw[360+j*4].split()
        require(key=="C","counts")
        v=records[label]=dict(zip(METRICS,map(int,values),strict=True))
        for index,name in enumerate(("seed","trial","slope")):
            key,sub,*values=raw[361+j*4+index].split()
            require(key=="H" and sub==name,"histograms")
            h=v[name]=dict(zip(HIST,map(int,values),strict=True))
            require(h["sparse_one_amplitude"]<=h["sparse"]<=h["queries"] and h["axial_y"]<=h["axial"]<=h["queries"]
                    and h["top64"]<=h["queries"] and h["zero_nodes"]>=4*h["sparse"],"histogram bounds")
        n=v["patches"]
        count=lambda k:sum(r[k] for r in original[first:last])
        require(n==count("optimized_patches") and 5*n==v["seed"]["queries"],"patch accounting")
        require(v["clear_edge_signals"]==v["rejected_flips"]<=v["common_chart"]<=v["same_axis"]<=n,
                "chart classification")
        require(v["candidate_probe_count"]==6*v["clear_edge_signals"] and
                v["no_trial"]>=v["clear_edge_signals"],"coverage")
        scalar=v["seed"]["queries"]+v["trial"]["queries"]
        slope=v["slope"]["queries"]
        require(n+v["trial"]["queries"]-v["rejected_trials"]==slope,"accepted steps")
        require(scalar+count("projection_probes")==count("scalar_field_probes"),"scalar accounting")
        require(slope<=count("full_field_probes"),"full accounting")
        v["patch_fraction"]=round(v["clear_edge_signals"]/n,7)
        v["patch_probe_fraction"]=round(v["candidate_probe_count"]/(scalar+slope),7)
        v["sparse_scalar_fraction"]=round((v["seed"]["sparse"]+v["trial"]["sparse"])/scalar,7)
    print(json.dumps(dict(scope="R5L dynamic search probes only, original R4B tapes, empirical classification.",
                          tapes=PINS,kernels=PIN,source=sha(d/"main.cpp"),records=records),
                     indent=2,allow_nan=False))


if __name__=="__main__":
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument("folder",type=Path)
    p.add_argument("--base",type=Path,default=Path("build/r5l2/lookup"))
    p.add_argument("--tape",type=Path,default=Path("build/r5/export"))
    p.add_argument("--report-only",action="store_true")
    a=p.parse_args()
    require(all(sha(a.tape/(k+".bin"))==v for k,v in PINS.items()),"tape mismatch")
    if not a.report_only:build(a.folder.resolve(),a.tape.resolve(),a.base.resolve())
    report(a.folder,a.base)
