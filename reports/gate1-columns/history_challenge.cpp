// Independent two-pass map oracle, unchanged revision/sleep predicates.
// No engine, locks, broad phase or altered World trajectory.
#include "ordered_history.hpp"
#include "row_tape.hpp"
#include <iostream>
#include <set>

namespace {
using namespace prp_rows;
struct Value {
    Vec3 normal,tangent;
    double normal_impulse;
    Vec3 local_a,local_b;
    auto packed()const {
        return std::array<Word,13>{bits(normal.x),bits(normal.y),bits(normal.z),
            bits(tangent.x),bits(tangent.y),bits(tangent.z),bits(normal_impulse),
            bits(local_a.x),bits(local_a.y),bits(local_a.z),bits(local_b.x),bits(local_b.y),bits(local_b.z)};
    }
};
using Map=std::map<Key,Value>;
using Flat=fixed_sweeps::OrderedHistory<Key,Value>;
using Links=std::set<std::pair<BodyId,BodyId>>;
using Rows=std::vector<Row>;
struct Rng {
    unsigned x=0xa5bad379;
    unsigned operator()(){x^=x<<13;x^=x>>17;x^=x<<5;return x;}
    double number(){return (*this)()&1?1.+(*this)()/4294967296.:-0.;}
    Vec3 vector(){return {number(),number(),number()};}
};
struct Study {
    Rng gen;
    Word exact{},bad{},lookups{},stale{},query{},moving{},equal{},beyond{},carried{};
    void challenge(unsigned k) {
        constexpr unsigned count=12;
        std::array<bool,count> fixed{},quiet{};
        for(unsigned i=0;i<count;++i) {
            fixed[i]=i==0 || gen()%9==0;
            quiet[i]=gen()&1;
        }
        Links queried;
        Map previous;
        Rows rows;
        for(unsigned a=0;a<count;++a)for(unsigned b=a+1;b<count;++b) {
            if(gen()%4)continue;
            if(gen()%3==0)queried.emplace(a,b);
            const auto size=gen()%9;
            for(unsigned i=0;i<size;++i) {
                const Key key{a,b,1,1,Word(i),static_cast<ContactKind>(gen()%3)};
                if(gen()%3) {
                    auto old=key;
                    old.revision_a+=gen()%9==0;
                    old.revision_b+=gen()%6==0;
                    previous.emplace(old,Value{gen.vector(),gen.vector(),gen.number(),gen.vector(),gen.vector()});
                }
                if(gen()%4==0)continue;
                Row r;r.key=key;
                r.contact.local_a=gen.vector();r.contact.local_b=gen.vector();
                r.contact.normal=gen.vector();r.tangent=gen.vector();r.normal_impulse=gen.number();
                r.margin=.005;
                switch(gen()%4) {
                case 0:r.contact.separation=r.margin;++equal;break;
                case 1:r.contact.separation=std::nextafter(r.margin,1.);++beyond;break;
                case 2:r.contact.separation=std::nextafter(r.margin,0.);break;
                default:r.contact.separation=-.003;
                }
                rows.push_back(r);
            }
        }
        if(k%3==0)for(auto& r:rows)queried.emplace(r.key.a,r.key.b);
        if(k%19==0 && !rows.empty()) {rows.back().contact.separation=-.1;rows.push_back(rows.back());}
        Map expected;Links impulse;
        for(auto& [id,entry]:previous) {
            if(id.revision_a!=1 || id.revision_b!=1){++stale;continue;}
            if(queried.contains({id.a,id.b})){++query;continue;}
            if((!fixed[id.a]&&!quiet[id.a])||(!fixed[id.b]&&!quiet[id.b])){++moving;continue;}
            expected.emplace(id,entry);++carried;
        }
        bool invalid=false;
        for(const auto& r:rows) {
            if(r.contact.separation<=r.margin && !expected.emplace(r.key,Value{
                r.contact.normal,r.tangent,r.normal_impulse,r.contact.local_a,r.contact.local_b}).second) {
                invalid=true;break;
            }
            if(!fixed[r.key.a] && !fixed[r.key.b] && r.normal_impulse>0)impulse.emplace(r.key.a,r.key.b);
        }
        const auto compare=[&](const auto& map,const auto& oracle) {
            demand(map.size()==oracle.size(),"size mismatch");
            auto i=map.begin();
            for(const auto& [key,val]:oracle) {
                demand(i->first==key && i->second.packed()==val.packed(),"order/value mismatch");++i;
                auto q=key;
                for(unsigned j=0;j<3;++j) {
                    const auto l=map.lower_bound(q),r=oracle.lower_bound(q);
                    demand(l==map.end()?r==oracle.end():r!=oracle.end() && l->first==r->first,
                           "range mismatch");
                    ++lookups;q.feature+=j*100000+1;
                }
            }
        };
        const auto test=[&](auto map) {
            Links got;
            compare(map,previous);
            const auto retain=[&](const auto& k) {
                return (fixed[k.a]||quiet[k.a]) && (fixed[k.b]||quiet[k.b]) &&
                   !queried.contains({k.a,k.b}) && k.revision_a==1 && k.revision_b==1;
            };
            const auto observe=[&](const auto& c) {
                if(!fixed[c.key.a] && !fixed[c.key.b] && c.normal_impulse>0)got.emplace(c.key.a,c.key.b);
            };
            bool rejected=false;
            try {fixed_sweeps::advance(map,rows,retain,observe);}
            catch(const std::runtime_error& e) {
                demand(std::string_view(e.what())=="DUPLICATE_CONTACT_CACHE_FEATURE","wrong exception");
                rejected=true;
            }
            demand(got==impulse && invalid==rejected,"link or failure mismatch");
            compare(map,rejected?previous:expected);
        };
        test(Flat(previous));test(previous);
        ++(invalid?bad:exact);
    }
};
}
int main()try {
    Study s;
    for(unsigned i=0;i<4096;++i)s.challenge(i);
    Flat f;
    f.emplace_hint(f.end(),Key{0,1,1,1,3},Value{});
    bool caught=false;
    try {f.emplace_hint(f.end(),Key{0,1,1,1,2},Value{});}
    catch(const std::runtime_error& e){caught=std::string_view(e.what())=="UNORDERED_CONTACT_HISTORY";}
    demand(caught && s.exact && s.bad && s.carried && s.stale && s.query && s.moving && s.equal && s.beyond,
           "missing control");
    std::cout<<"pass="<<s.exact<<" duplicates="<<s.bad<<" lookups="<<s.lookups<<" stale="<<s.stale
             <<" queried="<<s.query<<" awake="<<s.moving<<" retained="<<s.carried<<" equality="<<s.equal
             <<" next="<<s.beyond<<" unordered=1\n";
} catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}
