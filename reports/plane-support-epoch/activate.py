"""Opt-in scratch trial: entirely before live velocity application."""
from pathlib import Path
import sys
src,out=map(Path,sys.argv[1:])
s=src.read_text()
def patch(a,b):
    global s
    assert s.count(a)==1,a
    s=s.replace(a,b)
patch('        applyVelocityPasses(constraints);','')
patch('            std::vector<std::uint64_t> selected;', '''            std::vector<std::uint64_t> selected;
            std::vector<Constraint> stock_rows;''')
patch('                selected.push_back(row.contact.feature_id);','                selected.push_back(row.contact.feature_id);stock_rows.push_back(row);')
patch('            const double omitted=minimum(d.linear_velocity,d.angular_velocity,true);','''            if(raw_voxel_neighbors[id]!=0)continue;
            if(std::count_if(witness.raw.begin(),witness.raw.end(),
                [](const auto& c){return c.separation<0;})!=3)continue;
            unsigned old=0,loaded=0;
            const ContactKey key_floor{a.id,b.id,0,0,0,ContactKind::QuantizedSdf};
            for(auto it=solved_impulses.lower_bound(key_floor);it!=solved_impulses.end() &&
                it->first.a==a.id && it->first.b==b.id;++it)if(it->first.revision_a==a.map.revision() &&
                it->first.revision_b==b.map.revision() && it->first.kind==ContactKind::InfinitePlane) {
                ++old;loaded+=it->second.normal_impulse>0;
            }
            if(old!=4 || loaded!=4)continue;
            Body stock_a=a,stock_b=b;
            const Body& projected=witness.plane_a?stock_b:stock_a;
            applyVelocityPasses(stock_rows,&stock_a,&stock_b);
            const double omitted=minimum(projected.linear_velocity,projected.angular_velocity,true);''')
patch('            const double stock=minimum(d.linear_velocity,d.angular_velocity,false);','            const double stock=minimum(projected.linear_velocity,projected.angular_velocity,false);')
patch('            unsigned tries=0, admissible=0;','''            unsigned tries=0, admissible=0;
            std::vector<Constraint> chosen_rows;''')
patch('                applyVelocityPasses(rebuilt,&copy_a,&copy_b);','''                auto solved=rebuilt;
                applyVelocityPasses(solved,&copy_a,&copy_b);''')
patch('!std::all_of(rebuilt.begin(),rebuilt.end(),','!std::all_of(solved.begin(),solved.end(),')
patch('                    best=score;best_feature=slot.feature_id;','                    best=score;best_feature=slot.feature_id;chosen_rows=std::move(rebuilt);')
patch('            std::cerr<<std::setprecision(17)<<"SHADOW,"','''            if(!chosen_rows.empty()) {
                const auto ka=a.id,kb=b.id;
                constraints.erase(std::remove_if(constraints.begin(),constraints.end(),[&](const auto& c){
                    return c.key.a==ka && c.key.b==kb;
                }),constraints.end());
                constraints.insert(constraints.end(),chosen_rows.begin(),chosen_rows.end());
                std::sort(constraints.begin(),constraints.end(),[](const auto& x,const auto& y){return x.key<y.key;});
                for(const auto& c:chosen_rows) {
                    discovery_penetration[ka]=std::max(discovery_penetration[ka],-c.contact.separation);
                    discovery_penetration[kb]=std::max(discovery_penetration[kb],-c.contact.separation);
                }
            }
            std::cerr<<std::setprecision(17)<<"PREFLIGHT,"''')
patch('        std::map<ContactKey,CachedImpulse> next_impulses;', '''        applyVelocityPasses(constraints);
        std::map<ContactKey,CachedImpulse> next_impulses;''')
out.write_text(s)
