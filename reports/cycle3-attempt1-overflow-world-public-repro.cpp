#include "voxics/world.hpp"
#include "overlap_oracle.hpp"
#include "fixtures/cycle3_attempt1_incoming.hpp"
#include <iomanip>
#include <iostream>
#include <stdexcept>
#include <string>
using namespace voxics;
namespace {
void require(bool value,const char* message){if(!value)throw std::runtime_error(message);}
void pair(bool first) {
    WorldConfig config;config.friction=.7;config.restitution=0;World world(config);
    const auto ids=first?fixtures::addCycle3Attempt1Pair72108(world):fixtures::addCycle3Attempt1Pair5591(world);
    world.captureBaseline();const auto initial=world.stateHash();
    require(validateDynamicOverlap(world).max_overlap==0,"incoming fixture initially overlaps");
    const auto metrics=world.step();const auto hash=world.stateHash();
    const double sat=validateDynamicOverlap(world).max_overlap;
    NarrowphaseStats stats{};const auto& a=world.body(ids[0]);const auto& b=world.body(ids[1]);
    const auto fresh=collide({a.shape.get(),a.gridTransform()},{b.shape.get(),b.gridTransform()},.025,stats,.025);
    double depth=0;for(unsigned i=0;i<fresh.count;++i)depth=std::max(depth,-fresh.contacts[i].separation);
    require(std::abs(sat-(first?.03446958873574622:.02670666103122303))<1e-9,"frozen pair SAT changed");
    require(std::abs(depth-(first?.044873916510636734:.03184366419511675))<1e-9,"frozen fresh depth changed");
    world.resetBaseline();require(world.stateHash()==initial,"pair reset changed");
    world.step();require(world.stateHash()==hash,"pair replay changed");
    std::cout<<std::setprecision(17)<<"REPRODUCED cold incoming pair="<<(first?"72/108":"55/91")
             <<" initial_sat_m=0 sat_m="<<sat<<" fresh_depth_m="<<depth
             <<" retained_depth_m="<<metrics.max_penetration<<" fresh_count="<<unsigned(fresh.count)
             <<" actual_motion_voxels="<<metrics.max_actual_motion_ratio
             <<" envelope_excesses="<<metrics.discovery_envelope_exceedances
             <<" exact_reset=true replay_hashes=1/1\n";
}
void column() {
    WorldConfig config;config.friction=.7;config.restitution=0;World world(config);
    fixtures::addCycle3Attempt1Column72(world);world.captureBaseline();const auto initial=world.stateHash();
    const auto metrics=world.step();const auto first_hash=world.stateHash();
    const double sat=validateDynamicOverlap(world).max_overlap;
    require(std::abs(sat-.03153849571182421)<1e-9,"frozen column first-tick SAT changed");
    std::string fault;try{world.step();}catch(const std::exception& e){fault=e.what();}
    require(fault.find("pair=2,3 MANIFOLD_PENETRATING_BUCKET_OVERFLOW: required=9 capacity=8")!=std::string::npos,
            "cold column failed to reproduce original overflow class");
    world.resetBaseline();require(world.stateHash()==initial,"column reset changed");
    world.step();require(world.stateHash()==first_hash,"column first-tick replay changed");
    std::string replay_fault;try{world.step();}catch(const std::exception& e){replay_fault=e.what();}
    require(replay_fault==fault,"column fault replay changed");
    std::cout<<"REPRODUCED cold four-body column=0/36/72/108 first_tick_sat_m="<<sat
             <<" retained_depth_m="<<metrics.max_penetration<<" exact_reset=true replay_hashes=1/1 identical_fault=true\n"
             <<fault<<'\n';
}
}
int main(){try{pair(true);pair(false);column();return 0;}
catch(const std::exception& e){std::cerr<<"FAILED public frozen reproduction: "<<e.what()<<'\n';return 1;}}
