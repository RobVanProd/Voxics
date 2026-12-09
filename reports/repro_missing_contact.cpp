#include "voxics/world.hpp"
#include "overlap_oracle.hpp"
#include <iostream>
#include <iomanip>
#include <stdexcept>
using namespace voxics;
int main() {
    WorldConfig config;config.friction=.7;World world(config);
    BrickMap map_a({5,5,5},.1);
    const IVec3 coords_a[]={{1,1,0},{2,1,0},{3,1,0},{4,1,0},{1,2,0},{2,2,0},{3,2,0},{0,3,0},{1,3,0},{2,3,0},{3,3,0},{4,3,0},{1,4,0},{2,4,0},{0,0,1},{1,0,1},{2,0,1},{3,0,1},{4,0,1},{0,1,1},{1,1,1},{2,1,1},{3,1,1},{4,1,1},{0,2,1},{1,2,1},{2,2,1},{3,2,1},{4,2,1},{0,3,1},{1,3,1},{2,3,1},{3,3,1},{4,3,1},{0,4,1},{1,4,1},{2,4,1},{3,4,1},{4,4,1},{1,0,2},{2,0,2},{3,0,2},{4,0,2},{0,1,2},{1,1,2},{2,1,2},{3,1,2},{4,1,2},{0,2,2},{1,2,2},{2,2,2},{3,2,2},{4,2,2},{0,3,2},{1,3,2},{2,3,2},{3,3,2},{4,3,2},{0,4,2},{1,4,2},{2,4,2},{3,4,2},{4,4,2},{0,0,3},{1,0,3},{2,0,3},{3,0,3},{0,1,3},{1,1,3},{2,1,3},{3,1,3},{4,1,3},{0,2,3},{1,2,3},{2,2,3},{3,2,3},{4,2,3},{0,3,3},{1,3,3},{2,3,3},{3,3,3},{4,3,3},{1,4,3},{2,4,3},{3,4,3},{4,4,3},{1,0,4},{2,0,4},{3,0,4},{0,1,4},{1,1,4},{2,1,4},{3,1,4},{4,1,4},{0,2,4},{1,2,4},{2,2,4},{3,2,4},{4,2,4},{0,3,4},{1,3,4},{2,3,4},{3,3,4},{4,3,4},{1,4,4},{2,4,4},{3,4,4}};
    for(auto p:coords_a)map_a.setVoxel(p,1);
    const BodyId id_a=world.addBody(std::move(map_a),{{2.065650911477629,0.9780893648863584,3.5534720130058775},{0.995201425751442,-0.014134021944809798,0.0915615217943884,0.03147760049076874}},false,{-0.1939937010891404,0.4336047543515147,-0.13375728772736567},{-2.0720706473181645,-0.9508332313084524,0.5522508317626192});
    BrickMap map_b({5,5,5},.1);
    const IVec3 coords_b[]={{1,0,0},{2,0,0},{3,0,0},{0,1,0},{1,1,0},{2,1,0},{3,1,0},{4,1,0},{0,2,0},{1,2,0},{2,2,0},{3,2,0},{0,3,0},{1,3,0},{2,3,0},{3,3,0},{4,3,0},{2,4,0},{3,4,0},{1,0,1},{2,0,1},{3,0,1},{0,1,1},{1,1,1},{2,1,1},{3,1,1},{4,1,1},{0,2,1},{1,2,1},{2,2,1},{3,2,1},{4,2,1},{0,3,1},{1,3,1},{2,3,1},{3,3,1},{4,3,1},{0,4,1},{1,4,1},{2,4,1},{3,4,1},{4,4,1},{0,0,2},{1,0,2},{2,0,2},{3,0,2},{4,0,2},{0,1,2},{1,1,2},{2,1,2},{3,1,2},{4,1,2},{0,2,2},{1,2,2},{2,2,2},{3,2,2},{4,2,2},{0,3,2},{1,3,2},{2,3,2},{3,3,2},{4,3,2},{0,4,2},{1,4,2},{2,4,2},{3,4,2},{4,4,2},{0,0,3},{1,0,3},{2,0,3},{3,0,3},{4,0,3},{0,1,3},{1,1,3},{2,1,3},{3,1,3},{4,1,3},{0,2,3},{1,2,3},{2,2,3},{3,2,3},{4,2,3},{0,3,3},{1,3,3},{2,3,3},{3,3,3},{4,3,3},{1,4,3},{2,4,3},{3,4,3},{1,0,4},{2,0,4},{3,0,4},{1,1,4},{2,1,4},{3,1,4},{0,2,4},{1,2,4},{2,2,4},{3,2,4},{4,2,4},{0,3,4},{1,3,4},{2,3,4},{3,3,4},{4,3,4},{1,4,4}};
    for(auto p:coords_b)map_b.setVoxel(p,1);
    const BodyId id_b=world.addBody(std::move(map_b),{{2.03218473834624,1.6046745161211067,3.5331212070752858},{0.9937124589488416,0.037235955806352396,0.08738479505180624,-0.059269976537772766}},false,{0.0,-4.905000000000005,0.0},{0.0,0.0,0.0});

    world.captureBaseline();
    const auto before=validateDynamicOverlap(world);
    const double upper_v_before=world.body(id_b).linear_velocity.y;
    const auto metrics=world.step();
    const auto state=world.stateHash();
    const auto after=validateDynamicOverlap(world);
    NarrowphaseStats stats{};
    const Body& a=world.body(id_a);const Body& b=world.body(id_b);
    const auto fresh=collide({a.shape.get(),a.gridTransform()},{b.shape.get(),b.gridTransform()},.025,stats);
    double penetration=0;for(unsigned i=0;i<fresh.count;++i)penetration=std::max(penetration,-fresh.contacts[i].separation);
    if(std::abs(metrics.max_penetration-penetration)>1e-12)throw std::runtime_error("final metric disagrees with independent fresh narrowphase");
    if(b.linear_velocity.y<=upper_v_before+config.gravity.y*config.fixed_dt+1e-6)throw std::runtime_error("previously missing impact still has no velocity response");
    if(penetration>.025)throw std::runtime_error("missing-contact repro retains excessive SDF overlap");
    const double upper_v_after=b.linear_velocity.y;
    world.resetBaseline();world.step();
    if(world.stateHash()!=state)throw std::runtime_error("fresh geometry replay mismatch");
    std::cout<<std::setprecision(17)<<"PASS missing-feature repro: sat_before="<<before.max_overlap<<" sat_after="<<after.max_overlap
        <<" fresh_sdf_penetration="<<penetration<<" reported="<<metrics.max_penetration<<" upper_v_before="<<upper_v_before<<" upper_v_after="<<upper_v_after
        <<" geometry_passes="<<metrics.geometry_refreshes<<" peak_rows="<<metrics.contacts<<" total_rows="<<metrics.total_contact_rows
        <<" sdf_queries="<<metrics.sdf_queries<<" physics_ms="<<metrics.tick_ms<<'\n';
}
