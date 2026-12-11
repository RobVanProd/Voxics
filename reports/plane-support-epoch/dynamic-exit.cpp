#include "voxics/world.hpp"
#include <iostream>
#include <stdexcept>
#include <tuple>
#include <vector>

namespace voxics {
struct Cycle5CacheTestAccess {
    static bool active(const World& w,BodyId id){return w.floor_epochs_.contains(id);}
};
}
using namespace voxics;
using Epoch=Cycle5CacheTestAccess;
void expect(bool value,const char* why){if(!value)throw std::runtime_error(why);}

std::tuple<unsigned,unsigned,std::vector<std::uint64_t>> trial(unsigned workers,bool miss) {
    WorldConfig cfg;cfg.gravity={0,-1,0};cfg.narrowphase_threads=workers;
    World w(cfg);
    w.addStaticPlane();
    BrickMap slab({1,4,3},.125,{{0},{128},{256},{384}});
    for(int z=0;z<3;++z)for(int y=0;y<4;++y)slab.setVoxel(0,y,z,0xc01);
    const auto id=w.addBody(std::move(slab),{{0,3.25,.25},{}});
    while(w.tick()<300&&!Epoch::active(w,id))w.step();
    expect(Epoch::active(w,id),"expected real floor epoch before inserting flying prop");
    const Vec3 centre=w.body(id).position;
    BrickMap prop({2,2,2},.125,{{0},{128},{256},{384}});
    for(int z=0;z<2;++z)for(int y=0;y<2;++y)for(int x=0;x<2;++x)prop.setVoxel(x,y,z,0xc01);
    w.addBody(std::move(prop),{centre+Vec3{.34,-.125,miss?.6:-.125},{}},false,{-0.8,0,0});
    w.captureBaseline();
    const auto baseline=w.stateHash();
    unsigned exit=0,first_impulse=0;
    std::vector<std::uint64_t> hashes;
    for(int pass=0;pass<2;++pass) {
        w.resetBaseline();
        expect(w.stateHash()==baseline && Epoch::active(w,id),"launch reset drift");
        unsigned e=0,j=0;
        for(unsigned tick=0;tick<120;++tick){
            auto metrics=w.step();
            if(!e && !Epoch::active(w,id))e=w.tick();
            if(!j && metrics.dynamic_impulse_pairs>0)j=w.tick();
            if(pass==0)hashes.push_back(w.stateHash());
            else expect(hashes.at(tick)==w.stateHash(),"launch replay mismatch");
        }
        if(pass==0){exit=e;first_impulse=j;}
        else expect(exit==e && first_impulse==j,"exit or impact replay mismatch");
    }
    if(miss)expect(exit==0 && first_impulse==0,"miss should retain floor epoch with no load");
    else expect(exit!=0 && first_impulse!=0 && exit<=first_impulse,"candidate must exit before actual competing impulse");
    std::cout<<workers<<','<<miss<<','<<exit<<','<<first_impulse<<','<<hashes.size()<<'\n';
    return {exit,first_impulse,std::move(hashes)};
}
int main(){
    for(bool miss:{false,true}){
        const auto serial=trial(1,miss);
        const auto parallel=trial(4,miss);
        expect(serial==parallel,"impact/miss worker divergence");
    }
}
