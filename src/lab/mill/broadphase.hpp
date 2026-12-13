#pragma once

#include "voxics/lab/publish/hierarchy.hpp"

#if defined(__SSE2__) && !defined(VOXICS_MILL_SCALAR_TREE)
#include <emmintrin.h>
#define VOXICS_MILL_PACKED_BOUNDS
#endif

namespace voxics::lab::mill::detail {

// Leaf tests are frequent and the rejecting axis varies with the pose.
// Test all six endpoints together. Round the first box's expansion on
// the same side as Aabb::expanded, including at exact contact.
inline bool runOverlap(const Aabb& a,const Aabb& b,double d) {
    unsigned x=(a.min.x-d<=b.max.x) & unsigned(a.max.x+d>=b.min.x);
    unsigned y=(a.min.y-d<=b.max.y) & unsigned(a.max.y+d>=b.min.y);
    unsigned z=(a.min.z-d<=b.max.z) & unsigned(a.max.z+d>=b.min.z);
    return (x & y & z)!=0;
}

// A conservative index into the exact tree. Both implementations enumerate
// the same intersecting leaves in the original longest-subtree order. The
// exact run boxes, rotations and support points remain double precision.
template<class Shape>
class RunTree : public publish::Hierarchy<Shape> {
    using Base=publish::Hierarchy<Shape>;
#ifdef VOXICS_MILL_PACKED_BOUNDS
    struct Node {
        __m128i span;
        int leaf,left,right,size;
    };
    std::vector<Node> compact;
    // Store (-min, max) in units of 1/1024 metre. Clamp before converting
    // so even a far-away body cannot wrap a coordinate to the other side.
    static __m128i pack(Aabb b) {
        auto pair=[](double x,double y) {
            auto v=_mm_mul_pd(_mm_setr_pd(x,y),_mm_set1_pd(1024));
            return _mm_cvttpd_epi32(_mm_max_pd(_mm_set1_pd(-32767),_mm_min_pd(v,_mm_set1_pd(32767))));
        };
        auto lo=_mm_unpacklo_epi64(pair(-b.min.x,-b.min.y),pair(-b.min.z,0));
        auto hi=_mm_unpacklo_epi64(pair(b.max.x,b.max.y),pair(b.max.z,0));
        return _mm_packs_epi32(lo,hi);
    }
    static __m128i opposite(__m128i y) {return _mm_shuffle_epi32(y,_MM_SHUFFLE(1,0,3,2));}
    static bool possible(__m128i x,__m128i y,__m128i threshold) {
        return !_mm_movemask_epi8(_mm_cmpgt_epi16(threshold,_mm_adds_epi16(x,y)));
    }
    template<class Test>
    void visit(const RunTree& b,int i,int j,double margin,__m128i cutoff,Test& test) const {
        for(;;) {
            const auto& x=compact[i];
            const auto& y=b.compact[j];
            if(x.size>=y.size) {
                if(x.size==1) {
                    if(runOverlap(this->nodes[i].bounds,b.nodes[j].bounds,margin))
                        test(x.leaf,y.leaf);
                    return;
                }
                auto range=opposite(y.span);
                bool l=possible(compact[x.left].span,range,cutoff);
                bool r=possible(compact[x.right].span,range,cutoff);
                if(!(l|r)) return;
                if(l&&r) visit(b,x.left,j,margin,cutoff,test);
                i=r?x.right:x.left;
            } else {
                auto range=opposite(x.span);
                bool l=possible(b.compact[y.left].span,range,cutoff);
                bool r=possible(b.compact[y.right].span,range,cutoff);
                if(!(l|r)) return;
                if(l&&r) visit(b,i,y.left,margin,cutoff,test);
                j=r?y.right:y.left;
            }
        }
    }
#else
    template<class Test>
    void visit(const RunTree& b,int i,int j,double margin,Test& test) const {
        const auto& x=this->nodes[i];
        const auto& y=b.nodes[j];
        if(!x.bounds.expanded(margin).overlaps(y.bounds)) return;
        if(x.leaf>=0 && y.leaf>=0) test(x.leaf,y.leaf);
        else if(x.size>=y.size) {
            visit(b,x.left,j,margin,test);
            visit(b,x.right,j,margin,test);
        } else {
            visit(b,i,y.left,margin,test);
            visit(b,i,y.right,margin,test);
        }
    }
#endif
public:
    void transform(const Transform& pose) {
        Base::transform(pose);
#ifdef VOXICS_MILL_PACKED_BOUNDS
        compact.resize(this->nodes.size());
        for(int i=int(compact.size())-1;i>=0;--i) {
            const auto& n=this->nodes[i];
            auto span=n.leaf>=0?pack(n.bounds):_mm_max_epi16(compact[n.left].span,compact[n.right].span);
            compact[i]={span,n.leaf,n.left,n.right,n.size};
        }
#endif
    }
    template<class Test>
    void pairs(const RunTree& b,double margin,Test test) const {
        if(this->nodes.empty() || b.nodes.empty()) return;
#ifdef VOXICS_MILL_PACKED_BOUNDS
        // Each exact overlap implies max(A)-min(B) >= -margin on
        // both signs of every axis. Clamping both endpoints cannot
        // increase a separation. Allow one unit per endpoint, one for
        // the margin and another for rounding the expanded double.
        // At larger margins enumerate all leaves and let them decide.
        auto cutoff=_mm_set1_epi16(margin>=31?-32768:-int(margin*1024)-4);
        visit(b,0,0,margin,cutoff,test);
#else
        visit(b,0,0,margin,test);
#endif
    }
};
} // namespace voxics::lab::mill::detail

#undef VOXICS_MILL_PACKED_BOUNDS
