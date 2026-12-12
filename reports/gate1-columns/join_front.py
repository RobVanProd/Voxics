#!/usr/bin/env python3
"""Build a detached, complete R4B discovery pass at one frozen pose per substep."""
import argparse
from pathlib import Path
import subprocess
from row_capture import HERE,ROOT,FLAGS,OBJECTS,part,replace,stock
from front_variants import decoder,core
from front_options import options,general_match
from pair_report import sha
from verify import require

PIN={"collision.cpp":"5e16f62a02196b2b5a11a2e89a59a7cc1b5317140cf2ec07d7a834e5ed5f8f27",
     "manifold.cpp":"1a5ac1e6799faa1a1f1dd842fc5881017a9e369de321bc1717b01117542f237f"}

# All mutation probes are on task-private copies; no shared counter is needed.
NEGATIVES="""
            if constexpr(Check) {
                const auto& q=calls[static_cast<std::size_t>(&pair-pairs.data())];
                const auto match=[&](const Transform& ta,double distance,const ManifoldHistory& hints) {
                    return matches(q,pair,ta,view_b.transform,distance,margin,hints);
                };
                demand(match(view_a.transform,discovery_margin,history),"query input");
                demand(q.call.matches(manifold)&&semantic(stats)==q.call.physical,"query output");
                auto ta=view_a.transform;
                ta.position.z=value(bits(ta.position.z)^1);
                demand(!match(ta,discovery_margin,history),"undetected pose");
                demand(!match(view_a.transform,value(bits(discovery_margin)^1),history),"undetected margin");
                if(history.previous.count) {
                    auto wrong=history;
                    wrong.previous.contacts[0].feature_id^=1;
                    demand(!match(view_a.transform,discovery_margin,wrong),"undetected hint");
                }
                if(manifold.count) {
                    auto wrong=manifold;
                    wrong.contacts[0].feature_id^=1;
                    demand(!q.call.matches(wrong),"undetected feature");
                    wrong.contacts[0].feature_id^=1;
                    auto& x=wrong.contacts[0].local_a.x;
                    x=value(bits(x)^1);
                    demand(!q.call.matches(wrong),"undetected endpoint");
                }
            }"""


def harness(src,mode,sort_anchor="        std::sort(result.begin(),result.end(),[](const Constraint&"):
    # The selected tape is fixed floor-support OFF. Do not alter task slot
    # layout, worker launch, statistic reduction or geometric error checks.
    t=(part(src,"    const auto addStats=[&]","    const auto solveVelocities=[&]")
       +part(src,"    const auto hydrate=[&]","    // Fixed capacity local trials")
       +part(src,"    const auto discover=[&]","        std::vector<std::uint8_t> voxel_neighbors;")
       +part(src,"        std::sort(pairs.begin(),pairs.end());","    // Fixed-normal contact constraint."))
    start=t.index("                    const Body& d=plane_a?b:a;")
    end=t.index("                } else {\n                    // Finite certified",start)
    t=t[:start]+"""                    const Body& p=plane_a?a:b;
                    manifold=collideInfinitePlane(plane_a?view_b:view_a,p.gridTransform(),
                        plane_a,discovery_margin,stats,margin,history_view);
"""+t[end:]
    start=t.index("            if(output.floor_admitted)")
    t=t[:start]+t[t.index("            batch_history_workspace=",start):]
    t=replace(t,"            unsigned floor_rows=0,floor_loaded=0;","")
    start=t.index("                if(config_.research_floor_support && old->first.kind")
    t=t[:start]+t[t.index("                if(history.previous.count>=8)",start):]
    for index,key in enumerate(("        const auto narrow_start=","        std::vector<bool> awake_root(count,false);",
                                "        std::vector<Constraint> result;",sort_anchor)):
        prefix='        demand(calls.size()==pairs.size(),"pair count");\n' if index==0 else ''
        t=replace(t,key,prefix+f"        clocks.mark({index});\n"+key)
    anchor="            validateDiscoveredPair(pair,manifold,stats);"
    t=replace(t,anchor,anchor+NEGATIVES)
    return options(t,mode)


def driver():
    t=(HERE/"front_replay.cpp").read_text()
    t='#include "voxics/narrowphase_executor.hpp"\n'+t[t.index('#include "decoder.hpp"'):]
    t=replace(t,"    std::array<Aabb,bodies> bounds_by_id;",
              "    std::shared_ptr<DeterministicPairExecutor> narrowphase_executor_;\n    std::array<Aabb,bodies> bounds_by_id;")
    t=replace(t,"        Rng rng{",'        demand(!f.cfg.research_floor_support,"wrong tape mode");\n        Rng rng{')
    t=replace(t,"b.map=chunk(i-1,rng,n);total+=n;",
              "b.map=chunk(i-1,rng,n);total+=n;\n            b.shape=std::make_shared<CollisionShape>(b.map);")
    t=replace(t,"        for(auto v:clocks.ns)","""        std::cout<<' '<<m.narrowphase_sdf_pair_calls<<' '<<m.narrowphase_plane_pair_calls
            <<' '<<m.raw_contacts<<' '<<m.duplicate_contacts<<' '<<m.sdf_queries
            <<' '<<m.scalar_field_probes<<' '<<m.full_field_probes<<' '<<m.optimized_patches
            <<' '<<m.projection_probes<<' '<<m.projection_face_tests<<' '<<m.projection_pruned_planes
            <<' '<<m.projection_pruned_rows<<' '<<m.patch_search_limit_hits<<' '<<m.boundary_normal_queries
            <<' '<<m.analytic_queries<<' '<<m.analytic_refresh_queries<<' '<<m.staged_manifold_peak_bytes
            <<' '<<m.narrowphase_task_slot_peak_bytes<<' '<<m.narrowphase_history_workspace_bound_bytes;
        for(auto v:clocks.ns)""")
    t=replace(t,"std::string_view fault","std::span<char*> counts")
    t=replace(t,"    std::size_t cursor=0,pairs=0;\n    bool applied=false;","""    const auto begin=in.tellg();
    for(const auto* s:counts) {
    const auto n=std::stoul(s);
    demand(n==1||n==2||n==4||n==8,"worker count");
    model.narrowphase_executor_.reset();
    if(n!=1)model.narrowphase_executor_=std::make_shared<DeterministicPairExecutor>(n);
    f.cfg.narrowphase_threads=n;
    input.clear();input.seekg(0);in.clear();in.seekg(begin);
    std::size_t cursor=0,pairs=0,hints=0,contacts=0;""")
    t=t[:t.index('            if(!applied')]+"""            hints+=c.call.history.previous.count!=0;
            contacts+=c.call.n!=0;
"""+t[t.index("            ++pairs;"):]
    return t[:t.index('    demand(!applied')]+"""    demand(input.peek()==EOF && in.peek()==EOF && pairs==63861,"incomplete or extra calls");
    std::cout<<"PASS "<<n<<' '<<pairs<<' '<<hints<<' '<<contacts<<'\\n';
    }
}
}
int main(int argc,char** argv)try {
    demand(argc>=5,"post.bin calls.bin verify|timed workers ...");
    std::span<char*> workers(argv+4,static_cast<std::size_t>(argc-4));
    if(std::string_view(argv[3])=="verify")run<true>(argv[1],argv[2],workers);
    else {demand(std::string_view(argv[3])=="timed","invalid mode");run<false>(argv[1],argv[2],workers);}
} catch(const std::exception& e){std::cerr<<e.what()<<'\\n';return 1;}
"""


def build(folder,mode,lookup):
    src=stock()
    folder.mkdir(parents=True)
    match=core(src)
    flags=[]
    if mode=="view":
        match=general_match(match)
        flags=["-DPRP_VECTOR_QUERIED","-include",str(HERE/"prior_span.hpp")]
    validate=part(src,"void World::validateDiscoveredPair(","StepMetrics World::step()")
    (folder/"front_core.hpp").write_text(match+replace(validate,"void World::","void "))
    (folder/"front_work.hpp").write_text(harness(src,mode))
    (folder/"decoder.hpp").write_text(decoder(mode!="map"))
    (folder/"joined.cpp").write_text(driver())
    objs=OBJECTS.copy()
    if mode!="map":
        for name,digest in PIN.items():
            require(sha(lookup/name)==digest,"wrong kernel source")
            obj=Path(name).with_suffix(".o")
            objs[objs.index("build/"+obj.name)]=lookup/obj
    subprocess.run([*FLAGS,*flags,"-I"+str(folder),folder/"joined.cpp",*objs,
                    "build/world.o","-o",folder/"run"],cwd=ROOT,check=True)


if __name__=="__main__":
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument("folder",type=Path)
    p.add_argument("mode",choices=["map","ordered","view"])
    p.add_argument("--lookup",type=Path,default=Path("build/r5l2/lookup"))
    a=p.parse_args()
    build(a.folder.resolve(),a.mode,a.lookup.resolve())
