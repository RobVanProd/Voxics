#pragma once

#include "state.hpp"
#include "../collapse/contact.hpp"

#include <cmath>

#if defined(__x86_64__) && (defined(__GNUC__) || defined(__clang__)) && !defined(VOXICS_MILL_SCALAR_FEATURES)
#include <immintrin.h>
#define VOXICS_MILL_AVX2 __attribute__((target("avx2")))
#endif

namespace voxics::lab::mill::detail {
namespace sat=collapse::collision;

// All runs in a body share a rotation. Prepare each separating axis
// only once per pair of bodies per substep. Projection distances and
// signed witnesses are still computed independently for each run.
struct ScalarFeatures {
    struct Axis {Vec3 normal,ra,rb; int index;};
    Axis axes[15];
    int count{};
    bool edges{};
    void reset() {count=0;edges=false;}
    static Vec3 projection(const sat::Shape& s,Vec3 n) {
        return abs({dot(s.axis[0],n),dot(s.axis[1],n),dot(s.axis[2],n)});
    }
    void faces(const sat::Shape& a,const sat::Shape& b) {
        for(int i=0;i<3;++i)
            axes[i]={a.axis[i],mill::axes[i],projection(b,a.axis[i]),i};
        for(int i=0;i<3;++i)
            axes[i+3]={b.axis[i],projection(a,b.axis[i]),mill::axes[i],3+i};
        count=6;
    }
    void crosses(const sat::Shape& a,const sat::Shape& b) {
        edges=true;
        for(int i=0;i<3;++i) for(int j=0;j<3;++j) {
            Vec3 n=cross(a.axis[i],b.axis[j]);
            double l=lengthSquared(n);
            if(l<1.e-18) continue;
            n*=1/std::sqrt(l);
            axes[count++]={n,projection(a,n),projection(b,n),6+3*i+j};
        }
    }
    bool closest(const sat::Shape& a,const sat::Shape& b,double margin,sat::Feature& best) {
        if(!count) faces(a,b);
        Vec3 d=b.center-a.center;
        best.gap=-std::numeric_limits<double>::infinity();
        auto test=[&](const Axis& n,double tolerance) {
            double center=dot(d,n.normal);
            double gap=std::abs(center)-(dot(n.ra,a.half)+dot(n.rb,b.half));
            if(gap>margin) return false;
            if(gap>best.gap+tolerance) best={center<0?-n.normal:n.normal,gap,n.index};
            return true;
        };
        for(int i=0;i<6;++i) if(!test(axes[i],1.e-8)) return false;
        if(!edges) crosses(a,b);
        for(int i=6;i<count;++i) if(!test(axes[i],.00025)) return false;
        return true;
    }
};

#ifdef VOXICS_MILL_AVX2
// Project four independent axes at a time. Keep the additions within
// each dot product in scalar order. A vector maximum cannot select
// the feature because face and edge ties have different tolerances.
struct Features : ScalarFeatures {
    struct Four {
        double x[4],y[4],z[4];
        void set(int i,Vec3 v) {x[i]=v.x;y[i]=v.y;z[i]=v.z;}
        VOXICS_MILL_AVX2 __m256d project(Vec3 v) const {
            auto u=_mm256_mul_pd(_mm256_loadu_pd(x),_mm256_set1_pd(v.x));
            auto w=_mm256_mul_pd(_mm256_loadu_pd(y),_mm256_set1_pd(v.y));
            auto t=_mm256_mul_pd(_mm256_loadu_pd(z),_mm256_set1_pd(v.z));
            return _mm256_add_pd(_mm256_add_pd(u,w),t);
        }
    };
    struct Group {Four normal,ra,rb;};
    Group groups[4];

    void prepare(const sat::Shape& a,const sat::Shape& b) {
        faces(a,b);
        crosses(a,b);
        // Parallel edges can reduce the axis count. Duplicate the first
        // real test into unused lanes, and never select a padding lane.
        for(int i=0;i<16;++i) {
            auto& axis=axes[i<count?i:0];
            auto& g=groups[i/4];
            g.normal.set(i%4,axis.normal);
            g.ra.set(i%4,axis.ra);
            g.rb.set(i%4,axis.rb);
        }
    }
    VOXICS_MILL_AVX2 bool packed(const sat::Shape& a,const sat::Shape& b,double margin,sat::Feature& best) {
        if(!count) prepare(a,b);
        Vec3 d=b.center-a.center;
        double gap[16];
        for(int j=0;j<4;++j) {
            const auto& g=groups[j];
            auto center=_mm256_andnot_pd(_mm256_set1_pd(-0.),g.normal.project(d));
            auto radius=_mm256_add_pd(g.ra.project(a.half),g.rb.project(b.half));
            auto q=_mm256_sub_pd(center,radius);
            if(_mm256_movemask_pd(_mm256_cmp_pd(q,_mm256_set1_pd(margin),_CMP_GT_OQ))) return false;
            _mm256_storeu_pd(gap+4*j,q);
        }
        int k=0;
        for(int i=1;i<6;++i) if(gap[i]>gap[k]+1.e-8) k=i;
        for(int i=6;i<count;++i) if(gap[i]>gap[k]+.00025) k=i;
        auto& n=axes[k];
        best={dot(d,n.normal)<0?-n.normal:n.normal,gap[k],n.index};
        return true;
    }
    bool closest(const sat::Shape& a,const sat::Shape& b,double margin,sat::Feature& best) {
        if(__builtin_cpu_supports("avx2")) return packed(a,b,margin,best);
        return ScalarFeatures::closest(a,b,margin,best);
    }
};
#undef VOXICS_MILL_AVX2
#else
using Features=ScalarFeatures;
#endif
} // namespace voxics::lab::mill::detail
