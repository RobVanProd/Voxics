#!/usr/bin/env python3
"""Passive R4B row export, or detached replay generated from its exact velocity loop."""
import argparse
from hashlib import sha256
import os
from pathlib import Path
import subprocess

from pair_capture import FLAGS, HERE, HORIZON_PIN, ROOT, OBJECTS, replace, require


def stock():
    path=ROOT/"src/world.cpp"
    require(sha256(path.read_bytes()).hexdigest()==HORIZON_PIN,"unreviewed World")
    return path.read_text()


def capture(out):
    source=stock()
    anchor="        if(config_.research_contact_blocks)\n            contact_dispatch::initialize"
    source=replace(source,anchor,"""        static prp_rows::Tape tape(std::getenv("VPRP_ROW_EXPORT"));
        tape.start(tick_+1,substep,config_,h,constraints,bodies_,inverse_inertia,solved_impulses);
"""+anchor)
    anchor="        solveVelocities(constraints,[&](BodyId id) {"
    source=replace(source,anchor,"        tape.afterSeed(constraints,metrics.blocks);\n"+anchor)
    anchor="        std::map<ContactKey,CachedImpulse> next_impulses;"
    source=replace(source,anchor,"        tape.finish(constraints,bodies_);\n"+anchor)
    out.mkdir(parents=True)
    (out/"world.cpp").write_text('#include "row_tape.hpp"\n'+source)
    subprocess.run([*FLAGS,HERE/"observe.cpp",out/"world.cpp",*OBJECTS,"-o",out/"observe"],cwd=ROOT,check=True)
    with (out/"1.trace").open("x") as trace:
        subprocess.run([out/"observe","full","1","--research-load-horizon"],cwd=ROOT,check=True,stdout=trace,
                       env=dict(os.environ,VPRP_ROW_EXPORT=str(out/"velocity.bin")))


def part(src,first,last):
    require(src.count(first)==1,"opening anchor "+first)
    i=src.index(first)
    return src[i:src.index(last,i)]


def baseline():
    src=stock()
    return (part(src,"struct UnionFind {","void hashWord(")
           +part(src,"struct VelocityEndpoint {","} // namespace")
           +"""void baseline(Frame& frame) {
    auto& bodies_=frame.bodies;
    auto& constraints=frame.rows;
    const auto& inverse_inertia=frame.inertia;
    const auto& config_=frame.cfg;
    const auto h=frame.h;
"""
           +part(src,"    const auto solveVelocities=[&]","    const auto hydrate=[&]")
           +part(src,"        solveVelocities(constraints,[&](BodyId id)", "        std::map<ContactKey,CachedImpulse> next_impulses;")
           +"}\n")


def replay(out):
    out.mkdir(parents=True)
    (out/"baseline.hpp").write_text(baseline())
    subprocess.run([*FLAGS,"-Wall","-Wextra","-Wpedantic","-I"+str(out),HERE/"row_replay.cpp",
                    "build/brickmap.o","build/narrowphase_executor.o","-o",out/"run"],cwd=ROOT,check=True)


if __name__=="__main__":
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument("mode",choices=["capture","replay"])
    p.add_argument("directory",type=Path)
    args=p.parse_args()
    (capture if args.mode=="capture" else replay)(args.directory.resolve())
