#!/usr/bin/env python3
"""Add observation hooks to an already exported frozen World copy only."""
from pathlib import Path
import hashlib,json,subprocess

ROOT=Path(__file__).resolve().parents[1]
DEST=Path('/tmp/voxics-cycle3-attempt1-overflow-14669aa')
REV='14669aa'
def replace(s,old,new):
    assert s.count(old)==1,(old[:100],s.count(old))
    return s.replace(old,new)
p=DEST/'src/world.cpp';original=subprocess.check_output(['git','show',REV+':src/world.cpp'],cwd=ROOT)
assert p.read_bytes()==original
s=original.decode()
s=replace(s,'#include "voxics/world.hpp"','#include "voxics/world.hpp"\n#include "cycle3-attempt1-overflow-world-hooks.hpp"')
s=replace(s,'    StepMetrics metrics;','    overflow_world::tick=tick_+1;\n    StepMetrics metrics;')
s=replace(s,'        const double ratio=actual_motion[body.id]/body.map.voxelSize();','        overflow_world::motion(body,translation,rotation,radii[body.id],actual_motion[body.id],stage);\n        const double ratio=actual_motion[body.id]/body.map.voxelSize();')
s=replace(s,'            ContactManifold manifold;','            overflow_world::discovery(a,b,margin,travel[a.id],travel[b.id]);\n            ContactManifold manifold;')
s=replace(s,'        auto constraints=discover(true,substep);','        overflow_world::substep=substep;overflow_world::iteration=999;\n        auto constraints=discover(true,substep);\n        overflow_world::probe(bodies_,constraints,"after_discovery");')
s=replace(s,'            const Vec3 translation=b.linear_velocity*h;','            overflow_world::row_a=overflow_world::row_b=std::numeric_limits<BodyId>::max();overflow_world::row_feature=0;\n            const Vec3 translation=b.linear_velocity*h;')
s=replace(s,'        // Retain this substep\'s discovered source witnesses through both','        overflow_world::probe(bodies_,constraints,"after_integration");\n        // Retain this substep\'s discovered source witnesses through both')
s=replace(s,'        for(unsigned iteration=0;iteration<config_.position_iterations;++iteration) {','        for(unsigned iteration=0;iteration<config_.position_iterations;++iteration) {\n            overflow_world::iteration=iteration;')
s=replace(s,'                const Vec3 j=n*(-(c.contact.separation+c.slop)/k);','                const Vec3 j=n*(-(c.contact.separation+c.slop)/k);\n                overflow_world::correction(c);')
s=replace(s,'                    b.orientation=integrateRotation(b.orientation,rotation);\n                }\n            }','                    b.orientation=integrateRotation(b.orientation,rotation);\n                }\n                if(overflow_world::interesting(c.key.a)||overflow_world::interesting(c.key.b))\n                    overflow_world::probe(bodies_,constraints,"after_correction",c.key.a,c.key.b,c.contact.feature_id);\n            }')
s=replace(s,'            validateFinite();\n        }\n        if(substep+1','            validateFinite();\n            overflow_world::probe(bodies_,constraints,"after_position_iteration");\n        }\n        if(substep+1')
s=replace(s,'    // Final telemetry/links/cache use freshly queried RETAINED source features.','    overflow_world::probe(bodies_,final_rows,"before_final_reporting");\n    // Final telemetry/links/cache use freshly queried RETAINED source features.')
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
    if(!events_.empty())throw std::runtime_error("unexpected diagnostic fixture event");
    return result;
}
std::vector<std::pair<BodyId,BodyId>> World::traceLinks() const {
    std::vector<std::pair<BodyId,BodyId>> result;for(const auto& l:links_)result.emplace_back(l.a,l.b);return result;
}
}
'''
p.write_text(s)
p=DEST/'include/voxics/world.hpp';orig_h=subprocess.check_output(['git','show',REV+':include/voxics/world.hpp'],cwd=ROOT)
assert p.read_bytes()==orig_h
s=replace(orig_h.decode(),'    StepMetrics step();','    StepMetrics step();\n    World traceSubset(const std::vector<BodyId>& ids,bool warm=true) const;\n    std::size_t traceCacheSize() const{return cache_.size();}\n    std::vector<std::pair<BodyId,BodyId>> traceLinks() const;')
p.write_text(s)
manifest={'diagnostic_only':True,'frozen_engine_commit':subprocess.check_output(['git','rev-parse',REV],text=True,cwd=ROOT).strip(),
          'files':{name:hashlib.sha256((DEST/name).read_bytes()).hexdigest() for name in ['src/world.cpp','include/voxics/world.hpp']}}
(ROOT/'reports/cycle3-attempt1-overflow-world-instrument.manifest.json').write_text(json.dumps(manifest,indent=2)+'\n')
print('Instrumented frozen World copy only; no physics runs.')
