#!/usr/bin/env python3
"""Substitute only the fixed-input velocity invocation, never a method in World."""
import argparse
from pathlib import Path
import subprocess
from row_capture import FLAGS, ROOT, HERE, baseline, replace


def generate(out,mode):
    out.mkdir(parents=True)
    code=baseline()
    launcher=(HERE/"row_replay.cpp").read_text()
    if mode!="reference":
        reuse=str(mode in ("cached","both")).lower()
        parallel=str(mode in ("groups","both")).lower()
        code=replace(code,"void baseline(Frame& frame) {","void baseline(Frame& frame,DeterministicPairExecutor* executor) {")
        code=replace(code,"        solveVelocities(constraints,[&](BodyId id) {",
                 "        fixed_sweeps::run<UnionFind,"+reuse+","+parallel+">(constraints,bodies_,[&](BodyId id) {")
        code=replace(code,"return inverse_inertia[id];});",
                    "return inverse_inertia[id];},tangents,h,config_,executor,solveVelocities);")
        launcher=replace(launcher,"    baseline(f);","    baseline(f,executor);")
    (out/"baseline.hpp").write_text(code)
    (out/"main.cpp").write_text('#include "velocity_work.hpp"\n'+launcher)
    subprocess.run([*FLAGS,"-Wall","-Wextra","-Wpedantic",out/"main.cpp",
                    "build/brickmap.o","build/narrowphase_executor.o","-o",out/"run"],cwd=ROOT,check=True)


if __name__=="__main__":
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument("mode",choices=["reference","cached","groups","both"])
    p.add_argument("out",type=Path)
    args=p.parse_args()
    generate(args.out.resolve(),args.mode)
