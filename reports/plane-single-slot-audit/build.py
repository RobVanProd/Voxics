"""Scratch one-step intervention enumerator. No production source is changed."""
import sys
from pathlib import Path
root,out=map(Path,sys.argv[1:])
(out/'slot.hpp').write_text('''#pragma once
#include <cstdlib>
#include <string_view>
namespace slot_audit {
inline thread_local bool boundary=false;
}
''')
def gen(name, old, new):
 p=root/'src'/name
 s=p.read_text()
 if s.count(old)!=1:raise ValueError(name)
 (out/name).write_text('#include "slot.hpp"\n'+s.replace(old,new))
gen('world.cpp','''                    manifold=collideInfinitePlane(plane_a?view_b:view_a,
                        plane_a?a.gridTransform():b.gridTransform(),plane_a,discovery_margin,stats,margin,history_view);''','''                    slot_audit::boundary=(tick_+1==154 && substep==0);
                    manifold=collideInfinitePlane(plane_a?view_b:view_a,
                        plane_a?a.gridTransform():b.gridTransform(),plane_a,discovery_margin,stats,margin,history_view);
                    slot_audit::boundary=false;''')
gen('plane.cpp','''    stats.analytic_contacts+=manifold.count;
    return manifold;
}

} // namespace voxics''','''    if(slot_audit::boundary) {
        if(const char* value=std::getenv("VOXICS_AUDIT_FEATURE")) {
            unsigned long choice=std::stoul(value);
            ContactManifold alternative;
            bool found=false;
            for(const auto& c:candidates) {
                const auto id=c.feature_id & ~(std::uint64_t{1}<<63);
                if(c.separation<0 || (id==choice && c.separation<=std::min(priority_margin,margin))) {
                    if(alternative.count==4)throw std::logic_error("single-slot experiment exceeds cap");
                    alternative.contacts[alternative.count++]=c;
                    found|=c.separation>=0 && id==choice;
                }
            }
            if(choice!=999999 && !found)throw std::logic_error("not an admitted near feature");
            stats.reduced_contacts-=manifold.count;
            manifold=alternative;
            stats.reduced_contacts+=manifold.count;
        }
    }
    stats.analytic_contacts+=manifold.count;
    return manifold;
}

} // namespace voxics''')
