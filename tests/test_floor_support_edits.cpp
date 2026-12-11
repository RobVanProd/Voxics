#include "voxics/world.hpp"
#include "voxics/lab/live_split.hpp"
#include <iostream>
#include <stdexcept>
#include <vector>

namespace voxics {
struct Cycle5CacheTestAccess {
    static bool active(const World& w,BodyId id){return w.floor_epochs_.contains(id);}
};
}
using namespace voxics;
using Epoch=Cycle5CacheTestAccess;
void expect(bool value,const char* why) { if(!value)throw std::runtime_error(why); }
std::vector<std::uint64_t> trial(unsigned workers) {
    WorldConfig config;
    config.gravity={0,-1,0};
    config.narrowphase_threads=workers;
    config.research_floor_support=true;
    World w(config);
    w.addStaticPlane();
    BrickMap prop({1,4,3},.125,{{0},{128},{256},{384}});
    for(int z=0;z<3;++z)for(int y=0;y<4;++y)prop.setVoxel(0,y,z,0xc01);
    const auto id=w.addBody(std::move(prop),{{0,3.25,.25},{}});
    expect(!Epoch::active(w,id),"epoch starts active before support");
    while(w.tick()<300 && !Epoch::active(w,id))w.step();
    expect(Epoch::active(w,id),"no real activation");
    const auto start=w.tick();
    w.captureBaseline();
    const auto before=w.stateHash();
    World branch=w;
    World transaction=w;
    BrickMap beam({3,1,1},.125);
    for(int x=0;x<3;++x)beam.setVoxel(x,0,0,1);
    const auto static_id=transaction.addBody(std::move(beam),{{4.,1.,0.},{}},true);
    transaction.captureBaseline();
    const auto transaction_hash=transaction.stateHash();
    try {
        const std::array<IVec3,2> both_ends{{{0,0,0},{2,0,0}}};
        (void)lab::StaticSplitExperiment::cut(transaction,static_id,{1,0,0},both_ends);
        throw std::logic_error("fragment transaction with two retained islands did not fail");
    }catch(const std::invalid_argument&){}
    expect(transaction.stateHash()==transaction_hash && Epoch::active(transaction,id),
           "failed native fragment transaction changed active epoch");
    const std::array<IVec3,1> retained_start{{{0,0,0}}};
    const auto children=lab::StaticSplitExperiment::cut(transaction,static_id,{1,0,0},retained_start);
    expect(children.size()==1 && Epoch::active(transaction,id) &&
           transaction.stateHash()!=transaction_hash,"unrelated successful split dropped epoch");
    transaction.resetBaseline();
    expect(transaction.stateHash()==transaction_hash && Epoch::active(transaction,id),
        "split rollback lost unrelated active epoch");
    try {
        branch.cutVoxel(id,{9,9,9});
        throw std::logic_error("out-of-bounds edit did not fail");
    }catch(const std::out_of_range&){}
    expect(branch.stateHash()==before && Epoch::active(branch,id),"rejected edit erased epoch or changed state");
    branch.cutVoxel(id,{0,3,0});
    expect(!Epoch::active(branch,id) && Epoch::active(w,id),"real edit did not invalidate only the branch");
    branch.resetBaseline();
    expect(branch.stateHash()==before && Epoch::active(branch,id),"reset after edit lost active epoch");
    branch.applyImpulse(id,{.01,0,0},branch.body(id).position);
    expect(!Epoch::active(branch,id),"external impulse kept old epoch");
    branch.resetBaseline();
    std::vector<std::uint64_t> hashes;
    bool slept=false;
    for(unsigned i=0;i<240;++i) {
        w.step();branch.step();
        expect(w.stateHash()==branch.stateHash(),"active baseline replay mismatch");
        if(w.body(id).sleeping)slept=true;
        hashes.push_back(w.stateHash());
    }
    expect(slept,"no subsequent sleeping");
    w.resetBaseline();
    expect(w.stateHash()==before && w.tick()==start && Epoch::active(w,id),"active epoch absent on original reset");
    for(const auto hash:hashes){w.step();expect(hash==w.stateHash(),"second epoch replay mismatch");}
    std::cout<<workers<<" workers: epoch entered at "<<start<<", rejected edit unchanged, real edit/impulse invalidate, all "<<hashes.size()<<" active-baseline replay hashes match\n";
    return hashes;
}
int main() {
    expect(trial(1)==trial(4),"cross-worker active epoch divergence");
}
