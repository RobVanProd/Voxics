#pragma once

#include "../collapse/contact.hpp"

#include <algorithm>
#include <cstddef>
#include <vector>

#if defined(__x86_64__) && (defined(__GNUC__) || defined(__clang__)) && !defined(VOXICS_MILL_SCALAR_FEATURES)
#include <immintrin.h>
#define VOXICS_MILL_FOOTPRINT_AVX2 __attribute__((target("avx2")))
#endif

namespace voxics::lab::mill::detail {
namespace sat=collapse::collision;

// A body pair can contact along many runs. Keep the deepest witness,
// then unrepresented penetrating normals, then span the footprint.
// Earlier witnesses win ties, including ties between different runs.
class Footprint {
    struct Candidate {
        sat::Hit hit;
        double distance=1.e20;
        bool covered=false;
    };
    std::vector<Candidate> pool;

#ifdef VOXICS_MILL_FOOTPRINT_AVX2
    struct alignas(32) Group {
        double x[4],y[4],z[4],nx[4],ny[4],nz[4],gap[4],distance[4],covered[4];
    };
    std::vector<Group> groups;

    VOXICS_MILL_FOOTPRINT_AVX2 void packed(sat::Patch& p,double border) {
        const auto count=(pool.size()+3)/4;
        if(groups.size()<count) groups.resize(count);
        std::size_t best=0;
        for(std::size_t i=0;i<count*4;++i) {
            auto& g=groups[i/4];
            const int k=int(i%4);
            // Duplicate a real point in the last packet. A negative
            // distance excludes padding and previously chosen witnesses.
            const auto& h=pool[i<pool.size()?i:0].hit;
            g.x[k]=h.point.x; g.y[k]=h.point.y; g.z[k]=h.point.z;
            g.nx[k]=h.normal.x; g.ny[k]=h.normal.y; g.nz[k]=h.normal.z;
            g.gap[k]=h.gap;
            g.distance[k]=i<pool.size()?1.e20:-1.;
            g.covered[k]=0;
            if(h.gap<pool[best].hit.gap) best=i;
        }
        const auto zero=_mm256_setzero_pd();
        for(;;) {
            const auto& h=pool[best].hit;
            p.hits[p.count++]=h;
            if(p.count==8) return;
            groups[best/4].distance[best%4]=-1;
            const auto x=_mm256_set1_pd(h.point.x),y=_mm256_set1_pd(h.point.y),z=_mm256_set1_pd(h.point.z);
            const auto nx=_mm256_set1_pd(h.normal.x),ny=_mm256_set1_pd(h.normal.y),nz=_mm256_set1_pd(h.normal.z);
            auto winner=zero,index=zero;
            auto positions=_mm256_setr_pd(0.,1.,2.,3.);
            for(std::size_t i=0;i<count;++i) {
                auto& g=groups[i];
                auto cosine=_mm256_load_pd(g.nx)*nx+_mm256_load_pd(g.ny)*ny+_mm256_load_pd(g.nz)*nz;
                auto seen=_mm256_or_pd(_mm256_load_pd(g.covered),
                                       _mm256_cmp_pd(cosine,_mm256_set1_pd(.94),_CMP_GT_OQ));
                auto u=_mm256_load_pd(g.x)-x,v=_mm256_load_pd(g.y)-y,w=_mm256_load_pd(g.z)-z;
                auto d=_mm256_min_pd(u*u+v*v+w*w,_mm256_load_pd(g.distance));
                _mm256_store_pd(g.covered,seen);
                _mm256_store_pd(g.distance,d);

                auto gap=_mm256_load_pd(g.gap);
                auto far=_mm256_cmp_pd(gap,_mm256_set1_pd(border),_CMP_GT_OQ);
                auto score=_mm256_blendv_pd(d,d*_mm256_set1_pd(.14),far);
                auto novel=_mm256_andnot_pd(seen,_mm256_cmp_pd(gap,zero,_CMP_LT_OQ));
                score=_mm256_blendv_pd(score,_mm256_set1_pd(1.e6)-gap,novel);
                auto duplicate=_mm256_and_pd(seen,_mm256_cmp_pd(d,_mm256_set1_pd(1.e-10),_CMP_LT_OQ));
                auto skip=_mm256_or_pd(duplicate,_mm256_cmp_pd(d,zero,_CMP_LT_OQ));
                auto wins=_mm256_andnot_pd(skip,_mm256_cmp_pd(score,winner,_CMP_GT_OQ));
                index=_mm256_blendv_pd(index,positions,wins);
                winner=_mm256_blendv_pd(winner,score,wins);
                positions=_mm256_add_pd(positions,_mm256_set1_pd(4.));
            }
            // Each lane retained its first strictly positive maximum.
            // Break cross-lane ties by input index, independent of lane.
            double value[4],id[4];
            _mm256_storeu_pd(value,winner);
            _mm256_storeu_pd(id,index);
            double score=0;
            best=pool.size();
            for(int k=0;k<4;++k) {
                if(value[k]>score || (value[k]==score && score>0 && std::size_t(id[k])<best)) {
                    best=std::size_t(id[k]);
                    score=value[k];
                }
            }
            if(best==pool.size()) return;
        }
    }
#endif

public:
    void clear() {pool.clear();}
    void add(const sat::Hit& h) {pool.push_back({h});}

    void scalar(sat::Patch& p,double border) {
        p.count=0;
        if(pool.empty()) return;
        int best=0;
        for(int i=1;i<int(pool.size());++i)
            if(pool[i].hit.gap<pool[best].hit.gap) best=i;
        while(best>=0 && p.count<8) {
            sat::Hit h=p.hits[p.count++]=pool[best].hit;
            if(p.count==8) break;
            pool[best].distance=-1;
            double score=0;
            best=-1;
            for(int i=0;i<int(pool.size());++i) {
                auto& x=pool[i];
                if(x.distance<0) continue;
                x.covered=x.covered || dot(x.hit.normal,h.normal)>.94;
                x.distance=std::min(x.distance,lengthSquared(x.hit.point-h.point));
                if(x.covered && x.distance<1.e-10) continue;
                double s=x.hit.gap<0 && !x.covered?1.e6-x.hit.gap:
                         x.distance*(x.hit.gap>border?.14:1.);
                if(s>score) {score=s;best=i;}
            }
        }
    }

    // The caller clears the candidates before starting another pair.
    void reduce(sat::Patch& p,double border) {
#ifdef VOXICS_MILL_FOOTPRINT_AVX2
        if(pool.size()>=8 && __builtin_cpu_supports("avx2")) {
            p.count=0;
            packed(p,border);
            return;
        }
#endif
        scalar(p,border);
    }
};
#ifdef VOXICS_MILL_FOOTPRINT_AVX2
#undef VOXICS_MILL_FOOTPRINT_AVX2
#endif
} // namespace voxics::lab::mill::detail
