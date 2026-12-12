#pragma once
#include "voxics/collision.hpp"
#include "sample_alias.hpp"

namespace voxics::fixed_work {

// Sufficient condition, not an estimate. If any premise fails, the caller
// uses the full first-exit, tile search and verification from R5H.
template<bool verify_cache, class Bricks, class Lookup>
inline bool exitCell(Vec3 p, const SdfQuery& raw, SdfQuery& out, double spacing,
                     const IVec3& dims, const IVec3& table, const Bricks& bricks,
                     const std::vector<std::int32_t>& owners, Lookup&& cached,
                     unsigned& attempts) {
    if(!(spacing>=0x1p-17 && spacing<=0x1p15 &&
         dims.x<=32768 && dims.y<=32768 && dims.z<=32768))return false;
    const Vec3 n=raw.normal_local;
    const Vec3 a=abs(n);
    const unsigned i=a.x>.9?0:(a.y>.9?1:2);
    const unsigned u=(i+1)%3,v=(i+2)%3;
    if(!(a[i]>.9 && a[i]<=1. && a[u]<.47 && a[v]<.47))return false;
    const int sign=n[i]>0?1:-1;
    const double inv=1./spacing;
    const Vec3 q=p*inv;
    if(!(q.x>0 && q.y>0 && q.z>0 && q.x<=2*dims.x && q.y<=2*dims.y && q.z<=2*dims.z))
        return false;
    IVec3 c{int(q.x),int(q.y),int(q.z)};
    const double f=q[i]-c[i];
    // Ratios above and below an integral coordinate use the same side
    // under direct division and multiplication by the reciprocal.
    if(!(f>1e-8 && f<1.-1e-8))return false;
    const int plane=c[i]+(sign>0);
    Vec3 closest=p;
    closest[i]=plane*spacing;
    if(closest[i]*inv!=plane)return false;
    const Vec3 delta=closest-p;
    const double t=delta[i]/n[i];
    const double r=t*inv;
    if(!(r>0 && r<.48))return false;
    // Tangential planes are outside the seed ball and the raw ray
    // stays well away from a tile edge at both scalar probes. Its
    // first open-interval midpoint is <= (.48 + .5/.9) spacings away.
    for(auto j:{u,v}) {
        const double b=q[j]-c[j];
        if(!(std::min(b,1.-b)>.006+std::max(r,1.05*a[j])))return false;
    }
    const double distance=std::sqrt(lengthSquared(delta));
    const Vec3 normal=delta/distance;
    // Check the actual re-emitted point, not just the ideal closest point.
    if(!SampleAliases::identical(p+normal*distance,closest))return false;

    // The first and second samples share all four zero nodes. Behind
    // and ahead, respectively, require weakly negative and positive
    // nodes with at least one strict sign in each layer.
    const auto base=[&](IVec3 point)->const std::int8_t* {
        const IVec3 b{(point.x>>3)+2,(point.y>>3)+2,(point.z>>3)+2};
        if(b.x>=table.x || b.y>=table.y || b.z>=table.z)return nullptr;
        const auto id=owners[std::size_t(b.x)+std::size_t(table.x)*
              (std::size_t(b.y)+std::size_t(table.y)*std::size_t(b.z))];
        if(id<0)return nullptr;
        return bricks[static_cast<std::size_t>(id)].values.data()
               +(point.x&7)+2+12*((point.y&7)+2+12*((point.z&7)+2));
    };
    if constexpr(!verify_cache) {
        // All four face node owners used to build the cache must
        // exist. Do not substitute halos for a missing adjacent core.
        if((c[u]&7)==7 || (c[v]&7)==7)return false;
    }
    ++attempts;
    if constexpr(verify_cache)if(!cached(i,plane,c[u],c[v]))return false;
    constexpr int pitch[3]={1,12,144};
    c[i]=plane;
    const auto* hi=base(c);
    c[i]=plane-1;
    const auto* lo=base(c);
    if(!hi || !lo)return false;
    bool positive=false,negative=false;
    for(int corner=0;corner<4;++corner) {
        const int k=((corner&1)?pitch[u]:0)+((corner&2)?pitch[v]:0);
        if(hi[k]!=0 || lo[k+pitch[i]]!=0)return false;
        const int far_hi=hi[k+pitch[i]]*sign,far_lo=lo[k]*sign;
        if(far_hi<0 || far_lo>0 || far_hi>4 || far_lo< -4)return false;
        positive|=far_hi>0;negative|=far_lo<0;
    }
    if(!positive || !negative)return false;
    out=raw;
    out.distance=-distance;
    out.normal_local=normal;
    return true;
}
} // namespace voxics::fixed_work
