// Offline audit only. Test every other dynamic solid, ignoring the
// engine's broad phase, collision fields and contact-reduction logic.
#pragma once
#include "voxics/world.hpp"
#include <array>
#include <iostream>
#include <cstdlib>

namespace voxics::alone04 {
inline const BodyId target=std::stoul(std::getenv("TIP_ID"));
struct Box{
    std::array<Vec3,3> axes;
    Vec3 center;
    double half;
    std::array<double,3> extent;
};
inline Box describe(const Body& b){
    auto p=b.gridTransform();
    auto d=b.map.dimensions();
    double r=.5*b.map.voxelSize();
    return {{rotate(p.rotation,{1,0,0}),rotate(p.rotation,{0,1,0}),rotate(p.rotation,{0,0,1})},
        p.apply(Vec3{double(d.x),double(d.y),double(d.z)}*r),r,{r*d.x,r*d.y,r*d.z}};
}
inline double project(const Box& x, Vec3 n,bool cell){
    double r=0;
    for(int i=0;i<3;++i)r+=std::abs(dot(x.axes[i],n))*(cell?x.half:x.extent[i]);
    return r;
}
inline std::vector<Vec3> centers(const Body& b){
    std::vector<Vec3> p;
    const auto t=b.gridTransform();
    for(auto v:b.map.solidVoxels())
        p.push_back(t.apply(Vec3{v.x+.5,v.y+.5,v.z+.5}*b.map.voxelSize()));
    if(p.empty())throw std::runtime_error("unoccupied dynamic map");
    return p;
}
inline void test(const std::vector<Body>& list,unsigned t,unsigned sub){
    if(t<277)return;
    const auto& self=list.at(target);
    const auto a=describe(self);
    const auto points=centers(self);
    unsigned pairs=0,boxes=0,cells=0;
    BodyId neighbor=0;
    double lowest=1.e30;
    for(const auto& other:list)if(!other.is_static && other.id!=target){
        const auto b=describe(other);
        ++pairs;
        std::array<Vec3,15> directions{};
        unsigned count=0;
        auto axis=[&](Vec3 d){if(lengthSquared(d)>1.e-14)directions[count++]=normalized(d);};
        for(auto x:a.axes)axis(x);
        for(auto x:b.axes)axis(x);
        for(auto x:a.axes)for(auto y:b.axes)axis(cross(x,y));
        if(count<6)throw std::runtime_error("missing face axis");
        auto gap=[&](Vec3 r,bool cell){
            double best=-1.e30;
            for(unsigned i=0;i<count;++i){
                const auto n=directions[i];
                best=std::max(best,std::abs(dot(n,r))-project(a,n,cell)-project(b,n,cell));
            }
            return best;
        };
        double limit=gap(a.center-b.center,false);
        if(limit<=.005+1.e-9){
            ++boxes;
            const auto set=centers(other);
            limit=1.e30;
            for(auto x:points)for(auto y:set){limit=std::min(limit,gap(x-y,true));++cells;}
        }
        if(limit<lowest){lowest=limit;neighbor=other.id;}
    }
    std::cout<<"L,"<<t<<','<<sub<<','<<pairs<<','<<boxes<<','<<cells<<','<<neighbor<<','<<lowest<<'\n';
}
}
