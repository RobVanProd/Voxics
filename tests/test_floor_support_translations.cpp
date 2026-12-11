#include "voxics/world.hpp"
#include <algorithm>
#include <array>
#include <cmath>
#include <iostream>
#include <iomanip>
#include <stdexcept>

using namespace voxics;
using Track=std::array<double,13>;
struct Case { std::vector<Track> trace; double floor=0; unsigned sleep=0; };
Case run(Vec3 shift,Vec3 plane,bool plane_first) {
    WorldConfig config;config.gravity={0,-1,0};
    config.research_floor_support=true;
    World w(config);
    if(plane_first)w.addStaticPlane({plane,{}});
    BrickMap prop({1,4,3},.125,{{0},{128},{256},{384}});
    for(int z=0;z<3;++z)for(int y=0;y<4;++y)prop.setVoxel(0,y,z,0xc01);
    const auto id=w.addBody(std::move(prop),{Vec3{0,3.25,.25}+shift,{}});
    if(!plane_first)w.addStaticPlane({plane,{}});
    Case all;
    for(unsigned t=1;t<=580;++t) {
        w.step();
        const Body& b=w.body(id);
        const Vec3 p=b.position-shift,v=b.linear_velocity,l=b.angular_velocity;
        const auto q=b.orientation;
        all.trace.push_back({p.x,p.y,p.z,q.w,q.x,q.y,q.z,v.x,v.y,v.z,l.x,l.y,l.z});
        for(double i:{-.0625,.0625})for(double j:{-.25,.25})for(double k:{-.1875,.1875})
            all.floor=std::min(all.floor,p.y+rotate(q,{i,j,k}).y);
        if(b.sleeping&&!all.sleep)all.sleep=t;
    }
    return all;
}
int main() {
   const auto base=run({}, {},true);
   for(bool plane_first:{true,false}) {
   for(const auto v:{Vec3{5,0,0},Vec3{-5,0,0},Vec3{.3,0,.4},Vec3{-7.21,0,12.3},Vec3{123.25,0,-109.5}}) {
       for(bool moving_plane:{false,true}) {
           const auto test=run(v,moving_plane?v:Vec3{},plane_first);
           double full=0,post=0;
           unsigned first=0;
           for(size_t i=0;i<test.trace.size();++i)for(size_t j=0;j<test.trace[i].size();++j){
               const auto e=std::abs(test.trace[i][j]-base.trace[i][j]);
               full=std::max(full,e);
               if(i>=153)post=std::max(post,e);
               if(e>2e-10&&!first)first=i+1;
           }
           if(base.sleep!=351 || test.sleep!=base.sleep || -test.floor>.00013314 || full>2e-10)
               throw std::runtime_error("isolated support placement contract");
           std::cout<<std::setprecision(17)<<plane_first<<','<<v.x<<','<<v.z<<','<<moving_plane<<','<<base.sleep<<','<<test.sleep
                  <<','<<test.floor<<','<<full<<','<<post<<','<<first<<'\n';
       }
   }
}
}
