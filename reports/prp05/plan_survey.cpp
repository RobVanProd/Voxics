// Independent geometry and 1/4-worker playback of the shipped .yard inputs.
// The 18-second observation window includes eight seconds after the last cut.
#include "collapse_oracle.hpp"
#include "player.hpp"

#include <algorithm>
#include <array>
#include <iostream>
#include <stdexcept>

using namespace voxics;
using namespace voxics::game;
using namespace voxics::lab::collapse;
namespace {
constexpr int frames=1080;

bool check(const Building& kit,test::Observer& observer,const std::string& text) {
    Player player(kit);
    Snapshot frame;
    std::array<std::uint64_t,frames> hashes{};
    player.loadPlan(text);
    const auto last=player.actions().back().tick;
    if(last>frames-480) throw std::invalid_argument("Last cut too late for the 18-second survey");
    int awake8=0,loose8=0,through=0,fractures=0,strikes=0;
    double overlap=0,retained=0,floor=0,solver=0,travel=0;
    std::uint64_t samples=0;
    for(int i=0;i<frames;++i) {
        auto pending=player.pending();
        auto m=player.advance(1,-1,frame).metrics;
        hashes[i]=player.simulation().hash();
        if(i==int(last)+479) {awake8=m.awake;loose8=m.loose;}
        if(m.awake) through=i+1;
        strikes+=m.rubble_impacts;
        fractures+=m.fractures;
        solver=std::max(solver,m.peak_overlap);
        travel=std::max(travel,m.peak_motion);
        if(m.awake || m.fractures || m.releases || pending!=player.pending() || !i || i==frames-1) {
            auto v=observer.measure(player.simulation());
            overlap=std::max(overlap,v.voxel);
            retained=std::max(retained,v.retained);
            floor=std::max(floor,v.floor);
            samples+=v.samples;
        }
    }
    // Save, reparse and replay on four workers through both cut boundaries.
    Player parallel(kit,4);
    parallel.loadPlan(player.plan());
    Snapshot other;
    for(int i=0;i<frames;++i) {
        parallel.advance(1,-1,other);
        if(parallel.simulation().hash()!=hashes[i])
            throw std::runtime_error("Worker replay differs at tick "+std::to_string(i+1));
    }
    bool geometry=std::max({overlap,retained,floor,solver})<=.025 && travel<=2*cell;
    bool settled=frame.sleeping==frame.loose && !frame.overloaded && through<frames-30;
    bool sleep8=!loose8 || awake8<.05*loose8;
    std::cout<<last<<','<<player.actions().size()<<','<<player.missed()<<','<<fractures<<','<<strikes
             <<','<<through<<','<<awake8<<','<<loose8<<','<<frame.sleeping<<','<<frame.loose
             <<','<<frame.fallen<<','<<frame.contained<<','<<frame.won()
             <<','<<solver*1000<<','<<overlap*1000<<','<<retained*1000<<','<<floor*1000<<','
             <<travel<<','<<samples<<','<<hashes.back()<<','<<geometry<<','<<sleep8<<','<<settled<<std::endl;
    return geometry && sleep8 && settled && !player.missed() && !player.pending();
}
} // namespace

int main(int argc,char** argv) try {
    if(argc<2) throw std::invalid_argument("usage: plan_survey ONE.yard [TWO.yard ...]");
    Building kit;
    test::Observer observer(kit);
    std::cout<<"last_cut,cuts,missed,fractures,rubble_strikes,last_moving,awake_at_8s,loose_at_8s,"
                "sleeping,loose,drop,inside,won,solver_mm,moving_mm,retained_mm,floor_mm,travel_m,"
                "voxel_tests,final_hash,geometry_pass,sleep8_pass,settled\n";
    std::cout.precision(10);
    bool pass=true;
    for(int i=1;i<argc;++i) pass=check(kit,observer,readPlan(argv[i])) && pass;
    return pass?0:1;
} catch(const std::exception& e) {
    std::cerr<<"FAIL: "<<e.what()<<'\n';
    return 1;
}
