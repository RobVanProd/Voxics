// Cost of World::cutVoxel on the static F1 frame (5,952 voxels): every cut
// rebuilds the whole collision field. Diagnostic for docs/gate2-release-result.md.
#include "voxics/world.hpp"
#include <chrono>
#include <cstdio>
using namespace voxics;
int main(){
    BrickMap map({84,76,4},0.1,{{0.0},{2400.0}});
    auto box=[&](int x0,int y0,int x1,int y1){for(int z=0;z<4;++z)for(int y=y0;y<y1;++y)for(int x=x0;x<x1;++x)map.setVoxel(x,y,z,1);};
    for(int x:{0,40,80}){box(x,0,x+4,36);box(x,40,x+4,72);}
    box(0,36,84,40);box(0,72,84,76);
    std::printf("solid voxels %llu\n",(unsigned long long)map.solidVoxelCount());
    World w; auto t0=std::chrono::steady_clock::now();
    BodyId s=w.addBody(map,{},true);
    double add=std::chrono::duration<double,std::milli>(std::chrono::steady_clock::now()-t0).count();
    t0=std::chrono::steady_clock::now();
    for(int y=4;y<8;++y)for(int z=0;z<4;++z)for(int x=0;x<4;++x)w.cutVoxel(s,{x,y,z});
    double ms=std::chrono::duration<double,std::milli>(std::chrono::steady_clock::now()-t0).count();
    std::printf("addBody %.1f ms; 64 cutVoxel calls %.1f ms, %.1f ms per cut\n",add,ms,ms/64);
}
