#pragma once
// AVX2 detached only. The four lanes are value, dx, dy, dz of
// the SAME lookup. No branch-dependent lane trajectories.
#include "voxics/collision.hpp"
#include <immintrin.h>
namespace voxics::fixed_work {
struct PacketField {double scalar;Vec3 gradient;};
__attribute__((always_inline)) inline PacketField derivative4(const std::int8_t* p,Vec3 f) {
    const __m256d x0=_mm256_setr_pd(1.-f.x,-1.,1.-f.x,1.-f.x);
    const __m256d x1=_mm256_setr_pd(f.x,1.,f.x,f.x);
    const __m256d y0=_mm256_setr_pd(1.-f.y,1.-f.y,-1.,1.-f.y);
    const __m256d y1=_mm256_setr_pd(f.y,f.y,1.,f.y);
    const __m256d z0=_mm256_setr_pd(1.-f.z,1.-f.z,1.-f.z,-1.);
    const __m256d z1=_mm256_setr_pd(f.z,f.z,f.z,1.);
    const auto a=_mm256_mul_pd(x0,y0),b=_mm256_mul_pd(x1,y0);
    const auto c=_mm256_mul_pd(x0,y1),d=_mm256_mul_pd(x1,y1);
    __m256d sum=_mm256_setzero_pd();
    const auto accumulate=[&](__m256d xy,__m256d z,int i) {
        auto w=_mm256_mul_pd(xy,z);
        sum=_mm256_add_pd(sum,_mm256_mul_pd(w,_mm256_set1_pd(double(p[i]))));
    };
    accumulate(a,z0,0);  accumulate(b,z0,1);  accumulate(c,z0,12);  accumulate(d,z0,13);
    accumulate(a,z1,144);accumulate(b,z1,145);accumulate(c,z1,156);accumulate(d,z1,157);
    alignas(32) double v[4];
    _mm256_store_pd(v,sum);
    return {v[0],{v[1],v[2],v[3]}};
}
} // namespace voxics::fixed_work
