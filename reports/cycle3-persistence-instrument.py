#!/usr/bin/env python3
"""Build a frozen-source diagnostic copy; never edit production engine files."""
from pathlib import Path
import hashlib,json,subprocess,sys

ROOT=Path(__file__).resolve().parents[1]
REV='95100aeb7142123f23e12d4de225908e1a2c4587'
DEST=Path(sys.argv[1] if len(sys.argv)>1 else '/tmp/voxics-cycle3-persistence-95100ae')
DEST.mkdir(parents=True,exist_ok=True)
def frozen(name):return subprocess.check_output(['git','show',f'{REV}:{name}'],cwd=ROOT)
paths=['src/brickmap.cpp','src/collision.cpp','src/world.cpp','include/voxics/brickmap.hpp',
       'include/voxics/collision.hpp','include/voxics/world.hpp','include/voxics/math.hpp','tests/overlap_oracle.hpp']
hashes={}
for name in paths:
    data=frozen(name);hashes[name]=hashlib.sha256(data).hexdigest()
    path=DEST/name;path.parent.mkdir(parents=True,exist_ok=True);path.write_bytes(data)
for name in ['cycle3-persistence-trace.hpp','cycle3-persistence-driver.cpp']:
    (DEST/name).write_bytes((ROOT/'reports'/name).read_bytes())
def replace(s,old,new,count=1):
    assert s.count(old)==count,(old[:100],s.count(old),count)
    return s.replace(old,new)

p=DEST/'src/collision.cpp';s=p.read_text()
s=replace(s,'#include "voxics/collision.hpp"','#include "voxics/collision.hpp"\n#include "cycle3-persistence-trace.hpp"')
s=replace(s,'    struct Group {','    trace3::candidates(candidates,normalBucket);\n    struct Group {')
s=replace(s,'    stats.reduced_contacts+=out.count;','    trace3::reduced(out);\n    stats.reduced_contacts+=out.count;')
s=replace(s,'            candidates.push_back(contact);','            trace3::emitted(contact);\n            candidates.push_back(contact);')
s=replace(s,'                emit(sample,target_point,query(target_point));','                trace3::patch=0;\n                emit(sample,target_point,query(target_point));')
s=replace(s,'            emit({position,id,mask},target_point,query(target_point));','            trace3::patch=patch.feature_id;\n            emit({position,id,mask},target_point,query(target_point));')
p.write_text(s)

p=DEST/'src/world.cpp';s=p.read_text()
s=replace(s,'#include "voxics/world.hpp"','#include "voxics/world.hpp"\n#include "cycle3-persistence-trace.hpp"')
s=replace(s,'    StepMetrics metrics;','    trace3::tick=tick_+1;\n    StepMetrics metrics;')
s=replace(s,'        const double ratio=actual_motion[body.id]/body.map.voxelSize();',
'''        trace3::motion(body,translation,rotation,radii[body.id],actual_motion[body.id],stage);
        const double ratio=actual_motion[body.id]/body.map.voxelSize();''')
s=replace(s,'            const auto manifold=collide(',
'''            trace3::begin("discovery",a.id,b.id,true);
            const auto manifold=collide(''')
s=replace(s,'        auto constraints=discover(true,substep);',
'''        trace3::substep=substep;trace3::iteration=999;
        auto constraints=discover(true,substep);
        trace3::probe(bodies_,constraints,"after_discovery");''')
s=replace(s,'            const Vec3 translation=b.linear_velocity*h;',
'''            trace3::row_a=trace3::row_b=std::numeric_limits<BodyId>::max();trace3::row_feature=0;
            const Vec3 translation=b.linear_velocity*h;''')
s=replace(s,'        // Retain this substep\'s discovered source witnesses through both',
'''        trace3::probe(bodies_,constraints,"after_integration");
        // Retain this substep's discovered source witnesses through both''')
s=replace(s,'        for(unsigned iteration=0;iteration<config_.position_iterations;++iteration) {',
'''        for(unsigned iteration=0;iteration<config_.position_iterations;++iteration) {
            trace3::iteration=iteration;''')
s=replace(s,'                const Vec3 j=n*(-(c.contact.separation+c.slop)/k);',
'''                const Vec3 j=n*(-(c.contact.separation+c.slop)/k);
                trace3::correction(c);''')
s=replace(s,'                    b.orientation=integrateRotation(b.orientation,rotation);\n                }\n            }',
'''                    b.orientation=integrateRotation(b.orientation,rotation);
                }
                if(c.key.a==156||c.key.b==156||c.key.a==192||c.key.b==192)
                    trace3::probe(bodies_,constraints,"after_correction",c.key.a,c.key.b,c.contact.feature_id);
            }''')
s=replace(s,'            validateFinite();\n        }\n        if(substep+1',
'''            validateFinite();
            trace3::probe(bodies_,constraints,"after_position_iteration");
        }
        if(substep+1''')
s=replace(s,'    // Final telemetry/links/cache use freshly queried RETAINED source features.',
'''    trace3::probe(bodies_,final_rows,"before_final_reporting");
    // Final telemetry/links/cache use freshly queried RETAINED source features.''')
s += '''\nnamespace voxics {
World World::traceSubset(const std::vector<BodyId>& ids,bool warm) const {
    World result(config_); result.tick_=tick_; result.next_sequence_=next_sequence_;
    std::map<BodyId,BodyId> remap;
    for(BodyId id:ids){const auto fresh=static_cast<BodyId>(result.bodies_.size());
        if(remap.count(id))throw std::runtime_error("duplicate diagnostic body");
        remap[id]=fresh;result.bodies_.push_back(bodies_.at(id));result.bodies_.back().id=fresh;}
    if(warm)for(const auto& [key,value]:cache_)if(remap.count(key.a)&&remap.count(key.b)){
        auto newkey=key;newkey.a=remap[key.a];newkey.b=remap[key.b];result.cache_[newkey]=value;}
    for(const auto& link:links_)if(remap.count(link.a)&&remap.count(link.b))result.links_.push_back({remap[link.a],remap[link.b]});
    if(!events_.empty())throw std::runtime_error("diagnostic fixture unexpectedly has events");
    return result;
}
}\n'''
p.write_text(s)
p=DEST/'include/voxics/world.hpp';s=p.read_text()
s=replace(s,'    StepMetrics step();','    StepMetrics step();\n    World traceSubset(const std::vector<BodyId>& ids,bool warm=true) const;\n    std::size_t traceCacheSize() const{return cache_.size();}')
p.write_text(s)
manifest={'diagnostic_only':True,'frozen_engine_commit':REV,'destination':str(DEST),
          'frozen_source_sha256':hashes,'instrumented_source_sha256':{name:hashlib.sha256((DEST/name).read_bytes()).hexdigest() for name in paths},
          'instrumentation_script_sha256':hashlib.sha256(Path(__file__).read_bytes()).hexdigest()}
(DEST/'source-manifest.json').write_text(json.dumps(manifest,indent=2)+'\n')
print(DEST)
