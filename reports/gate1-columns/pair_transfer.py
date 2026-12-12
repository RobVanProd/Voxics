#!/usr/bin/env python3
"""Compile held-out detached pairs and reducer ties. Byte-compare fields, outputs and semantic metadata."""
import argparse
from pathlib import Path
import subprocess

from pair_capture import FLAGS, HERE, ROOT, require
from pair_report import sha


def transfer(root,order):
    tester=root/"falsify.o"
    subprocess.run([*FLAGS,"-Wextra","-Wall","-Wpedantic","-c",HERE/"pair_falsify.cpp","-o",tester],
                   check=True,cwd=ROOT)
    base, label=None,None
    for mode in order:
        folder=root/mode
        binary=folder/"falsify"
        path=folder/"challenge.bin"
        subprocess.run([*FLAGS,tester,folder/"collision.o",folder/"manifold.o",
                        "build/brickmap.o","build/narrowphase_executor.o","-o",binary],
                       check=True,cwd=ROOT)
        output=subprocess.check_output([binary,path],text=True)
        if base is None:
            base,label=path,output
        else:
            require(output==label,"mismatched counts")
            subprocess.run(["cmp",base,path],check=True)
        print(mode,sha(path),path.stat().st_size,output.strip(),flush=True)


if __name__=="__main__":
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument("root",type=Path)
    p.add_argument("order",nargs="+")
    args=p.parse_args()
    transfer(args.root.resolve(),args.order)
