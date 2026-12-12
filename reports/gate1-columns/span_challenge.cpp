// Independent prior lookup through the compiled World matcher. Exercise
// missing queries, nonconsecutive keys, mixed revisions and maximum sizes.
#include "prior_span.hpp"
#include "front_oracle.hpp"

int main()try {
    Rng g{0x3ac9f29U};
    Word valid=0,exceptions=0,missed=0,hit=0,stale=0,member=0,absent=0,tamper=0;
    for(unsigned t=0;t<4096;++t) {
        std::map<ContactKey,CachedImpulse> original;
        std::set<Link> queries;
        for(BodyId a=0;a<15;++a)for(BodyId b=a+1;b<16;++b) {
            if(t && (t==1 || (g.next()&3)))queries.insert({a,b});
            unsigned count=(t%16==0?0:g.next()%10);
            for(unsigned j=0;j<count;++j) {
                const bool previous=g.next()%7==0;
                ContactKey k{a,b,7u+previous,2u,std::uint64_t(j*3+1),
                    g.next()%10==0?ContactKind::InfinitePlane:ContactKind::QuantizedSdf};
                stale+=previous;
                CachedImpulse v{g.next()%8==0?Vec3{0,0,1}:Vec3{0,1,0},{0,0,0},
                                   g.next()%64==0?-1.:1.,{.001*(int(g.next()%9)-4),0,0},{0,.002,0}};
                original.emplace(k,v);
            }
        }
        const RowMap ordered(original);
        std::vector<Link> links(queries.begin(),queries.end());
        auto regions=fixed_sweeps::priorSpans(ordered,links);
        demand(regions.size()==queries.size(),"span count");
        for(BodyId a=0;a<15;++a)for(BodyId b=a+1;b<16;++b) {
            const bool in=std::binary_search(links.begin(),links.end(),Link{a,b});
            demand(in==queries.contains({a,b}),"query membership");
            if(in)++member;else ++absent;
        }
        for(std::size_t i=0;i<links.size();++i) {
            const auto [a,b]=links[i];
            const ContactKey key{a,b,7,2,0,ContactKind::QuantizedSdf};
            const Old::Key canonical{a,b,7,2,0,ContactKind::QuantizedSdf};
            std::vector<Old::Prior> copied;
            for(auto old=original.lower_bound({a,b,0,0,0,ContactKind::QuantizedSdf});
                old!=original.end() && old->first.a==a && old->first.b==b;++old) {
                const auto& [k,v]=*old;
                demand(copied.size()<regions[i].size(),"short view");
                const auto prior=regions[i][copied.size()];
                demand(prp_rows::encodeKey(prior.key)==prp_rows::encodeKey(k) &&
                       prior.impulse.local_a==v.local_a && prior.impulse.local_b==v.local_b &&
                       prior.impulse.normal==v.normal && prior.impulse.tangent==v.tangent &&
                       prior.impulse.normal_impulse==v.normal_impulse,"history view");
                copied.push_back({{a,b,k.revision_a,k.revision_b,k.feature,k.kind},v});
            }
            demand(copied.size()==regions[i].size(),"range length");
            ContactManifold current;
            current.count=g.next()%9;
            for(unsigned j=0;j<current.count;++j) {
                auto& c=current.contacts[j];
                c.normal={0,1,0};c.feature_id=g.next()%26;c.separation=g.next()%7?-.002:.006;
                c.local_a={.001*(int(g.next()%9)-4),0,0};c.local_b={0,.002,0};
            }
            CacheMatches x,y;
            const auto r=outcome([&]{return Old::match(current,copied,canonical,.005,.005);},x);
            const auto v=outcome([&]{return matchContactCache(current,regions[i],key,.005,.005);},y);
            demand(r==v,"error mismatch");
            if(!r.empty()) {++exceptions;continue;}
            demand(equal(x,y),"cache correspondence");
            for(unsigned j=0;j<current.count;++j) {
                if(x.previous[j]<0)++missed;else ++hit;
            }
            ++valid;
            y.previous[t%8]^=1;
            tamper+=!equal(x,y);
        }
    }
    demand(member+absent==4096*120 && member==valid+exceptions && hit && missed && stale &&
           absent && exceptions && valid==tamper,"inadequate coverage");
    std::cout<<"member="<<member<<" absent="<<absent<<" valid="<<valid<<" invalid="<<exceptions
             <<" stale="<<stale<<" hits="<<hit<<" misses="<<missed<<" detected="<<tamper<<'\n';
} catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}
