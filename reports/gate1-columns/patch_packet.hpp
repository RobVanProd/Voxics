#pragma once
#include "voxics/collision.hpp"
#include <immintrin.h>
#include <cstdint>

// Four independent corner scalars, not a single reassociated interpolation.
// Build only in the detached AVX2 screen. On any nonlocal lane, let the
// unchanged scalar loop process all four corners.
namespace voxics::fixed_work {
template<class Field>
bool packet(const Field& field,Vec3 origin,Vec3 edge_u,Vec3 edge_v,
            Vec3& point,double& u,double& v,Trial& best,NarrowphaseStats& stats) {
    if(!field.eligible)return false;
    const auto U=_mm256_setr_pd(0,1,0,1),V=_mm256_setr_pd(0,0,1,1);
    const auto inv=_mm256_set1_pd(1.0/field.spacing);
    alignas(32) double positions[3][4],fractions[3][4],floors[3][4],values[4];
    __m256d weights[3][2];
    auto ok=_mm256_castsi256_pd(_mm256_set1_epi32(-1));
    for(unsigned i=0;i<3;++i) {
        const auto p=_mm256_add_pd(_mm256_add_pd(_mm256_set1_pd(origin[i]),_mm256_mul_pd(U,_mm256_set1_pd(edge_u[i]))),
                                   _mm256_mul_pd(V,_mm256_set1_pd(edge_v[i])));
        _mm256_store_pd(positions[i],p);
        const auto q=_mm256_mul_pd(p,inv);
        const auto cap=_mm256_set1_pd(2*field.dimensions[i]+32);
        ok=_mm256_and_pd(ok,_mm256_cmp_pd(q,_mm256_set1_pd(-16),_CMP_GE_OQ));
        ok=_mm256_and_pd(ok,_mm256_cmp_pd(q,cap,_CMP_LE_OQ));
        // Scalar code subtracts the converted integer floor. A -0
        // quotient therefore subtracts +0, not the -0 from VROUNDPD.
        const auto whole=_mm256_add_pd(_mm256_floor_pd(q),_mm256_setzero_pd());
        _mm256_store_pd(floors[i],whole);
        const auto f=_mm256_sub_pd(q,whole);
        _mm256_store_pd(fractions[i],f);
        weights[i][1]=f;
        weights[i][0]=_mm256_sub_pd(_mm256_set1_pd(1),f);
    }
    if(_mm256_movemask_pd(ok)!=15)return false;
    const std::int8_t* bases[4];
    for(unsigned j=0;j<4;++j) {
        const IVec3 c{static_cast<int>(floors[0][j]),static_cast<int>(floors[1][j]),static_cast<int>(floors[2][j])};
        const IVec3 b{(c.x>>3)+2,(c.y>>3)+2,(c.z>>3)+2};
        if(b.x>=field.table.x || b.y>=field.table.y || b.z>=field.table.z)return false;
        const auto id=field.owners[std::size_t(b.x)+std::size_t(field.table.x)*
            (std::size_t(b.y)+std::size_t(field.table.y)*std::size_t(b.z))];
        if(id<0)return false;
        const auto& brick=field.bricks[static_cast<std::size_t>(id)].values;
        bases[j]=brick.data()+(c.x&7)+2+12*((c.y&7)+2+12*((c.z&7)+2));
    }
    auto sum=_mm256_setzero_pd();
    for(unsigned z=0;z<2;++z)for(unsigned y=0;y<2;++y)for(unsigned x=0;x<2;++x) {
        const auto w=_mm256_mul_pd(_mm256_mul_pd(weights[0][x],weights[1][y]),weights[2][z]);
        const auto k=x+12*y+144*z;
        const auto data=_mm256_cvtepi32_pd(_mm_setr_epi32(bases[0][k],bases[1][k],bases[2][k],bases[3][k]));
        sum=_mm256_add_pd(sum,_mm256_mul_pd(w,data));
    }
    _mm256_store_pd(values,_mm256_mul_pd(sum,_mm256_set1_pd(.25*field.h)));
    stats.scalar_field_probes+=4;stats.sdf_queries+=4;
    for(unsigned j=0;j<4;++j) {
        const double q=values[j];
        if(!(q<best.value))continue;
        u=(j&1)?1.:0.;v=(j&2)?1.:0.;
        point={positions[0][j],positions[1][j],positions[2][j]};
        best=(q<=-16*field.h+1e-12*field.h || q>=16*field.h-1e-12*field.h)
            ?Trial{q,{},{}}:Trial{q,{fractions[0][j],fractions[1][j],fractions[2][j]},bases[j]};
    }
    return true;
}
} // namespace voxics::fixed_work
