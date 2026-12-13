#pragma once

#include "voxics/lab/publish/geometry.hpp"

#include <algorithm>
#include <array>
#include <numeric>

namespace voxics::lab::publish {

struct Proxy {
    std::array<Vec3,3> axis;
    Vec3 center,half;
    Aabb bounds;
};

struct Branch {
    Aabb bounds;
    int leaf=-1,left{},right{},size{};
};

// A balanced BVH on occupied runs, with a deterministic tie-breaker
// on the original run ID. Only bounds move each step.
template<class Shape=Proxy>
struct Hierarchy {
    std::vector<Box> local;
    std::vector<Shape> boxes;
    std::vector<Branch> nodes;
    std::vector<int> order;
    double reach{};
    Aabb bounds{};

private:
    using Axes=std::array<int*,3>;
    // Distribute centers monotonically into bins once per axis. Preserve
    // source order on ties. The bins are only a sorting aid: centers in
    // the same bin can differ even by a single representable value.
    void sortAxis(int k,int* sorted,int* bin,int* count,int n,const Aabb& domain) const {
        auto lo=domain.min[k],width=domain.max[k]-lo;
        auto less=[&](int a,int b) {
            double x=local[a].center[k],y=local[b].center[k];
            return x==y?a<b:x<y;
        };
        double scale=width>0?(n-1)/width:0;
        if(!std::isfinite(width) || !std::isfinite(scale) || scale==0) {
            std::iota(sorted,sorted+n,0);
            if(width) std::sort(sorted,sorted+n,less);
            return;
        }
        std::fill_n(count,n+1,0);
        for(int i=0;i<n;++i) {
            bin[i]=std::min(n-1,int((local[i].center[k]-lo)*scale));
            ++count[bin[i]];
        }
        std::partial_sum(count,count+n,count);
        count[n]=n;
        for(int i=n;i--;) sorted[--count[bin[i]]]=i;
        for(int b=0;b<n;++b) {
            auto first=sorted+count[b],end=sorted+count[b+1];
            if(end-first<2) continue;
            // Already ordered if all centers tie, the common lattice case.
            for(auto pair=first+1;pair!=end;++pair)
                if(local[*pair].center[k]<local[pair[-1]].center[k]) {
                    std::sort(first,end,less);
                    break;
                }
        }
    }

    int split(Axes ids,int n,int first,int* scratch,int* side) {
        int ix=int(nodes.size());
        auto& node=nodes.emplace_back();
        node.size=n;
        if(n==1) {
            node.leaf=order[first]=ids[0][0];
            return ix;
        }
        // Choose the original longest axis and original median. Stable
        // partitioning leaves the other axes sorted on both children.
        auto range=[&](int k) {
            return local[ids[k][n-1]].center[k]-local[ids[k][0]].center[k];
        };
        auto x=range(0),y=range(1);
        int k=range(2)>std::max(x,y)?2:(y>x?1:0);
        int left=n/2;
        if(n==2) {
            for(int i=0;i<2;++i) {
                auto& child=nodes.emplace_back();
                child.size=1;
                child.leaf=order[first+i]=ids[k][i];
            }
            node.left=ix+1;
            node.right=ix+2;
            return ix;
        }
        for(int i=0;i<n;++i) side[ids[k][i]]=i>=left;
        for(int j=0;j<3;++j) if(j!=k) {
            int l=0,r=0;
            auto p=ids[j];
            for(int i=0;i<n;++i) {
                int id=p[i];
                // Advance one stream. The other tentative write is
                // overwritten on the next append or during the copy.
                p[l]=id;
                scratch[r]=id;
                l+=1-side[id];
                r+=side[id];
            }
            std::copy_n(scratch,r,p+left);
        }
        node.left=split(ids,left,first,scratch,side);
        for(auto& column:ids) column+=left;
        node.right=split(ids,n-left,first+left,scratch,side);
        return ix;
    }
public:
    void seal() {
        if(local.size()>std::numeric_limits<int>::max()/2)
            throw std::length_error("collision hierarchy too large");
        int n=int(local.size());
        nodes.clear();
        nodes.reserve(2*n);
        boxes.resize(n);
        order.resize(n);
        if(!n) return;
        Aabb domain;
        for(auto& box:local) {
            if(!finite(box.center)) throw std::domain_error("nonfinite run center");
            domain.include(box.center);
        }
        auto work=std::make_unique_for_overwrite<int[]>(5*local.size()+1);
        Axes ids{work.get(),work.get()+n,work.get()+2*n};
        auto scratch=ids[2]+n,side=scratch+n;
        for(int k=0;k<3;++k) sortAxis(k,ids[k],scratch,side,n,domain);
        split(ids,n,0,scratch,side);
    }

    void transform(const Transform& t) {
        constexpr Vec3 axes[3]={{1,0,0},{0,1,0},{0,0,1}};
        std::array<Vec3,3> axis={rotate(t.rotation,axes[0]),rotate(t.rotation,axes[1]),rotate(t.rotation,axes[2])};
        Vec3 x=abs(axis[0]),y=abs(axis[1]),z=abs(axis[2]);
        for(size_t i=0;i<boxes.size();++i) {
            auto [p,h]=local[i];
            Vec3 c=t.apply(p),r=x*h.x+y*h.y+z*h.z;
            boxes[i]={axis,c,h,{c-r,c+r}};
        }
        for(int i=int(nodes.size())-1;i>=0;--i) {
            auto& n=nodes[i];
            if(n.leaf>=0) n.bounds=boxes[n.leaf].bounds;
            else {
                n.bounds=nodes[n.left].bounds;
                n.bounds.include(nodes[n.right].bounds.min);
                n.bounds.include(nodes[n.right].bounds.max);
            }
        }
        bounds=nodes.empty()?Aabb{}:nodes.front().bounds;
    }
};

} // namespace voxics::lab::publish
