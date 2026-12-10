#include "phase_probe.hpp"
#include "voxics/lab/live_split.hpp"
#include "voxics/lab/toy_support_fixture.hpp"
#include <array>
#include <chrono>
#include <iostream>
#include <stdexcept>
#include <string>
#include <vector>

using namespace voxics;
using namespace voxics::lab;
using Clock=std::chrono::steady_clock;
struct Trial {
    World w;
    std::array<ToySupportModel,3> models;
    unsigned release_count;
    std::uint64_t start_hash{},end_hash{};
    static WorldConfig config(){
        WorldConfig c;c.gravity={0,-1,0};c.narrowphase_threads=1;return c;
    }
    explicit Trial(unsigned opens):w(config()),release_count(opens){
        w.addStaticPlane();
        for(unsigned i=0;i<3;++i){
            auto pose=toy_support_pose;
            pose.position.x+=4*i;
            models[i]=toySupportModel(w.addBody(makeToySupportCells(),pose,true),i<opens?9:13);
        }
        for(unsigned t=0;t<20;++t)w.step();
        for(const auto& m:models){
            const auto ids=StaticSplitExperiment::cut(w,m.source,toy_support_a,m.anchors);
            if(!ids.empty()||w.body(m.source).map.solidVoxelCount()!=21)throw std::logic_error("starting cut altered fixture");
        }
        w.captureBaseline();
        start_hash=w.stateHash();
    }
};
int main(int argc,char** argv){
    const unsigned rounds=argc>1?std::stoul(argv[1]):24;
    const std::array<std::array<unsigned,3>,6> order{{{0,1,2},{2,1,0},{1,0,2},{2,0,1},{1,2,0},{0,2,1}}};
    std::array<Trial,3> trials{Trial(0),Trial(1),Trial(2)};
    std::cout<<"round,position,mode,policy,elapsed_ns,pre_hash,end_hash,bodies,releases,stock_substeps,sdf_bricks,field_nodes,distance_evals";
    for(auto name:probe::names)std::cout<<','<<name<<"_ns,"<<name<<"_calls";
    std::cout<<'\n';
    for(unsigned i=0;i<rounds+2;++i)for(unsigned j=0;j<3;++j)for(unsigned slot=0;slot<2;++slot){
        const unsigned policy=(i+j+slot)%2;
        const auto mode=order[i%order.size()][j];
        auto& t=trials[mode];
        t.w.resetBaseline();
        if(t.w.stateHash()!=t.start_hash)throw std::logic_error("baseline drift");
        probe::Stats stats;
        probe::active=&stats;
        const auto start=Clock::now();
        const auto r=policy?stepToySupportBatch(t.w,t.models,CollisionFieldBuild::ReuseCompletedHalos):
                            stepToySupportBatch(t.w,t.models);
        const auto elapsed=std::chrono::duration_cast<std::chrono::nanoseconds>(Clock::now()-start).count();
        probe::active=nullptr;
        if(r.source_tick!=20||t.w.tick()!=21||r.physics.geometry_refreshes!=4||t.w.bodies().size()!=4+mode)
            throw std::logic_error("wrong stock step or release count");
        for(unsigned n=0;n<3;++n){
            const auto& s=r.sources.at(n);
            const auto expected_ids=n<mode?std::vector<BodyId>{4+n}:std::vector<BodyId>{};
            if(s.source!=n+1||s.released!=expected_ids||s.opened.has_value()!=(n<mode)||s.graph.rooted_reaction!=12)
                throw std::logic_error("wrong automatic source decision");
        }
        const auto hash=t.w.stateHash();
        if(!t.end_hash)t.end_hash=hash;
        else if(t.end_hash!=hash)throw std::logic_error("changed exact output");
        if(i<2)continue;
        std::cout<<i-2<<','<<j<<','<<mode<<','<<policy<<','<<elapsed<<','<<t.start_hash<<','<<hash<<','<<t.w.bodies().size()<<','
                 <<mode<<','<<r.physics.geometry_refreshes<<','<<stats.field_bricks<<','<<stats.field_nodes<<','<<stats.distance_evals;
        for(unsigned z=0;z<probe::phase_count;++z)std::cout<<','<<stats.elapsed[z]<<','<<stats.calls[z];
        std::cout<<'\n';
    }
}
