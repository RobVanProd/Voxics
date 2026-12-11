import sys
from pathlib import Path
out=Path(sys.argv[1])
s=(out/'world.cpp').read_text()
a='''                std::cerr.precision(17);
                std::cerr<<"CENSUS,"<<tick_+1<<','<<substep<<','<<id<<','<<(c.feature_id & ~(std::uint64_t{1}<<63))
                    <<','<<witness.stock_count<<','<<dynamic_rows<<','<<loaded_dynamic_rows
                    <<','<<c.separation<<','<<speed<<','<<slack<<','<<slack*h<<'\\n';'''
b='''                // Scratch candidate, floor-only component and an existing
                // row slot. Leave stock impulses and tangents unmodified.
                if(dynamic_rows || floor_rows>=4 || !(slack<0))continue;
                const Vec3 j=cross(arm,n);
                const Vec3 response=inverse_inertia[id]*j;
                const double k=b.inv_mass+dot(j,response);
                if(!(k>0) || !std::isfinite(k))continue;
                const double delta=-slack/k;
                bool preserve=true;
                for(const auto& old:constraints) {
                    if(old.key.a!=id && old.key.b!=id)continue;
                    if(old.contact.kind!=ContactKind::InfinitePlane){preserve=false;break;}
                    const bool dyn_a=old.key.a==id;
                    const auto normal=dyn_a?old.contact.normal:-old.contact.normal;
                    const auto local=dyn_a?old.contact.local_a:old.contact.local_b;
                    const auto lever=rotate(b.orientation,local-b.local_com);
                    // Never increase the closing speed of a stock row.
                    if(dot(normal,n*b.inv_mass+cross(response,lever))<0) {preserve=false;break;}
                }
                if(!preserve)continue;
                auto& dynamic=bodies_[id];
                dynamic.linear_velocity+=n*(delta*b.inv_mass);
                dynamic.angular_velocity+=response*delta;
                // This one unilateral projected response has no friction or
                // cache entry; the existing stock solver owns those rows.
                std::cerr<<"SUPPLEMENT,"<<tick_+1<<','<<substep<<','<<id<<','
                    <<(c.feature_id & ~(std::uint64_t{1}<<63))<<','<<delta<<'\\n';'''
assert s.count(a)==1
(out/'world-supplement.cpp').write_text(s.replace(a,b))
