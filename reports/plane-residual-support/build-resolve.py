import sys
from pathlib import Path
out=Path(sys.argv[1])
header=(out/'census.hpp').read_text()
(out/'resolve.hpp').write_text(header.replace('unsigned stock_count;','unsigned stock_count; std::vector<voxics::Contact> missing;'))
plane=(out/'plane.cpp').read_text().replace('"census.hpp"','"resolve.hpp"')
old='''            if(omitted && chosen.separation>=0)
                census::pending.insert_or_assign(census::watched_body,
                    census::Pending{chosen,plane_is_a,manifold.count});'''
new='''            if(omitted && chosen.separation>=0) {
                std::vector<Contact> missing;
                for(const auto& raw:candidates) {
                    if(raw.separation>=0)continue;
                    bool has=false;
                    for(unsigned j=0;j<manifold.count;++j)
                        has|=manifold.contacts[j].feature_id==raw.feature_id;
                    if(!has)missing.push_back(raw);
                }
                missing.push_back(chosen);
                if(missing.size()+manifold.count<=4)
                    census::pending.insert_or_assign(census::watched_body,
                        census::Pending{chosen,plane_is_a,manifold.count,std::move(missing)});
            }'''
assert plane.count(old)==1
(out/'plane-resolve.cpp').write_text(plane.replace(old,new))
s=(out/'world.cpp').read_text().replace('"census.hpp"','"resolve.hpp"')
a=s.index('        // Exactly one warm application per substep.')
b=s.index('        std::map<ContactKey,CachedImpulse> next_impulses;',a)
stock=s[a:s.index('        if(!census::pending.empty())',a)]
# Make the native contact solver callable for either the full stock rows
# or one isolated pair. Stock passes and row order do not change.
stock=stock.replace('constraints','rows')
q='''        const auto applyVelocityPasses=[&](std::vector<Constraint>& rows) {
'''+stock+'''        };
        struct Saved { Vec3 v,w; };
        std::map<BodyId,Saved> starting;
        for(const auto& [id,witness]:census::pending) {
            const auto& body=bodies_[id];
            if(!body.sleeping)starting[id]={body.linear_velocity,body.angular_velocity};
        }
        applyVelocityPasses(constraints);
        for(const auto& [id,initial]:starting) {
            const auto& witness=census::pending.at(id);
            auto& d=bodies_[id];
            std::vector<Constraint> pair;
            bool isolated=true;
            for(const auto& row:constraints) {
                if(row.key.a!=id && row.key.b!=id) continue;
                if(row.contact.kind!=ContactKind::InfinitePlane){isolated=false;break;}
                pair.push_back(row);
            }
            if(!isolated || pair.empty() || pair.size()+witness.missing.size()>4)continue;
            const auto& near=witness.contact;
            const Vec3 n=witness.plane_a?-near.normal:near.normal;
            const Vec3 arm=rotate(d.orientation,(witness.plane_a?near.local_b:near.local_a)-d.local_com);
            if(!(dot(d.linear_velocity+cross(d.angular_velocity,arm),n)+near.separation/h<0))continue;
            const auto ka=pair[0].key.a,kb=pair[0].key.b;
            const auto& a=bodies_[ka];const auto& b=bodies_[kb];
            const double margin=pair[0].margin;
            const double unit=d.map.voxelSize();
            ContactManifold manifold;
            for(const auto& row:pair)manifold.contacts[manifold.count++]=row.contact;
            for(const auto& row:witness.missing)manifold.contacts[manifold.count++]=row;
            std::vector<CachedContact> previous;
            const ContactKey lower{a.id,b.id,0,0,0,ContactKind::QuantizedSdf};
            for(auto old=solved_impulses.lower_bound(lower);old!=solved_impulses.end()
                && old->first.a==a.id && old->first.b==b.id;++old)
                previous.push_back({old->first,old->second});
            const ContactKey key{a.id,b.id,a.map.revision(),b.map.revision(),0,ContactKind::QuantizedSdf};
            const auto matches=matchContactCache(manifold,previous,key,std::min(.25*unit,margin),margin);
            std::vector<Constraint> rebuilt;
            for(unsigned i=0;i<manifold.count;++i) {
                const auto& c=manifold.contacts[i];
                if(-c.separation>config_.max_motion_voxels_per_substep*unit)
                    throw std::runtime_error("RESOLVE_PENETRATION_DOMAIN_EXCEEDED");
                Constraint row;row.key=key;row.key.feature=c.feature_id;row.key.kind=c.kind;
                row.contact=c;row.margin=margin;row.slop=pair[0].slop;
                const Vec3 ra=rotate(a.orientation,c.local_a-a.local_com);
                const Vec3 rb=rotate(b.orientation,c.local_b-b.local_com);
                row.separation_offset=c.separation-dot(a.position-b.position+ra-rb,c.normal);
                if(matches.previous[i]>=0){
                    const auto& old=previous[static_cast<std::size_t>(matches.previous[i])].impulse;
                    row.normal_impulse=old.normal_impulse;
                    row.tangent=old.tangent-c.normal*dot(old.tangent,c.normal);
                    const double limit=config_.friction*row.normal_impulse, mag=length(row.tangent);
                    if(mag>limit)row.tangent*=limit/mag;
                }
                if(substep==0 && c.separation<=margin) {
                    // Same native incoming speed, before the gravity kick.
                    const Vec3 v=initial.v-config_.gravity*h;
                    const Vec3 pd=rotate(d.orientation,(witness.plane_a?c.local_b:c.local_a)-d.local_com);
                    const Vec3 normal=witness.plane_a?-c.normal:c.normal;
                    const double vn=dot(v+cross(initial.w,pd),normal);
                    if(vn < -length(config_.gravity)*dt)row.restitution_target=-config_.restitution*vn;
                }
                rebuilt.push_back(row);
            }
            std::sort(rebuilt.begin(),rebuilt.end(),[](const Constraint& x,const Constraint& y){return x.key<y.key;});
            d.linear_velocity=initial.v;d.angular_velocity=initial.w;
            applyVelocityPasses(rebuilt);
            constraints.erase(std::remove_if(constraints.begin(),constraints.end(),[&](const Constraint& row){
                return row.key.a==ka && row.key.b==kb;
            }),constraints.end());
            constraints.insert(constraints.end(),rebuilt.begin(),rebuilt.end());
            std::sort(constraints.begin(),constraints.end(),[](const Constraint& x,const Constraint& y){return x.key<y.key;});
            for(const auto& c:witness.missing){
                discovery_penetration[a.id]=std::max(discovery_penetration[a.id],-c.separation);
                discovery_penetration[b.id]=std::max(discovery_penetration[b.id],-c.separation);
            }
            std::cerr<<"RESOLVE,"<<tick_+1<<','<<substep<<','<<id<<','<<rebuilt.size()<<'\\n';
        }
'''
(out/'world-resolve.cpp').write_text(s[:a]+q+s[b:])
