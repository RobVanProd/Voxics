#!/usr/bin/env python3
"""R6C: immutable clipped direct-address field tile. Detached binaries only."""
import argparse
import json
from pathlib import Path
import shutil
import subprocess
from pair_capture import FLAGS,HERE,ROOT,replace,require
from pair_report import sha
from pair_matrix import parse
from join_front import PIN

MODES=("base","patch","witness","both")
ORIGINAL="f1697289cca35fabc109d66d1dda78e95b124d1dc1c1f7fe909f20e08495b6c3"

def header():
    h=(ROOT/"include/voxics/collision.hpp").read_text()
    h=replace(h,'#include "voxics/math.hpp"','#include "voxics/math.hpp"\n#include "direct_tile.hpp"')
    anchor="    std::vector<SdfBrick> sdf_bricks_;"
    return replace(h,anchor,anchor+"\n    fixed_work::DirectTile direct_;")

def cache(c):
    c=replace(c,"    nearest_binary64_field_=boundedFieldArithmetic();",
              "    direct_.clear();\n    nearest_binary64_field_=boundedFieldArithmetic();")
    c=replace(c,"    rebuildProjectionCache();",
              "    direct_.build(dimensions_,table_dimensions_,sdf_table_,sdf_bricks_);\n    rebuildProjectionCache();")
    return replace(c,"return sizeof(*this)+sdf_table_.capacity()",
                   "return sizeof(*this)+direct_.nodes.capacity()+sdf_table_.capacity()")

def patch(c):
    end=c.index("} // namespace voxics::fixed_work")
    t,c=c[:end],c[end:]
    t=replace(t,"    bool eligible;","    bool eligible;\n    const DirectTile& tile;")
    i=t.index("        if(!(u.x>=-16");j=t.index("        const Vec3 f{",i)
    t=t[:i]+"""        if(tile.nodes.empty()||!DirectTile::contains(u))return original();
        const IVec3 cell{integer(u.x),integer(u.y),integer(u.z)};
        const auto* base=tile.address(cell);
"""+t[j:]
    t=t.replace("x+12*y+144*z","x+20*y+400*z").replace("axis(12)","axis(20)").replace("axis(144)","axis(400)")
    c=replace(c,"grid.dimensions_.z<=(1<<20)};","grid.dimensions_.z<=(1<<20),grid.direct_};")
    return t+c

def witness(c):
    # Duplicate the arithmetic from the pinned reference but only
    # on validated cells. Non-tile full fallback stays intact.
    start=c.index("SdfQuery CollisionShape::evaluateField")
    begin=c.index("    const Vec3 f{u.x-cell.x",start)
    end=c.index("\n}\n\nSdfQuery CollisionShape::evaluateScalar",begin)
    t=c[begin:end]
    t=t.replace("local.x+x+12*(local.y+y+12*(local.z+z))","x+20*y+400*z")
    t=t.replace("[&values](int i)","[base](int i)").replace("values[static_cast<std::size_t>(i)]","base[i]")
    t=t.replace("axis(12)","axis(20)").replace("axis(144)","axis(400)")
    require(t.count("base[i]")==2 and "local." not in t,"field anchors")
    i=c.index("    const Vec3 u=p/field_spacing_;",start)+len("    const Vec3 u=p/field_spacing_;")
    return c[:i]+"""
    if(!direct_.nodes.empty()&&fixed_work::DirectTile::contains(u)) {
        const IVec3 cell{hotFloor(u.x),hotFloor(u.y),hotFloor(u.z)};
        const auto* base=direct_.address(cell);
"""+t+"\n    }"+c[i:]

def prep(d,base):
    require(all(sha(base/k)==v for k,v in PIN.items()),"kernel pin")
    d.mkdir(parents=True)
    (d/"voxics").mkdir()
    (d/"voxics/collision.hpp").write_text(header())
    flags=[*FLAGS[:1],"-I"+str(d),*FLAGS[1:]]
    def compile(path,obj,opts=()):
        subprocess.run([*flags,*opts,"-c",path,"-o",obj],cwd=ROOT,check=True)
    def link(out,*objs):
        subprocess.run([*flags,"-Wl,--gc-sections",*objs,"build/brickmap.o","build/narrowphase_executor.o",
                        "-o",out],cwd=ROOT,check=True)
    for name,path in (("plane",ROOT/"src/plane.cpp"),("manifold",base/"manifold.cpp"),
                      ("falsify",HERE/"pair_falsify.cpp"),("guard",HERE/"tile_guard.cpp")):
        compile(path,d/(name+".o"))
    compile(HERE/"pair_replay.cpp",d/"replay.o",("-DPRP_ALTERNATIVE_WORK","-ffunction-sections","-fdata-sections"))
    (d/"base").mkdir()
    for name in ("collision.cpp","manifold.cpp","run","raw.out"):
        shutil.copy(base/name,d/"base"/name)
    for mode in MODES[1:]:
        dest=d/mode
        dest.mkdir()
        c=cache((base/"collision.cpp").read_text())
        if mode in ("patch","both"):c=patch(c)
        if mode in ("witness","both"):c=witness(c)
        (dest/"collision.cpp").write_text(c)
        compile(dest/"collision.cpp",dest/"collision.o")
        objs=[dest/"collision.o",d/"manifold.o"]
        link(dest/"run",d/"replay.o",d/"plane.o",*objs)
        link(dest/"held",d/"falsify.o",*objs)
        if mode=="both":link(d/"guard",d/"guard.o",*objs)

def check(d,tape):
    with (d/"guard.out").open("x") as f:
        subprocess.run([d/"guard"],check=True,stdout=f)
    for mode in MODES[1:]:
        target=d/mode
        with (target/"held.out").open("x") as f:
            subprocess.run([target/"held",target/"challenge.bin"],check=True,stdout=f)
        require(sha(target/"challenge.bin")==ORIGINAL,"held-out mismatch")
        with (target/"raw.out").open("x") as f:
            subprocess.run([target/"run",tape,"raw"],check=True,stdout=f)

def report(d):
    ref=parse(d/"base/raw.out")
    guard=json.loads((d/"guard.out").read_text())
    require(guard["capacity_max"]<=16384 and guard["guarded"]>0 and
            guard["forced_sparse"]>0 and guard["rejected"]>0,"cache guard receipt")
    records={}
    for mode in MODES[1:]:
        dest=d/mode
        h=sha(dest/"challenge.bin")
        require(h==ORIGINAL,"held-out mismatch")
        values=parse(dest/"raw.out")
        for r,v in zip(ref,values,strict=True):
            require(all(r[k]==v[k] for k in r if k not in ("sdf_ns","plane_ns")),"work drift")
        records[mode]=dict(challenge=h,signature=(dest/"held.out").read_text().strip(),source=sha(dest/"collision.cpp"))
    print(json.dumps(dict(tiles=guard,kernels=PIN,variants=records),indent=2))


def dispatch(d,base):
    from dispatch_replay import build as make_dispatch
    out=d/"dispatch"
    make_dispatch(out,[base])
    # Original object layout for R5L, expanded declaration only
    # for worker binaries that actually own a tile.
    extra=["-I"+str(d),"-I"+str(out),"-ffunction-sections","-fdata-sections","-Wl,--gc-sections"]
    for mode in ("both",):
        dest=out/mode
        dest.mkdir()
        objs=(d/mode/"collision.o",d/"manifold.o",d/"plane.o")
        subprocess.run([FLAGS[0],*extra,*FLAGS[1:],HERE/"dispatch_replay.cpp",*objs,
                       "build/brickmap.o","build/narrowphase_executor.o","-o",dest/"run"],cwd=ROOT,check=True)
        (dest/"objects.json").write_text(json.dumps({o.name:sha(o) for o in objs},indent=2)+"\n")

if __name__=="__main__":
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument("action",choices=("build","check","dispatch","report"))
    p.add_argument("folder",type=Path)
    p.add_argument("--base",type=Path,default=Path("build/r5l2/lookup"))
    p.add_argument("--tape",type=Path,default=Path("build/r5/export"))
    a=p.parse_args()
    d=a.folder.resolve()
    if a.action=="build":prep(d,a.base.resolve())
    elif a.action=="check":check(d,a.tape.resolve()); report(d)
    elif a.action=="dispatch":dispatch(d,a.base.resolve())
    else:report(d)
