#pragma once
// Analyze a complete frozen query stream. Thread-locality is unnecessary:
// this binary never advances a World or launches a discovery executor.
#include "pair_tape.hpp"
#include <algorithm>
#include <iostream>
#include <unordered_map>
#include <vector>

namespace chart_census {
using namespace prp_tape;

struct Cell {
    int axis{-1},slope{},constant{};
    bool operator==(const Cell&)const=default;
};
struct Histogram {
    Word seen{},zeros{},sparse{},nonzero_same{},plane{},y{},other_affine{};
    std::unordered_map<Word,Word> counts;
    Cell record(Vec3 p,const auto& trial,double inverse) {
        demand(trial.base,"unexpected outside-band fallback");
        const auto* node=trial.base;
        Word code=0;
        int z=0,amp=0;
        bool equal=true,linear=true;
        const int d[3]={node[1]-node[0],node[12]-node[0],node[144]-node[0]};
        for(int i=0;i<8;++i) {
            const int x=i&1,y=(i>>1)&1,k=i>>2;
            const int v=node[x+12*y+144*k];
            code|=Word(static_cast<unsigned char>(v))<<(i*8);
            z+=!v;
            if(v && !amp)amp=v;
            if(v && v!=amp)equal=false;
            linear&=v==node[0]+d[0]*x+d[1]*y+d[2]*k;
        }
        ++seen;zeros+=z;sparse+=z>=4;nonzero_same+=z>=4&&equal;
        ++counts[code];
        if(!linear)return {};
        if((d[0]!=0)+(d[1]!=0)+(d[2]!=0)!=1) {++other_affine;return {};}
        const int axis=d[0]?0:(d[1]?1:2);
        ++plane;y+=axis==1;
        const double v=p[axis]*inverse;
        const auto a=std::floor(v);
        demand(v-a==trial.f[axis],"wrong owner coordinates");
        return {axis,d[axis],node[0]-static_cast<int>(a)*d[axis]};
    }
    void report(const char* label)const {
        std::vector<Word> ranked;
        for(const auto& [key,volume]:counts){(void)key;ranked.push_back(volume);}
        std::sort(ranked.rbegin(),ranked.rend());
        std::cout<<"H "<<label<<' '<<seen<<' '<<zeros<<' '<<sparse<<' '<<nonzero_same
                 <<' '<<plane<<' '<<y<<' '<<other_affine<<' '<<ranked.size();
        for(const auto k:{1U,4U,8U,16U,32U,64U}) {
            Word n=0;
            for(unsigned i=0;i<k && i<ranked.size();++i)n+=ranked[i];
            std::cout<<' '<<n;
        }
        std::cout<<'\n';
    }
};
struct State {
    Word patches{},start_same{},start_cell{},proved{},flipped{},trial_same{},trial_slope{},line_duplicate{},
         protected_terms{},line_rejected{},initially_corner{},zero_step{},box_axis{},box_resident{};
    Histogram seed{},trial{},slope{};
    void report()const {
        std::cout<<"C "<<patches<<' '<<start_same<<' '<<start_cell<<' '<<proved<<' '<<flipped<<' '<<trial_same
                 <<' '<<trial_slope<<' '<<line_duplicate<<' '<<protected_terms<<' '<<line_rejected
                 <<' '<<initially_corner<<' '<<zero_step<<' '<<box_axis<<' '<<box_resident<<'\n';
        seed.report("seed");trial.report("trial");slope.report("slope");
    }
};
inline std::array<State,3> summary;
inline unsigned active;
inline void set(unsigned tick) {active=tick<=35?0:tick<=65?1:2;}
inline void finish() {for(const auto& e:summary)e.report();}

struct Monitor {
    State& s=summary[active];
    double r;
    Cell motif{};
    const std::int8_t* original{};
    const std::int8_t* previous{};
    const std::int8_t* slope_base{};
    bool same=true,initial=false,stable=true,within=true;
    unsigned slot{},n{},steps{};
    int common_axis=-2;
    Vec3 u{},v{},last{};
    explicit Monitor(double inv,Vec3 a,Vec3 b):r(inv),u(a),v(b) {++s.patches;}
    void record(Vec3 p,const auto& data) {
        const Cell c=s.seed.record(p,data,r);
        if(!n++) {
            motif=c;
            original=data.base;
            common_axis=c.axis;
        }
        same&=c.axis>=0 && c==motif;
        if(c.axis!=common_axis)common_axis=-1;
        within&=data.base==original;
    }
    void first(Vec3 p,const auto& seed,double a,double b) {
        demand(n==5,"five seed cells");
        s.initially_corner+=(a==0||a==1)&&(b==0||b==1);
        s.start_same+=same;s.start_cell+=within;
        s.box_axis+=common_axis>=0;
        s.slope.record(p,seed,r);slope_base=seed.base;
        if(!same)return;
        const auto dx=motif.slope*u[motif.axis]*r;
        const auto dy=motif.slope*v[motif.axis]*r;
        if(std::min(std::abs(dx),std::abs(dy))<1e-8)return;
        // This is an experimental discriminator, not a certified fast path.
        slot=unsigned(dx<0)+2U*unsigned(dy<0);
        initial=true;
        demand(a==(slot&1) && b==(slot>>1),"unexpected affine winner");
        ++s.proved;
        demand(a!=((slot^1)&1),"insensitive sign control");
        ++s.flipped;
    }
    void line(Vec3 p,const auto& data,unsigned backtrack) {
        const Cell c=s.trial.record(p,data,r);
        ++steps;
        stable&=c==motif;
        s.trial_same+=backtrack && data.base==previous;
        s.trial_slope+=data.base==slope_base;
        s.line_duplicate+=backtrack && bits(p.x)==bits(last.x)&&bits(p.y)==bits(last.y)&&bits(p.z)==bits(last.z);
        ++s.line_rejected;
        last=p;previous=data.base;
    }
    void accepted(Vec3 p,const auto& data) {
        --s.line_rejected;
        s.slope.record(p,data,r);slope_base=data.base;
    }
    void end(double a,double b) {
        s.zero_step+=steps==0;
        s.box_resident+=same && stable;
        if(!initial)return;
        demand(a==(slot&1) && b==(slot>>1) && steps==0,"common stencil descent disagrees");
        s.protected_terms+=6;
    }
};
} // namespace chart_census
