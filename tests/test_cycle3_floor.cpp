#include "voxics/world.hpp"
#include "fixtures/cycle3_floor.hpp"

#include <algorithm>
#include <cmath>
#include <iomanip>
#include <iostream>
#include <stdexcept>
#include <vector>

using namespace voxics;
namespace fixture=voxics::fixtures::cycle3_floor;

namespace {
void require(bool value,const char* message) {
    if(!value)throw std::runtime_error(message);
}
double floorIntrusion(const Body& body,const Body& floor) {
    const auto source=body.gridTransform(),target=floor.gridTransform();
    const double h=body.map.voxelSize(),fh=floor.map.voxelSize();
    const IVec3 dims=floor.map.dimensions();
    double depth=0;
    for(const auto& p:body.map.surfaceVoxels())for(unsigned k=0;k<8;++k) {
        const Vec3 corner{(p.x+((k&1)?1:0))*h,(p.y+((k&2)?1:0))*h,
                          (p.z+((k&4)?1:0))*h};
        const Vec3 q=target.inverse(source.apply(corner));
        require(q.x>0 && q.x<dims.x*fh && q.z>0 && q.z<dims.z*fh,
                "Body26 fixture escaped the finite floor footprint");
        require(q.y>0,"Body26 fixture crossed the slab bottom");
        depth=std::max(depth,dims.y*fh-q.y);
    }
    return depth;
}
}

int main() {
    try {
        WorldConfig config;config.friction=.7;config.restitution=0;config.sleep_enabled=false;
        World world(config);
        const auto floor=world.addBody(fixture::mapFloor(),fixture::floorPose,true);
        const auto body=world.addBody(fixture::mapBody26(),fixture::bodyPose,false,
                                      fixture::bodyVelocity,fixture::bodyAngularVelocity);
        const double initial=floorIntrusion(world.body(body),world.body(floor));
        require(std::abs(initial-fixture::expectedIntrusion)<1e-12,
                "frozen Body26 floor intrusion changed");
        world.captureBaseline();const auto baseline_hash=world.stateHash();
        std::vector<std::uint64_t> hashes;
        double first=0,maximum=0,last=0;
        std::uint64_t plane_queries=0,plane_refreshes=0,sdf_queries=0;
        for(unsigned tick=1;tick<=60;++tick) {
            const auto metrics=world.step();
            const auto& b=world.body(body);
            require(finite(b.position)&&finite(b.orientation)&&finite(b.linear_velocity)
                    &&finite(b.angular_velocity),"Body26 response became nonfinite");
            last=floorIntrusion(b,world.body(floor));
            if(tick==1)first=last;
            maximum=std::max(maximum,last);
            plane_queries+=metrics.analytic_queries;
            plane_refreshes+=metrics.analytic_refresh_queries;
            sdf_queries+=metrics.sdf_queries;
            hashes.push_back(world.stateHash());
            std::cout<<std::setprecision(17);
            if(last>.025) {
                std::cout<<"FAIL cycle3_floor tick="<<tick<<" physical_intrusion_m="<<last
                    <<" retained_residual_m="<<metrics.max_penetration<<'\n';
                throw std::runtime_error("Body26 correction exceeds frozen25mm bound");
            }
            require(metrics.geometry_refreshes==config.substeps,"floor response added a hidden full discovery");
            require(metrics.position_sdf_queries==0&&metrics.final_sdf_queries==0
                    &&metrics.candidate_refresh_passes==0&&metrics.candidate_refresh_evaluations==0,
                    "floor response performs forbidden in-solver geometry work");
            require(!b.sleeping,"sleep-disabled floor regression must remain awake");
        }
        require(plane_queries>0 && plane_refreshes==0,
                "analytical geometry runs only during discovery, never solver/report refresh");
        require(sdf_queries==0,"certified interior floor response unexpectedly used SDF");
        world.resetBaseline();
        require(world.stateHash()==baseline_hash,"Body26 initial reset hash mismatch");
        for(unsigned i=0;i<hashes.size();++i) {
            world.step();
            require(world.stateHash()==hashes[i],"Body26 replay hash mismatch");
        }

        // Geometry edits must invalidate the certificate, and reset must restore
        // both the immutable shape and the full original world state.
        world.resetBaseline();
        world.cutVoxel(floor,{0,0,0});
        require(!world.body(floor).shape->solidCuboid(),"cut did not invalidate solid-slab certificate");
        const CollisionBodyView edited_floor{world.body(floor).shape.get(),world.body(floor).gridTransform(),true};
        const CollisionBodyView chunk{world.body(body).shape.get(),world.body(body).gridTransform(),false};
        NarrowphaseStats edited_stats;
        require(!tryCollideAnalyticTop(edited_floor,chunk,.025,0,.2,edited_stats,.025),
                "edited floor silently retained analytical collision");
        world.resetBaseline();
        require(world.body(floor).shape->solidCuboid(),"reset did not restore slab certificate");
        require(world.stateHash()==baseline_hash,"edited-floor reset changed canonical state");
        world.step();require(world.stateHash()==hashes[0],"edited-floor reset replay differs");

        std::cout<<std::setprecision(17)<<"PASS cycle3_floor initial_intrusion_m="<<initial
            <<" tick1_intrusion_m="<<first<<" maximum_after_tick1_m="<<maximum
            <<" tick60_intrusion_m="<<last<<" analytic_queries="<<plane_queries
            <<" analytic_refresh_queries="<<plane_refreshes<<" sdf_queries="<<sdf_queries
            <<" exact_reset=true replay_hashes=60/60 edit_reset=true\n";
        return 0;
    } catch(const std::exception& error) {
        std::cerr<<"FAIL cycle3_floor: "<<error.what()<<'\n';return 1;
    }
}
