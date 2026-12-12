#pragma once
#include "atlas.hpp"
namespace voxics::atlas {
// Vectorize ordinary surface lookups on the very same immutable bank.
// No result bypasses the declared projection, exception and emission order.
struct alignas(64) Samples {
    double x[8],y[8],z[8],value[8],gx[8],gy[8],gz[8],nx[8],ny[8],nz[8],distance[8];
    const SurfaceSample* source[8];
    unsigned size=0;
    void add(const SurfaceSample& s,Vec3 p) {
        x[size]=p.x;y[size]=p.y;z[size]=p.z;
        source[size++]=&s;
    }
    Vec3 at(unsigned j)const {return {x[j],y[j],z[j]};}
    SdfQuery get(unsigned j)const {
        return {distance[j],{nx[j],ny[j],nz[j]},SdfStatus::Valid,value[j],{gx[j],gy[j],gz[j]},false};
    }
};
__attribute__((target("avx512f,avx512dq,avx512vl")))
inline M sample(Samples& r,const Bank& bank,double h,double spacing) {
    const Field field{bank.data(),1./spacing,.25*h,.25*h/spacing};
    M live=lanes(r.size);
    const auto q=field.lookup(Triple{_mm512_maskz_load_pd(live,r.x),_mm512_maskz_load_pd(live,r.y),
                                     _mm512_maskz_load_pd(live,r.z)},live);
    const auto g=field.derive(q,live);
    const auto magnitude=_mm512_mask_sqrt_pd(splat(1),live,g.dot(g));
    const auto inverse=splat(1)/magnitude;
    _mm512_store_pd(r.gx,g.x);_mm512_store_pd(r.gy,g.y);_mm512_store_pd(r.gz,g.z);
    _mm512_store_pd(r.nx,g.x*inverse);_mm512_store_pd(r.ny,g.y*inverse);_mm512_store_pd(r.nz,g.z*inverse);
    _mm512_store_pd(r.value,q.value);_mm512_store_pd(r.distance,q.value/magnitude);
    return live;
}
}
