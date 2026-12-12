#pragma once
// Census only: isolated fixed-work calls on the immutable R4B shape set.
// Never supplies a field value, a witness, or a branch to the real search.
#include "pair_tape.hpp"
#include <array>
#include <algorithm>
#include <cmath>
#include <map>
#include <unordered_map>
#include <tuple>
#include <cstdio>

namespace reuse {
using namespace prp_tape;
struct Counts {
    Word pairs{},pose_equal{},directions{},relative_equal{},patches{},revisits{},starts{},
         no_trials{},trials{},wrong_stale{},same_stale{},certified{},same_cells{},gap_proved{},
         sign_proved{},oracle_both{},same_winner{},identical_points{},old_corner{};
};
inline std::array<Counts,361> data;
inline Counts *now;
inline unsigned pair,direction;
inline void begin(const auto& c) {
    now=&data.at(c.tick);
    if(!c.a)return;
    ++now->pairs;
    pair=c.a*217+c.b;
    static std::map<unsigned,std::pair<Pose,Pose>> poses;
    auto& last=poses[pair];
    const auto current=std::make_pair(encode(c.ta),encode(c.tb));
    now->pose_equal+=last==current;
    last=current;
}
inline void orient(bool reverse,const Transform& t) {
    ++now->directions;
    direction=pair*2+reverse;
    static std::map<unsigned,Pose> transforms;
    auto& old=transforms[direction];
    now->relative_equal+=old==encode(t);
    old=encode(t);
}
struct Start {
    const std::int8_t* base{};
    Vec3 f{},p{};
    double scalar{};
};
struct Patch {
    std::array<Start,5> starts;
    unsigned best{};
    Vec3 grad{};
    bool stationary{};
    void add(unsigned i,Vec3 p,const auto& z) {
        starts[i]={z.base,z.f,p,z.value};
        if(i && z.value<starts[best].scalar)best=i;
    }
};
using Previous=std::unordered_map<Word,Patch>;
inline std::map<unsigned,Previous> cache;

// Supremum bounds of each derivative on one trilinear cell. No condition is
// derived from the new sample values: only cell identity, movement and axes.
inline Vec3 differences(const std::int8_t* base) {
    Vec3 bound{};
    for(int sx:{0,1})for(int sy:{0,1})for(int sz:{0,1}) {
        const auto p=base+sx+12*sy+144*sz;
        if(!sx)bound.x=std::max(bound.x,double(std::abs(p[1]-*p)));
        if(!sy)bound.y=std::max(bound.y,double(std::abs(p[12]-*p)));
        if(!sz)bound.z=std::max(bound.z,double(std::abs(p[144]-*p)));
    }
    return bound;
}
inline Vec3 magnitude(Vec3 v) {return {std::abs(v.x),std::abs(v.y),std::abs(v.z)};}
inline Vec3 slope_error(const std::int8_t* p,Vec3 delta) {
    const int stride[]={1,12,144};
    Vec3 e{};
    for(int i=0;i<3;++i)for(int j=i+1;j<3;++j) {
        const auto mix=[&](int off) {
            return std::abs(p[off+stride[i]+stride[j]]-p[off+stride[i]]-p[off+stride[j]]+p[off]);
        };
        const double bound=.5*std::max(mix(0),mix(stride[3-i-j]));
        e[i]+=bound*delta[j]; e[j]+=bound*delta[i];
    }
    return e;
}
inline void observe(Word feature,Patch& x,double h,Vec3 u,Vec3 v,unsigned trials) {
    ++now->patches; now->starts+=5; now->trials+=trials;
    x.stationary=!trials && x.best!=0;
    now->no_trials+=x.stationary;
    auto [it,fresh]=cache[direction].try_emplace(feature,x);
    if(fresh)return;
    ++now->revisits;
    const auto& old=it->second;
    bool same=true;
    for(unsigned i=0;i<5;++i) {
        const auto& a=old.starts[i]; const auto& b=x.starts[i];
        same&=a.base && a.base==b.base;
        now->identical_points+=bits(a.p.x)==bits(b.p.x) && bits(a.p.y)==bits(b.p.y) && bits(a.p.z)==bits(b.p.z);
    }
    now->same_cells+=same;
    now->same_winner+=old.best==x.best;
    if(old.stationary) {
        ++now->old_corner;
        const auto win=old.best;
        const bool correct=win==x.best && x.stationary;
        now->same_stale+=correct;
        now->wrong_stale+=!correct;
        if(same) {
            now->oracle_both+=correct;
            const auto delta=[&](int i){return magnitude(old.starts[i].f-x.starts[i].f);};
            const auto error=[&](int i){return .25*h*dot(differences(old.starts[i].base),delta(i))+1e-9*h;};
            const double upper=old.starts[win].scalar+error(win);
            bool gap=true;
            for(unsigned i=0;i<5;++i)if(i!=win)
                gap&=old.starts[i].scalar-error(i)>upper;
            const Vec3 tol=slope_error(old.starts[win].base,delta(win));
            auto sign=[&](Vec3 dir){
                return dot(old.grad,dir)-dot(tol,magnitude(dir))>1e-8*h;
            };
            const bool stationary=sign(((win-1)&1)?-u:u) && sign(((win-1)&2)?-v:v);
            now->gap_proved+=gap; now->sign_proved+=stationary;
            if(gap && stationary) {
                demand(correct,"unsafe patch prediction");
                ++now->certified;
            }
        }
    }
    it->second=x;
}
inline void emit() {
    auto* f=std::fopen("reuse.csv","wx");
    demand(f,"refused overwrite");
    std::fprintf(f,"tick,pairs,pose_equal,directions,relative_equal,patches,revisits,starts,no_trials,trials,wrong_stale,same_stale,certified,same_cells,gap_proved,sign_proved,oracle_both,same_winner,identical_points,old_corner\n");
    for(unsigned i=1;i<=360;++i) {
        auto& c=data[i];std::fprintf(f,"%u",i);
        for(auto x:{c.pairs,c.pose_equal,c.directions,c.relative_equal,c.patches,c.revisits,
                    c.starts,c.no_trials,c.trials,c.wrong_stale,c.same_stale,c.certified,c.same_cells,
                    c.gap_proved,c.sign_proved,c.oracle_both,c.same_winner,c.identical_points,c.old_corner})
            std::fprintf(f,",%llu",static_cast<unsigned long long>(x));
        std::fputc('\n',f);
    }
    demand(!std::fclose(f),"output failure");
}
}
