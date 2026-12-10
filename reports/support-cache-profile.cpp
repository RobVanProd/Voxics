#include "voxics/lab/live_split.hpp"
#include "voxics/lab/toy_support_fixture.hpp"
#include <algorithm>
#include <chrono>
#include <iomanip>
#include <iostream>
#include <stdexcept>
#include <string_view>
#include <vector>

using namespace voxics;
using namespace voxics::lab;
using Clock=std::chrono::steady_clock;
using Samples=std::vector<double>;
constexpr unsigned runs=32,ticks=80,edit=40;
double micro(Clock::time_point start) {
    return std::chrono::duration<double,std::micro>(Clock::now()-start).count();
}
void show(const char* label,Samples s) {
    std::sort(s.begin(),s.end());
    std::cout<<label<<','<<s.size()<<','<<s[(s.size()-1)/2]<<','<<s[(s.size()-1)*95/100]<<'\n';
}
int main(int argc,char** argv) {
    if(argc!=2||(std::string_view(argv[1])!="cache"&&std::string_view(argv[1])!="reference"))
        throw std::invalid_argument("usage: profile-support cache|reference");
    const bool use_cache=std::string_view(argv[1])=="cache";
    Samples inspect,quiet_before, authored,opened, post_open, quiet_held,step_before,step_edit;
    std::uint64_t tape=0;
    for(unsigned run=0;run<runs;++run){
        ToySupportAnalysisCache cache;
        WorldConfig cfg;cfg.gravity={0,-1,0};
        World w(cfg);
        w.addStaticPlane();
        const auto id=w.addBody(makeToySupportCells(),toy_support_pose,true);
        const auto model=toySupportModel(id,9);
        for(unsigned i=0;i<ticks;++i){
            const auto ta=Clock::now(); const auto g=inspectToySupportGraph(w,model); inspect.push_back(micro(ta));
            if(g.rooted_reaction!=12)throw std::logic_error("unexpected input");
        }
        for(unsigned i=0;i<ticks;++i) {
            if(i==edit){
                const auto ta=Clock::now(); const auto ids=StaticSplitExperiment::cut(w,id,toy_support_a,model.anchors);
                authored.push_back(micro(ta)); if(!ids.empty())throw std::logic_error("authored release");
            }
            const auto ts=Clock::now(); const auto s=use_cache?stepToySupportGraph(w,model,cache):stepToySupportGraph(w,model);
            const double total=micro(ts), structure=total-1000*s.physics.tick_ms;
            if(i==edit) {
                if(s.opened!=toy_support_b||s.released.size()!=1)throw std::logic_error("wrong native split");
                opened.push_back(structure);step_edit.push_back(s.physics.tick_ms*1000);
            } else if(i==edit+1)post_open.push_back(structure);
            else if(i<edit){quiet_before.push_back(structure);step_before.push_back(s.physics.tick_ms*1000);}
            else quiet_held.push_back(structure);
        }
        if(use_cache&&cache.work()!=ToySupportAnalysisCache::Work{3,77})
            throw std::logic_error("expected 3 rebuilds and 77 reusable graph reads on every trial");
        if(run==0)tape=w.stateHash();
        else if(tape!=w.stateHash())throw std::logic_error("changed step digest");
    }
    std::cout<<std::setprecision(9)<<"phase,samples,median_us,p95_us\n";
    show("inspect_unchanged",inspect);show("quiet_structural_before_edit",quiet_before);
    show("quiet_stock_step_before_edit",step_before);show("manual_edit_split",authored);
    show("automatic_edit_graph_plus_split",opened);show("automatic_tick_stock_step",step_edit);
    show("first_step_after_automatic_change",post_open);show("quiet_after_split_with_moving_piece",quiet_held);
    std::cerr<<"end_state_hash="<<tape<<'\n';
}
