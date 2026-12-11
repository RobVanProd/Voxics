import sys
from pathlib import Path
root,out=map(Path,sys.argv[1:])
prior=root/'reports/plane-support-coverage/coverage.hpp'
s=prior.read_text().replace('namespace coverage_trial','namespace census_geometry')
s=s.replace('!enabled() || ', '')
(out/'census_geometry.hpp').write_text(s)
(out/'census.hpp').write_text('''#pragma once
#include "voxics/world.hpp"
#include <iostream>
#include <map>
namespace census {
struct Pending { voxics::Contact contact; bool plane_a; unsigned stock_count; };
inline thread_local std::map<voxics::BodyId, Pending> pending;
inline thread_local bool active=false;
inline thread_local voxics::BodyId watched_body=0;
}
''')
def gen(name,edits,head):
 s=(root/name).read_text()
 for old,new in edits:
  assert s.count(old)==1,(name,old)
  s=s.replace(old,new)
 (out/Path(name).name).write_text(head+s)
gen('src/plane.cpp',[('''    stats.analytic_contacts+=manifold.count;
    return manifold;
}

} // namespace voxics''','''    if (census::active) {
        auto alternative=manifold;
        if(census_geometry::replace(alternative,candidates,voxel.transform.rotation,plane_is_a,
                                     std::min(priority_margin,margin))) {
            const auto& chosen=alternative.contacts[2];
            bool omitted=true;
            for(unsigned i=0;i<manifold.count;++i)
                if(manifold.contacts[i].feature_id==chosen.feature_id) omitted=false;
            if(omitted && chosen.separation>=0)
                census::pending.insert_or_assign(census::watched_body,
                    census::Pending{chosen,plane_is_a,manifold.count});
        }
    }
    stats.analytic_contacts+=manifold.count;
    return manifold;
}

} // namespace voxics''')],'#include "census.hpp"\n#include "census_geometry.hpp"\n')
gen('src/world.cpp',[
('                    manifold=collideInfinitePlane(plane_a?view_b:view_a,','''                    census::watched_body=plane_a?b.id:a.id;
                    census::active=true;
                    manifold=collideInfinitePlane(plane_a?view_b:view_a,'''),
('plane_a?a.gridTransform():b.gridTransform(),plane_a,discovery_margin,stats,margin,history_view);','''plane_a?a.gridTransform():b.gridTransform(),plane_a,discovery_margin,stats,margin,history_view);
                    census::active=false;'''),
('        auto constraints=discover(substep);','''        census::pending.clear();
        auto constraints=discover(substep);'''),
('        std::map<ContactKey,CachedImpulse> next_impulses;', '''        if(!census::pending.empty()) {
            for(const auto& [id,witness]:census::pending) {
                const auto& b=bodies_[id];
                if(b.sleeping)continue;
                unsigned dynamic_rows=0, loaded_dynamic_rows=0, floor_rows=0;
                for(const auto& c:constraints) {
                    if(c.key.a!=id && c.key.b!=id)continue;
                    if(c.contact.kind==ContactKind::InfinitePlane)++floor_rows;
                    const auto other=c.key.a==id?c.key.b:c.key.a;
                    if(!bodies_[other].is_static){
                        ++dynamic_rows;
                        loaded_dynamic_rows+=c.normal_impulse>0;
                    }
                }
                if(!floor_rows)continue;
                const auto& c=witness.contact;
                const Vec3 n=witness.plane_a?-c.normal:c.normal;
                const Vec3 arm=rotate(b.orientation,(witness.plane_a?c.local_b:c.local_a)-b.local_com);
                const double speed=dot(b.linear_velocity+cross(b.angular_velocity,arm),n);
                const double slack=speed+c.separation/h;
                std::cerr.precision(17);
                std::cerr<<"CENSUS,"<<tick_+1<<','<<substep<<','<<id<<','<<(c.feature_id & ~(std::uint64_t{1}<<63))
                    <<','<<witness.stock_count<<','<<dynamic_rows<<','<<loaded_dynamic_rows
                    <<','<<c.separation<<','<<speed<<','<<slack<<','<<slack*h<<'\\n';
            }
        }
        std::map<ContactKey,CachedImpulse> next_impulses;''')],'#include "census.hpp"\n')
