#pragma once

// Optional x86-64 raster kernels. Keep the portable path for the browser,
// other platforms and pixel comparison tests. These never touch the world.
#if defined(__x86_64__) && (defined(__GNUC__) || defined(__clang__)) && !defined(VOXICS_SCALAR_PIXELS)
#include <immintrin.h>
#include <cstdint>
#define VOXICS_AVX2 __attribute__((target("avx2")))

namespace voxics::game::pixels {

inline bool available() { return __builtin_cpu_supports("avx2"); }

VOXICS_AVX2 inline __m256i scale(__m256i c,__m256i k) {
    const auto rb=_mm256_set1_epi32(0xff00ff);
    const auto g=_mm256_set1_epi32(0xff00);
    auto a=_mm256_mullo_epi32(_mm256_and_si256(c,rb),k);
    auto b=_mm256_mullo_epi32(_mm256_and_si256(c,g),k);
    return _mm256_or_si256(_mm256_and_si256(_mm256_srli_epi32(a,8),rb),
                           _mm256_and_si256(_mm256_srli_epi32(b,8),g));
}

// Same four bilinear shadow tests as the scalar reference. Invalid lanes
// sample texel zero and cannot write a pixel. The caller handles the tail.
VOXICS_AVX2 inline int shadows(int x,int end,std::uint32_t* pixels,const float* depth,
                              const float* map,int stride,float ex,float ey,float ez,
                              float sx,float sy,float sz,float dx,float dy,float dz) {
    const auto one=_mm256_set1_ps(1.f),zero=_mm256_setzero_ps();
    const auto hi=_mm256_set1_ps(float(stride-1));
    for(;x+8<=end;x+=8) {
        auto* target=reinterpret_cast<__m256i*>(pixels+x);
        const auto src=_mm256_loadu_si256(target);
        const auto power=_mm256_srli_epi32(src,24);
        if(_mm256_testz_si256(power,power)) continue;
        const auto offset=_mm256_add_ps(_mm256_set1_ps(float(x)),_mm256_setr_ps(0,1,2,3,4,5,6,7));
        const auto z=_mm256_div_ps(one,_mm256_max_ps(_mm256_loadu_ps(depth+x),_mm256_set1_ps(1e-20f)));
        const auto u=_mm256_set1_ps(ex)+(_mm256_set1_ps(sx)+offset*_mm256_set1_ps(dx))*z;
        const auto v=_mm256_set1_ps(ey)+(_mm256_set1_ps(sy)+offset*_mm256_set1_ps(dy))*z;
        auto valid=_mm256_castsi256_ps(_mm256_cmpgt_epi32(power,_mm256_setzero_si256()));
        valid=_mm256_and_ps(valid,_mm256_cmp_ps(u,zero,_CMP_GE_OQ));
        valid=_mm256_and_ps(valid,_mm256_cmp_ps(v,zero,_CMP_GE_OQ));
        valid=_mm256_and_ps(valid,_mm256_cmp_ps(u,hi,_CMP_LT_OQ));
        valid=_mm256_and_ps(valid,_mm256_cmp_ps(v,hi,_CMP_LT_OQ));
        if(!_mm256_movemask_ps(valid)) continue;
        auto a=_mm256_cvttps_epi32(u),b=_mm256_cvttps_epi32(v);
        auto index=_mm256_add_epi32(a,_mm256_mullo_epi32(b,_mm256_set1_epi32(stride)));
        index=_mm256_and_si256(index,_mm256_castps_si256(valid));
        const auto d=(_mm256_set1_ps(ez)+(_mm256_set1_ps(sz)+offset*_mm256_set1_ps(dz))*z)+_mm256_set1_ps(.068f);
        const auto fx=u-_mm256_cvtepi32_ps(a),fy=v-_mm256_cvtepi32_ps(b);
        auto s00=_mm256_cmp_ps(d,_mm256_i32gather_ps(map,index,4),_CMP_LT_OQ);
        auto s10=_mm256_cmp_ps(d,_mm256_i32gather_ps(map+1,index,4),_CMP_LT_OQ);
        auto s01=_mm256_cmp_ps(d,_mm256_i32gather_ps(map+stride,index,4),_CMP_LT_OQ);
        auto s11=_mm256_cmp_ps(d,_mm256_i32gather_ps(map+stride+1,index,4),_CMP_LT_OQ);
        auto lo_y=_mm256_and_ps(s00,one-fx)+_mm256_and_ps(s10,fx);
        auto hi_y=_mm256_and_ps(s01,one-fx)+_mm256_and_ps(s11,fx);
        const auto cover=lo_y*(one-fy)+hi_y*fy;
        valid=_mm256_and_ps(valid,_mm256_cmp_ps(cover,zero,_CMP_GT_OQ));
        if(!_mm256_movemask_ps(valid)) continue;
        auto amount=_mm256_cvttps_epi32(_mm256_cvtepi32_ps(power)*cover);
        // (n * 5243) >> 17 equals floor(n / 25) for 0 <= n <= 255*23.
        auto dark=_mm256_srli_epi32(_mm256_mullo_epi32(amount,_mm256_set1_epi32(23*5243)),17);
        auto bias=_mm256_mullo_epi32(_mm256_srli_epi32(amount,4),_mm256_set1_epi32(0x010203));
        auto out=_mm256_add_epi32(scale(src,_mm256_sub_epi32(_mm256_set1_epi32(256),dark)),bias);
        _mm256_storeu_si256(target,_mm256_blendv_epi8(src,out,_mm256_castps_si256(valid)));
    }
    return x;
}

// SIMD texture coordinates for the horizontal apron. Use doubles in
// exactly the scalar evaluation order, even at material boundaries.
VOXICS_AVX2 inline int apron(int x,int end,std::uint32_t* dst,const int* colors,double hw,
                            double sx,double sz,double dx,double dz) {
    auto sign=_mm256_set1_pd(-0.);
    for(;x+4<=end;x+=4) {
        auto offset=_mm256_set1_pd(double(x))+_mm256_setr_pd(.5,1.5,2.5,3.5)-_mm256_set1_pd(hw);
        auto wx=_mm256_set1_pd(sx)+_mm256_set1_pd(dx)*offset;
        auto wz=_mm256_set1_pd(sz)+_mm256_set1_pd(dz)*offset;
        auto u=_mm256_cvttpd_epi32((wx+_mm256_set1_pd(80))*_mm256_set1_pd(52));
        auto v=_mm256_cvttpd_epi32((wz+_mm256_set1_pd(80))*_mm256_set1_pd(52));
        auto uv=_mm_or_si128(_mm_and_si128(u,_mm_set1_epi32(255)),
                             _mm_and_si128(_mm_slli_epi32(v,8),_mm_set1_epi32(0xff00)));
        auto ax=_mm256_andnot_pd(sign,wx),az=_mm256_andnot_pd(sign,wz);
        auto area=_mm256_and_pd(_mm256_cmp_pd(ax,_mm256_set1_pd(10.2),_CMP_LT_OQ),
                                _mm256_cmp_pd(az,_mm256_set1_pd(6.15),_CMP_LT_OQ));
        auto line=_mm256_and_pd(_mm256_cmp_pd(az,_mm256_set1_pd(8.95),_CMP_GT_OQ),
                                _mm256_cmp_pd(az,_mm256_set1_pd(9.55),_CMP_LT_OQ));
        auto layer=_mm256_or_pd(_mm256_and_pd(area,_mm256_set1_pd(65536)),
                                _mm256_and_pd(line,_mm256_set1_pd(131072)));
        auto id=_mm_or_si128(uv,_mm256_cvttpd_epi32(layer));
        _mm_storeu_si128(reinterpret_cast<__m128i*>(dst+x),_mm_i32gather_epi32(colors,id,4));
    }
    return x;
}


// Eight pairs of columns at half resolution. Shuffle the two loads so
// the taps correspond to 0,2,8,10,4,6,12,14. Restore order only when
// there is a surface to darken.
VOXICS_AVX2 inline __m256 even(const float* z) {
    return _mm256_shuffle_ps(_mm256_loadu_ps(z),_mm256_loadu_ps(z+8),_MM_SHUFFLE(2,0,2,0));
}
VOXICS_AVX2 inline __m256 tap(const float* z,__m256 center,__m256 unit) {
    auto d=(even(z)-center)*unit;
    auto distance=_mm256_andnot_ps(_mm256_set1_ps(-0.f),d);
    auto delta=_mm256_max_ps(_mm256_set1_ps(-1),_mm256_min_ps(_mm256_set1_ps(1),d));
    return delta*_mm256_max_ps(_mm256_setzero_ps(),_mm256_set1_ps(1)-distance*_mm256_set1_ps(.115f));
}
VOXICS_AVX2 inline int contact(int x,int end,std::uint32_t* dst,const float* depth,int w,int radius) {
    const int offsets[]={radius,radius*w,2+2*w,2-2*w};
    for(;x+15<end;x+=16) {
        auto z=depth+x;
        auto center=even(z);
        auto valid=_mm256_cmp_ps(center,_mm256_set1_ps(.013f),_CMP_GE_OQ);
        if(!_mm256_movemask_ps(valid)) continue;
        auto unit=_mm256_set1_ps(1)/_mm256_max_ps(_mm256_set1_ps(1e-20f),center*center*_mm256_set1_ps(.25f));
        auto amount=_mm256_setzero_ps();
        for(int delta:offsets) {
            auto sum=tap(z+delta,center,unit)+tap(z-delta,center,unit);
            amount+=_mm256_max_ps(_mm256_setzero_ps(),sum-_mm256_set1_ps(.035f));
        }
        valid=_mm256_and_ps(valid,_mm256_cmp_ps(amount,_mm256_set1_ps(.08f),_CMP_GT_OQ));
        if(!_mm256_movemask_ps(valid)) continue;
        auto shade=_mm256_sub_epi32(_mm256_set1_epi32(256),
                                   _mm256_cvttps_epi32(_mm256_set1_ps(22)*amount));
        for(int half:{0,8}) {
            // Unpack the earlier lane order directly into two adjacent
            // screen pixels in each 128-bit half.
            auto idx=half==0?_mm256_setr_epi32(0,0,1,1,4,4,5,5):_mm256_setr_epi32(2,2,3,3,6,6,7,7);
            auto active=_mm256_permutevar8x32_ps(valid,idx);
            if(!_mm256_movemask_ps(active)) continue;
            auto base=_mm256_permutevar8x32_ps(center,idx);
            auto weight=_mm256_permutevar8x32_ps(unit,idx);
            auto factor=_mm256_permutevar8x32_epi32(shade,idx);
            for(int offset:{half,half+w}) {
                auto diff=_mm256_andnot_ps(_mm256_set1_ps(-0.f),_mm256_loadu_ps(z+offset)-base);
                auto same=_mm256_cmp_ps(diff*weight,_mm256_set1_ps(1.7f),_CMP_LT_OQ);
                auto mask=_mm256_castps_si256(_mm256_and_ps(same,active));
                auto target=reinterpret_cast<__m256i*>(dst+x+offset);
                auto src=_mm256_loadu_si256(target);
                _mm256_storeu_si256(target,_mm256_blendv_epi8(src,scale(src,factor),mask));
            }
        }
    }
    return x;
}


// Depth and material lookup for long opaque scanline spans. Each material
// is 256 x 256 bytes plus one padding word for the final unaligned load.
VOXICS_AVX2 inline int paint(int end,float* depth,std::uint32_t* dest,const int* tile,
                            float start,float dz,int u,int v,int du,int dv,std::uint32_t color) {
    auto x8=_mm256_setr_epi32(0,1,2,3,4,5,6,7);
    auto tint=_mm256_set1_epi32(int(color));
    auto mask=_mm256_set1_epi32(255);
    int i=0;
    for(;i+8<=end;i+=8) {
        auto x=_mm256_add_epi32(x8,_mm256_set1_epi32(i));
        auto z=_mm256_set1_ps(start)+_mm256_cvtepi32_ps(x)*_mm256_set1_ps(dz);
        auto before=_mm256_loadu_ps(depth+i);
        auto visible=_mm256_cmp_ps(z,before,_CMP_GT_OQ);
        int bits=_mm256_movemask_ps(visible);
        if(!bits) continue;
        _mm256_storeu_ps(depth+i,_mm256_blendv_ps(before,z,visible));
        auto s=_mm256_add_epi32(_mm256_set1_epi32(u),_mm256_mullo_epi32(x,_mm256_set1_epi32(du)));
        auto t=_mm256_add_epi32(_mm256_set1_epi32(v),_mm256_mullo_epi32(x,_mm256_set1_epi32(dv)));
        auto uv=_mm256_or_si256(_mm256_and_si256(_mm256_srli_epi32(s,12),mask),
                                _mm256_and_si256(_mm256_srli_epi32(t,4),_mm256_set1_epi32(0xff00)));
        auto value=_mm256_and_si256(_mm256_i32gather_epi32(tile,uv,1),mask);
        auto rgb=_mm256_or_si256(scale(tint,value),_mm256_set1_epi32(int(color&0xff000000u)));
        auto out=reinterpret_cast<__m256i*>(dest+i);
        if(bits!=255) rgb=_mm256_blendv_epi8(_mm256_loadu_si256(out),rgb,_mm256_castps_si256(visible));
        _mm256_storeu_si256(out,rgb);
    }
    return i;
}


// Four independent water colors in double precision, matching the
// scalar operation order and truncation before packing.
VOXICS_AVX2 inline __m128i glint(const double* ripple,std::uint32_t water,double clear) {
    auto t=_mm256_set1_pd(.12)+_mm256_loadu_pd(ripple)*_mm256_set1_pd(clear);
    auto a=_mm256_set1_pd(1.)-t;
    auto r=_mm256_cvttpd_epi32(_mm256_set1_pd(water>>16)*a+_mm256_set1_pd(228)*t);
    auto g=_mm256_cvttpd_epi32(_mm256_set1_pd((water>>8)&255)*a+_mm256_set1_pd(241)*t);
    auto b=_mm256_cvttpd_epi32(_mm256_set1_pd(water&255)*a+_mm256_set1_pd(245)*t);
    return _mm_or_si128(_mm_or_si128(_mm_slli_epi32(r,16),_mm_slli_epi32(g,8)),b);
}

// Derive the lane permutation from the same run boundaries as the
// reference. Each of the two 30-pixel spans has its own eight colors.
template<const auto& Limits,int First,int Offset>
VOXICS_AVX2 inline void expand(std::uint32_t* dst,__m256i palette) {
    constexpr auto index=[](int x) {
        int j=0;
        while(x+Offset>=Limits[First+j+1]) ++j;
        return j;
    };
    auto lanes=_mm256_setr_epi32(index(0),index(1),index(2),index(3),index(4),index(5),index(6),index(7));
    auto* out=reinterpret_cast<__m256i*>(dst+Offset);
    _mm256_storeu_si256(out,_mm256_permutevar8x32_epi32(palette,lanes));
}
template<const auto& Limits,int First>
VOXICS_AVX2 inline void water(std::uint32_t* dst,const double* ripple,std::uint32_t base,double clear) {
    constexpr int x=Limits[First];
    static_assert(Limits[First+8]-x==30);
    auto palette=_mm256_set_m128i(glint(ripple+First+4,base,clear),glint(ripple+First,base,clear));
    expand<Limits,First,x>(dst,palette);
    expand<Limits,First,x+8>(dst,palette);
    expand<Limits,First,x+16>(dst,palette);
    // Last two pixels overlap the previous store. Do not cross the span.
    expand<Limits,First,x+22>(dst,palette);
}


// Eight quarter-resolution smoke samples. Each lane reads the same
// top-left depth as the reference. The padded cloud map makes even a
// four-byte gather at texel 65535 valid.
VOXICS_AVX2 inline int smoke(int x,int end,const float* depth,unsigned short* fog,
                            const int* clouds,int center,int step,int row,unsigned seed,
                            float falloff,float opacity,float limit) {
    auto offset=_mm256_setr_epi32(0,4,8,12,16,20,24,28);
    auto unit=_mm256_set1_epi32(256);
    for(;x+8<=end;x+=8) {
        auto z=_mm256_i32gather_ps(depth+x*4,offset,4);
        auto visible=_mm256_cmp_ps(z,_mm256_set1_ps(limit),_CMP_LE_OQ);
        if(!_mm256_movemask_ps(visible)) continue;
        auto d=_mm256_add_epi32(_mm256_set1_epi32(4*x-center),offset);
        auto u=_mm256_srai_epi32(_mm256_mullo_epi32(d,_mm256_set1_epi32(step)),9);
        auto cover=_mm256_set1_ps(falloff)-_mm256_cvtepi32_ps(_mm256_mullo_epi32(u,u))*_mm256_set1_ps(1.f/16384);
        visible=_mm256_and_ps(visible,_mm256_cmp_ps(cover,_mm256_setzero_ps(),_CMP_GT_OQ));
        if(!_mm256_movemask_ps(visible)) continue;
        auto ix=_mm256_add_epi32(u,_mm256_set1_epi32(int(seed&255)+128));
        ix=_mm256_or_si256(_mm256_and_si256(ix,_mm256_set1_epi32(255)),_mm256_set1_epi32(row*256));
        auto grain=_mm256_and_si256(_mm256_i32gather_epi32(clouds,ix,1),_mm256_set1_epi32(255));
        auto density=_mm256_cvtepi32_ps(_mm256_add_epi32(grain,_mm256_set1_epi32(63)));
        auto alpha=_mm256_cvttps_epi32(cover*_mm256_set1_ps(opacity)*density);
        alpha=_mm256_and_si256(alpha,_mm256_castps_si256(visible));
        auto* p=reinterpret_cast<__m128i*>(fog+x);
        auto old=_mm256_cvtepu16_epi32(_mm_loadu_si128(p));
        auto increment=_mm256_mullo_epi32(_mm256_sub_epi32(unit,old),alpha);
        auto result=_mm256_add_epi32(old,_mm256_srli_epi32(increment,8));
        _mm_storeu_si128(p,_mm_packus_epi32(_mm256_castsi256_si128(result),_mm256_extracti128_si256(result,1)));
    }
    return x;
}

// Two adjacent groups of four pixels share an interpolation endpoint.
// Skip fully clear groups so their high byte stays untouched.
VOXICS_AVX2 inline int composite(int x,int last,std::uint32_t* dst,const unsigned short* top,
                                const unsigned short* bottom,int v) {
    const auto step=_mm256_setr_epi32(0,1,2,3,0,1,2,3);
    const auto tint=_mm256_set1_epi32(0xc9b69b);
    int left=top[x]*(4-v)+bottom[x]*v;
    for(;x+2<=last;x+=2) {
        int mid=top[x+1]*(4-v)+bottom[x+1]*v;
        int right=top[x+2]*(4-v)+bottom[x+2]*v;
        if((left|mid|right)>0) {
            auto a=_mm256_set_m128i(_mm_set1_epi32(mid),_mm_set1_epi32(left));
            auto b=_mm256_set_m128i(_mm_set1_epi32(right),_mm_set1_epi32(mid));
            auto ramp=_mm256_mullo_epi32(_mm256_sub_epi32(b,a),step);
            auto alpha=_mm256_srli_epi32(_mm256_add_epi32(_mm256_slli_epi32(a,2),ramp),4);
            auto* p=reinterpret_cast<__m256i*>(dst+4*x);
            auto src=_mm256_loadu_si256(p);
            auto shade=scale(src,_mm256_sub_epi32(_mm256_set1_epi32(256),alpha));
            auto clear=_mm256_cmpeq_epi32(_mm256_or_si256(a,b),_mm256_setzero_si256());
            auto result=_mm256_add_epi32(shade,scale(tint,alpha));
            _mm256_storeu_si256(p,_mm256_blendv_epi8(result,src,clear));
        }
        left=right;
    }
    return x;
}


} // namespace voxics::game::pixels
#endif
