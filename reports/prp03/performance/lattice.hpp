#pragma once
// Detached decision proof. Use sample fields only to constrain the original
// search start. A cached number never becomes a contact, gradient or step.
#include "voxics/collision.hpp"
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>

namespace voxics::lattice {
struct Table {
    using Token=std::uint32_t;
    static constexpr int slots=2048;
    static constexpr Token rank_unit=64;
    // Rank = trunc(2^18*value/h), plus a bias, then six oriented signs.
    static constexpr double scale=0x1p18;
    static constexpr Token offset=1u<<23;
    // Leave >=7 lattice bins plus truncation and representation slack.
    static constexpr Token gap=8*rank_unit;
    std::array<Token,slots> data;
    Token outside=0;
    double inverse{},h{};
    bool active=false;
    Table(double size,double other,IVec3 dim,IVec3 target,Transform t,bool eligible,double margin,bool covered):
        inverse(1./size),h(size) {
        const auto ok=[](IVec3 d){return d.x>0 && d.y>0 && d.z>0 && d.x<=16 && d.y<=16 && d.z<=16;};
        const auto q=t.rotation;
        active=eligible && ok(dim)&&ok(target) && size==other && size>=0x1p-16 && size<=0x1p16 &&
           (2*dim.x+1)*(2*dim.y+1)*(2*dim.z+1)<=slots &&
           std::abs(t.position.x)<=64*h && std::abs(t.position.y)<=64*h && std::abs(t.position.z)<=64*h &&
           std::abs(q.w)<=1.001 && std::abs(q.x)<=1.001 && std::abs(q.y)<=1.001 && std::abs(q.z)<=1.001;
        if(active) {
            const auto n=(2*dim.x+1)*(2*dim.y+1)*(2*dim.z+1);
#if defined(PRP_LOWER)
            const auto lower=std::min(margin*inverse,5.0);
            if(covered && lower>0x1p-10) {
#  if PRP_LOWER == 1
                outside=rank_unit*offset;
#  elif PRP_LOWER == 2
                outside=rank_unit*(offset+int(scale*(lower-0x1p-10)));
#  endif
            }
#else
            (void)margin;(void)covered;
#endif
            std::fill_n(data.data(),n,outside);
        }
    }
    static bool interior(double x) {
        // Input bounded by size and translation guards. Covers either sign.
        const double f=std::abs(x-static_cast<int>(x));
        return f>0x1p-20 && f<1-0x1p-20;
    }
    void add(std::uint64_t key,Vec3 p,const SdfQuery& q,const std::array<Vec3,3>& axes) {
        if(!active)return;
        data[key]=0;
        if(q.status!=SdfStatus::Valid || !(std::abs(q.field_value)<15*h))return;
        const auto u=p*(2*inverse);
        if(!interior(u.x)||!interior(u.y)||!interior(u.z))return;
        const auto tag=rank_unit*(offset+int((scale*inverse)*q.field_value));
        Token mask=0;
#ifndef PRP_RANK_ONLY
        for(unsigned j=0;j<3;++j) {
            const auto s=dot(q.field_gradient,axes[j]);
            mask|=Token(s>0x1p-15*h)<<j;
            mask|=Token(s< -0x1p-15*h)<<(j+3);
        }
#else
        (void)axes;
#endif
        data[key]=tag|mask;
    }
    struct Choice {
        unsigned index=5; // 0 center, 1..4 corners, 5 exact fallback
        bool stop=false;
    };
    Choice find(std::uint64_t k,std::uint64_t du,std::uint64_t dv,unsigned u,unsigned v)const {
        if(!active)return {};
        const Token t[]={data[k],data[k-du-dv],data[k+du-dv],data[k-du+dv],data[k+du+dv]};
        Token low=t[0],second=~Token(0);
        unsigned win=0;
        for(unsigned i=1;i<5;++i) {
            second=std::min(second,std::max(low,t[i]));
            if(t[i]<low)win=i;
            low=std::min(low,t[i]);
        }
        if(low==0 || low==outside || second-low<gap)return {};
        const auto need=Token(1)<<(u+(((win-1)&1U)?3:0)) |
                        Token(1)<<(v+(((win-1)&2U)?3:0));
        return {win,win!=0 && (low&need)==need};
    }
};
}
