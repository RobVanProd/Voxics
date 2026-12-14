// Per-tick trace of the demonstration take: material events, glass stock
// and the world hash. Builds against any revision of the Mill, so a
// baseline and a candidate can be compared line by line.
#include "game.hpp"

#include <cstdio>
#include <cstdlib>
#include <string_view>

using namespace voxics;
using namespace voxics::millgame;

int main(int argc,char** argv) {
    int ticks=argc>1?std::atoi(argv[1]):2700;
    Site site;
#ifdef GLASS_FLAG
    // Revisions with Settings::brittleGlass: pass "glass" to enable it.
    bool glass=argc>2 && std::string_view(argv[2])=="glass";
    Player player(site,1,true,glass);
#else
    Player player(site,1);
#endif
    player.reset(demonstration());
    Frame f;
    int glass_cells=0;
    for(Cell c:site.cells) glass_cells+=site[c].material==Material::Glass;
    std::printf("glass cells %d of %zu\n",glass_cells,site.cells.size());
    std::printf("tick removed crushed shed released fractures bonds transfers loose awake retained drop glass_fixed glass_rigid glass_cut glass_seam glass_impact glass_island hash\n");
    for(int i=0;i<ticks;++i) {
        auto r=player.advance(1,{},f);
        auto& m=r.metrics;
        auto& g=f.inventory[std::size_t(Material::Glass)];
        bool event=m.removed||m.crushed||m.shed||m.released||m.fractures||m.bonds_failed;
        if(event || i%100==99)
            std::printf("%llu %d %d %d %d %d %d %d %d %d %.4f %.4f %d %d %d %d %d %d %llu\n",
                        (unsigned long long)f.tick,m.removed,m.crushed,m.shed,m.released,m.fractures,
                        m.bonds_failed,m.transfers,f.loose,f.awake,f.retained,f.drop,g.fixed,g.rigid,
                        g.chips[0],g.chips[1],g.chips[2],g.chips[3],
                        (unsigned long long)player.simulation().hash());
    }
}
