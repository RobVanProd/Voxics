"""Discardable, one-tick forward calculations; unmodified A is the only running World."""
from argparse import ArgumentParser
from pathlib import Path
import json
import subprocess
import resource
from row_capture import ROOT,HERE,FLAGS,OBJECTS,part,replace,require
from prp03_live import CASES,collect
from prp03_tape import LINKED
from transfer_shadow import FRAME
from fixed_runs import sha

CHALLENGE=r"""
                    if(!plane && (mode&1U) && projection::sharp(a,b,radii[a.id],radii[b.id],
                         margin,quantum,h,stats,manifold)){
                        ++stats.candidate_contacts;++stats.reduced_contacts;
                        std::cout<<"E,"<<substep<<','<<a.id<<','<<b.id<<'\n';
                    }
                    if(inspect && (mode&2U) && projection::blind(a,b,margin,quantum,h,
                         config_.penetration_slop_m,raw,manifold)){
                        output.blind=true;
                        std::cout<<"B,"<<substep<<','<<a.id<<','<<b.id<<'\n';
                    }
"""
POSE=r"""
        const auto pose=[&](char stage){
            const auto peak=reportOnly(bodies_);
            const auto local=reportOnly(std::vector<Body>{bodies_.at(lo),bodies_.at(hi)});
            double kinetic=0.,potential=0.;
            for(const auto& b:bodies_)if(!b.is_static){
                const auto w=inverseRotate(b.orientation,b.angular_velocity);
                kinetic+=.5*(b.mass*lengthSquared(b.linear_velocity)+dot(w,b.inertia_local*w));
                potential-=b.mass*dot(b.position,config_.gravity);
            }
            std::cout<<"P,"<<substep<<','<<stage<<','<<peak.max_overlap<<','<<peak.max_overlap_body_a
                     <<','<<peak.max_overlap_body_b<<','<<local.max_overlap<<','<<kinetic<<','<<potential<<'\n';
        };
        pose('S');
"""
SOLVED=r"""
        for(const auto& r:constraints)if(r.key.a==lo && r.key.b==hi) {
            const auto& p=r.contact;
            const double speed=linked_dispatch::speed(bodies_[lo],bodies_[hi],p);
            std::cout<<"J,"<<substep<<','<<unsigned(p.kind)<<','<<p.feature_id<<','<<p.separation
                     <<','<<r.normal_impulse<<','<<length(r.tangent)<<','<<speed<<'\n';
        }
        pose('V');
"""

def generate():
    src=ROOT/'src/world.cpp'
    require(sha(src)==LINKED,"projection must be built against A")
    source=src.read_text()
    pre=part(source,'#include "floor_support_query.hpp"','Transform Body::gridTransform()')
    finite=part(source,"void World::validateFinite() const {","void World::validateDiscoveredPair(")
    finite=replace(finite,"void World::validateFinite","    void validateFinite")
    oracle=part((ROOT/'tests/overlap_oracle.hpp').read_text(),'inline VoxelOverlapStats validateDynamicOverlap','} // namespace voxics')
    oracle=replace(oracle,'validateDynamicOverlap(const World& world)','reportOnly(const std::vector<Body>& data)').replace('world.bodies()','data')
    state=replace(FRAME,"if(config_.research_contact_blocks || config_.research_floor_support ||",
                  "if(!config_.research_contact_blocks || !config_.research_load_horizon || !config_.research_linked_rubble || config_.research_floor_support ||")
    state=replace(state,"config_.narrowphase_threads!=1","config_.narrowphase_threads!=4")
    body=part(source,'    StepMetrics metrics;\n    metrics.narrowphase_threads=',"    // Final telemetry/links/cache")
    body=replace(body,"    processEvents();","")
    body=replace(body,"ContactManifold manifold; bool hidden{}; };","ContactManifold manifold; bool hidden{},blind{}; };")
    body=replace(body,"            bool hidden{};", "            bool hidden{},blind{};")
    body=replace(body,"staged.push_back({pair,manifold,output.hidden});","staged.push_back({pair,manifold,output.hidden,output.blind});")
    mark="                    output.alert_heap=raw.capacity()*sizeof(Contact);"
    body=replace(body,mark,mark+CHALLENGE)
    body=replace(body,"if(entry.hidden && linked_dispatch::exchanged(a,b,std::span<const Constraint>{result}.subspan(begin)))",
                      "if(entry.blind || (entry.hidden && linked_dispatch::exchanged(a,b,std::span<const Constraint>{result}.subspan(begin))))")
    for mark,edit in [("        auto constraints=discover(substep);",POSE),
                      ("        tick_history.advance(constraints,",SOLVED),
                      ("        metrics.solver_ms+=elapsed(velocity_start);","        pose('I');\n"),
                      ("        if(substep+1==config_.substeps)final_rows=","        pose('C');\n")]:
        body=replace(body,mark,edit+mark)
    matches=part(source, "template<class Previous>","World::PositionRowCorrection World::projectPositionRow")
    matches=replace(matches,"World::CacheMatches World::matchContactSpan","static CacheMatches matchContactSpan")
    return pre+oracle+state+matches+finite+"""
    void run(unsigned mode,unsigned lo,unsigned hi) {
        config_.narrowphase_threads=1;
        const std::unique_ptr<DeterministicPairExecutor> narrowphase_executor_;
"""+body+r"""
        if(metrics.geometry_refreshes!=4 || metrics.position_sdf_queries || metrics.final_sdf_queries
           || metrics.analytic_refresh_queries || metrics.candidate_refresh_passes || metrics.ccd_budget_failures)
            throw std::runtime_error("bad geometry or motion");
        std::cout<<"Z,"<<metrics.max_actual_motion_ratio<<','<<metrics.max_position_surface_motion_m
                 <<','<<metrics.max_discovery_envelope_ratio<<','<<metrics.blocks.alert_trials
                 <<','<<metrics.blocks.alert_accepts<<'\n';
    }
};
} // namespace voxics
"""

def build(out):
    out.mkdir(exist_ok=True,parents=True)
    generated=generate()
    require("World::step" not in generated and ".step(" not in generated,"not a projection")
    (out/"p4_shadow_generated.hpp").write_text(generated)
    objects=[p.replace("build/","build/fixed-work/") for p in [*OBJECTS,"build/world.o"]]
    subprocess.run([*FLAGS,"-I"+str(out),"-DVOXICS_PRP02_FIXED_WORK=1",HERE/"prp04_projection.cpp",
                    *objects,"-o",out/"project"],cwd=ROOT,check=True)

def run(out,base,key,when):
    r,h=collect(base,key,4,"rub",False,True,run=False)
    lo,hi=sorted(r['peaks']['pair'])
    tick=when or (36 if key=='h6' else r['peaks']['sat'][1])
    f=out/f"{key}-{tick}.csv"
    before=resource.getrusage(resource.RUSAGE_CHILDREN)
    with f.open("xb")as writer:
        subprocess.run([out/"project",*map(str,(CASES[key],tick,lo,hi))],stdout=writer,check=True)
    after=resource.getrusage(resource.RUSAGE_CHILDREN)
    hashes=[line.split(",")[2]for line in f.read_text().splitlines() if line.startswith("H,")]
    require(hashes==h[:tick+1],"native prefix mismatch")
    receipt=dict(case=key,tick=tick,low=lo,high=hi,cpu_s=after.ru_utime+after.ru_stime-before.ru_stime-before.ru_utime,
                 native_prefix=hashes,receipt=sha(f),binary=sha(out/"project"))
    f.with_suffix('.json').write_text(json.dumps(receipt,sort_keys=True)+'\n')
    print(key,tick,receipt['cpu_s'],flush=True)

if __name__=="__main__":
    p=ArgumentParser(description=__doc__)
    p.add_argument("folder",type=Path)
    p.add_argument("base",type=Path)
    p.add_argument("actions",nargs="+")
    p.add_argument("--at",type=int,default=0)
    a=p.parse_args()
    out=a.folder.resolve()
    for item in a.actions:
        if item=="compile":build(out)
        else:run(out,a.base.resolve(),item,a.at)
