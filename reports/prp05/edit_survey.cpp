// Slow regression survey for the playable kit. Use --geometry for an
// independent moving-tick audit of every case. Include the intact slots
// only in the first group, then run a fixed corpus of multi-input tapes.
#include "collapse_oracle.hpp"
#include "scene.hpp"

#include <algorithm>
#include <cstdlib>
#include <iostream>
#include <random>
#include <string_view>

using namespace voxics;
using namespace voxics::game;
using namespace voxics::lab::collapse;
namespace {
constexpr int random_cases=40;
constexpr int input_window=240;

bool run(const Building& kit,test::Observer& observer,Simulation& sim,int key,bool audit,int frames) {
    sim.reset();
    const int id=key<int(kit.pieces.size())?key:-1;
    if(id>=0 && kit.pieces[id].parent>=0) return true;
    std::mt19937 rng(9578+key);
    int loose=0,asleep=0,last=0,edits=0,next=0,awake8=0,refine=0;
    double overlap=0,travel=0,moving=0,retained=0,floor=0;
    std::uint64_t samples=0;
    for(int t=0;t<frames;++t) {
        int edit=-1;
        if(id<0 && t==next && t<input_window) {
            std::vector<int> visible;
            for(int j=0;j<int(kit.pieces.size());++j)
                if(sim.bodies()[j].visible()) visible.push_back(j);
            edit=visible.at(rng()%visible.size());
            next=t+int(rng()%39+1);
        } else if(!t) edit=id;
        edits+=edit>=0;
        auto m=sim.step(edit);
        refine+=m.refinements;
        overlap=std::max(overlap,m.peak_overlap);
        travel=std::max(travel,m.peak_motion);
        if(t==(id>=0?0:input_window)+479) awake8=m.awake;
        loose=m.loose;
        asleep=m.sleeping;
        if(m.awake) last=t+1;
        if(audit && (t==0 || m.awake || m.fractures || m.releases || edit>=0 || t==frames-1)) {
            auto result=observer.measure(sim);
            samples+=result.samples;
            moving=std::max(moving,result.voxel);
            retained=std::max(retained,result.retained);
            floor=std::max(floor,result.floor);
        }
    }
    Snapshot end;
    end.capture(sim,{});
    const auto& part=kit.pieces[std::max(id,0)];
    std::cout<<key<<','<<(id<0?-1:int(part.kind))<<','<<(id<0?-1:part.node)<<','<<edits
             <<','<<awake8<<','<<loose<<','<<last<<','<<overlap*1000<<','<<travel<<','<<refine
             <<','<<asleep<<','<<end.contained<<','<<end.fallen<<',';
    if(audit) std::cout<<moving*1000<<','<<retained*1000<<','<<floor*1000<<','<<samples;
    else std::cout<<",,,";
    std::cout<<','<<sim.hash()<<std::endl;
    return std::max({overlap,moving,retained,floor})<=.025 && travel<=2*cell &&
           asleep==loose && !end.overloaded;
}
} // namespace

int main(int argc,char** argv) try {
    const Building kit;
    const int cases=int(kit.pieces.size())+random_cases;
    bool audit=false;
    int frames=1080;
    int begin=0,end=cases;
    for(int i=1;i<argc;++i) {
        std::string_view arg=argv[i];
        if(arg=="--geometry") audit=true;
        else if(arg=="--follow") frames=3600;
        else if(arg=="--range" && i+2<argc) {
            begin=std::atoi(argv[++i]);
            end=std::atoi(argv[++i]);
            if(begin<0 || end>cases || begin>=end) throw std::invalid_argument("invalid range");
        } else throw std::invalid_argument("usage: edit_survey [--geometry] [--follow] [--range FIRST END]");
    }
    Simulation sim(kit);
    test::Observer observer(kit);
    std::cout<<"case,kind,node,edits,awake_at_8s,loose,last_moving,solver_mm,travel_m,refinements,"
                "sleeping,inside,drop,moving_mm,retained_mm,floor_mm,voxel_tests,final_hash\n";
    std::cout.precision(10);
    bool passed=true;
    for(int k=begin;k<end;++k) passed=run(kit,observer,sim,k,audit,frames) && passed;
    return passed?0:1;
} catch(const std::exception& e) {
    std::cerr<<"FAIL: "<<e.what()<<'\n';
    return 1;
}
