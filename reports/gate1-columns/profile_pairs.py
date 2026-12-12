#!/usr/bin/env python3
"""Flag/profile controls on unchanged, fully detached R5L discovery."""
import argparse
from datetime import datetime,timezone
import json
from pathlib import Path
import subprocess
import time
from pair_capture import ROOT,HERE,FLAGS,require
from pair_matrix import parse,matrix
from pair_transfer import transfer
from alias_variants import test
from pair_report import sha,PINS
from spatial_census import BASE,TAPE

ORDER=("base","profile","zen","zenprofile")
OTHERS=["build/"+k+".o"for k in ("brickmap","world","plane","narrowphase_executor")]


def call(args):
    subprocess.run(args,cwd=ROOT,check=True)


def train(folder,profile):
    binary=folder/"train"
    objects=[folder/"collision.o",folder/"manifold.o"]
    call([*FLAGS,*profile,folder.parent/"input.o",*objects,*OTHERS,"-o",binary])
    return subprocess.check_output([binary],text=True).strip()


def build(d):
    require(sha(BASE/"collision.cpp")=="5e16f62a02196b2b5a11a2e89a59a7cc1b5317140cf2ec07d7a834e5ed5f8f27"and
            sha(BASE/"manifold.cpp")=="1a5ac1e6799faa1a1f1dd842fc5881017a9e369de321bc1717b01117542f237f","source")
    d.mkdir(parents=True)
    call([*FLAGS,"-c",HERE/"profile_pairs.cpp","-o",d/"input.o"])
    call([*FLAGS,"-DPRP_ALTERNATIVE_WORK","-c",HERE/"pair_replay.cpp","-o",d/"test.o"])
    build_info={}
    for mode in ORDER:
        path=d/mode
        path.mkdir()
        flags=["-march=znver4"] if "zen" in mode else []
        objects=[path/"collision.o",path/"manifold.o"]

        def cc(profile):
            for obj in objects:
                call([*FLAGS,*flags,*profile,"-fno-fast-math","-ffp-contract=off",
                      "-c",BASE/(obj.stem+".cpp"),"-o",obj])

        timestamp=datetime.now(timezone.utc).isoformat()
        start=time.monotonic()
        apply=[]
        if "profile" in mode:
            path_profile=path/"learn"
            path_profile.mkdir()
            generate=["-fprofile-generate="+str(path_profile),"-fprofile-update=single"]
            cc(generate)
            training=train(path,generate)
            require(training==ref,"generation digest")
            require(len(list(path_profile.rglob("*.gcda")))==2,"training data")
            apply=["-fprofile-use="+str(path_profile),"-Werror=missing-profile","-Werror=coverage-mismatch"]
        switch=time.monotonic()
        cc(apply)
        call([*FLAGS,d/"test.o",*objects,*OTHERS,"-o",path/"run"])
        done=time.monotonic()
        held=train(path,[])
        if mode=="base":ref=held
        require(held==ref,"digest")
        item=dict(start=timestamp,compiler_flags=flags,training_s=round(switch-start,3),build_s=round(done-switch,3),
                  train_digest=held,bytes={o.stem:o.stat().st_size for o in objects},
                  objects={o.stem:sha(o)for o in objects})
        print(mode,item,flush=True)
        build_info[mode]=item
    (d/"build.json").write_text(json.dumps(build_info)+"\n")


def check(d):
    require(all(sha(TAPE/(k+".bin"))==v for k,v in PINS.items()),"tape")
    ref=parse(BASE/"raw.out")
    for mode in ORDER:
        path=d/mode
        with (path/"raw.out").open("x") as out:
            subprocess.run([path/"run",TAPE,"raw"],check=True,stdout=out)
        for a,b in zip(ref,parse(path/"raw.out"),strict=True):
            require(all(x==b[k]for k,x in a.items()if k not in ("sdf_ns","plane_ns")),"reference work")
        print("raw",mode,flush=True)
    transfer(d,ORDER)
    test(d,ORDER)


def measure(d):
    matrix(d,TAPE,ORDER,2)


def report(d):
    build=json.loads((d/"build.json").read_text())
    ref=parse(BASE/"raw.out")
    result={}
    for mode in ORDER:
        path=d/mode
        m=build[mode]
        require(all(sha(path/(k+".o"))==v for k,v in m["objects"].items()),"changed build")
        m["challenges"]={label:sha(path/(label+".bin"))for label in ("challenge","no_raw")}
        require(m["challenges"]==build["base"]["challenges"],"challenges")
        work=[]
        for n in range(1,3):
            sample=parse(path/f"measure{n}.out")
            for a,b in zip(ref,sample,strict=True):
                require(all(x==b[k]for k,x in a.items()if k not in ("sdf_ns","plane_ns")),"work")
            work.append(dict(all=sum(row["sdf_ns"]for row in sample),
                             crowded=sum(row["sdf_ns"]for row in sample[35:65])))
        result[mode]=work
        m["ns"]=work
        m["ratio"]={label:[round(a[label]/b[label],6)for a,b in zip(work,result["base"],strict=True)]
                    for label in ("all","crowded")}
        m["screened"]=max(m["ratio"]["all"])<=.95 and max(m["ratio"]["crowded"])<=1
    print(json.dumps(dict(scope="Detached serial SDF only, no live settings.",order=ORDER,
                          training_sha256=sha(HERE/"profile_pairs.cpp"),data=build),allow_nan=False))


if __name__=="__main__":
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument("action",choices=["build","check","measure","report"])
    p.add_argument("folder",type=Path)
    args=p.parse_args()
    globals()[args.action](args.folder.resolve())
