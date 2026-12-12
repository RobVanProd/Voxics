#!/usr/bin/env python3
"""Replay from R4B poses and old history to corrected poses. One substep only."""
import argparse
from pathlib import Path
import subprocess

from row_capture import HERE,ROOT,FLAGS,OBJECTS,part,replace,stock
from front_options import general_match
from front_variants import decoder,core
from join_front import driver,harness,PIN
from post_variants import generate
from history_variants import merged
from pair_report import sha
from verify import require

MODES=("map","work")


def actual(mode):
    code=generate("base" if mode=="map" else "hybrid")
    if mode=="work":
        code=merged(code)
        code=replace(code,"!queried_pairs.contains({key.a,key.b})",
                     "!std::binary_search(queried_pairs.begin(),queried_pairs.end(),Link{key.a,key.b})")
    # These types/functions are also compiled by the real discovery half.
    code=code[code.index("struct VelocityEndpoint {"):]
    code=code[:code.index("template<class Endpoint>\nVec3 relativeVelocity(")]+code[code.index("std::pair<Vec3, Vec3> tangents("):]
    code=replace(code,"const std::unique_ptr<DeterministicPairExecutor>&","const std::shared_ptr<DeterministicPairExecutor>&")
    code=replace(code,"             Timings& stopwatch) {","             const auto& queried_pairs,Timings& stopwatch) {")
    code=replace(code,"    const auto& queried_pairs=f.queried;\n","")
    # Map metadata is available directly in the reconstructed bodies.
    require(code.count("f.size[body.id]")==2,"motion metadata")
    code=code.replace("f.size[body.id]","body.map.voxelSize()")
    code=replace(code,"f.revision[a.id]","a.map.revision()")
    code=replace(code,"f.revision[b.id]","b.map.revision()")
    return code


def joined():
    s=driver()
    pre=(HERE/"post_replay.cpp").read_text()
    times=part(pre,"struct Timings {",'#include "post_generated.hpp"')
    s='#include "fused_rows.hpp"\n'+s
    s=replace(s,'#include "front_core.hpp"','#include "front_core.hpp"\n'+times+'#include "post_generated.hpp"')
    s=replace(s,"    Clocks clocks;","""    Clocks clocks;
    Timings post;
    Word full{};
    unsigned mask{};""")
    s=replace(s,"        metrics={};clocks={};","        metrics={};clocks={};post={};full=0;")
    s=replace(s,"const Final& pre) {","const Final& pre,const Final& after) {")
    i=s.index("        clocks.start=Clock::now();")
    j=s.index("    void report(",i)
    s=s[:i]+"""        // No decoded result may enter the solver. Remove both the
        // expected input rows and travel, use model.queried_pairs directly.
        std::vector<Row>().swap(f.rows);
        std::fill(f.travel.begin(),f.travel.end(),std::numeric_limits<double>::quiet_NaN());
        const auto begin=clocks.start=Clock::now();
        f.rows=discover(substep);
        clocks.mark(4);
        f.travel.swap(discovery_travel);
        if constexpr(Check) {
            Final actual;
            f.encodeState(actual);
            demand(!actual.compare(pre),"handoff state mismatch");
        }
        compute(f,substep,narrowphase_executor_,queried_pairs,post);
        full+=std::chrono::duration_cast<std::chrono::nanoseconds>(Clock::now()-begin).count();
        demand(std::equal(queried_pairs.begin(),queried_pairs.end(),f.queried.begin(),f.queried.end()),"query pairs");
        demand(!metrics.contact_wake_events,"unexpected wake");
        Final got;f.encodeState(got);
        demand(got.compare(after)==0,"post state mismatch");
        for(unsigned j=0;j<prp_post::groups;++j)if(!(mask&(1u<<j)) && !got.p[j].x.empty()) {
            auto& a=got.p[j].x;
            auto& v=a[a.size()/2];v^=1;
            demand(got.compare(after)==(1u<<j),"missed one-bit error");
            v^=1;mask|=1u<<j;
        }
    }
"""+s[j:]
    s=replace(s,"        for(auto v:clocks.ns)std::cout<<' '<<v;","""        for(auto v:clocks.ns)std::cout<<' '<<v;
        for(auto v:post.time)std::cout<<' '<<v;
        std::cout<<' '<<full;""")
    s=replace(s,"    f.cfg.narrowphase_threads=n;","    f.cfg.narrowphase_threads=n;model.mask=0;")
    s=replace(s,"        model.run<Check>(f,i%4,group,pre);","        model.run<Check>(f,i%4,group,pre,after);")
    s=replace(s,"    demand(input.peek()==EOF", """    demand(model.mask==63,"not all post mutations detected");
    demand(input.peek()==EOF""")
    return s


def build(folder,mode,lookup):
    src=stock()
    folder.mkdir(parents=True)
    fast=mode=="work"
    match=core(src)
    flags=[]
    if fast:
        match=general_match(match)
        flags=["-DPRP_VECTOR_QUERIED","-include",str(HERE/"prior_span.hpp")]
    validate=part(src,"void World::validateDiscoveredPair(","StepMetrics World::step()")
    (folder/"front_core.hpp").write_text(match+replace(validate,"void World::","void "))
    (folder/"front_work.hpp").write_text(harness(src,"view" if fast else "map"))
    (folder/"decoder.hpp").write_text(decoder(fast))
    (folder/"post_generated.hpp").write_text(actual(mode))
    (folder/"joined.cpp").write_text(joined())
    objs=OBJECTS.copy()
    if fast:
        for name,digest in PIN.items():
            require(sha(lookup/name)==digest,"wrong kernel source")
            obj=Path(name).with_suffix(".o")
            objs[objs.index("build/"+obj.name)]=lookup/obj
    subprocess.run([*FLAGS,*flags,"-I"+str(folder),folder/"joined.cpp",*objs,
                    "build/world.o","-o",folder/"run"],cwd=ROOT,check=True)


if __name__=="__main__":
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument("folder",type=Path)
    p.add_argument("mode",choices=MODES)
    p.add_argument("--lookup",type=Path,default=Path("build/r5l2/lookup"))
    a=p.parse_args()
    build(a.folder.resolve(),a.mode,a.lookup.resolve())
