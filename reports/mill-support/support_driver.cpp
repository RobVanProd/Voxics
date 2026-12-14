// Per-step support-graph timings for the Mill demonstration take, using the
// instrumented copy of support.cpp (support_probe.patch). Prints one row per
// step that walked, rebuilt, solved or broke a joint, then summaries.
// Build (from the repository root, after make builds build/mill/*.o):
//   cp src/lab/mill/support.cpp X/support_probe.cpp && patch X/support_probe.cpp reports/mill-support/support_probe.patch
//   g++ -Iinclude -Itests -Isrc/lab/mill -Ireports/mill-support -O3 -DNDEBUG -std=c++20 -ffp-contract=off -pthread -c X/support_probe.cpp -o X/support_probe.o
//   g++ -Iinclude -Itests -Iapps/mill -Ireports/mill-support -O3 -DNDEBUG -std=c++20 -ffp-contract=off -pthread reports/mill-support/support_driver.cpp
//       build/mill/{site,skin}.o X/support_probe.o build/mill/{rigid,grains,world,render,game,overlay}.o build/collapse/contact.o build/narrowphase_executor.o -o X/support_driver
//   X/support_driver 2700 2 [cold]
#include "game.hpp"
#include "probe.hpp"

#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <string_view>
#include <vector>

using namespace voxics;
using namespace voxics::millgame;
namespace P=voxics::lab::mill::probe;

static double pct(std::vector<double> v,double q){
    if(v.empty()) return 0;
    std::sort(v.begin(),v.end());
    return v[std::min(v.size()-1,size_t(q*(v.size()-1)+.5))];
}
int main(int argc,char** argv) {
    int ticks=argc>1?std::atoi(argv[1]):2700;
    unsigned workers=argc>2?unsigned(std::atoi(argv[2])):2;
    P::main=std::this_thread::get_id();
    // Third argument "cold": also run a private cold-start CG per solve.
    P::shadow=argc>3 && std::string_view(argv[3])=="cold";
    Site site;
    Player player(site,workers,true,false);
    player.reset(demonstration());
    Frame f;
    std::printf("workers %u ticks %d cells %zu shadow %d\n",workers,ticks,site.cells.size(),int(P::shadow));
    std::printf("tick released transfers bonds_failed structure_ms ownership_ms ready_ms | rebuild_n dirty nodes rebuild_ms | walk_groups walk_ms | "
                "solve active ground joined springs iters solve_ms cg_ms bend_ms main parallel | adv_scanned adv_broke adv_ms\n");
    std::vector<double> solveMs,cgMs,advMs,walkMs,rebuildMs,coldMs,coldIt,ratio;std::vector<int> iters;
    int solveTicks=0,mainSolves=0;
    for(int i=0;i<ticks;++i) {
        size_t s0=P::solves.size(),r0=P::rebuilds.size(),w0=P::walks.size(),a0=P::advances.size();
        auto r=player.advance(1,{},f);
        auto& m=r.metrics;
        double rb=0,wk=0;int dn=0,nodes=0,groups=0;
        for(size_t k=r0;k<P::rebuilds.size();++k){rb+=P::rebuilds[k].ms;dn+=P::rebuilds[k].dirty;nodes=P::rebuilds[k].nodes_after;}
        for(size_t k=w0;k<P::walks.size();++k){wk+=P::walks[k].ms;groups+=P::walks[k].groups;}
        for(size_t k=w0;k<P::walks.size();++k) walkMs.push_back(P::walks[k].ms);
        for(size_t k=r0;k<P::rebuilds.size();++k) rebuildMs.push_back(P::rebuilds[k].ms);
        int sc=0,br=0;double am=0;
        for(size_t k=a0;k<P::advances.size();++k){sc+=P::advances[k].scanned;br+=P::advances[k].broke;am+=P::advances[k].ms;advMs.push_back(P::advances[k].ms);}
        bool solved=P::solves.size()>s0;
        if(solved) ++solveTicks;
        for(size_t k=s0;k<P::solves.size();++k){auto& s=P::solves[k];solveMs.push_back(s.ms);cgMs.push_back(s.cg_ms);iters.push_back(s.iters);mainSolves+=s.main;coldMs.push_back(s.cold_ms);coldIt.push_back(s.cold_iters);ratio.push_back(double(s.iters)/std::max(1,s.cold_iters));}
        bool row=solved||P::rebuilds.size()>r0||groups||br||m.released||m.bonds_failed;
        if(!row) continue;
        std::printf("%llu %d %d %d %.3f %.3f %.3f | %zu %d %d %.4f | %d %.4f | ",(unsigned long long)f.tick,m.released,m.transfers,m.bonds_failed,
                    m.structure_ms,m.ownership_ms,m.ready_ms,P::rebuilds.size()-r0,dn,nodes,rb,groups,wk);
        if(solved) for(size_t k=s0;k<P::solves.size();++k){auto& s=P::solves[k];
            std::printf("S %d %d %d %d %d %.4f %.4f %.4f %d %d cold %d %.4f faces %ld ",s.active,s.ground,s.joined,s.springs,s.iters,s.ms,s.cg_ms,s.bend_ms,int(s.main),int(s.parallel),s.cold_iters,s.cold_ms,s.faces);}
        else std::printf("- ");
        std::printf("| %d %d %.4f\n",sc,br,am);
    }
    std::printf("hash %llu\n",(unsigned long long)player.simulation().hash());
    std::printf("summary solves %zu in %d ticks (main thread %d); solve ms median %.4f p99 %.4f max %.4f; cg ms max %.4f; iters median %.0f max %.0f\n",
        solveMs.size(),solveTicks,mainSolves,pct(solveMs,.5),pct(solveMs,.99),pct(solveMs,1),pct(cgMs,1),
        pct(std::vector<double>(iters.begin(),iters.end()),.5),pct(std::vector<double>(iters.begin(),iters.end()),1));
    if(P::shadow) std::printf("summary cold-start shadow: iters median %.0f max %.0f; cg ms median %.4f max %.4f; warm/cold iteration ratio median %.3f max %.3f\n",
        pct(coldIt,.5),pct(coldIt,1),pct(coldMs,.5),pct(coldMs,1),pct(ratio,.5),pct(ratio,1));
    std::printf("summary advance ms median %.4f max %.4f; walk ms median %.4f max %.4f (n=%zu); rebuild ms median %.4f max %.4f (n=%zu)\n",
        pct(advMs,.5),pct(advMs,1),pct(walkMs,.5),pct(walkMs,1),walkMs.size(),pct(rebuildMs,.5),pct(rebuildMs,1),rebuildMs.size());
}
