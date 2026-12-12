#!/usr/bin/env python3
"""Export immutable pre/post response packets and independently pin the seed/solver tape."""
import argparse
import os
from pathlib import Path
import subprocess

from row_capture import FLAGS, HERE, ROOT, OBJECTS, stock, replace
from pair_report import check_trace, sha
from verify import require


def capture(out,matrix):
    source=stock()
    anchor="        const auto velocity_start=Clock::now();"
    record="""        post.record(bodies_,constraints,solved_impulses,dynamic_impulse_pairs,metrics,discovery_travel,
                    position_translation,position_rotation,position_virtual_translation,position_virtual_rotation,
                    envelope_valid_tick,actual_motion,envelope_exceeded_substep);
"""
    source=replace(source,anchor,"""        static prp_post::Tape post(std::getenv("VPRP_POST"));
        post.start(tick_+1,substep,config_,h,shared_half_margin,bodies_,radii,queried_pairs);
"""+record+anchor)
    anchor="        if(substep+1==config_.substeps)final_rows=std::move(constraints);"
    source=replace(source,anchor,record+anchor)
    anchor="        if(config_.research_contact_blocks)\n            contact_dispatch::initialize"
    source=replace(source,anchor,"""        static prp_rows::Tape rows_dump(std::getenv("VPRP_ROWS"));
        rows_dump.start(tick_+1,substep,config_,h,constraints,bodies_,inverse_inertia,solved_impulses);
"""+anchor)
    anchor="        solveVelocities(constraints,[&](BodyId id) {"
    source=replace(source,anchor,"        rows_dump.afterSeed(constraints,metrics.blocks);\n"+anchor)
    anchor="        std::map<ContactKey,CachedImpulse> next_impulses;"
    source=replace(source,anchor,"        rows_dump.finish(constraints,bodies_);\n"+anchor)
    out.mkdir(parents=True)
    (out/"world.cpp").write_text('#include "post_tape.hpp"\n'+source)
    subprocess.run([*FLAGS,HERE/"observe.cpp",out/"world.cpp",*OBJECTS,"-o",out/"observe"],cwd=ROOT,check=True)
    with (out/"1.trace").open("x") as trace:
        subprocess.run([out/"observe","full","1","--research-load-horizon"],cwd=ROOT,check=True,stdout=trace,
                       env=dict(os.environ,VPRP_POST=str(out),VPRP_ROWS=str(out/"velocity.bin")))
    print(check_trace(out/"1.trace",matrix,1))
    require(sha(out/"velocity.bin")=="0d7a44b96a7f86444ce733d2d5a09261dc80b8d72aaff719e7315d52a7e6c52f",
            "changed R5D inputs, seed or output")
    print(sha(out/"post.bin"),(out/"post.bin").stat().st_size)


if __name__=="__main__":
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument("out",type=Path)
    p.add_argument("matrix",type=Path)
    a=p.parse_args()
    capture(a.out.resolve(),a.matrix.resolve())
