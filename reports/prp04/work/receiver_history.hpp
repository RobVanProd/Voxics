#pragma once
// Detached upper screen. Deliberately looks at the answer after all query
// clocks have finished. Never installed in the engine; not a predictive rule.
#include "pair_tape.hpp"
#include <algorithm>
#include <array>
#include <iostream>
#include <map>
#include <span>
#include <string_view>
#include <utility>
#include <vector>
namespace history_screen {
using namespace prp_tape;
using Seq=std::vector<Witness>;
using Names=std::vector<Word>;

inline Names ids(std::span<const Witness> rows) {
    Names out;
    out.reserve(rows.size());
    for(auto& x:rows)out.push_back(x[10]);
    return out;
}
inline bool subset(const Names& small,const Names& big) {
    // Upper screen allows cloning a single name. Ignores multiplicity, sign,
    // source point, coordinates, target, normals, ties and changed ordering.
    for(auto key:small)if(std::find(big.begin(),big.end(),key)==big.end())return false;
    return true;
}
inline bool sameSet(Names a,Names b){
    std::sort(a.begin(),a.end());std::sort(b.begin(),b.end());
    return a==b;
}
inline bool seenBefore(const Witness& row,const Seq& previous) {
    return std::find(previous.begin(),previous.end(),row)!=previous.end();
}
// Keep the same fourteen normal choices and first-wins tie as manifold.cpp.
inline int group(const Witness& row,double priority) {
    constexpr double c=0.57735026918962576451;
    constexpr std::array<Vec3,14> dirs={{
        {1,0,0},{-1,0,0},{0,1,0},{0,-1,0},{0,0,1},{0,0,-1},
        {c,c,c},{c,c,-c},{c,-c,c},{c,-c,-c},
        {-c,c,c},{-c,c,-c},{-c,-c,c},{-c,-c,-c}}};
    auto normal=decode(row).normal;
    int winner=0;
    double score=dot(normal,dirs[0]);
    for(int i=1;i<14;++i) {
        const double next=dot(normal,dirs[i]);
        if(next>score){winner=i;score=next;}
    }
    const double sep=value(row[9]);
    return 3*winner+(sep<0?0:sep<=priority?1:2);
}
inline bool fixedSource(const Witness& a,const Witness& b) {
    unsigned i=(a[10]>>63)?3:0;
    return a[10]==b[10] && a[i]==b[i] && a[i+1]==b[i+1] && a[i+2]==b[i+2];
}
inline bool stableSources(const Seq& a,const Seq& b) {
    return std::equal(a.begin(),a.end(),b.begin(),b.end(),fixedSource);
}
inline void selftest() {
    Witness row{};row[10]=5;
    auto changed=row;changed[9]^=Word(1);
    demand(!seenBefore(row,{changed}) && ids(Seq{changed})==ids(Seq{row}),"ULP not distinguished");
    changed=row;changed[10]|=Word(1)<<63;
    demand(!subset(ids(Seq{row}),ids(Seq{changed})),"wrong direction cache");
    auto point=row;point[0]^=1;
    demand(!fixedSource(row,point),"moved forward source");
    row[10]|=Word(1)<<63;point[10]=row[10];
    demand(fixedSource(row,point),"reverse target mistaken for source");
    point[3]^=1;
    demand(!fixedSource(row,point),"moved reverse source");
    demand(subset({5,5},{5}) && !sameSet({5,5},{5}) && subset({},{}) &&
           !subset({5},{}) && !subset({5,6},{5,7}) && sameSet({5,7},{7,5}),"set semantics");
}
struct History {
    unsigned age=0,last=0;
    Physical semantic{};double priority=0;
    Seq kept,raw;
    std::array<Names,4> names;
};
enum Category {All,Empty,Seen,Adjacent,Exact,SameReduced,SameRawNames,SameKeys,
               Ordered,Permuted,Last,Four,PriorRaw,Recent4RawStable,
               StableKeptSource,StableRawSource,StableSemantic,StableClasses,Template,CategoryCount};
constexpr std::array<const char*,CategoryCount> labels={
    "all","empty_reduced","seen","adjacent","exact","same_reduced","same_raw_names","same_keys",
    "ordered","permutation","last","four","prior_raw","four_and_raw_names",
    "kept_points","raw_points","key_semantics","key_classes","full_template"};
struct Cost {Word calls{},ns{};};
struct Tick {
    Cost cost[CategoryCount]{};
    Word raw{},raw_exact{},kept{},kept_exact{},kept_named{},changed_raw_on_ordered{};
    Word raw_entries{},history_entries{},pairs{};
    void add(Category c,Word dt,bool hit) {
        if(hit){++cost[c].calls;cost[c].ns+=dt;}
    }
};
inline void write(const std::vector<Call>& calls,const std::vector<Word>& costs,const std::string& dir) {
    selftest();
    std::ifstream in(dir+"/witnesses.bin",std::ios::binary);
    in.exceptions(std::ios::failbit|std::ios::badbit);
    demand(calls.size()==costs.size(),"timing coverage");
    std::array<Tick,361> ticks{};
    Word liveWords=0,liveHistory=0;
    std::map<std::pair<BodyId,BodyId>,History> latest;
    Word rawCount=0,pairCount=0;
    for(std::size_t at=0;at<calls.size();++at) {
        const auto& q=calls[at];
        demand(q.first==rawCount,"gap in witnesses");
        if(!q.a)continue;
        const Word dt=costs[at];
        ++pairCount;
        auto& t=ticks[q.tick];
        auto& prev=latest[{q.a,q.b}];
        unsigned sub=4*(q.tick-1)+q.sub;
        bool present=prev.age!=0;
        demand(!present || prev.last<sub,"history leak");
        Seq raw;raw.reserve(q.physical[0]);
        for(unsigned i=0;i<q.physical[0];++i)raw.push_back(read<Witness>(in));
        Seq kept(q.reduced.begin(),q.reduced.begin()+q.n);
        rawCount+=raw.size();
        const auto k=ids(kept),prior=ids(prev.kept),pk=ids(prev.raw);
        const bool sameNames=present && ids(raw)==pk;
        const bool ordered=present && k==prior;
        Names four;
        for(auto& s:prev.names)four.insert(four.end(),s.begin(),s.end());
        // Fresh and changed empty outputs count as free even without a hit
        // for the three deliberately generous subset screens.
        const bool last=subset(k,prior),recent=subset(k,four);
        t.add(All,dt,true);
        t.add(Empty,dt,k.empty());
        t.add(Seen,dt,present);
        t.add(Adjacent,dt,present && prev.last+1==sub);
        t.add(Exact,dt,present && raw==prev.raw && kept==prev.kept && q.physical==prev.semantic);
        t.add(SameReduced,dt,present && kept==prev.kept);
        t.add(SameRawNames,dt,sameNames);
        t.add(SameKeys,dt,sameNames && ordered);
        t.add(Ordered,dt,ordered);
        t.add(Permuted,dt,present && sameSet(k,prior));
        t.add(Last,dt,last);t.add(Four,dt,recent);t.add(PriorRaw,dt,subset(k,pk));
        t.add(Recent4RawStable,dt,recent && sameNames);
        const bool a=ordered && stableSources(kept,prev.kept);
        const bool b=sameNames && stableSources(raw,prev.raw);
        const bool uniform=ordered && sameNames && q.physical==prev.semantic;
        const bool classes=sameNames && ordered &&
            std::equal(raw.begin(),raw.end(),prev.raw.begin(),prev.raw.end(),
               [&](const Witness& x,const Witness& y){return group(x,q.priority)==group(y,prev.priority);});
        t.add(StableKeptSource,dt,a);
        t.add(StableRawSource,dt,b);
        t.add(StableSemantic,dt,uniform);
        t.add(StableClasses,dt,classes);
        t.add(Template,dt,a && b && uniform && classes);
        if(ordered && !sameNames)++t.changed_raw_on_ordered;
        t.raw+=raw.size();t.kept+=kept.size();
        for(auto& row:raw)t.raw_exact+=seenBefore(row,prev.raw);
        for(auto& row:kept) {
            t.kept_exact+=seenBefore(row,prev.kept);
            t.kept_named+=std::find(prior.begin(),prior.end(),row[10])!=prior.end();
        }
        auto& ring=prev.names[prev.age%4];
        liveWords-=prev.raw.size();liveHistory-=ring.size();
        liveWords+=raw.size();liveHistory+=k.size();
        ++prev.age;prev.last=sub;prev.raw=std::move(raw);prev.kept=std::move(kept);
        prev.semantic=q.physical;prev.priority=q.priority;ring=k;
        t.raw_entries=std::max(t.raw_entries,liveWords);
        t.history_entries=std::max(t.history_entries,liveHistory);
        t.pairs=latest.size();
    }
    demand(in.peek()==std::char_traits<char>::eof()&&rawCount==6157251&&pairCount==52337,"tape end");
    std::cout<<"tick,raw,raw_exact,kept,kept_exact,kept_named,ordered_raw_change,raw_history,kept_history,pairs";
    for(auto label:labels)std::cout<<','<<label<<','<<label<<"_ns";
    std::cout<<'\n';
    for(unsigned i=1;i<=360;++i) {
        auto& t=ticks[i];
        std::cout<<i<<','<<t.raw<<','<<t.raw_exact<<','<<t.kept<<','<<t.kept_exact<<','<<t.kept_named
                 <<','<<t.changed_raw_on_ordered<<','<<t.raw_entries<<','<<t.history_entries<<','<<t.pairs;
        for(auto& x:t.cost)std::cout<<','<<x.calls<<','<<x.ns;
        std::cout<<'\n';
    }
}
}
