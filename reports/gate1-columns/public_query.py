#!/usr/bin/env python3
"""Keep pair acceleration private. No World steps, only component checks."""
import argparse
from pathlib import Path
import json
import subprocess as sp
import numpy as np

from pair_capture import FLAGS,ROOT,HERE,replace,require
from pair_matrix import parse
from pair_report import sha,PINS
from join_front import PIN
from spatial_census import BASE,TAPE

MODES=("original","lookup","guard")
TESTS=("collision","sdf_boundary","cycle6_queries")
CHECKS=("challenge","no_raw")
PROBES=("field","projection","faces","scalar","full","planes","rows")
PUBLIC="2e72bdc547ab545828bf861e48db132860f10f51c149fb2697356b236081f42d"


def pair_only(header,text):
    anchor="    SdfQuery projectInside(Vec3 grid_local,const SdfQuery& raw) const;"
    header=replace(header,anchor,anchor+"""
    // Internal calls may use projection shortcuts and report different
    // work. Standalone public query accounting keeps its original contract.
    template<bool pair_work>
    SdfQuery projectFor(Vec3 grid_local,const SdfQuery& raw) const;""")
    anchor="SdfQuery CollisionShape::projectInside(Vec3 p,const SdfQuery& raw) const {"
    text=replace(text,anchor,anchor+"""
    return projectFor<false>(p,raw);
}

template<bool pair_work>
SdfQuery CollisionShape::projectFor(Vec3 p,const SdfQuery& raw) const {""")
    text=replace(text,"    if(nearest_binary64_field_ && boundedFieldArithmetic() &&\n       fixed_work::exitCell",
                      "    if(pair_work && nearest_binary64_field_ && boundedFieldArithmetic() &&\n       fixed_work::exitCell")
    text=replace(text,"    if(!isolated())","    if(!pair_work || !isolated())")
    text=replace(text,"    if(!axial())","    if(!pair_work || !axial())")
    text=replace(text,"target.shape->projectInside(target_point,raw)",
                      "target.shape->projectFor<true>(target_point,raw)")
    return header,text


def compile_run(args,cmd=None):
    sp.run(args,check=True,cwd=ROOT)
    if cmd:return sp.check_output(cmd,text=True,cwd=ROOT)


def components(d,flags,objects):
    for test in TESTS:
        src=ROOT/"tests"/("test_"+test+".cpp")
        text=src.read_text()
        require(".step(" not in text and "->step(" not in text,"no World execution")
        binary=d/("test_"+test)
        out=compile_run([*flags,src,*objects,"-o",binary],[binary])
        require("PASS "+test in out,"component "+test)
        (d/(test+".out")).write_text(out)


def emit(d,flags,objects):
    exe=d/"image"
    result=compile_run([*flags,HERE/"query_image.cpp",*objects,"-o",exe],[exe,d/"public.bin"])
    (d/"public.out").write_text(result)
    print(d.name,result.strip(),sha(d/"public.bin"),flush=True)


def transfer(d,flags,objects):
    src=HERE/"pair_falsify.cpp"
    text=replace(src.read_text(),".05*h,&w,hints);",".05*h,nullptr,hints);")
    text=replace(text,"                if(!reverse)hist.previous=m;",
                      '                demand(w.empty(),"no raw output");\n                if(!reverse)hist.previous=m;')
    (d/"no_raw.cpp").write_text(text)
    for name,path in zip(CHECKS,(src,d/"no_raw.cpp"),strict=True):
        out=compile_run([*flags,path,*objects,"-o",d/name],[d/name,d/(name+".bin")])
        (d/(name+".out")).write_text(out)
    with (d/"raw.out").open("x") as stream:
        exe=d/"replay"
        compile_run([*flags,"-DPRP_ALTERNATIVE_WORK",HERE/"pair_replay.cpp",*objects,"-o",exe])
        sp.run([exe,TAPE,"raw"],check=True,cwd=ROOT,stdout=stream)


def build(root):
    require(all(sha(BASE/name)==digest for name,digest in PIN.items()),"changed lookup")
    require(all(sha(TAPE/(k+".bin"))==v for k,v in PINS.items()),"changed tape")
    for mode in MODES:
        d=root/mode
        d.mkdir(parents=True)
        flags=list(FLAGS)
        obj=[ROOT/"build/brickmap.o",ROOT/"build/narrowphase_executor.o"]
        if mode=="guard":
            flags.insert(1,"-I"+str(d))
            header,program=pair_only((ROOT/"include/voxics/collision.hpp").read_text(),(BASE/"collision.cpp").read_text())
            (d/"voxics").mkdir()
            (d/"voxics/collision.hpp").write_text(header)
            (d/"collision.cpp").write_text(program)
            for name,source in (("collision",d),("manifold",BASE),("plane",ROOT/"src"),("world",ROOT/"src")):
                target=d/(name+".o")
                compile_run([*flags,"-c",source/(name+".cpp"),"-o",target])
                obj.append(target)
        else:
            src=ROOT/"build" if mode=="original" else BASE
            obj.extend([src/"collision.o",src/"manifold.o",ROOT/"build/plane.o",ROOT/"build/world.o"])
        emit(d,flags,obj)
        components(d,flags,obj)
        if mode=="guard":transfer(d,flags,obj)


def load(d):
    require((d/"public.out").read_text().strip()=="queries 393216 negative 127624 invalid 288","query counts")
    require((d/"public.bin").stat().st_size==393216*17*8,"public record length")
    return np.memmap(d/"public.bin",mode="r",dtype="<u8").reshape(8,3,4,4096,17)


def report(root):
    require(sha(root/"original/public.bin")==PUBLIC,"changed original")
    ref=load(root/"original")
    modes={}
    for mode in MODES:
        d=root/mode
        work=load(d)
        diff=work!=ref
        changes=np.any(diff,axis=-1)
        require(not np.any(diff[...,:10]),"changed public physics")
        require(np.any(changes)==(mode=="lookup"),"public accounting regression or missing positive control")
        if mode=="guard":
            wrong=work.reshape(-1,17).copy()
            wrong[np.arange(len(wrong)),np.arange(len(wrong))%17]^=np.uint64(1)
            require(np.all(np.count_nonzero(wrong!=ref.reshape(-1,17),axis=-1)==1),"insensitive image")
        for name in TESTS:
            require("PASS "+name in (d/(name+".out")).read_text(),"component "+name)
        counts=np.count_nonzero(diff[...,10:],axis=(0,1,3))
        modes[mode]=dict(image=sha(d/"public.bin"),driver=sha(d/"image"),
            changed=int(np.count_nonzero(changes)),changed_by_mode=np.count_nonzero(changes,axis=(0,1,3)).tolist(),
            counters_by_mode={k:v.tolist() for k,v in zip(PROBES,counts.T,strict=True)},
            projection_to_zero=int(np.count_nonzero((ref[...,11]>0)&(work[...,11]==0))))
    d=root/"guard"
    target=json.loads((ROOT/"reports/prp02/r7c-address.json").read_text())["checks"]
    for name,key in zip(CHECKS,("contacts","suppressed"),strict=True):
        require(sha(d/(name+".bin"))==target[key],"changed sparse case: "+name)
    for a,b in zip(parse(BASE/"raw.out"),parse(d/"raw.out"),strict=True):
        require(all(x==b[k] for k,x in a.items() if k not in ("sdf_ns","plane_ns")),"changed pair work")
    print(json.dumps(dict(scope="Public query and pairs only; no World stepping.",
       queries_per_build=393216,altered_records_rejected=393216,modes=modes,
       query_rounding=["nearest","downward","upward","toward_zero"],tests=TESTS,
       guarded={k:sha(d/k)for k in ("voxics/collision.hpp","collision.cpp","replay","challenge.bin","no_raw.bin")},
       raw=6157251),allow_nan=False))


if __name__=="__main__":
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument("action",choices=["build","report"])
    p.add_argument("root",type=Path)
    a=p.parse_args()
    globals()[a.action](a.root.resolve())
