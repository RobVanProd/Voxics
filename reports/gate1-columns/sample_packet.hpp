#pragma once
// Four independent SDF evaluations in the same target field.
// The caller processes their results in the original sample order.
// This header is only built by the detached AVX2 experiment.
#include "voxics/collision.hpp"
#include <cmath>
#include <cstring>
#include <immintrin.h>

namespace voxics::fixed_work {
struct alignas(32) CellQuad {
    const std::int8_t* nodes[4];
    double fraction[3][4];
    double value[4],dx[4],dy[4],dz[4];

    // Lookup is transactional: no SDF probe executed until all
    // four cells have known owners and interior stencil addresses.
    template<class Field>
    bool lookup(const Field& field,const Vec3* points) {
        if(!field.eligible)return false;
        const auto inv=_mm256_set1_pd(field.reciprocal);
        alignas(16) int cells[3][4];
        auto ok=_mm256_castsi256_pd(_mm256_set1_epi32(-1));
        for(unsigned i=0;i<3;++i) {
            const auto p=_mm256_setr_pd(points[0][i],points[1][i],points[2][i],points[3][i]);
            const auto q=_mm256_mul_pd(p,inv);
            const auto cap=_mm256_set1_pd(2*field.dimensions[i]+32);
            ok=_mm256_and_pd(ok,_mm256_cmp_pd(q,_mm256_set1_pd(-16),_CMP_GE_OQ));
            ok=_mm256_and_pd(ok,_mm256_cmp_pd(q,cap,_CMP_LE_OQ));
            if(_mm256_movemask_pd(ok)!=15)return false;
            // Convert through integer, so even -0 subtracts +0.
            const auto whole=_mm256_cvttpd_epi32(_mm256_floor_pd(q));
            _mm_store_si128(reinterpret_cast<__m128i*>(cells[i]),whole);
            _mm256_store_pd(fraction[i],_mm256_sub_pd(q,_mm256_cvtepi32_pd(whole)));
        }
        for(unsigned i=0;i<4;++i) {
            const IVec3 c{cells[0][i],cells[1][i],cells[2][i]};
            const IVec3 b{(c.x>>3)+2,(c.y>>3)+2,(c.z>>3)+2};
            if(b.x>=field.table.x||b.y>=field.table.y||b.z>=field.table.z)return false;
            const auto id=field.owners[std::size_t(b.x)+std::size_t(field.table.x)*
                    (std::size_t(b.y)+std::size_t(field.table.y)*std::size_t(b.z))];
            if(id<0)return false;
            const auto& brick=field.bricks[static_cast<std::size_t>(id)].values;
            nodes[i]=brick.data()+(c.x&7)+2+12*((c.y&7)+2+12*((c.z&7)+2));
        }
        return true;
    }

    void evaluate(double value_scale,double gradient_scale) {
        __m256d w[3][2];
        const auto one=_mm256_set1_pd(1.);
        const __m256d sign[]={_mm256_set1_pd(-1.),one};
        for(unsigned i=0;i<3;++i) {
            w[i][1]=_mm256_load_pd(fraction[i]);
            w[i][0]=_mm256_sub_pd(one,w[i][1]);
        }
        auto s=_mm256_setzero_pd(),a=s,b=s,c=s;
        for(unsigned z=0;z<2;++z)for(unsigned y=0;y<2;++y) {
            const unsigned offset=12*y+144*z;
            const auto bytes=[&](unsigned i) {
                std::int16_t v;
                std::memcpy(&v,nodes[i]+offset,2);
                return v;
            };
            const auto pair=_mm_setr_epi16(bytes(0),bytes(1),bytes(2),bytes(3),0,0,0,0);
            const auto ordered=_mm_shuffle_epi8(pair,_mm_setr_epi8(0,2,4,6,1,3,5,7,-1,-1,-1,-1,-1,-1,-1,-1));
            for(unsigned x=0;x<2;++x) {
                const auto data=_mm256_cvtepi32_pd(_mm_cvtepi8_epi32(x?_mm_srli_si128(ordered,4):ordered));
                const auto add=[&](__m256d prev,__m256d xx,__m256d yy,__m256d zz) {
                    const auto weight=_mm256_mul_pd(_mm256_mul_pd(xx,yy),zz);
                    return _mm256_add_pd(prev,_mm256_mul_pd(weight,data));
                };
                s=add(s,w[0][x],w[1][y],w[2][z]);
                a=add(a,sign[x],w[1][y],w[2][z]);
                b=add(b,w[0][x],sign[y],w[2][z]);
                c=add(c,w[0][x],w[1][y],sign[z]);
            }
        }
        const auto gs=_mm256_set1_pd(gradient_scale);
        _mm256_store_pd(value,_mm256_mul_pd(s,_mm256_set1_pd(value_scale)));
        _mm256_store_pd(dx,_mm256_mul_pd(a,gs));
        _mm256_store_pd(dy,_mm256_mul_pd(b,gs));
        _mm256_store_pd(dz,_mm256_mul_pd(c,gs));
    }

    template<class Field>
    SdfQuery finish(const Field& field,unsigned j)const {
        const auto q=value[j];
        const Vec3 g{dx[j],dy[j],dz[j]};
        const double g2=lengthSquared(g);
        const bool boundary=std::abs(q)<=1e-12*field.h && g2<1e-24;
        Vec3 central{};
        if(boundary || (q<0 && g2>=1e-24)) {
            const Vec3 f{fraction[0][j],fraction[1][j],fraction[2][j]};
            const auto axis=[&](int stride) {
                double sum=0.;
                for(int z=0;z<2;++z)for(int y=0;y<2;++y)for(int x=0;x<2;++x) {
                    const double w=(x?f.x:1.-f.x)*(y?f.y:1.-f.y)*(z?f.z:1.-f.z);
                    const auto i=x+12*y+144*z;
                    sum+=w*(nodes[j][i+stride]-nodes[j][i-stride]);
                }
                return sum*field.central_scale;
            };
            central.y=axis(12);
            if(boundary || central.y*central.y<1e-24) {
                central.x=axis(1);
                if(boundary || central.x*central.x<1e-24)central.z=axis(144);
            }
        }
        const double c2=lengthSquared(central);
        if(boundary && c2>=1e-24)return {0,central/std::sqrt(c2),SdfStatus::Valid,q,g,true};
        if(g2<1e-24 || (q<0 && c2<1e-24)) {
            const auto status=q<=-field.cap?SdfStatus::SaturatedInterior:
                              q>=field.cap?SdfStatus::OutsideBand:SdfStatus::DegenerateGradient;
            return {q,{},status,q,g,false};
        }
        const double mag=std::sqrt(g2);
        return {q/mag,g/mag,SdfStatus::Valid,q,g,false};
    }
};
} // namespace voxics::fixed_work
