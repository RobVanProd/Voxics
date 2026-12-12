#!/usr/bin/env python3
"""Read-only trigger exposure immediately before the stock velocity solve."""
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
        // All data here are known before any warm or new impulse at this
        // substep. No new contact query and no feedback into World state.
        {
            UnionFind graph(bodies_.size());
            for(const auto& c:constraints)if(!bodies_[c.key.a].is_static && !bodies_[c.key.b].is_static)
                graph.join(c.key.a,c.key.b);
            const auto group=[&](const auto& c) {
                return graph.root(bodies_[c.key.a].is_static?c.key.b:c.key.a);
            };
            std::size_t groups=0,positive=0,near=0,cold=0;
            for(std::size_t i=0,j;i<constraints.size();i=j) {
                auto& k=constraints[i].key;
                const auto& a=bodies_[k.a]; const auto& b=bodies_[k.b];
                j=i+1;
                while(j<constraints.size() && constraints[j].key.a==k.a && constraints[j].key.b==k.b)++j;
                if(a.is_static||b.is_static)continue;
                ++groups;
                if(j-i!=4)continue;
                const auto first=constraints.begin()+static_cast<std::ptrdiff_t>(i);
                const auto last=constraints.begin()+static_cast<std::ptrdiff_t>(j);
                if(!std::all_of(first,last,[](const auto& c){return c.contact.separation>0;}))continue;
                ++positive;
                if(!std::all_of(first,last,[](const auto& c){return c.contact.separation<=c.margin;}))continue;
                ++near;
                if(!std::all_of(first,last,[](const auto& c){return c.normal_impulse==0;}))continue;
                ++cold;
                unsigned closing=0;
                double min_v=1e20,max_v=-1e20;
                for(auto it=first;it!=last;++it) {
                    const auto& c=it->contact;
                    const auto ra=rotate(a.orientation,c.local_a-a.local_com);
                    const auto rb=rotate(b.orientation,c.local_b-b.local_com);
                    const auto demand=-dot(relativeVelocity(a,b,ra,rb),c.normal)-c.separation/h;
                    closing+=demand>0; min_v=std::min(min_v,demand); max_v=std::max(max_v,demand);
                }
                if(!closing)continue;
                unsigned prior=0,loaded=0;
                double old_load=0;
                const ContactKey lower{k.a,k.b,0,0,0,ContactKind::QuantizedSdf};
                for(auto old=solved_impulses.lower_bound(lower);old!=solved_impulses.end()
                    && old->first.a==k.a && old->first.b==k.b;++old) {
                    if(old->first.revision_a!=k.revision_a || old->first.revision_b!=k.revision_b)continue;
                    ++prior;
                    loaded+=old->second.normal_impulse>0;
                    old_load+=old->second.normal_impulse;
                }
                unsigned support=0,rows=0;
                for(const auto& c:constraints)if(group(c)==group(*first)) {
                    ++rows;
                    support+=bodies_[c.key.a].is_static||bodies_[c.key.b].is_static;
                }
                std::clog<<std::setprecision(17)<<"E,"<<tick_+1<<','<<substep<<','<<k.a<<','<<k.b
                         <<','<<closing<<','<<min_v<<','<<max_v<<','<<prior<<','<<loaded<<','<<old_load
                         <<','<<support<<','<<rows;
                for(const auto& body:bodies_)if(!body.is_static && graph.root(body.id)==group(*first))
                    std::clog<<','<<body.id;
                std::clog<<'\n';
            }
            std::clog<<"T,"<<tick_+1<<','<<substep<<','<<groups<<','<<positive<<','<<near<<','<<cold<<'\n';
        }
"""+marker), end="")
