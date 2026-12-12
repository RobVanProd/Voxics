#pragma once
// Count opportunities on unaltered scalar searches; never predict activity from future trials.
#include "voxics/collision.hpp"
#include <algorithm>
#include <cstdio>
#include <vector>

namespace voxics::atlas_census {
struct Totals {
    unsigned directions{},patches{},hot{},moving{},cohorts{},probes{},negative{},uncertain{},weak{},sliver{},mixed{},ineligible{},
       rejected{},tail{},hotmoves{},hottrials{},full8{},used8{},rounds8{},rounds4{},groups4{},groups8{},moved8{},recycled{},same_cell{};
};
inline Totals totals[361],*t;
inline std::vector<unsigned> trials;
inline bool inside;
inline unsigned q;
inline const std::int8_t* previous=nullptr;
inline void begin() {
    ++t->directions;
    trials.clear();
}
inline void start(Vec3 o,Vec3 u,Vec3 v,double spacing) {
    ++t->patches;
    inside=true;
    for(unsigned i=0;i<3;++i) {
        const double lo=(o[i]+std::min(u[i],0.)+std::min(v[i],0.))/spacing;
        const double hi=(o[i]+std::max(u[i],0.)+std::max(v[i],0.))/spacing;
        inside=inside&&lo> -3.+1e-8 && hi<13.-1e-8;
    }
    t->hot+=inside;
    q=0;previous=nullptr;
}
inline void trial(const std::int8_t* base,double value,bool accepted,Vec3 f) {
    ++q;++t->probes;
    t->rejected+=!accepted;
    t->negative+=value<0;
    if(!base) {++t->ineligible;return;}
    t->same_cell+=base==previous;
    previous=base;
    if(!accepted||value>=0)return;
    bool certain=false,weak=false;
    for(int stride:{1,12,144}) {
        bool positive=true,negative=true,plus=false,minus=false;
        for(int i=0;i<8;++i) {
            int k=(i&1)+12*((i>>1)&1)+144*(i>>2);
            int d=base[k+stride]-base[k-stride];
            positive=positive&&(d>0);
            negative=negative&&(d<0);
            plus=plus||(d>0);minus=minus||(d<0);
        }
        certain=certain||positive||negative;weak=weak||(plus!=minus);
    }
    t->uncertain+=!certain;
    if(!certain){
        t->weak+=weak;
        t->sliver+=weak && std::min({f.x,f.y,f.z,1-f.x,1-f.y,1-f.z})<=0x1p-11;
        t->mixed+=!weak;
    }
}
inline void finish() {
    t->moving+=q>0;
    t->hotmoves+=inside&&q>0;
    if(inside&&q) {trials.push_back(q);t->hottrials+=q;}
}
inline void end() {
    if(trials.empty())return;
    ++t->cohorts;
    for(unsigned n:{4,8}) {
        for(std::size_t i=0;i<trials.size();i+=n) {
            const auto b=trials.begin()+i;
            const auto e=b+std::min<std::size_t>(n,trials.size()-i);
            auto h=*std::max_element(b,e);
            if(n==4){ t->rounds4+=h;++t->groups4;continue; }
            t->rounds8+=h; ++t->groups8;
            for(auto it=b;it!=e;++it) {
                if(*it==8)++t->moved8;
                if(e-b==8)t->used8+=*it;else t->tail+=*it;
            }
            if(e-b==8)t->full8+=h;
        }
    }
    // Independent lower bound for arbitrary perfect dynamic refill.
    unsigned sum=0;
    for(auto i:trials)sum+=i;
    t->recycled+=std::max((sum+7)/8,*std::max_element(trials.begin(),trials.end()));
}
inline void dump(){
    auto f=std::fopen("atlas.csv","wx");
    if(!f)throw std::runtime_error("atlas row open");
    std::fprintf(f,"tick,directions,patches,hot,moving,cohorts,probes,negative,uncertain,ineligible,rejected,tail,hotmoves,hottrials,full8,used8,rounds8,rounds4,groups4,groups8,moved8,recycled,same_cell,weak,sliver,mixed\n");
    for(unsigned i=1;i<=360;++i) {
        const auto& r=totals[i];
        std::fprintf(f,"%u,%u,%u,%u,%u,%u,%u,%u,%u,%u,%u,%u,%u,%u,%u,%u,%u,%u,%u,%u,%u,%u,%u,%u,%u,%u\n",
            i,r.directions,r.patches,r.hot,r.moving,r.cohorts,r.probes,r.negative,r.uncertain,r.ineligible,
            r.rejected,r.tail,r.hotmoves,r.hottrials,r.full8,r.used8,r.rounds8,r.rounds4,r.groups4,r.groups8,r.moved8,r.recycled,r.same_cell,r.weak,r.sliver,r.mixed);
    }
    if(std::fclose(f))throw std::runtime_error("atlas row close");
}
}
