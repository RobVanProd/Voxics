#!/usr/bin/env python3
"""Run the native collision TUs against the exact isolated R4B call tape; never World::step."""
import argparse
from hashlib import sha256
import json
from pathlib import Path
import subprocess as sp

from public_query import FLAGS, ROOT, HERE, TESTS, PINS, PUBLIC, CHECKS, TAPE, compile_run, emit, components
from pair_capture import require, replace
from pair_matrix import parse
from pair_report import sha

SOURCES=["include/voxics/collision.hpp","src/collision.cpp","src/manifold.cpp",
    *["src/research/fixed/"+f+".hpp" for f in ("selection","exit_cell","patch_field","sample_alias")]]
MODES=("original","fixed")


def prepare(stage,root,mode):
    d=root/mode
    d.mkdir(parents=True)
    flags=FLAGS[:1]+["-I"+str(stage/"include"),"-I"+str(stage/"src")]+FLAGS[1:]
    if mode=="fixed":flags.append("-DVOXICS_PRP02_FIXED_WORK=1")
    objects=[]
    for k in ("collision","manifold","plane","brickmap","narrowphase_executor","world"):
        src=stage/"src"/(k+".cpp")
        if not src.is_file():src=ROOT/"src"/(k+".cpp")
        objects.append(d/(k+".o"))
        compile_run([*flags,"-c",src,"-o",objects[-1]])
    emit(d,flags,objects)
    components(d,flags,objects)
    src=HERE/"pair_falsify.cpp"
    text=replace(src.read_text(),".05*h,&w,hints);",".05*h,nullptr,hints);")
    text=replace(text,"                if(!reverse)hist.previous=m;",
        '                demand(w.empty(),"no raw output");\n                if(!reverse)hist.previous=m;')
    (d/"no_raw.cpp").write_text(text)
    for name,path in zip(CHECKS,(src,d/"no_raw.cpp"),strict=True):
        out=compile_run([*flags,path,*objects,"-o",d/name],[d/name,d/(name+".bin")])
        (d/(name+".out")).write_text(out)
    replay_flags=flags+(["-DPRP_ALTERNATIVE_WORK"] if mode=="fixed" else [])
    compile_run([*replay_flags,HERE/"pair_replay.cpp",*objects,"-o",d/"replay"])
    with (d/"raw.out").open("x") as stream:
        sp.run([d/"replay",TAPE,"raw"],check=True,cwd=ROOT,stdout=stream)


def work(path):
    records=parse(path)
    require(sum(a["raw_sdf"] for a in records)==6157251 and
            sum(a["sdf_queries"] for a in records)>0,"wrong witness count")
    values=[{k:v for k,v in record.items() if k not in ("sdf_ns","plane_ns")} for record in records]
    return dict(sha=sha256(json.dumps(values,sort_keys=True).encode()).hexdigest(),
                queries=sum(a["sdf_queries"] for a in records))


def report(root,original,lookup):
    target=json.loads((ROOT/"reports/prp02/r7c-address.json").read_text())["checks"]
    modes={}
    for mode in MODES:
        d=root/mode
        require(sha(d/"public.bin")==PUBLIC,"changed public image")
        require((d/"public.out").read_text().strip()=="queries 393216 negative 127624 invalid 288","image counts")
        for name in TESTS:require("PASS "+name in (d/(name+".out")).read_text(),"component "+name)
        for name,key in zip(CHECKS,("contacts","suppressed"),strict=True):
            require(sha(d/(name+".bin"))==target[key],"changed sparse case: "+name)
        current=work(d/"raw.out")
        require(current==work(original if mode=="original" else lookup),"wrong workload "+mode)
        modes[mode]=dict(work=current,public_image=PUBLIC,challenge=target["contacts"],
                          no_raw=target["suppressed"],binaries={k:sha(d/k) for k in ("image","challenge","no_raw","replay")})
    require(modes["original"]["work"]!=modes["fixed"]["work"],"unchanged query work")
    print(json.dumps(dict(scope="C++ isolated preflight, no World integration.",public=393216,raw_sdf=6157251,
                          tests=TESTS,tapes=PINS,modes=modes),indent=2))


if __name__=="__main__":
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument("action",choices=[*MODES,"report"])
    p.add_argument("root",type=Path)
    p.add_argument("--stage",type=Path,default=ROOT)
    p.add_argument("--original",type=Path,default=Path("build/r5/raw.out"))
    p.add_argument("--lookup",type=Path,default=Path("build/r5l2/lookup/raw.out"))
    a=p.parse_args()
    if a.action=="report":report(a.root,a.original,a.lookup)
    else:
        require(all(sha(TAPE/(k+".bin"))==v for k,v in PINS.items()),"changed tape")
        require(all((a.stage/k).is_file() for k in SOURCES),"missing preflight sources")
        prepare(a.stage.resolve(),a.root.resolve(),a.action)
