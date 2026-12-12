#!/usr/bin/env python3
"""Detached solver comparison: shuffled mixed components, concurrent callers, bad rows."""
import argparse
import json
import os
from pathlib import Path
import subprocess
from pair_capture import FLAGS, ROOT, HERE, require, replace
from row_capture import baseline
from row_fusion import hybrid_source
from pair_report import sha

MODES={"release":[],"checked":["-O1","-g1","-fno-omit-frame-pointer","-fsanitize=address,undefined",
                              "-fno-sanitize-recover=all","-no-pie"]}


def build(d):
    d.mkdir(parents=True)
    serial=replace(baseline(),"void baseline(Frame& frame)","void baseline(Plan& frame)")
    hybrid=replace(hybrid_source(),"void fusedSolve(Frame& f","void fusedSolve(Scratch& f")
    (d/"serial.hpp").write_text(serial)
    (d/"fusion.hpp").write_text(hybrid)
    for label,flags in MODES.items():
        exe=d/label
        subprocess.run([*FLAGS,*flags,"-I"+str(d),HERE/"ownership.cpp",ROOT/"src/narrowphase_executor.cpp",
                        ROOT/"src/brickmap.cpp","-Wall","-Wextra","-Wpedantic","-o",exe],check=True,cwd=ROOT)
        out=subprocess.check_output([exe],text=True)
        print(label,out.strip(),flush=True)
        (d/(label+".out")).write_text(out)


def threads(d):
    flags=["-O1","-g1","-fno-omit-frame-pointer","-fsanitize=thread","-fno-sanitize-recover=all","-no-pie"]
    subprocess.run([*FLAGS,*flags,"-I"+str(d),HERE/"ownership.cpp",ROOT/"src/narrowphase_executor.cpp",
                    ROOT/"src/brickmap.cpp","-o",d/"threads"],check=True,cwd=ROOT)
    out=subprocess.check_output([d/"threads"],text=True,env=dict(os.environ,TSAN_OPTIONS="halt_on_error=1"))
    (d/"tsan.out").write_text(out)


def report(d):
    a=(d/"release.out").read_text()
    b=(d/"checked.out").read_text()
    require(a==b==(d/"tsan.out").read_text(),"changed sanitizer coverage")
    words=a.strip().split()
    counts={k:int(v) for k,v in zip(words[::2],words[1::2],strict=True)}
    require(counts["plans"]==512 and counts["mixed"]==256 and counts["corruptions"]==2048 and
            counts["guard_probes"]==16 and min(counts.values())>0,"incomplete ownership checks")
    print(json.dumps(dict(scope="Detached proposal and velocity only. No World step.",inputs=counts,
        workers=[1,2,4,8],repetitions=2,sources={k:sha(d/k) for k in ("serial.hpp","fusion.hpp",*MODES,"threads")})))


if __name__=="__main__":
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument("action",choices=["build","threads","report"])
    p.add_argument("root",type=Path)
    a=p.parse_args()
    globals()[a.action](a.root.resolve())
