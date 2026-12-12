#pragma once
#include "voxics/collision.hpp"
#include <algorithm>

namespace voxics::fixed_work {
// Sufficient condition for exactly zero *first* projected step. Does
// not replace a descent leg with an approximate normal. Only considered
// after choosing a true corner seed with a valid local interpolation.
template<bool axial>
inline bool clampedCorner(const std::int8_t* p,double u,double v,Vec3 du,Vec3 dv,double h) {
    if(!p || u==.5 || !(h>=0x1p-16 && h<=0x1p16))return false;
    // Only called on five-seed output. Reject non-corners explicitly.
    if(!((u==0 || u==1) && (v==0 || v==1)))return false;
    for(unsigned i=0;i<3;++i)if(!(std::abs(du[i])<=2*h && std::abs(dv[i])<=2*h))return false;
    if(u==1)du=-du;
    if(v==1)dv=-dv;
    // Coefficients below are twice the dimensionless field slope.
    // Margin is > 100x a conservative absolute error allowance for
    // the two independent round-to-nearest dot evaluations.
    const double margin=1e-8*h;
    const int x=p[0],y=p[1],a=p[12],b=p[13],c=p[144],d=p[145],e=p[156],f=p[157];
    if constexpr(axial) {
        const auto check=[&](unsigned i,int g) {
            return g*du[i]>margin && g*dv[i]>margin;
        };
        if(x==y && c==d && e==f && a==b) {
            if(x==a && c==e)return check(2,c-x);
            if(x==c && a==e)return check(1,a-x);
            return false;
        }
        return x==a && c==e && y==b && d==f && x==c && y==d && check(0,y-x);
    } else {
        // Each component is a bilinear convex combination of four
        // parallel signed differences. Take the worst corner per axis
        // even when these extrema occur at different locations.
        const Vec3 low{double(std::min({y-x,b-a,d-c,f-e})),double(std::min({a-x,b-y,e-c,f-d})),
                       double(std::min({c-x,d-y,e-a,f-b}))};
        const Vec3 high{double(std::max({y-x,b-a,d-c,f-e})),double(std::max({a-x,b-y,e-c,f-d})),
                        double(std::max({c-x,d-y,e-a,f-b}))};
        const auto test=[&](const Vec3& r) {
            return dot({r.x>=0?low.x:high.x,r.y>=0?low.y:high.y,r.z>=0?low.z:high.z},r)>margin;
        };
        return test(du) && test(dv);
    }
}
} // namespace voxics::fixed_work
