// C2 detached geometry. The caller owns separate candidate selection.
// No grid lookup, AABB contact, witness projection or ground truth here.
#pragma once
#include "voxics/collision.hpp"
#include <algorithm>
#include <array>
#include <bit>
#include <cstdint>
#include <limits>

namespace voxics::open_edge {

struct Pose {
    const CollisionShape* shape;
    Transform frame;
    Vec3 com,v,w;
};
struct Witness {
    Vec3 a,b,n;
    double gap{},vn{},entry{},clearance{};
    std::uint64_t feature{};
};
struct Batch {
    Witness first{};
    unsigned eligible{},pairs{},tested{},geometric{},approaching{};
    bool unsupported{};
};
struct Edge {
    Vec3 local;
    std::uint32_t id;
    unsigned axis,mask;
};
inline unsigned axis(Vec3 d) {return d.x!=0.?0U:(d.y!=0.?1U:2U);}

// Enumerate one side of each *convex* open segment. At a seam both
// patches supply the same incidence; at a re-entrant edge the second
// direction points inward relative to the patch side; at a diagonal
// edge at least one further direction is present. Reject all three.
template<class F>
inline void features(const CollisionShape& shape,F visit) {
    std::uint32_t i=0;
    for(const auto& patch:shape.surfacePatches()){
        const auto face=unsigned(patch.incident_normal_mask);
        const auto f=unsigned(std::countr_zero(face))/2;
        for(unsigned side=0;side<4;++side){
            const auto transverse=side<2?patch.edge_u:patch.edge_v;
            const auto j=axis(transverse);
            if(j<=f)continue;
            const auto mask=face|(1U<<(2*j+(1-(side&1))));
            if(unsigned(patch.edge_masks[side])!=mask)continue;
            visit(Edge{patch.origin+transverse*double(side&1),4*i+side,
                       axis(side<2?patch.edge_v:patch.edge_u),mask});
        }
        ++i;
    }
}

inline bool supports(const Edge& e,Vec3 outward) {
    for(unsigned j=0;j<3;++j)if(j!=e.axis) {
        if(std::abs(outward[j])<=1.e-10 || !(e.mask&(1U<<(2*j+unsigned(outward[j]<0)))))return false;
    }
    return std::abs(outward[e.axis])<1.e-10;
}

inline Batch search(const Pose& a,const Pose& b,double margin,double h) {
    Batch result;
    // Skip oversized domains rather than partially scanning a feature set.
    constexpr std::size_t max_faces=512;
    const double ha=a.shape->voxelSize(),hb=b.shape->voxelSize();
    if(!(margin>0 && h>0 && margin<std::min(ha,hb)*.5) ||
       a.shape->surfacePatches().size()>max_faces || b.shape->surfacePatches().size()>max_faces) {
        result.unsupported=true;return result;
    }
    const auto axes=[](const Pose& p) {
        return std::array<Vec3,3>{rotate(p.frame.rotation,{1,0,0}),
            rotate(p.frame.rotation,{0,1,0}),rotate(p.frame.rotation,{0,0,1})};
    };
    const auto A=axes(a),B=axes(b);
    features(*a.shape,[&](const Edge& x) {
        const Vec3 u=A[x.axis],p=a.frame.apply(x.local);
        // Clip b's search to the one-dimensional support cones of this edge.
        std::array<Vec3,3> normals{},target_cones{};
        std::array<bool,3> possible{};
        for(unsigned j=0;j<3;++j){
            const Vec3 axis=cross(u,B[j]);
            const auto n2=lengthSquared(axis);
            if(n2<=1.e-12)continue;
            Vec3 n=axis/std::sqrt(n2);
            Vec3 need=-inverseRotate(a.frame.rotation,n);
            if(!supports(x,need)){
                if(!supports(x,-need))continue;
                n=-n;
            }
            normals[j]=n;
            target_cones[j]=inverseRotate(b.frame.rotation,n);
            possible[j]=true;
        }
        features(*b.shape,[&](const Edge& y){
            ++result.pairs;
            if(!possible[y.axis]||!supports(y,target_cones[y.axis]))return;
            const auto n=normals[y.axis],v=B[y.axis],delta=p-b.frame.apply(y.local);
            const double gap=dot(n,delta);
            if(!(gap>=0 && gap<=margin))return;
            ++result.tested;
            const double f=dot(u,v),den=1-f*f;
            if(den<=1.e-12)return;
            const double s=(f*dot(delta,v)-dot(delta,u))/den;
            const double t=dot(delta,v)+f*s;
            const double clearance=std::min({s,ha-s,t,hb-t});
            if(!(clearance>margin))return;
            Vec3 pa=x.local,pb=y.local;
            pa[x.axis]+=s;pb[y.axis]+=t;
            const auto wa=a.frame.apply(pa),wb=b.frame.apply(pb);
            if(lengthSquared(wa-wb-n*gap)>1.e-18*std::min(ha*ha,hb*hb))return;
            ++result.geometric;
            const auto va=a.v+cross(a.w,wa-a.com),vb=b.v+cross(b.w,wb-b.com);
            const double speed=dot(va-vb,n);
            if(speed>=0)return;
            ++result.approaching;
            if(-h*speed<=gap)return;
            const auto key=(std::uint64_t(x.id)<<32)|y.id;
            const auto entry=gap/-speed;
            if(!result.eligible||entry<result.first.entry||
               (entry==result.first.entry && key<result.first.feature))
                result.first=Witness{pa,pb,n,gap,speed,entry,clearance,key};
            ++result.eligible;
        });
    });
    return result;
}
}
