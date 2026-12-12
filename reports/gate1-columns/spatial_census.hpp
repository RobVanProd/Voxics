#pragma once
// Detached R4B pair-tape census; no World callback or reduced-set change.
#include "voxics/collision.hpp"
#include <array>
#include <cstdint>
#include <iostream>
#include <map>
#include <stdexcept>
#include <vector>

namespace voxics::spatial {

struct Hull {
    std::array<Vec3,20> axis{};
    std::array<double,20> support{};
    explicit Hull(const CollisionShape& shape) {
        std::size_t next=0;
        for(int i=-1;i<=1;++i)for(int j=-1;j<=1;++j)for(int k=-1;k<=1;++k) {
            if(i*i+j*j+k*k<2)continue;
            const Vec3 n=normalized(Vec3{double(i),double(j),double(k)});
            double v=-1e300;
            for(const auto& p:shape.surfaceSamples())if(p.is_corner)
                v=std::max(v,dot(n,p.local_position));
            axis.at(next)=n;support.at(next++)=v;
        }
        if(next!=20)throw std::runtime_error("hull directions");
    }
    bool outside(Vec3 p,Vec3 u,Vec3 v,double margin)const {
        for(std::size_t k=0;k<axis.size();++k){
            const auto n=axis[k];
            const double lo=dot(n,p)+std::min(0.,dot(n,u))+std::min(0.,dot(n,v));
            if(lo>support[k]+margin)return true;
        }
        return false;
    }
};

inline std::map<const CollisionShape*,Hull> hulls;
inline unsigned tick;
constexpr std::size_t methods=13;
using Count=std::uint64_t;
struct Entry {Count origins{},probes{},bad{};};
struct Row {
    std::array<Entry,methods> entries{};
    Count cells{},padded_cells{};
    void add(const std::array<bool,methods>& values,Count probes,bool emitted) {
        for(std::size_t k=0;k<values.size();++k)if(values[k]){
            ++entries[k].origins;entries[k].probes+=probes;entries[k].bad+=emitted;
        }
    }
};
inline std::array<std::array<Row,2>,361> frames;

struct Axis {
    std::array<double,12> p{};
    unsigned n{};
    Axis(double a,double b,double step) {
        p.at(n++)=a;
        for(int i=int(std::floor(a/step))+1;i*step<b;++i)p.at(n++)=i*step;
        if(a!=b)p.at(n++)=b;
    }
};
struct Monitor {
    const CollisionShape& shape;
    double margin,h,guard;
    const Hull& hull;
    Monitor(const CollisionShape& s,double distance):shape(s),margin(distance),h(s.voxelSize()),guard(1.e-9*h),
        hull(hulls.try_emplace(&s,s).first->second){}
    template<class Scalar,class Distance>
    void test(Vec3 p,Vec3 u,Vec3 v,Vec3 final_point,bool sheet,Count probes,bool emitted,Scalar scalar,Distance distance) const {
        Row& row=frames.at(tick)[sheet?1:0];
        const double bound=margin+guard;
        const auto bounds=shape.localBounds().expanded(bound);
        const auto lo=p+voxics::min(u,Vec3{})+voxics::min(v,Vec3{});
        const auto hi=p+voxics::max(u,Vec3{})+voxics::max(v,Vec3{});
        const auto box=Aabb{lo,hi}.expanded(guard);
        if(!box.contains(final_point))throw std::runtime_error("projection box");
        const bool out=!box.overlaps(bounds);
        const bool convex=out||hull.outside(p,u,v,bound+.125*h);
        const bool center=scalar(p+u*.5+v*.5)>bound;
        bool corners=center;
        if(sheet)for(int j=0;j<4&&corners;++j)
            corners=scalar(p+u*double(j&1)+v*double((j&2)!=0))>bound;
        const double safe=1.5*std::sqrt(3.)*margin+guard;
        const bool box2=!box.overlaps(shape.localBounds().expanded(safe));
        const bool convex2=box2||hull.outside(p,u,v,safe+.125*h);
        const bool seed2=scalar(p+u*.5+v*.5)>safe;
        bool starts2=seed2;
        if(sheet)for(int j=0;j<4&&starts2;++j)
            starts2=scalar(p+u*double(j&1)+v*double((j&2)!=0))>safe;
        const auto clipped=[&](bool clip,double limit,Count& visits) {
            if(!sheet||!clip)return clip;
            const auto a=box.min,b=box.max;
            const Axis x(a.x,b.x,.5*h),y(a.y,b.y,.5*h),z(a.z,b.z,.5*h);
            for(unsigned i=0;i<x.n&&clip;++i)for(unsigned j=0;j<y.n&&clip;++j)
                for(unsigned k=0;k<z.n&&clip;++k) {
                    ++visits;
                    clip=scalar({x.p[i],y.p[j],z.p[k]})>limit;
                }
            return clip;
        };
        const bool clip=clipped(corners,bound,row.cells),clip2=clipped(starts2,safe,row.padded_cells);
        const bool far=distance(final_point)>margin;
        const bool final=scalar(final_point)>bound;
        row.add({true,out,convex,center,corners,clip,final,!emitted,box2,convex2,clip2,far,starts2},probes,emitted);
    }
};
inline void report(){
    for(unsigned t=1;t<=360;++t)for(unsigned mode=0;mode<2;++mode) {
        const auto& r=frames[t][mode];
        std::cerr<<"S "<<t<<' '<<mode<<' '<<r.cells<<' '<<r.padded_cells;
        for(auto e:r.entries)std::cerr<<' '<<e.origins<<' '<<e.probes<<' '<<e.bad;
        std::cerr<<'\n';
    }
}

} // namespace voxics::spatial
