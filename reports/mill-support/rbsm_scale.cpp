// Cost of one Gate 2 RBSM linear solve (6 DOF per node, RCM envelope
// Cholesky) on hollow multi-storey boxes of growing footprint. Diagnostic.
#include "voxics/structure.hpp"
#include <chrono>
#include <cstdio>
#include <vector>
using namespace voxics;
namespace st=voxics::structure;
int main(){
    const int storey=32,slab=8,wall=8,storeys=3;
    std::printf("edge footprint_vox nodes interfaces dofs envelope build_ms solve_ms max_residual\n");
    for(int edge:{8,4}) for(int F:{48,96,144,192}) {
        if(edge==4 && F>96) continue;
        int H=storeys*storey+slab;
        BrickMap map({F,H,F},0.1,{{0.0},{2400.0}});
        for(int y=0;y<H;++y) for(int z=0;z<F;++z) for(int x=0;x<F;++x) {
            bool shell=x<wall||z<wall||x>=F-wall||z>=F-wall;
            bool floor=(y%storey)<slab;
            if(shell||floor) map.setVoxel(x,y,z,1);
        }
        st::Config cfg; cfg.block_edge=edge; cfg.max_breaks=0;
        st::StructuralMaterial c; cfg.materials={{},c};
        for(int z=0;z<F;++z) for(int x=0;x<F;++x) for(int y=0;y<edge;++y) cfg.anchors.push_back({x,y,z});
        double best=1e9; st::Report r;
        for(int rep=0;rep<3;++rep){ r=st::analyze(map,cfg); if(r.solve_ms<best) best=r.solve_ms; }
        std::printf("%d %d %zu %zu %zu %zu %.3f %.3f %.2e %s\n",edge,F,r.nodes.size(),r.interfaces.size(),r.dofs,r.envelope,r.build_ms,best,r.max_residual,r.failure.c_str());
    }
}
