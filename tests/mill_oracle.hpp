#pragma once

#include "overlap_oracle.hpp"
#include "voxics/lab/mill/world.hpp"

#include <algorithm>

// Exhaustive at sampled world steps. Rebuild membership from the asset and
// the ownership ledger, never from the greedy mesher, BVH or solver contact
// set. Excludes decorative grains converted from crushed cells.
namespace mill_audit {
using namespace voxics;
namespace mill=voxics::lab::mill;
using mill::Cell;
constexpr double h=mill::pitch;

struct Result {
    double floor{},retained{},moving{};
    std::uint64_t tests{};
    int worstA{},worstB{};
    std::uint64_t tick{};
    double max() const {return std::max({floor,retained,moving});}
};

struct Shape {
    int id{};
    std::vector<Cell> cells;
    Transform pose{};
    std::array<Vec3,3> axes{};
    Aabb bounds{};
    Aabb local{};
};
struct Check {
    const mill::Site& site;
    Result result{};
    std::vector<Shape> shapes;
    explicit Check(const mill::Site& s):site(s) {}

    void pair(const Shape& a,const Shape& b,std::span<const int> owner,std::uint64_t tick) {
        if(!a.bounds.overlaps(b.bounds)) return;
        if(b.cells.size()<a.cells.size()) {pair(b,a,owner,tick);return;}
        overlap_oracle_detail::PairAxes sat(a.axes,h,b.axes,h);
        Vec3 width{h*.5,h*.5,h*.5};
        for(int k=0;k<3;++k) for(auto v:a.axes) width[k]+=h*.5*std::abs(dot(v,b.axes[k]));
        auto relative=transpose(rotationMatrix(b.pose.rotation))*rotationMatrix(a.pose.rotation);
        auto offset=b.pose.inverse(a.pose.position);
        auto radius=width/h;
        for(Cell i:a.cells) {
            Vec3 p=offset+relative*mill::center(i);
            auto q=p/h-Vec3{.5,.5,.5};
            Vec3 lo=q-radius,hi=q+radius;
            int x0=std::max(int(std::ceil(lo.x-1.e-8)),1-mill::sx/2);
            int x1=std::min(int(std::floor(hi.x+1.e-8)),mill::sx/2-2);
            int y0=std::max(int(std::ceil(lo.y-1.e-8)),0);
            int y1=std::min(int(std::floor(hi.y+1.e-8)),mill::sy-3);
            int z0=std::max(int(std::ceil(lo.z-1.e-8)),1-mill::sz/2);
            int z1=std::min(int(std::floor(hi.z+1.e-8)),mill::sz/2-2);
            for(int y=y0;y<=y1;++y) for(int z=z0;z<=z1;++z) for(int x=x0;x<=x1;++x) {
                int j=mill::key(x,y,z);
                if(owner[j]!=b.id) continue;
                ++result.tests;
                Vec3 delta=b.pose.apply(mill::center(j))-a.pose.apply(mill::center(i));
                auto depth=sat.overlap(delta);
                if(!depth) continue;
                if(*depth>result.max()) {
                    result.worstA=a.id;result.worstB=b.id;result.tick=tick;
                }
                auto& high=(a.id && b.id)?result.moving:result.retained;
                high=std::max(high,*depth);
            }
        }
    }
    void sample(const mill::World& world,const mill::Frame& frame,bool edited) {
        bool refresh=edited || shapes.size()!=size_t(frame.loose+1);
        int cursor=1;
        if(!refresh) for(auto& p:frame.parts) if(p.id && shapes[cursor++].id!=p.id) {
            refresh=true;break;
        }
        if(refresh) {
            shapes.clear();shapes.resize(frame.loose+1);
            int last=0,i=0;
            for(auto& p:frame.parts) if(p.id) {
                shapes[++i].id=p.id;
                last=std::max(last,p.id);
            }
            std::vector<int> index(last+1,-1);
            for(int j=0;j<=frame.loose;++j) index[shapes[j].id]=j;
            auto owner=world.owners();
            for(int c:site.cells) if(owner[c]>=0) {
                auto& shape=shapes.at(index.at(owner[c]));
                shape.cells.push_back(c);
                shape.local.include(mill::corner(mill::index(c)));
                shape.local.include(mill::corner(mill::index(c)+IVec3{1,1,1}));
            }
        }
        cursor=1;
        for(auto& p:frame.parts) if(p.id) shapes[cursor++].pose=p.pose;
        for(auto& s:shapes) if(!s.cells.empty()) {
            if(!finite(s.pose.position)||!finite(s.pose.rotation)) throw std::runtime_error("nonfinite pose");
            s.axes=overlap_oracle_detail::boxAxes(s.pose.rotation);
            s.bounds=transformed(s.local,s.pose);
            if(s.id && s.bounds.min.y<0) {
                double dy=0;
                for(Vec3 v:s.axes) dy+=h*.5*std::abs(v.y);
                for(Cell c:s.cells) {
                    double intrusion=dy-s.pose.apply(mill::center(c)).y;
                    if(intrusion>result.max()) {
                        result.worstA=s.id;result.worstB=-1;result.tick=frame.tick;
                    }
                    result.floor=std::max(result.floor,intrusion);
                }
            }
        }
        for(int i=1;i<=frame.loose;++i)
            for(int j=0;j<i;++j) if(!shapes[j].cells.empty())
                pair(shapes[i],shapes[j],world.owners(),world.tick());
    }
};
} // namespace mill_audit
