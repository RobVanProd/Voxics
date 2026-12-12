#!/usr/bin/env python3
"""Detached R5C phase timers and geometric census; no calls to World's step."""
import argparse
from collections import Counter
from pathlib import Path
import json
import subprocess

from pair_capture import FLAGS, ROOT, HERE, require, replace
from pair_detached import kernel
from pair_probe import timed
from pair_report import sha, PINS, FIELDS
from pair_matrix import matrix, parse

MODES = ["all","sections","inside"]
KEYS = "projected verified same_normal axis first_only half_unique one_tile verifier_2 seed_2 first_and_axis".split()
MEASURES = "sample_ns patch_ns reduce_ns inside_ns inside_calls".split()

def census(text):
    before = """    SdfQuery result=traceFirstExit(p,raw);"""
    text = replace(text, before, before+"\n    ++prp_counts[0];")
    site = "    const SdfQuery verification=traceFirstExit(p,verification_input);"
    text = replace(text, site, site+r"""
    ++prp_counts[1];
    const bool same=prp_tape::bits(raw.normal_local.x)==prp_tape::bits(normal.x) &&
        prp_tape::bits(raw.normal_local.y)==prp_tape::bits(normal.y) &&
        prp_tape::bits(raw.normal_local.z)==prp_tape::bits(normal.z);
    const bool axis=((normal.x!=0)+(normal.y!=0)+(normal.z!=0))==1;
    const bool few=result.projection_probes==2;
    unsigned planes=0;
    for(unsigned axis=0;axis<3;++axis) {
        const int j=static_cast<int>(std::floor(p[axis]/field_spacing_));
        for(int k=j-1;k<=j+2;++k) {
            const double dx=k*field_spacing_-p[axis];
            planes+=dx*dx<=radius_squared;
        }
    }
    prp_counts[2]+=same;
    prp_counts[3]+=axis;
    prp_counts[4]+=few && verification.projection_probes==2;
    prp_counts[5]+=planes==1;
    prp_counts[6]+=result.projection_face_tests==1;
    prp_counts[7]+=verification.projection_probes==2;
    prp_counts[8]+=few;
    prp_counts[9]+=few && axis;""")
    return "inline unsigned long long prp_counts[10]{};\n"+text

def build(d):
    target=d/"all"
    kernel(target,["alias","table","select","address","central","patch"])
    replay=replace((HERE/"pair_replay.cpp").read_text(),"    run(batch,raw);",
         """    run(batch,raw);
    std::cout<<"T "<<pair_profile::sample_ns<<' '<<pair_profile::patch_ns<<' '
        <<pair_profile::reduce_ns<<' '<<pair_profile::exit_ns<<' '<<pair_profile::exit_calls<<'\\n';""")
    original=(target/"collision.cpp").read_text()
    for mode in ["sections","inside","census"]:
        folder=d/mode
        folder.mkdir()
        code=(census(original) if mode=="census" else timed(original,mode=="inside"))
        path=folder/"main.cpp"
        path.write_text('#include "pair_profile.hpp"\n'+code+'\n'+(replace(replay,"    run(batch,raw);",
            """    run(batch,raw);
    std::cout<<"C";
    for(auto value:prp_counts)std::cout<<' '<<value;
    std::cout<<'\\n';""") if mode=="census" else replay))
        others=["build/"+name+".o" for name in ("brickmap","plane","world","narrowphase_executor")]
        subprocess.run([*FLAGS,"-DPRP_ALTERNATIVE_WORK",path,target/"manifold.o",*others,
                        "-o",folder/"run"],cwd=ROOT,check=True)

def read(path,reference):
    sums=Counter()
    clocks=counts=None
    for line in path.read_text().splitlines():
        tag,*words=line.split()
        if tag=="T":
            require(clocks is None,"repeat clock")
            clocks=dict(zip(MEASURES,map(int,words),strict=True))
        elif tag=="C":
            require(counts is None,"repeat census")
            counts=dict(zip(KEYS,map(int,words),strict=True))
        else:
            r=dict(zip(FIELDS,map(int,words),strict=True))
            require(tag=="F" and r["tick"]==sums["ticks"]+1 and min(r.values())>=0,"invalid frame")
            require(all(reference[sums["ticks"]][k]==r[k] for k in FIELDS
                        if k not in ("sdf_ns","plane_ns")),"per-frame counters differ")
            sums["ticks"]+=1
            sums["sdf_ns"]+=r["sdf_ns"]
            sums["plane_ns"]+=r["plane_ns"]
    require(sums.pop("ticks")==360,"missing tail")
    if clocks:
        sums.update(clocks)
    return sums,counts

def summary(root,tape,baseline):
    require(all(sha(tape/(k+".bin"))==v for k,v in PINS.items()),"input tapes")
    reference=parse(baseline/"raw.out")
    facts={}
    _,counts=read(root/"census/raw.out",reference)
    require(counts and counts["projected"]==counts["verified"]>0,"incomplete projections")
    for mode in MODES:
        side=root/mode
        read(side/"raw.out",reference)
        values=[]
        for i in (1,2):
            s,_=read(side/("measure%d.out"%i),reference)
            if mode!="all":
                require(0<s["sample_ns"]+s["patch_ns"]+s["reduce_ns"]<=s["sdf_ns"],"timer overlap")
            if mode=="inside":
                require(s["inside_calls"]==counts["projected"],"negative count")
            values.append(dict(s))
        facts[mode]=dict(sha256=sha(side/"run"),samples=values)
    print(json.dumps(dict(scope="Fixed work on R5C generic combined, 1 worker, nested projection clock",
                          census=counts,phases=facts,source_sha256=sha(baseline/"raw.out")),
                     sort_keys=True,indent=2))

if __name__=="__main__":
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument("action",choices=["build","measure","summary"])
    p.add_argument("d",type=Path)
    p.add_argument("--tape",type=Path,default=Path("build/r5/export"))
    p.add_argument("--baseline",type=Path,default=Path("build/r5c/all"))
    a=p.parse_args()
    if a.action=="build":
        build(a.d.resolve())
    elif a.action=="measure":
        matrix(a.d,a.tape,MODES,2)
    else:
        summary(a.d,a.tape,a.baseline)
