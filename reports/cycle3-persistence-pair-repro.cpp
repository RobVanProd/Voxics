#include "voxics/world.hpp"
#include "overlap_oracle.hpp"
#include "fixtures/cycle3_incoming_pair.hpp"
#include <iomanip>
#include <iostream>
#include <stdexcept>
using namespace voxics;
int main(){
    WorldConfig config;config.friction=.7;config.restitution=0;
    World world(config);const auto [ia,ib]=fixtures::addCycle3IncomingPair(world);
    world.captureBaseline();const auto initial_hash=world.stateHash();
    const auto before=validateDynamicOverlap(world);
    const auto metrics=world.step();const auto hash=world.stateHash();
    const auto after=validateDynamicOverlap(world);
    const auto& a=world.body(ia);const auto& b=world.body(ib);
    NarrowphaseStats stats{};const auto manifold=collide({a.shape.get(),a.gridTransform()},{b.shape.get(),b.gridTransform()},.025,stats);
    double fresh=0;for(unsigned i=0;i<manifold.count;++i)fresh=std::max(fresh,-manifold.contacts[i].separation);
    if(before.max_overlap>1e-12)throw std::runtime_error("incoming fixture initially overlaps");
    if(std::abs(after.max_overlap-.038228602730782685)>1e-9)throw std::runtime_error("frozen incoming failure changed");
    if(std::abs(fresh-.0459096566402793)>1e-9)throw std::runtime_error("frozen fresh residual changed");
    if(metrics.max_penetration>1e-12)throw std::runtime_error("frozen retained residual changed");
    world.resetBaseline();if(world.stateHash()!=initial_hash)throw std::runtime_error("reset mismatch");
    world.step();if(world.stateHash()!=hash)throw std::runtime_error("replay mismatch");
    std::cout<<std::setprecision(17)<<"REPRODUCED incoming-pair failure: initial_sat_m="<<before.max_overlap
      <<" final_sat_m="<<after.max_overlap<<" fresh_depth_m="<<fresh<<" retained_depth_m="<<metrics.max_penetration
      <<" fresh_contacts="<<unsigned(manifold.count)<<" full_discoveries="<<metrics.geometry_refreshes
      <<" actual_motion_voxels="<<metrics.max_actual_motion_ratio<<" envelope_excesses="<<metrics.discovery_envelope_exceedances
      <<" exact_reset=true replay_hashes=1/1\n";
}
