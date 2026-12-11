"""Read-only per-substep shadow of single-slot support; never changes live rows."""
import sys
from pathlib import Path
root,out,prior=map(Path,sys.argv[1:])
(out/'shadow.hpp').write_text("""#pragma once
#include "voxics/world.hpp"
#include <iostream>
#include <iomanip>
#include <map>
namespace shadow {
struct Capture { bool plane_a; std::vector<voxics::Contact> raw; };
inline thread_local std::optional<Capture>* sink=nullptr;
}
""")
def replace(s,old,new):
    assert s.count(old)==1,old
    return s.replace(old,new)
plane=(root/'src/plane.cpp').read_text()
plane=replace(plane,'    stats.analytic_contacts+=manifold.count;\n    return manifold;\n}\n\n} // namespace voxics',"""    if(shadow::sink) {
        unsigned penetrating=0;
        for(const auto& c:candidates)penetrating+=c.separation<0;
        if(penetrating>0 && penetrating<4) {
            shadow::Capture batch{plane_is_a,{}};
            for(const auto& c:candidates)if(c.separation<=std::min(priority_margin,margin))
                batch.raw.push_back(c);
            bool omitted=false;
            for(const auto& c:batch.raw)if(c.separation>=0) {
                bool selected=false;
                for(unsigned i=0;i<manifold.count;++i)
                    selected|=manifold.contacts[i].feature_id==c.feature_id;
                omitted|=!selected;
            }
            if(omitted)shadow::sink->emplace(std::move(batch));
        }
    }
    stats.analytic_contacts+=manifold.count;
    return manifold;
}

} // namespace voxics""")
(out/'plane.cpp').write_text('#include "shadow.hpp"\n'+plane)
s=(root/'src/world.cpp').read_text()
s=replace(s,'        struct PairResult {','        struct PairResult {\n            std::optional<shadow::Capture> witnesses;')
s=replace(s,'                    manifold=collideInfinitePlane','''                    struct Reset { ~Reset(){shadow::sink=nullptr;} } reset;
                    shadow::sink=&output.witnesses;
                    manifold=collideInfinitePlane''')
s=replace(s,'            queried_pairs.insert(pair);','''            queried_pairs.insert(pair);
            if(output.witnesses) {
                const auto id=output.witnesses->plane_a?pair.b:pair.a;
                if(!witnesses.emplace(id,&*output.witnesses).second)
                    multiple_planes.insert(id);
            }''')
# PairResult temporaries do not survive serial merge; move data into owned scratch.
s=s.replace('!witnesses.emplace(id,&*output.witnesses).second','!witnesses.emplace(id,*output.witnesses).second')
key=s.index('    const auto discover=')
s=s[:key]+'''    std::map<BodyId,shadow::Capture> witnesses;
    std::set<BodyId> multiple_planes;
'''+s[key:]
s=replace(s,'        auto constraints=discover(substep);','        witnesses.clear();multiple_planes.clear();\n        auto constraints=discover(substep);')
a=s.index('        // Exactly one warm application per substep.')
b=s.index('        std::map<ContactKey,CachedImpulse> next_impulses;',a)
solver=s[a:b].replace('constraints','rows')
for side in ('a','b'):
    old='Body& '+side+'=bodies_[c.key.'+side+'];'
    assert solver.count(old)==2
    solver=solver.replace(old,'Body& '+side+'=scratch_'+side+'?*scratch_'+side+':bodies_[c.key.'+side+'];')
# Reuse the archived native row hydration, without applying the earlier policy.
archive=(prior/'world-resolve.cpp').read_text()
x=archive.index('            std::vector<CachedContact> previous;',archive.index('const auto applyVelocityPasses='))
y=archive.index('            d.linear_velocity=initial.v;',x)
hydrate=archive[x:y].replace('const Vec3 v=initial.v-config_.gravity*h;', 'const Vec3 v=before_gravity;')
q='''        const auto applyVelocityPasses=[&](std::vector<Constraint>& rows,Body* scratch_a=nullptr,Body* scratch_b=nullptr) {
'''+solver+'''        };
        struct Saved { Vec3 v,w; };
        std::map<BodyId,Saved> starting;
        for(const auto& [id,_]:witnesses) {
            const Body& body=bodies_[id];
            if(!body.sleeping) starting.emplace(id,Saved{body.linear_velocity,body.angular_velocity});
        }
        applyVelocityPasses(constraints);
        for(const auto& [id,initial]:starting) {
            const auto& witness=witnesses.at(id);
            const Body& d=bodies_[id];
            const Constraint* first=nullptr;
            bool isolated=!multiple_planes.contains(id);
            std::vector<std::uint64_t> selected;
            for(const auto& row:constraints) {
                if(row.key.a!=id && row.key.b!=id)continue;
                if(row.contact.kind!=ContactKind::InfinitePlane
                   || (first && (row.key.a!=first->key.a || row.key.b!=first->key.b))) {
                    isolated=false;break;
                }
                if(!first)first=&row;
                selected.push_back(row.contact.feature_id);
            }
            if(!isolated || !first)continue;
            const Body& a=bodies_[first->key.a];const Body& b=bodies_[first->key.b];
            const Body& p=witness.plane_a?a:b;
            const Vec3 n=rotate(p.orientation,{0,1,0});
            const double height=dot(d.position-p.position,n);
            const auto minimum=[&](Vec3 v,Vec3 w,bool only_omitted) {
                const auto qn=rotate(conjugate(integrateOrientation(d.orientation,w,h)),n);
                double m=std::numeric_limits<double>::infinity();
                for(const auto& c:witness.raw) {
                    if(only_omitted && (c.separation<0 ||
                        std::find(selected.begin(),selected.end(),c.feature_id)!=selected.end()))continue;
                    const Vec3 local=(witness.plane_a?c.local_b:c.local_a)-d.local_com;
                    m=std::min(m,height+dot(v,n)*h+dot(qn,local));
                }
                return m;
            };
            const double unit=d.map.voxelSize();
            const double eps=64*std::numeric_limits<double>::epsilon()*std::max(unit,std::abs(height));
            const double omitted=minimum(d.linear_velocity,d.angular_velocity,true);
            if(!(omitted < -eps))continue;
            const double stock=minimum(d.linear_velocity,d.angular_velocity,false);
            const double margin=first->margin;
            const std::vector<Constraint> pair{*first};
            const Vec3 before_gravity=initial.v-config_.gravity*h;
            const Mat3 r=rotationMatrix(d.orientation);
            const Mat3 inertia=r*d.inertia_local*transpose(r);
            const auto energy=[&](Vec3 v,Vec3 w){return .5*(d.mass*dot(v,v)+dot(w,inertia*w));};
            const double initial_energy=energy(initial.v,initial.w);
            std::uint64_t best_feature=std::numeric_limits<std::uint64_t>::max();
            double best=stock;
            unsigned tries=0, admissible=0;
            for(const auto& slot:witness.raw) {
                if(slot.separation<0)continue;
                ContactManifold manifold;
                for(const auto& c:witness.raw)if(c.separation<0 || c.feature_id==slot.feature_id)
                    manifold.contacts[manifold.count++]=c;
'''+hydrate+'''
                Body copy_a=a, copy_b=b;
                Body& copy=witness.plane_a?copy_b:copy_a;
                copy.linear_velocity=initial.v;copy.angular_velocity=initial.w;
                applyVelocityPasses(rebuilt,&copy_a,&copy_b);
                ++tries;
                const double e=energy(copy.linear_velocity,copy.angular_velocity);
                if(!std::isfinite(e) || e>initial_energy+64*std::numeric_limits<double>::epsilon()*std::max(1.,initial_energy)
                  || !std::all_of(rebuilt.begin(),rebuilt.end(),[](const auto& row){
                      return std::isfinite(row.normal_impulse) && row.normal_impulse>=0 && finite(row.tangent);
                  }))continue;
                ++admissible;
                const double score=minimum(copy.linear_velocity,copy.angular_velocity,false);
                if(score>stock+eps && (score>best+eps
                    || (std::abs(score-best)<=eps && slot.feature_id<best_feature))) {
                    best=score;best_feature=slot.feature_id;
                }
            }
            std::cerr<<std::setprecision(17)<<"SHADOW,"<<tick_+1<<','<<substep<<','<<id
                <<','<<stock<<','<<omitted<<','<<best<<','
                <<(best_feature==std::numeric_limits<std::uint64_t>::max()?-1LL:
                    static_cast<long long>(best_feature&~(std::uint64_t{1}<<63)))
                <<','<<tries<<','<<admissible<<'\\n';
        }
'''
(out/'world.cpp').write_text('#include "shadow.hpp"\n'+s[:a]+q+s[b:])
