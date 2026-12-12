#!/usr/bin/env python3
"""Output currently closed, rooted dynamic component captures, without response."""
from hashlib import sha256
from pathlib import Path

source = (Path(__file__).resolve().parents[2]/"src/world.cpp").read_bytes()
if sha256(source).hexdigest() != "95b4d9cee43eb5d7e5caf96a4921f1f5bf56da3b2d13842115012a44e01d97a7":
    raise SystemExit("re-audit pre-reaction exposure site")
source = source.decode("ascii")
marker = "        solveVelocities(constraints,"
if source.count(marker) != 1:
    raise SystemExit("ambiguous velocity site")

print("#include <iomanip>\n#include <iostream>")
print(source.replace(marker, r"""
        {
            UnionFind graph(bodies_.size());
            for(const auto& c:constraints)
                if(!bodies_[c.key.a].is_static && !bodies_[c.key.b].is_static)graph.join(c.key.a,c.key.b);
            std::map<std::size_t,std::vector<const Constraint*>> groups;
            for(const auto& c:constraints)
                groups[graph.root(bodies_[c.key.a].is_static?c.key.b:c.key.a)].push_back(&c);
            const auto vec=[](Vec3 x){std::clog<<','<<x.x<<','<<x.y<<','<<x.z;};
            std::clog<<std::setprecision(17)<<"S,"<<tick_+1<<','<<substep<<','<<groups.size()<<'\n';
            for(const auto& [root,points]:groups) {
                bool closed=true;
                unsigned edges=0;
                std::pair<BodyId,BodyId> old{};
                std::set<BodyId> moving,fixed;
                for(const auto* p:points) {
                    const std::pair pair{p->key.a,p->key.b};
                    if(pair!=old) {old=pair;++edges;}
                    for(auto id:{pair.first,pair.second})
                        (bodies_[id].is_static?fixed:moving).insert(id);
                    if(p->contact.separation>0 || p->restitution_target!=0)closed=false;
                }
                const bool record=closed && fixed.size()==1 && edges==moving.size();
                std::clog<<"C,"<<moving.size()<<','<<fixed.size()<<','<<edges<<','<<points.size()
                         <<','<<closed<<','<<record;
                for(auto id:moving)std::clog<<','<<id;
                std::clog<<'\n';
                if(!record)continue;
                if(*fixed.begin()!=0 || config_.friction!=.7)
                    throw std::runtime_error("nonstandard balance fixture");
                for(auto id:moving) {
                    const auto& b=bodies_[id];
                    const auto R=rotationMatrix(b.orientation);
                    std::clog<<"B,"<<id<<','<<b.mass;
                    vec(b.linear_velocity);vec(b.angular_velocity);
                    vec((R*b.inertia_local*transpose(R))*b.angular_velocity);
                    std::clog<<','<<b.sleep_timer<<'\n';
                }
                for(const auto* p:points) {
                    const auto& a=bodies_[p->key.a];const auto& b=bodies_[p->key.b];
                    std::clog<<"R,"<<a.id<<','<<b.id<<','<<p->contact.separation;
                    vec(p->contact.normal);vec(rotate(a.orientation,p->contact.local_a-a.local_com));
                    vec(rotate(b.orientation,p->contact.local_b-b.local_com));
                    vec(p->tangent);std::clog<<','<<p->normal_impulse<<'\n';
                }
            }
        }
"""+marker), end="")
