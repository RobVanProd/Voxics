#!/usr/bin/env python3
"""Emit a private data-only copy of R4B's substep algebra and an unchanged live control."""
import argparse
from pathlib import Path
import subprocess
from row_capture import HERE,ROOT,FLAGS,OBJECTS,stock,part,replace,require
from transfer_audit import CASES
from pair_report import sha

# Seed, original root, adjacent root, selected lower layer (one-based).
CASES_I={"miss":(CASES["miss"][0],5,0,4),"near":(CASES["near"][0],29,0,4),
         "source":(CASES["source"][0],29,23,4),"alone":(CASES["source"][0],29,0,4)}


def instrument(src):
    for anchor,call in (
        ("        auto constraints=discover(substep);","shadow::pose('B',substep,bodies_);"),
        ("        if(config_.research_contact_blocks)\n            contact_dispatch::initialize",
            "shadow::pose('G',substep,bodies_);shadow::patch('F',substep,constraints);"),
        ("        solveVelocities(constraints,", "shadow::patch('S',substep,constraints);"),
        ("        std::map<ContactKey,CachedImpulse> next_impulses;",
            "shadow::pose('V',substep,bodies_);shadow::patch('J',substep,constraints);")):
        src=replace(src,anchor,"        "+call+"\n"+anchor)
    for anchor,call in (("        metrics.solver_ms+=elapsed(velocity_start);","shadow::pose('I',substep,bodies_);"),
                        ("            metrics.solver_ms+=elapsed(position_start);",
                         "shadow::pose(iteration?'Q':'P',substep,bodies_);")):
        src=replace(src,anchor,anchor+"\n        "+call)
    return src


FRAME=r"""
struct Cycle5PositionTestAccess {
    using Link=World::Link;
    using ContactKey=World::ContactKey;
    using CachedImpulse=World::CachedImpulse;
    using CachedContact=World::CachedContact;
    using CacheMatches=World::CacheMatches;
    using CacheMiss=World::CacheMiss;
    using FloorEpoch=World::FloorEpoch;
    std::vector<Body> bodies_;
    WorldConfig config_;
    std::map<ContactKey,CachedImpulse> cache_;
    World::FloorEpochs floor_epochs_;
    std::vector<Link> links_;
    explicit Cycle5PositionTestAccess(const World& w)
        :bodies_(w.bodies_),config_(w.config_),cache_(w.cache_),links_(w.links_) {
        if(config_.research_contact_blocks || config_.research_floor_support ||
           config_.substeps!=4 || config_.narrowphase_threads!=1 || !w.floor_epochs_.empty() ||
           !w.events_.empty())throw std::runtime_error("unexpected source state");
    }
    static auto projectPositionRow(const auto&... a) {return World::projectPositionRow(a...);}
    static auto validateDiscoveredPair(const auto&... a) {return World::validateDiscoveredPair(a...);}
    static auto matchContactCache(const auto&... a) {return World::matchContactCache(a...);}
"""


CHALLENGE=r"""
        if(int(substep)==when) {
            using namespace contact_dispatch;
            UnionFind g(count);
            for(const auto& c:constraints)if(c.key.a)g.join(c.key.a,c.key.b);
            if(g.root(lo)!=g.root(hi))throw std::runtime_error("missing watched component");
            std::vector<std::size_t> indices;
            for(std::size_t i=0;i<constraints.size();++i)
                if(g.root(constraints[i].key.b)==g.root(lo))indices.push_back(i);
            Job job{indices,true};
            contact_dispatch::propose<Constraint>(job,constraints,bodies_,inverse_inertia,config_,h);
            std::cout<<"A "<<substep<<' '<<job.attempted<<' '<<unsigned(job.result)<<' '
                     <<job.trials<<' '<<job.solves<<' '<<indices.size()<<'\n';
            if(job.attempted && job.result==contact_block::Result::accepted) {
                unsigned k=0;
                for(auto i:indices) {
                    auto& c=constraints[i];const auto& r=job.proposals[k++];
                    c.normal_impulse=r.normal;c.tangent=r.tangent;c.disk=true;
                }
            }
        }
"""

def projection(src):
    pre=part(src,'#include "floor_support_query.hpp"','Transform Body::gridTransform()')
    finite=part(src,"void World::validateFinite() const {","void World::validateDiscoveredPair(")
    finite=replace(finite,"void World::validateFinite","    void validateFinite")
    body=part(src,'    StepMetrics metrics;\n    metrics.narrowphase_threads=',"    // Final telemetry/links/cache")
    body=replace(body,"    processEvents();","")
    marker="        shadow::patch('S',substep,constraints);"
    body=replace(body,marker,CHALLENGE+marker)
    return pre+FRAME+finite+"""
    void run(int when,unsigned lo,unsigned hi) {
        const std::unique_ptr<DeterministicPairExecutor> narrowphase_executor_;
"""+body+"""
        if(metrics.geometry_refreshes!=4 || metrics.position_sdf_queries || metrics.final_sdf_queries
           || metrics.analytic_refresh_queries || metrics.candidate_refresh_passes || metrics.ccd_budget_failures)
            throw std::runtime_error("bad geometry or motion");
        std::cout<<"Z "<<metrics.max_actual_motion_ratio<<' '<<metrics.max_position_surface_motion_m
                 <<' '<<metrics.max_discovery_envelope_ratio<<'\\n';
    }
};
} // namespace voxics
"""


def build(folder):
    folder.mkdir(parents=True)
    base=instrument(stock())
    generated=projection(base)
    require("World::step" not in generated and ".step(" not in generated,"not an offline projection")
    (folder/"shadow_generated.hpp").write_text(generated)
    (folder/"control.cpp").write_text('#include "shadow_log.hpp"\n'+base)
    subprocess.run([*FLAGS,"-I"+str(folder),folder/"control.cpp",HERE/"transfer_shadow.cpp",*OBJECTS,
                    "-o",folder/"project"],cwd=ROOT,check=True)


def run(folder):
    for name,args in CASES_I.items():
        out=folder/(name+".trial")
        with out.open("xb") as f:
            subprocess.run([folder/"project",*map(str,args)],stdout=f,cwd=ROOT,check=True)
        print(name,sha(out),flush=True)


if __name__=="__main__":
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument("folder",type=Path)
    d=p.parse_args().folder.resolve()
    build(d)
    run(d)
