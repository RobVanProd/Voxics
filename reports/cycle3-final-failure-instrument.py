#!/usr/bin/env python3
"""Export frozen final physics and instrument observation only, outside checkout."""
from pathlib import Path
import hashlib,json,subprocess

ROOT=Path(__file__).resolve().parents[1]
DEST=Path('/tmp/voxics-cycle3-final-9fd6f79')
REV='9fd6f79'
def replace(source,old,new):
    assert source.count(old)==1,(old[:120],source.count(old))
    return source.replace(old,new)
paths=subprocess.check_output(['git','ls-tree','-r','--name-only',REV],text=True,cwd=ROOT).splitlines()
paths=[p for p in paths if p.startswith('src/') or p.startswith('include/') or p=='tests/overlap_oracle.hpp']
original={}
for name in paths:
    data=subprocess.check_output(['git','show',REV+':'+name],cwd=ROOT)
    path=DEST/name;path.parent.mkdir(parents=True,exist_ok=True);path.write_bytes(data)
    original[name]=hashlib.sha256(data).hexdigest()
p=DEST/'src/world.cpp';s=p.read_text()
s=replace(s,'#include "voxics/world.hpp"','#include "voxics/world.hpp"\n#include "cycle3-final-failure-hooks.hpp"\n#include "cycle3-final-contact-hooks.hpp"')
s=replace(s,'    StepMetrics metrics;','    final_failure::tick=final_contact_trace::tick=tick_+1;\n    StepMetrics metrics;')
s=replace(s,'        const double ratio=actual_motion[body.id]/body.map.voxelSize();','        final_failure::motion(body,translation,rotation,radii[body.id],actual_motion[body.id],stage);\n        const double ratio=actual_motion[body.id]/body.map.voxelSize();')
s=replace(s,'                if(ratio>config_.max_motion_voxels_per_substep) {','                final_failure::predictedGuard(b,substep,h,radii[b.id],speed,motion,ratio);\n                if(b.id==185&&ratio>config_.max_motion_voxels_per_substep){final_failure::rejecting_guard_substep=substep;final_failure::rejecting_guard_ratio=ratio;final_failure::pre_guard_state_hash=stateHash();}\n                if(ratio>config_.max_motion_voxels_per_substep) {')
s=replace(s,'            addStats(stats);\n            if(stats.invalid_gradients','            final_contact_trace::discovery(a,b,margin,discovery_margin,pool.witnesses,manifold);\n            addStats(stats);\n            if(stats.invalid_gradients')
s=replace(s,'            addStats(stats);\n            if(manifold.count>8)','            final_contact_trace::refresh(a,b,pool.witnesses,candidates,manifold,static_cast<unsigned>(metrics.candidate_refresh_passes),final_reporting);\n            addStats(stats);\n            if(manifold.count>8)')
s=replace(s,'        auto constraints=discover(true,substep);','        final_failure::substep=final_contact_trace::substep=substep;\n        final_failure::iteration=final_contact_trace::iteration=999;\n        final_contact_trace::discovered_pool.clear();final_contact_trace::pool_tick=final_contact_trace::tick;final_contact_trace::pool_substep=substep;\n        auto constraints=discover(true,substep);\n        final_contact_trace::stage(bodies_,constraints,"after_discovery");')
s=replace(s,'            const Vec3 translation=b.linear_velocity*h;','            final_failure::row_a=final_failure::row_b=std::numeric_limits<BodyId>::max();final_failure::row_feature=0;\n            const Vec3 translation=b.linear_velocity*h;')
s=replace(s,'        // Refresh all ADMITTED source witnesses before each position sweep.','        final_contact_trace::stage(bodies_,constraints,"after_integration");\n        // Refresh all ADMITTED source witnesses before each position sweep.')
s=replace(s,'        for(unsigned iteration=0;iteration<config_.position_iterations;++iteration) {','        for(unsigned iteration=0;iteration<config_.position_iterations;++iteration) {\n            final_failure::iteration=final_contact_trace::iteration=iteration;')
s=replace(s,'                const Vec3 j=n*(-(c.contact.separation+c.slop)/k);','                const Vec3 j=n*(-(c.contact.separation+c.slop)/k);\n                final_failure::correction(c);')
s=replace(s,'                    b.orientation=integrateRotation(b.orientation,rotation);\n                }\n            }','                    b.orientation=integrateRotation(b.orientation,rotation);\n                }\n                if(c.key.a==24||c.key.b==24||c.key.a==60||c.key.b==60)\n                    final_contact_trace::stage(bodies_,constraints,"after_correction",c.key.a,c.key.b,c.contact.feature_id);\n            }')
s=replace(s,'            validateFinite();\n        }\n        if(substep+1','            validateFinite();\n            final_contact_trace::stage(bodies_,constraints,"after_position_iteration");\n        }\n        if(substep+1')
s=replace(s,'    final_rows=refreshPools(true);','    final_rows=refreshPools(true);\n    final_contact_trace::stage(bodies_,final_rows,"final_pool_reporting");')
s+='''
namespace voxics {
World World::traceSubset(const std::vector<BodyId>& ids,bool warm) const {
    World result(config_);result.tick_=tick_;result.next_sequence_=next_sequence_;
    std::map<BodyId,BodyId> remap;
    for(BodyId id:ids){const auto fresh=static_cast<BodyId>(result.bodies_.size());
        if(remap.count(id))throw std::runtime_error("duplicate diagnostic body");
        remap[id]=fresh;result.bodies_.push_back(bodies_.at(id));result.bodies_.back().id=fresh;}
    if(warm)for(const auto& [key,value]:cache_)if(remap.count(key.a)&&remap.count(key.b)){
        auto newkey=key;newkey.a=remap[key.a];newkey.b=remap[key.b];result.cache_[newkey]=value;}
    for(const auto& link:links_)if(remap.count(link.a)&&remap.count(link.b))result.links_.push_back({remap[link.a],remap[link.b]});
    if(!events_.empty())throw std::runtime_error("unexpected fixture event");
    return result;
}
std::vector<std::pair<BodyId,BodyId>> World::traceLinks() const {
    std::vector<std::pair<BodyId,BodyId>> result;for(const auto& l:links_)result.emplace_back(l.a,l.b);return result;
}
}
'''
p.write_text(s)
p=DEST/'include/voxics/world.hpp';s=p.read_text()
s=replace(s,'    StepMetrics step();','    StepMetrics step();\n    World traceSubset(const std::vector<BodyId>& ids,bool warm=true) const;\n    std::size_t traceCacheSize() const{return cache_.size();}\n    std::vector<std::pair<BodyId,BodyId>> traceLinks() const;')
p.write_text(s)
manifest={'diagnostic_only':True,'frozen_engine_commit':subprocess.check_output(['git','rev-parse',REV],cwd=ROOT,text=True).strip(),
          'destination':str(DEST),'original_source_sha256':original,
          'instrumented_source_sha256':{name:hashlib.sha256((DEST/name).read_bytes()).hexdigest() for name in paths}}
(ROOT/'reports/cycle3-final-failure-instrument.manifest.json').write_text(json.dumps(manifest,indent=2)+'\n')
print('Prepared frozen final diagnostic copy; no production changes and no physics runs.')
