// Sensitivity of the demonstration collapse to small authoring changes.
// Variant k delays every scripted cut by k ticks and moves it k cm along x.
// Prints the final drop, retained fraction, loose bodies and fractures.
#include "game.hpp"

#include <cstdio>
#include <cstdlib>
#include <string_view>
#include <cstdlib>

using namespace voxics;
using namespace voxics::millgame;

int main(int argc,char** argv) {
    int k=argc>1?std::atoi(argv[1]):0;
    Site site;
#ifdef GLASS_FLAG
    // Revisions with Settings::brittleGlass: pass "glass" to enable it.
    bool glass=argc>2 && std::string_view(argv[2])=="glass";
    Player player(site,1,true,glass);
#else
    Player player(site,1);
#endif
    Tape tape=demonstration();
    for(auto& a:tape) {
        a.tick+=std::uint64_t(k);
        a.edit.point.x+=.01*k;
    }
    player.reset(tape);
    Frame f;
    int fractures=0,shattered=0;
    for(int i=0;i<2700;++i) {
        auto r=player.advance(1,{},f);
        fractures+=r.metrics.fractures;
#ifdef GLASS_METRICS
        shattered+=r.metrics.shattered;
#endif
    }
    auto& g=f.inventory[std::size_t(Material::Glass)];
    std::printf("variant %d drop %.4f retained %.4f loose %d fractures %d shattered %d glass_fixed %d glass_rigid %d awake %d\n",
                k,f.drop,f.retained,f.loose,fractures,shattered,g.fixed,g.rigid,f.awake);
}
