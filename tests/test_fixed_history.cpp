// Header-only exercise of both native cache policies. No World step required.
#include "../src/research/fixed/tick_history.hpp"
#include "voxics/collision.hpp"
#include <array>
#include <bit>
#include <cmath>
#include <compare>
#include <cstdint>
#include <iostream>
#include <string_view>

namespace {
using namespace voxics;
using Word=std::uint64_t;
void check(bool ok,const char* why){if(!ok)throw std::runtime_error(why);}
template<class F> void rejects(F f,std::string_view reason){
    try{f();}catch(const std::runtime_error& e){check(e.what()==reason,"wrong rejection");return;}
    throw std::runtime_error("accepted invalid input");
}
struct Link {
    unsigned a,b;
    auto operator<=>(const Link&)const=default;
};
struct Key {
    unsigned a{},b{},revision_a{},revision_b{},feature{};
    ContactKind kind{};
    auto operator<=>(const Key&)const=default;
    Link pair()const{return {a,b};}
};
struct Value {
    Vec3 n,t;
    double impulse;
    Vec3 a,b;
    auto words()const {
        const auto word=[](double x){return std::bit_cast<Word>(x);};
        return std::array{word(n.x),word(n.y),word(n.z),word(t.x),word(t.y),word(t.z),
                          word(impulse),word(a.x),word(a.y),word(a.z),word(b.x),word(b.y),word(b.z)};
    }
};
struct Prior {Key key;Value impulse;};
struct Row {
    Key key{};
    Contact contact{};
    Vec3 tangent{};
    double normal_impulse{},margin{.005};
    Value value()const{return {contact.normal,tangent,normal_impulse,contact.local_a,contact.local_b};}
};
using Map=std::map<Key,Value>;
using Rows=std::vector<Row>;
template<bool flat> using History=fixed_work::TickHistory<flat,Key,Value,Prior,Link>;
struct Rng {
    unsigned x;
    unsigned operator()(){x^=x<<13;x^=x>>17;x^=x<<5;return x;}
    double number(){return (*this)()&1?1.+(*this)()/4294967296.:-0.;}
    Vec3 vec(){return {number(),number(),number()};}
    Value value(){return {vec(),vec(),number(),vec(),vec()};}
};

void compare(const auto& data,const Map& ref) {
    check(data.size()==ref.size(),"bad cache count");
    auto actual=data.begin();
    for(const auto& [k,v]:ref) {
        check(actual->first==k && actual->second.words()==v.words(),"bad entry or order");
        const auto id=data.lower_bound(k);
        check(id==actual,"bad lower bound");
        ++actual;
    }
}
struct Counts {
    std::size_t lookups{},prior{},stale{},retained{},empty{},at_margin{},beyond{},excluded{};
};
void run(unsigned trial,Counts& stats) {
    constexpr unsigned n=12;
    Rng rng{trial+0x94a15c27U};
    std::array<unsigned,n> revision{};
    Map expected;
    for(unsigned a=0;a<n;++a)for(unsigned b=a+1;b<n;++b)
        if(trial%16 && rng()%3==0)expected.emplace(Key{a,b,0,0,0},rng.value());
    History<false> original(expected);
    History<true> fixed(expected);
    for(unsigned t=0;t<8;++t) {
        std::array<bool,n> quiet{};
        for(unsigned i=0;i<n;++i){quiet[i]=!i || (rng()&1);revision[i]+=rng()%8==0;}
        Rows rows;
        std::set<Link> queries;
        for(unsigned a=0;a<n;++a)for(unsigned b=a+1;b<n;++b) {
            if((t==0 && trial%16==0) || (t!=1 && rng()%3))continue;
            queries.insert({a,b});
            const unsigned count=(quiet[a]&&quiet[b])?0:rng()%9;
            for(unsigned j=0;j<count;++j) {
                auto& r=rows.emplace_back();
                r.key={a,b,revision[a],revision[b],3*j,static_cast<ContactKind>(rng()%3)};
                r.contact.normal=rng.vec();r.contact.local_a=rng.vec();r.contact.local_b=rng.vec();
                r.tangent=rng.vec();r.normal_impulse=rng.number();
                switch(rng()%4){
                case 0:r.contact.separation=r.margin;++stats.at_margin;break;
                case 1:r.contact.separation=std::nextafter(r.margin,1.);++stats.beyond;break;
                case 2:r.contact.separation=std::nextafter(r.margin,0.);break;
                default:r.contact.separation=-.003;
                }
            }
        }

        // Two independent map passes, with current revisions and sleep
        // held outside the tested policy. Old queried keys never survive.
        Map next;
        for(const auto& [k,v]:expected) {
            if(k.revision_a!=revision[k.a]||k.revision_b!=revision[k.b]){++stats.stale;continue;}
            if(queries.contains(k.pair())){++stats.excluded;continue;}
            if(quiet[k.a]&&quiet[k.b]){next.emplace(k,v);++stats.retained;}
        }
        for(const auto& r:rows)if(r.contact.separation<=r.margin)
            check(next.emplace(r.key,r.value()).second,"invalid oracle");
        const auto test=[&]<bool flat>(History<flat>& cache) {
            compare(cache.solved(),expected);
            std::vector<Link> pairs(queries.begin(),queries.end());
            const auto count=pairs.size();
            {
                const auto index=cache.prepare(pairs);
                for(std::size_t i=0;i<pairs.size();++i) {
                    const Link q=pairs[i];
                    const Key k{q.a,q.b};
                    const auto view=index.previous(i,k);
                    auto at=index.first(i,k);
                    std::size_t used=0;
                    for(auto it=expected.lower_bound(k);it!=expected.end()&&it->first.pair()==q;++it) {
                        check(at!=cache.solved().end() && at->first==it->first &&
                              at->second.words()==it->second.words(),"start lookup");
                        check(used<view.size() && view[used].key==it->first &&
                              view[used].impulse.words()==it->second.words(),"span lookup");
                        ++at;++used;
                    }
                    check(used==view.size(),"extra prior");
                    if constexpr(flat){++stats.lookups;stats.prior+=used;stats.empty+=!used;}
                    cache.mark(q);
                }
            }
            cache.finish(std::move(pairs));
            for(unsigned a=0;a<n;++a)for(unsigned b=a+1;b<n;++b)
                check(cache.queried({a,b})==queries.contains({a,b}),"membership");
            std::size_t observed=0;
            const auto retain=[&](const Key& k){
                return quiet[k.a] && quiet[k.b] && !cache.queried(k.pair()) &&
                       k.revision_a==revision[k.a] && k.revision_b==revision[k.b];
            };
            cache.advance(rows,retain,[&](const auto& c){check(&c==&rows.at(observed++),"observe order");});
            check(observed==rows.size(),"row accounting");
            compare(cache.solved(),next);
            if constexpr(flat) {
                const auto slots=(2*expected.size()+rows.size())*sizeof(std::pair<Key,Value>);
                check(cache.peakBytes()>=slots+count*sizeof(Link),"unreported simultaneous buffers");
            } else check(!cache.peakBytes(),"extra baseline capacity");
        };
        test(original);test(fixed);
        expected=std::move(next);
    }
}

void corruptions() {
    const Map seed{{Key{1,2},Value{}}};
    History<true> cache(seed);
    const auto yes=[](const Key&){return true;};
    const auto no=[](const Key&){return false;};
    const auto ignore=[](const auto&){};
    const std::vector<Link> links{{0,1},{1,2}};
    const auto index=cache.prepare(links);
    rejects([&]{(void)index.first(0,Key{1,2});},"MISMATCHED_CONTACT_PAIR_INDEX");
    rejects([&]{(void)index.previous(2,Key{1,2});},"MISMATCHED_CONTACT_PAIR_INDEX");
    const std::vector<Link> reversed{{1,2},{0,1}},duplicate{{1,2},{1,2}};
    rejects([&]{cache.prepare(reversed);},"UNORDERED_CONTACT_PAIRS");
    rejects([&]{cache.prepare(duplicate);},"UNORDERED_CONTACT_PAIRS");
    Rows rows(2);rows[0].key={1,2};rows[1].key={1,2};
    rejects([&]{cache.advance(rows,no,ignore);},"DUPLICATE_CONTACT_CACHE_FEATURE");
    compare(cache.solved(),seed);
    rejects([&]{cache.advance(rows,yes,ignore);},"DUPLICATE_CONTACT_CACHE_FEATURE");
    compare(cache.solved(),seed);
    rows[1].key={0,1};
    rejects([&]{cache.advance(rows,no,ignore);},"UNORDERED_CONTACT_HISTORY");
    compare(cache.solved(),seed);
}
}
int main()try {
    Counts c{};
    for(unsigned trial=0;trial<1024;++trial)run(trial,c);
    corruptions();
    check(c.lookups && c.prior && c.stale && c.retained && c.empty && c.at_margin && c.beyond && c.excluded,
          "missing coverage");
    std::cout<<"PASS fixed_history rounds 8192 lookups "<<c.lookups<<" prior "<<c.prior
             <<" stale "<<c.stale<<" retained "<<c.retained<<" empty "<<c.empty
             <<" equal "<<c.at_margin<<" beyond "<<c.beyond<<" queried "<<c.excluded<<" corruptions 7\n";
} catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}
