// A collision cost baseline, never used to drive the live scene.
// Detach an intact room or release the complete assembly at a boundary.
#include "voxics/lab/collapse/building.hpp"
#include "voxics/world.hpp"

#include <chrono>
#include <iostream>

using namespace voxics;
using namespace voxics::lab::collapse;

int main(int argc,char** argv) {
    using Clock=std::chrono::steady_clock;
    auto start=Clock::now();
    auto elapsed=[&]{return std::chrono::duration<double,std::milli>(Clock::now()-start).count();};
    Building kit;
    std::cerr<<"voxel_build_ms="<<elapsed()<<" cells="<<kit.voxel_count<<'\n';
    WorldConfig config;
    config.narrowphase_threads=4;
    World world(config);
    world.addStaticPlane({});
    start=Clock::now();
    for(const auto& part:kit.pieces) if(part.parent<0)
        world.addBody(part.map,{metric(part.origin),{}},argc==1 && part.node!=node(0,1,0));
    std::cerr<<"prepare_ms="<<elapsed()<<" pieces="<<world.bodies().size()-1<<'\n';
    std::cout<<"tick,wall_ms,broad_ms,narrow_ms,solver_ms,rows,solver_mm\n";
    try {
        for(int t=0;t<(argc>1?std::stoi(argv[1]):8);++t) {
            start=Clock::now();
            auto m=world.step();
            std::cout<<world.tick()<<','<<elapsed()<<','<<m.broadphase_ms<<','<<m.narrowphase_ms
                     <<','<<m.solver_ms<<','<<m.total_contact_rows<<','<<m.max_penetration*1000<<std::endl;
        }
    } catch(const std::exception& e) { std::cerr<<e.what()<<'\n'; return 1; }
}
