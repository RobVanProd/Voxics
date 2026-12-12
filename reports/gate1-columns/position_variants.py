#!/usr/bin/env python3
"""Compare a local copy of the position row code to the same code with anchor arms reused."""
import argparse
from pathlib import Path
import subprocess
from history_variants import merged
from post_variants import generate
from row_capture import FLAGS,ROOT,HERE,OBJECTS,replace,part,stock

PAIR="""    const Vec3 ra=rotate(a.orientation,contact.local_a-a.local_com);
    const Vec3 rb=rotate(b.orientation,contact.local_b-b.local_com);
"""

def project(reuse):
    src=stock()
    code=part(src,"World::PositionRowCorrection World::projectPositionRow(","World::World(WorldConfig config)")
    code=replace(code,"World::PositionRowCorrection World::projectPositionRow(","PositionRowCorrection projectPositionRow(")
    if reuse:
        code=replace(code,PAIR,"")
        code=replace(code,"const WorldConfig& config)","const WorldConfig& config,Vec3 ra,Vec3 rb)")
    return code


def variant(reuse):
    code=merged(generate("hybrid"))
    code=replace(code,"    const auto projectPositionRow=[](const auto&... args) {return Access::project(args...);};","")
    code=replace(code,"void compute(Frame&",project(reuse)+"void compute(Frame&")
    if not reuse:
        return code
    code=replace(code,"const auto updateAnchor=[&](Constraint& row,bool final_reporting=false)",
                 "const auto updateAnchor=[&](Constraint& row,Vec3& ra,Vec3& rb,bool final_reporting=false)")
    code=replace(code,"const Vec3 ra=rotate(a.orientation,row.contact","ra=rotate(a.orientation,row.contact")
    code=replace(code,"const Vec3 rb=rotate(b.orientation,row.contact","rb=rotate(b.orientation,row.contact")
    code=replace(code,"(void)updateAnchor(c);","Vec3 ra,rb;\n                (void)updateAnchor(c,ra,rb);")
    code=replace(code,"radii[a.id],radii[b.id],config_);","radii[a.id],radii[b.id],config_,ra,rb);")
    return code


def build(out,mode):
    out.mkdir(parents=True)
    if mode=="challenge":
        code=part(stock(),"template<class Endpoint>\ndouble inverseEffectiveMass(","void impulse(")
        code+=project(True)
        (out/"position.hpp").write_text(code)
        main=HERE/"position_challenge.cpp"
    else:
        src=(HERE/"post_replay.cpp").read_text()
        src=replace(src,"    using Link=World::Link;","    using Position=World::PositionRowCorrection;\n    using Link=World::Link;")
        src=replace(src,"using RowMap=std::map<ContactKey,CachedImpulse>;",
                    "using PositionRowCorrection=Access::Position;\nusing RowMap=fixed_sweeps::OrderedHistory<ContactKey,CachedImpulse>;")
        main=out/"main.cpp"
        main.write_text('#include "ordered_history.hpp"\n'+src)
        (out/"post_generated.hpp").write_text(variant(mode=="reuse"))
    subprocess.run([*FLAGS,"-I"+str(out),"-Wall","-Wextra","-Wpedantic",main,"build/world.o",*OBJECTS,
                    "-o",out/"run"],cwd=ROOT,check=True)


if __name__=="__main__":
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument("mode",choices=["inline","reuse","challenge"])
    p.add_argument("out",type=Path)
    a=p.parse_args()
    build(a.out.resolve(),a.mode)
