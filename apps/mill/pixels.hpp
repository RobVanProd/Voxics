#pragma once

#include "../collapse/pixels.hpp"

#ifdef VOXICS_AVX2
namespace voxics::millgame::scan {

// Sixteen independent bilinear shadow tests. Mask the memory reads
// themselves at the edge of the map. Zero power, empty shadows and
// the row tail leave the caller's original pixels untouched.
__attribute__((target("avx512f"))) inline int sunlight(
        int x,int end,std::uint32_t* pixels,const float* depth,const float* map,int stride,
        float ex,float ey,float ez,float sx,float sy,float sz,float dx,float dy,float dz) {
    const auto one=_mm512_set1_ps(1.f),zero=_mm512_setzero_ps();
    const auto hi=_mm512_set1_ps(float(stride-1));
    for(;x+16<=end;x+=16) {
        auto* target=pixels+x;
        const auto src=_mm512_loadu_si512(target);
        const auto power=_mm512_maskz_srli_epi32(0xffff,src,24);
        auto valid=_mm512_cmpneq_epi32_mask(power,_mm512_setzero_si512());
        if(!valid) continue;
        const auto offset=_mm512_add_ps(_mm512_set1_ps(float(x)),
                                        _mm512_setr_ps(0,1,2,3,4,5,6,7,8,9,10,11,12,13,14,15));
        const auto z=_mm512_div_ps(one,_mm512_maskz_max_ps(0xffff,_mm512_loadu_ps(depth+x),_mm512_set1_ps(1e-20f)));
        const auto u=_mm512_set1_ps(ex)+(_mm512_set1_ps(sx)+offset*_mm512_set1_ps(dx))*z;
        const auto v=_mm512_set1_ps(ey)+(_mm512_set1_ps(sy)+offset*_mm512_set1_ps(dy))*z;
        valid&=_mm512_cmp_ps_mask(u,zero,_CMP_GE_OQ);
        valid&=_mm512_cmp_ps_mask(v,zero,_CMP_GE_OQ);
        valid&=_mm512_cmp_ps_mask(u,hi,_CMP_LT_OQ);
        valid&=_mm512_cmp_ps_mask(v,hi,_CMP_LT_OQ);
        if(!valid) continue;
        auto a=_mm512_maskz_cvttps_epi32(0xffff,u),b=_mm512_maskz_cvttps_epi32(0xffff,v);
        auto index=_mm512_add_epi32(a,_mm512_mullo_epi32(b,_mm512_set1_epi32(stride)));
        const auto d=(_mm512_set1_ps(ez)+(_mm512_set1_ps(sz)+offset*_mm512_set1_ps(dz))*z)+_mm512_set1_ps(.068f);
        const auto fx=u-_mm512_maskz_cvtepi32_ps(0xffff,a),fy=v-_mm512_maskz_cvtepi32_ps(0xffff,b);
        auto s00=_mm512_cmp_ps_mask(d,_mm512_mask_i32gather_ps(zero,valid,index,map,4),_CMP_LT_OQ);
        auto s10=_mm512_cmp_ps_mask(d,_mm512_mask_i32gather_ps(zero,valid,index,map+1,4),_CMP_LT_OQ);
        auto s01=_mm512_cmp_ps_mask(d,_mm512_mask_i32gather_ps(zero,valid,index,map+stride,4),_CMP_LT_OQ);
        auto s11=_mm512_cmp_ps_mask(d,_mm512_mask_i32gather_ps(zero,valid,index,map+stride+1,4),_CMP_LT_OQ);
        auto lo_y=_mm512_maskz_mov_ps(s00,one-fx)+_mm512_maskz_mov_ps(s10,fx);
        auto hi_y=_mm512_maskz_mov_ps(s01,one-fx)+_mm512_maskz_mov_ps(s11,fx);
        const auto cover=lo_y*(one-fy)+hi_y*fy;
        valid&=_mm512_cmp_ps_mask(cover,zero,_CMP_GT_OQ);
        if(!valid) continue;
        auto amount=_mm512_maskz_cvttps_epi32(0xffff,_mm512_maskz_cvtepi32_ps(0xffff,power)*cover);
        auto dark=_mm512_maskz_srli_epi32(0xffff,_mm512_mullo_epi32(amount,_mm512_set1_epi32(23*5243)),17);
        auto bias=_mm512_mullo_epi32(_mm512_maskz_srli_epi32(0xffff,amount,4),_mm512_set1_epi32(0x010203));
        const auto rb=_mm512_set1_epi32(0xff00ff);
        const auto gg=_mm512_set1_epi32(0xff00);
        auto k=_mm512_sub_epi32(_mm512_set1_epi32(256),dark);
        auto r=_mm512_maskz_srli_epi32(0xffff,_mm512_mullo_epi32(_mm512_and_si512(src,rb),k),8);
        auto g=_mm512_maskz_srli_epi32(0xffff,_mm512_mullo_epi32(_mm512_and_si512(src,gg),k),8);
        auto out=_mm512_add_epi32(_mm512_or_si512(_mm512_and_si512(r,rb),_mm512_and_si512(g,gg)),bias);
        _mm512_mask_storeu_epi32(target,valid,out);
    }
    return x;
}

// Most fragment runs cover just one to four pixels. Test four depths at
// once, keeping the same additions, source order and first-wins ties.
// A masked pixel is still read. Never let a load or store reach the next
// worker's strip, including at the bottom of an odd-sized viewport.
template<class Runs>
VOXICS_AVX2 inline void debris(const Runs& runs,float* depth,std::uint32_t* pixels,int limit) {
    const auto lane=_mm_setr_epi32(0,1,2,3);
    for(const auto& run:runs) {
        float z=run.z;
        int i=run.at;
        for(;i<run.end && i<=limit-4;i+=4) {
            float z1=z+run.dz,z2=z1+run.dz,z3=z2+run.dz;
            auto now=_mm_setr_ps(z,z1,z2,z3);
            z=z3+run.dz;
            auto old=_mm_loadu_ps(depth+i);
            auto valid=_mm_cmpgt_epi32(_mm_set1_epi32(run.end-i),lane);
            auto wins=_mm_and_ps(_mm_cmpgt_ps(now,old),_mm_castsi128_ps(valid));
            if(!_mm_movemask_ps(wins)) continue;
            _mm_storeu_ps(depth+i,_mm_blendv_ps(old,now,wins));
            auto* target=reinterpret_cast<__m128i*>(pixels+i);
            auto color=_mm_set1_epi32(run.color);
            _mm_storeu_si128(target,_mm_blendv_epi8(_mm_loadu_si128(target),color,_mm_castps_si128(wins)));
        }
        for(;i<run.end;++i,z+=run.dz)
            if(depth[i]<z) {depth[i]=z;pixels[i]=run.color;}
    }
}

VOXICS_AVX2 inline int compose(int begin,int end,float* depth,std::uint32_t* pixels,
                                const float* layer,const std::uint32_t* paint) {
    int i=begin;
    for(;i+8<=end;i+=8) {
        auto z=_mm256_loadu_ps(layer+i);
        auto closer=_mm256_cmp_ps(_mm256_loadu_ps(depth+i),z,_CMP_LT_OQ);
        if(!_mm256_movemask_ps(closer)) continue;
        auto lanes=_mm256_castps_si256(closer);
        _mm256_maskstore_ps(depth+i,lanes,z);
        _mm256_maskstore_epi32(reinterpret_cast<int*>(pixels+i),lanes,
                               _mm256_loadu_si256(reinterpret_cast<const __m256i*>(paint+i)));
    }
    return i;
}

// Smoke uses double precision for the perspective divide and the final
// opacity. The radial falloff uses floats. Keep even the zero-opacity
// writes, since they clear the lighting channel in the scalar path.
VOXICS_AVX2 inline int smoke(int begin,int end,const float* z,std::uint32_t* pixels,
                             double focal,double cutoff,double center,double radius,
                             float dy,double opacity) {
    const auto f=_mm256_set1_pd(focal),limit=_mm256_set1_pd(cutoff);
    const auto c=_mm256_set1_pd(center),r=_mm256_set1_pd(radius);
    const auto op=_mm256_set1_pd(opacity),k=_mm256_set1_pd(57.);
    const auto y2=_mm256_set1_ps(dy*dy);
    const auto one=_mm256_set1_ps(1);
    const auto color=_mm256_set1_epi32(0xddc7ae);
    const auto full=_mm256_set1_epi32(256);
    const auto x=_mm256_setr_pd(0,1,2,3);
    int i=begin;
    for(;i+8<=end;i+=8) {
        auto lo=_mm256_cvtps_pd(_mm_loadu_ps(z+i));
        auto hi=_mm256_cvtps_pd(_mm_loadu_ps(z+i+4));
        auto a=_mm256_cmp_pd(lo*f,limit,_CMP_NGT_UQ);
        auto b=_mm256_cmp_pd(hi*f,limit,_CMP_NGT_UQ);
        if(!_mm256_movemask_pd(_mm256_or_pd(a,b))) continue;
        auto p=_mm256_cvtpd_ps((_mm256_set1_pd(i)+x-c)/r);
        auto q=_mm256_cvtpd_ps((_mm256_set1_pd(i+4)+x-c)/r);
        auto dx=_mm256_insertf128_ps(_mm256_castps128_ps256(p),q,1);
        auto t=one-dx*dx-y2;
        auto radial=_mm256_cmp_ps(t,_mm256_setzero_ps(),_CMP_GT_OQ);
        if(!_mm256_movemask_ps(radial)) continue;
        auto t0=_mm256_cvtps_pd(_mm256_castps256_ps128(t));
        auto t1=_mm256_cvtps_pd(_mm256_extractf128_ps(t,1));
        auto first=_mm256_cvttpd_epi32(op*t0*t0*k);
        auto last=_mm256_cvttpd_epi32(op*t1*t1*k);
        auto scale=_mm256_inserti128_si256(_mm256_castsi128_si256(first),last,1);
        // Select one all-zero or all-one word per double comparison.
        auto bits=_mm256_shuffle_ps(_mm256_castpd_ps(a),_mm256_castpd_ps(b),_MM_SHUFFLE(2,0,2,0));
        auto mask=_mm256_permute4x64_epi64(_mm256_castps_si256(bits),_MM_SHUFFLE(3,1,2,0));
        auto src=_mm256_loadu_si256(reinterpret_cast<const __m256i*>(pixels+i));
        auto value=_mm256_add_epi32(game::pixels::scale(src,_mm256_sub_epi32(full,scale)),
                                     game::pixels::scale(color,scale));
        auto keep=_mm256_and_si256(mask,_mm256_castps_si256(radial));
        _mm256_storeu_si256(reinterpret_cast<__m256i*>(pixels+i),_mm256_blendv_epi8(src,value,keep));
    }
    return i;
}
} // namespace voxics::millgame::scan
#endif
