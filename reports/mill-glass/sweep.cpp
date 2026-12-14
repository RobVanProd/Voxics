// Pre-registered glass sweep (docs/research/mill-glass-sweep-protocol.md).
// One run of the demonstration with every scripted action delayed by T
// ticks and moved D centimetres along x, glass off or on. Prints one line.
//   sweep T D off|on
#include "game.hpp"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <exception>
#include <string_view>

using namespace voxics;
using namespace voxics::millgame;

int main(int argc,char** argv) {
    if(argc!=4) {std::fprintf(stderr,"usage: sweep T D off|on\n");return 2;}
    int T=std::atoi(argv[1]);
    double D=std::atof(argv[2]);
    bool glass=std::string_view(argv[3])=="on";
    Site site;
    Player player(site,1,true,glass);
    Tape tape=demonstration();
    for(auto& a:tape) {
        a.tick+=std::uint64_t(T);
        a.edit.point.x+=.01*D;
    }
    player.reset(tape);
    Frame f;
    int fractures=0,shattered=0,lost=0,awake37=-1;
    double overlap=0,travel=0;
    const char* error="";
    try {
        for(int i=0;i<2700;++i) {
            auto r=player.advance(1,{},f);
            auto& m=r.metrics;
            fractures+=m.fractures;
            shattered+=m.shattered;
            if(m.detached+m.grains+m.fixed!=int(site.cells.size())) ++lost;
            overlap=std::max(overlap,m.overlap);
            travel=std::max(travel,m.travel);
            if(i==2219) awake37=m.awake;
        }
    } catch(const std::exception& e) {error=e.what();}
    bool finite=std::isfinite(f.drop)&&std::isfinite(f.retained);
    bool collapse=f.loose>10 && f.retained>.12 && f.retained<.7 && f.drop>.25;
    auto& g=f.inventory[std::size_t(Material::Glass)];
    std::printf("T %d D %+.1f glass %s complete %d tick %llu lost_ticks %d finite %d collapse %d drop %.4f retained %.4f loose %d "
                "fractures %d shattered %d glass_fixed %d glass_rigid %d awake37 %d solver_mm %.3f travel %.4f hash %llu error \"%s\"\n",
                T,D,glass?"on":"off",int(!*error && f.tick==2700),(unsigned long long)f.tick,lost,int(finite),int(collapse),
                f.drop,f.retained,f.loose,fractures,shattered,g.fixed,g.rigid,awake37,1000*overlap,travel,
                (unsigned long long)player.simulation().hash(),error);
}
