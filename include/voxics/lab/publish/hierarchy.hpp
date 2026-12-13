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
// independent of nth_element implementation. Only bounds move each step.
template<class Shape=Proxy>
struct Hierarchy {
    std::vector<Box> local;
    std::vector<Shape> boxes;
    std::vector<Branch> nodes;
    std::vector<int> order;
    double reach{};
    Aabb bounds{};

    int build(int first,int end) {
        int ix=int(nodes.size());
        auto& n=nodes.emplace_back();
        n.size=end-first;
        if(n.size==1) {n.leaf=order[first];return ix;}
        Aabb b;
        for(int i=first;i<end;++i) b.include(local[order[i]].center);
        Vec3 d=b.max-b.min;
        int k=d.x>=d.y?0:1;
        if(d.z>d[k]) k=2;
        int mid=first+(end-first)/2;
        std::nth_element(order.begin()+first,order.begin()+mid,order.begin()+end,[&](int a,int b) {
            double x=local[a].center[k],y=local[b].center[k];
            return x==y?a<b:x<y;
        });
        int l=build(first,mid),r=build(mid,end);
        nodes[ix].left=l;
        nodes[ix].right=r;
        return ix;
    }
    void seal() {
        int count=int(local.size());
        nodes.clear();
        nodes.reserve(2*count);
        boxes.resize(count);
        order.resize(count);
        std::iota(order.begin(),order.end(),0);
        if(count) build(0,count);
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
