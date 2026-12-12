#!/usr/bin/env python3
"""Recover actual patch iteration counts and packing exposure; no vector arithmetic or World feedback."""
import argparse
import json
from pathlib import Path
import shutil
import subprocess

from pair_capture import ROOT, FLAGS, HERE, require, replace
from pair_matrix import parse, matrix
from pair_probe import timed
from pair_residual import MEASURES, read
from pair_report import sha, PINS, FIELDS

MODES=["all","sections","inside"]
PACKING="sample seeds trials slopes final".split()
PROBES="queries negative positive_too_far scalar_above_margin unsafe_scalar_rejection nonvalid".split()
CELLS="queries fast_address zero_nodes at_least_four_zeros affine axial negative".split()


def census(code):
    anchor="        const auto& samples=source.shape->surfaceSamples();"
    code=replace(code,anchor,anchor+"""
        wave_census::Direction lane;
        auto& tally=wave_census::total;""")
    code=replace(code,"            emit(sample,target_point,query(target_point));","""            const auto measured=query(target_point);
                ++lane.samples;tally.sample.record(measured,margin);
                emit(sample,target_point,measured);""")
    code=replace(code,"            auto seed=field.scalar(best_point,stats,scalar_query);","""            auto& stats_wave=lane.patches.emplace_back();
            auto seed=field.scalar(best_point,stats,scalar_query);
            tally.initial.record(seed);""")
    mark="const auto q=field.scalar(point,stats,scalar_query);"
    i=code.index(mark)
    j=code.index(mark,i+1)
    code=code[:i]+mark+"\n                tally.initial.record(q);"+code[i+len(mark):j]+mark+"""
                    ++stats_wave.trials.at(iteration);
                    tally.trial.record(q);"""+code[j+len(mark):]
    mark="best=field.slope(point,q,stats,query);best_u=u;best_v=v;accepted=true;break;"
    code=replace(code,mark,"stats_wave.accept.at(iteration)=1;"+mark)
    code=code.replace("++stats.patch_search_limit_hits;","++tally.limits;++stats.patch_search_limit_hits;")
    code=replace(code,"if(!terminated) ++tally.limits;++stats.patch_search_limit_hits;",
                 "if(!terminated) {++tally.limits;++stats.patch_search_limit_hits;}")
    code=replace(code,"            emit({position,id,mask},target_point,query(target_point));","""            const auto last=query(target_point);
            ++lane.final;tally.final.record(last,margin);
            emit({position,id,mask},target_point,last);""")
    end="    };\n    directional(a,b,false);"
    return replace(code,end,"        tally.record(lane);\n"+end)


def build(root,base):
    require(sha(base/"collision.cpp")=="5e16f62a02196b2b5a11a2e89a59a7cc1b5317140cf2ec07d7a834e5ed5f8f27",
            "not R5L lookup")
    require(sha(base/"manifold.cpp")=="1a5ac1e6799faa1a1f1dd842fc5881017a9e369de321bc1717b01117542f237f",
            "not R5I reducer")
    (root/"all").mkdir(parents=True)
    for name in ("run","raw.out"):
        shutil.copy2(base/name,root/"all"/name)
    text=(base/"collision.cpp").read_text()
    replay=(HERE/"pair_replay.cpp").read_text()
    anchor="    run(batch,raw);"
    clocks="""    std::cout<<"T "<<pair_profile::sample_ns<<' '<<pair_profile::patch_ns<<' '
        <<pair_profile::reduce_ns<<' '<<pair_profile::exit_ns<<' '<<pair_profile::exit_calls<<'\\n';"""
    for mode in ["census","sections","inside"]:
        folder=root/mode;folder.mkdir()
        changed=census(text) if mode=="census" else timed(text,mode=="inside")
        final="    wave_census::total.report();" if mode=="census" else clocks
        path=folder/"main.cpp"
        path.write_text('#include "wave_census.hpp"\n'+changed+'\n'+replace(replay,anchor,anchor+"\n"+final))
        others=["build/"+name+".o" for name in ("brickmap","plane","world","narrowphase_executor")]
        subprocess.run([*FLAGS,"-DPRP_ALTERNATIVE_WORK",path,base/"manifold.o",*others,
                        "-o",folder/"run"],cwd=ROOT,check=True)


def covered(data):
    used=data["used"]
    for width in (4,8):
        for name in ("lock","regroup"):
            record=data[name+str(width)]
            require(len(record)==5 and all(x>=n and x%width==0 for n,x in zip(used,record,strict=True)),
                    "unaccounted lanes")
        require(all(a>=b for a,b in zip(data["lock"+str(width)],data["regroup"+str(width)],strict=True)),
                "compaction increased work")


def check(path,ref):
    data={}
    tick=0
    for line in path.read_text().splitlines():
        tag,*words=line.split()
        if tag=="P":
            k=words[0]
            require(k not in data,"repeated total")
            data[k]=list(map(int,words[1:]))
        else:
            row=dict(zip(FIELDS,map(int,words),strict=True))
            require(tag=="F" and all(v==ref[tick][k] for k,v in row.items() if k not in ("sdf_ns","plane_ns")),
                    "census differs from control")
            tick+=1
    require(tick==360,"capture length")
    covered(data)
    good=data["lock4"][2];data["lock4"][2]-=1
    try:
        covered(data)
    except SystemExit as e:
        require("unaccounted lanes" in str(e),"unrelated failure")
    else:
        raise SystemExit("mutation missed")
    data["lock4"][2]=good
    def count(k):return sum(r[k] for r in ref)
    n=count("optimized_patches")
    ordinary,seeds,lines,slopes,last=data["used"]
    require(seeds==6*n and data["seed_cells"][0]==5*n and
            data["trial_cells"][0]==lines and data["sample"][0]==ordinary and data["final"][0]==last and
            data["layout"][-1]==count("patch_search_limit_hits"),"counter mismatch")
    for label,expected,size in (("degrees",slopes,9),("trials",lines,65)):
        a=data[label]
        require(len(a)==size and sum(a)==n and sum(i*x for i,x in enumerate(a))==expected,
                "incorrect histogram")
    require(seeds+lines+slopes+ordinary+last+count("projection_probes")==count("sdf_queries"),
            "probe accounting")
    require(5*n+lines+count("projection_probes")==count("scalar_field_probes"),"scalar accounting")
    ratios={}
    for name in ("lock4","lock8","regroup4","regroup8"):
        values=data[name]
        ratios[name]=dict(zip(PACKING,[round(v/t,6) for v,t in zip(data["used"],values)],strict=True))
        ratios[name]["search"]=round(sum(data["used"][1:4])/sum(values[1:4]),6)
        ratios[name]["descent"]=round(sum(data["used"][2:4])/sum(values[2:4]),6)
    for k in ("used","lock4","lock8","regroup4","regroup8"):
        data[k]=dict(zip(PACKING,data[k],strict=True))
    for k in ("seed_cells","trial_cells"):
        data[k]=dict(zip(CELLS,data[k],strict=True))
    for k in ("sample","final"):
        data[k]=dict(zip(PROBES,data[k],strict=True))
    data["layout"]=dict(zip(["directions","patch_directions","max_patches","max_samples","search_limits"],
                            data["layout"],strict=True))
    return dict(counters=data,utilization=ratios,one_lane_mutation_caught=True)


def summary(d,tape,base):
    require(all(sha(tape/(k+".bin"))==v for k,v in PINS.items()),"input tapes")
    ref=parse(base/"raw.out")
    stats=check(d/"census/raw.out",ref)
    clocks={}
    for mode in MODES:
        folder=d/mode
        read(folder/"raw.out",ref)
        trials=[]
        for k in (1,2):
            rec,_=read(folder/f"measure{k}.out",ref)
            if mode!="all":
                require(0<rec["sample_ns"]+rec["patch_ns"]+rec["reduce_ns"]<=rec["sdf_ns"],"timer overlap")
            if mode=="inside":
                count=sum(stats["counters"][a]["negative"] for a in ("sample","final"))
                require(count==rec["inside_calls"],"negative census mismatch")
            trials.append(dict(rec))
        clocks[mode]=dict(binary_sha256=sha(folder/"run"),samples=trials)
    print(json.dumps(dict(timers=clocks,scope="R5L serial, modelled packet counts only. Nested exit clocks.",
                          **stats),sort_keys=True,indent=2))


if __name__=="__main__":
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument("action",choices=["build","check","measure","summary"])
    p.add_argument("out",type=Path)
    p.add_argument("--tape",type=Path,default=Path("build/r5/export"))
    p.add_argument("--base",type=Path,default=Path("build/r5l2/lookup"))
    a=p.parse_args()
    if a.action=="build":build(a.out.resolve(),a.base.resolve())
    elif a.action=="measure":matrix(a.out,a.tape,MODES,2)
    elif a.action=="check":print(check(a.out/"census/raw.out",parse(a.base/"raw.out")))
    else:summary(a.out,a.tape,a.base)
