#!/usr/bin/env python3
"""Layout-matched holdout and fallback performance for the R6C direct stencil."""
import argparse
from datetime import datetime,timezone
import json
from pathlib import Path
import statistics as st
import subprocess
from pair_capture import ROOT,HERE,FLAGS,replace,require
from pair_report import sha
from pair_matrix import parse
from join_front import PIN
from tile_variants import header,cache,patch,witness,ORIGINAL

MODES=("original","shadow","both","dual")
CASES=("eligible","mixed","outside")
REPEAT=6

def dual(c):
    # Specialize once per target. Tile-ineligible shapes retain
    # the previously tested generic patch path, not full fallback.
    old=witness(cache(c))
    dense=patch(old)
    first="template<class Bricks>\nstruct PatchField"
    end="\n} // namespace voxics::fixed_work"
    begin="        const fixed_work::PatchField field{"
    at="        for(const SurfacePatch& patch:source.shape->surfacePatches())"
    last="\n    };\n    directional(a,b,false);"
    cls=dense[dense.index(first):dense.index(end)].replace("struct PatchField","struct DirectField")
    hot=dense[dense.index(begin):dense.index(at)].replace("::PatchField","::DirectField")
    cold=old[old.index(begin):old.index(at)]
    old=replace(old,end,"\n"+cls+end)
    start=old.index(begin)
    return old[:start]+"""        const auto search=[&](const auto& field) {
"""+old[old.index(at):old.index(last)]+"""
        };
        if(grid.direct_.nodes.empty()) {
"""+cold+"""            search(field);
        } else {
"""+hot+"""            search(field);
        }"""+old[old.index(last):]

def build(d,r6c,base):
    d.mkdir(parents=True)
    require((r6c/"voxics/collision.hpp").read_text()==header(),"layout")
    require(all(sha(base/k)==v for k,v in PIN.items()),"R5L kernel")
    c=(base/"collision.cpp").read_text()
    require((r6c/"both/collision.cpp").read_text()==witness(patch(cache(c))),"R6C kernel")
    def flags(shadow):
        return [FLAGS[0],*(["-I"+str(r6c)] if shadow else []),*FLAGS[1:]]
    def compile_t(shadow,src,out):
        subprocess.run([*flags(shadow),"-c",src,"-o",out],cwd=ROOT,check=True)
    def link(out,*obj):
        subprocess.run(["c++","-pthread","-Wl,--gc-sections",*obj,"build/brickmap.o",
                        "build/narrowphase_executor.o","-o",out],cwd=ROOT,check=True)
    compile_t(False,HERE/"tile_transfer.cpp",d/"normal.o")
    compile_t(True,HERE/"tile_transfer.cpp",d/"shadow.o")
    for mode in MODES:
        dest=d/mode
        dest.mkdir()
        if mode=="original":
            link(dest/"test",d/"normal.o",base/"collision.o",base/"manifold.o")
            continue
        src=dict(shadow=cache(c),dual=dual(c),both=witness(patch(cache(c))))[mode]
        (dest/"collision.cpp").write_text(src)
        compile_t(True,dest/"collision.cpp",dest/"collision.o")
        objs=(dest/"collision.o",r6c/"manifold.o")
        link(dest/"test",d/"shadow.o",*objs)
        link(dest/"run",r6c/"replay.o",r6c/"plane.o",*objs)
        link(dest/"held",r6c/"falsify.o",*objs)

def check(d):
    base=d/"original/raw.bin"
    for mode in MODES:
        dest=d/mode
        with (dest/"raw.out").open("x") as f:
            subprocess.run([dest/"test","raw",dest/"raw.bin"],check=True,stdout=f)
        subprocess.run(["cmp",base,dest/"raw.bin"],check=True)
        if mode!="original":
            with (dest/"held.out").open("x") as f:
                subprocess.run([dest/"held",dest/"challenge.bin"],check=True,stdout=f)
            require(sha(dest/"challenge.bin")==ORIGINAL,"legacy transfer mismatch")
        print(mode,sha(dest/"raw.bin"),flush=True)

def measure(d):
    original=d/"original/time0.bin"
    with (d/"order.log").open("x") as log:
        for r in range(REPEAT):
            for mode in (MODES if r%2==0 else reversed(MODES)):
                dest=d/mode
                b=dest/f"time{r}.bin"
                require((dest/"raw.out").is_file(),"check first")
                start=datetime.now(timezone.utc).isoformat()
                with (dest/f"time{r}.out").open("x") as f:
                    subprocess.run([dest/"test","time",b],check=True,stdout=f)
                subprocess.run(["cmp",original,b],check=True)
                print(start,mode,r,flush=True,file=log)

def report(d):
    def read(path):
        out=[tuple(map(int,line.split())) for line in path.read_text().splitlines()]
        require(len(out)==3 and all(len(x)==6 and x[0]==384 and x[1] and x[3] and x[4] and x[5]>0
                                    for x in out),"uniform challenge")
        return out
    ref=read(d/"original/raw.out")
    raw=sha(d/"original/raw.bin")
    tim=sha(d/"original/time0.bin")
    records={}
    for mode in MODES:
        dest=d/mode
        if mode!="original":require(sha(dest/"challenge.bin")==ORIGINAL,"legacy challenge")
        require(sha(dest/"raw.bin")==raw,"raw stream")
        samples=[read(dest/f"time{r}.out") for r in range(REPEAT)]
        require(all(sha(dest/f"time{r}.bin")==tim for r in range(REPEAT)),"timed stream")
        for test in [read(dest/"raw.out"),*samples]:
            require(all(a[:-1]==b[:-1] for a,b in zip(ref,test,strict=True)),"different calls")
        records[mode]={"binary":sha(dest/"test")}
        for i,key in enumerate(CASES):
            vals=[v[i][-1]/1e6 for v in samples]
            rec=records[mode][key]=dict(total_ms=vals,mean_ms=round(st.mean(vals),6),
                                       median_ms=round(st.median(vals),6),worst_ms=max(vals))
    for mode in ("shadow","both","dual"):
        for key in CASES:
            rec=records[mode][key]
            for control in MODES[:MODES.index(mode)]:
                ratios=[x/y for x,y in zip(rec["total_ms"],records[control][key]["total_ms"],strict=True)]
                rec["vs_"+control]=dict(ratio=round(st.median(ratios),6),wins=sum(v<1 for v in ratios))
    print(json.dumps(dict(scope="New detached corpus, elapsed ms per 384 calls. Setup and output checks excluded.",
        raw_sha256=raw,timed_sha256=tim,old_holdout_sha256=ORIGINAL,
        controls={k:dict(zip(("calls","with_history","exception","candidates","retained"),row[:-1],strict=True))
                  for k,row in zip(CASES,ref,strict=True)},observations=records),indent=2,allow_nan=False))

def dispatch(d,r6c,base,tape,mode):
    require(mode in ("both","dual"),"choose eligible finalist")
    dest=d/"dispatch"
    dest.mkdir()
    flag=[FLAGS[0],"-I"+str(r6c),"-I"+str(r6c/"dispatch"),"-ffunction-sections","-fdata-sections",*FLAGS[1:]]
    subprocess.run([*flag,"-c",HERE/"dispatch_replay.cpp","-o",dest/"dispatch.o"],cwd=ROOT,check=True)
    # Rebuild a matching stock driver with no shadow declaration.
    native=dest/"original";native.mkdir()
    objs=[base/"collision.o",base/"manifold.o",ROOT/"build/plane.o"]
    subprocess.run([*FLAGS,"-I"+str(r6c/"dispatch"),"-ffunction-sections","-fdata-sections",
            "-Wl,--gc-sections",HERE/"dispatch_replay.cpp",*objs,"build/brickmap.o",
            "build/narrowphase_executor.o","-o",native/"run"],check=True,cwd=ROOT)
    (native/"objects.json").write_text(json.dumps({o.name:sha(o) for o in objs},indent=2)+"\n")
    ref=parse(base/"raw.out")
    for name in ("shadow",mode):
        work=d/name
        with (work/"tape.out").open("x") as out:
            subprocess.run([work/"run",tape,"raw"],stdout=out,check=True)
        for r,v in zip(ref,parse(work/"tape.out"),strict=True):
            require(all(r[k]==v[k] for k in r if k not in ("sdf_ns","plane_ns")),"changed work")
        path=dest/name
        path.mkdir()
        objs=[work/"collision.o",r6c/"manifold.o",r6c/"plane.o"]
        subprocess.run(["c++","-pthread","-Wl,--gc-sections",dest/"dispatch.o",*objs,
            "build/brickmap.o","build/narrowphase_executor.o","-o",path/"run"],check=True,cwd=ROOT)
        (path/"objects.json").write_text(json.dumps({o.name:sha(o) for o in objs},indent=2)+"\n")

if __name__=="__main__":
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument("action",choices=("build","check","measure","report","dispatch"))
    p.add_argument("d",type=Path)
    p.add_argument("--r6c",type=Path,default=Path("build/r6c"))
    p.add_argument("--base",type=Path,default=Path("build/r5l2/lookup"))
    p.add_argument("--tape",type=Path,default=Path("build/r5/export"))
    p.add_argument("--mode",choices=("both","dual"))
    a=p.parse_args()
    d=a.d.resolve()
    if a.action=="build":build(d,a.r6c.resolve(),a.base.resolve())
    elif a.action=="dispatch":dispatch(d,a.r6c.resolve(),a.base.resolve(),a.tape.resolve(),a.mode)
    else:dict(check=check,measure=measure,report=report)[a.action](d)
