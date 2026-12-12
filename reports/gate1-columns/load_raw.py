#!/usr/bin/env python3
"""Save existing unreduced discovery witnesses from an otherwise unaltered serial R4B run."""
import argparse
import os
from pathlib import Path
import subprocess
from load_frame import ROOT,HERE,TICKS,SEEDS,CASES,PIN,HORIZON_PIN,FLAGS,OBJECTS,sha,require,replace
from live_reduced import parse

PLANE="50ee56eafc828d54fcc5f9853810782e82f76cfa09cbc15ca260ea2ff08b8b28"
TAP=r"""
            if(config_.narrowphase_threads!=1 || !config_.research_load_horizon || config_.research_floor_support)
                throw std::runtime_error("raw capture mode");
            for(unsigned t:{TICK_LIST})if(t==tick_+1) {
                std::clog.precision(17);
                const auto& candidates=a.kind==BodyKind::InfinitePlane ? prp_floor_copy:raw;
                if(candidates.size()!=stats.candidate_contacts)
                    throw std::runtime_error("incomplete candidate copy");
                for(const auto& p:candidates)if(p.separation<=0.) {
                    std::clog<<"X "<<t<<' '<<substep<<' '<<a.id<<' '<<b.id<<' '<<p.feature_id<<' '<<p.separation;
                    const auto av=[](Vec3 v){std::clog<<' '<<v.x<<' '<<v.y<<' '<<v.z;};
                    av(p.normal);
                    av(rotate(a.orientation,p.local_a-a.local_com));
                    av(rotate(b.orientation,p.local_b-b.local_com));
                    std::clog<<'\n';
                }
            }
"""


def build(folder):
    folder.mkdir(parents=True)
    w=ROOT/"src/world.cpp"
    p=ROOT/"src/plane.cpp"
    d=HERE/"observe.cpp"
    require((sha(w),sha(p),sha(d))==(HORIZON_PIN,PLANE,PIN),"source pin")
    # No synthetic discovery pass. Copy the plane's private candidate vector
    # or use the public dynamic raw-output argument in the same discovery.
    plane=replace(p.read_text(),"namespace voxics {","namespace voxics {\nthread_local std::vector<Contact> prp_floor_copy;")
    plane=replace(plane,"    ContactManifold manifold;\n    if(query && query->canonical)",
                  "    prp_floor_copy=candidates;\n    ContactManifold manifold;\n    if(query && query->canonical)")
    (folder/"plane.cpp").write_text(plane)
    text=replace(w.read_text(),"namespace voxics {","namespace voxics {\nextern thread_local std::vector<Contact> prp_floor_copy;")
    anchor="            NarrowphaseStats& stats=output.stats;"
    text=replace(text,anchor,anchor+"\n            std::vector<Contact> raw;")
    text=replace(text,"collide(view_a,view_b,discovery_margin,stats,margin,nullptr,history_view)",
                 "collide(view_a,view_b,discovery_margin,stats,margin,&raw,history_view)")
    anchor="            validateDiscoveredPair(pair,manifold,stats);"
    text=replace(text,anchor,anchor+TAP.replace("TICK_LIST",",".join(map(str,TICKS))))
    (folder/"world.cpp").write_text("#include <iostream>\n"+text)
    text=replace(d.read_text(),"Rng rng{0x564f5849U};",
                 'Rng rng{std::uint32_t(std::stoul(std::getenv("VPRP_SEED")))};')
    (folder/"observe.cpp").write_text("#include <cstdlib>\n"+text)
    objects=[obj for obj in OBJECTS if obj!="build/plane.o"]
    subprocess.run([*FLAGS,folder/"world.cpp",folder/"plane.cpp",folder/"observe.cpp",*objects,"-o",folder/"trace"],
                   cwd=ROOT,check=True)


def run(folder):
    for i in CASES:
        env=dict(os.environ,VPRP_SEED=str(SEEDS[i]))
        stem=str(i)+"-horizon"
        trace=folder/(stem+".trace")
        events=folder/(stem+".raw")
        with trace.open("xb") as t,events.open("xb") as e:
            subprocess.run([folder/"trace","full","1","--research-load-horizon"],
                           stdout=t,stderr=e,env=env,check=True)
        require(parse(trace.read_bytes())[2]==parse((folder.parent/"r6j"/trace.name).read_bytes())[2],"R6J mismatch")
        print(stem,sha(trace),sha(events),flush=True)


if __name__=="__main__":
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument("folder",type=Path)
    d=p.parse_args().folder.resolve()
    build(d)
    run(d)
