#include "voxics/world.hpp"
#include "overlap_oracle.hpp"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <iomanip>
#include <iostream>
#include <limits>
#include <stdexcept>
#include <string>
#include <vector>

using namespace voxics;
namespace {
void require(bool condition,const char* message) {
    if(!condition)throw std::runtime_error(message);
}
BrickMap box(IVec3 dimensions,double h=.1) {
    BrickMap map(dimensions,h);
    for(int z=0;z<dimensions.z;++z)for(int y=0;y<dimensions.y;++y)
        for(int x=0;x<dimensions.x;++x)map.setVoxel(x,y,z,1);
    return map;
}
double cornerMinimumY(const Body& body) {
    double result=std::numeric_limits<double>::infinity();
    const double h=body.map.voxelSize();const Transform pose=body.gridTransform();
    for(const IVec3 v:body.map.solidVoxels())for(unsigned k=0;k<8;++k) {
        const Vec3 p=pose.apply({(v.x+(k&1U))*h,(v.y+((k>>1U)&1U))*h,
                                (v.z+((k>>2U)&1U))*h});
        require(finite(p),"nonfinite independent occupied-voxel corner");
        result=std::min(result,p.y);
    }
    return result;
}
Vec3 rotationChange(Quat before,Quat after) {
    Quat q=normalized(after*conjugate(before));
    if(q.w<0)q={-q.w,-q.x,-q.y,-q.z};
    const Vec3 vector{q.x,q.y,q.z};const double sine=length(vector);
    return sine>1e-15?vector*(2*std::atan2(sine,q.w)/sine):vector*2;
}
double shapeRadius(const Body& body) {
    const auto bounds=body.shape->localBounds();
    return length(max(abs(bounds.min-body.local_com),abs(bounds.max-body.local_com)));
}
void architecture(const StepMetrics& m,const WorldConfig& config) {
    require(m.geometry_refreshes==config.substeps,"not exactly one discovery per substep");
    require(m.position_sdf_queries==0&&m.final_sdf_queries==0&&m.analytic_refresh_queries==0,
            "solver or final reporting made a geometry query");
    require(m.candidate_refresh_passes==0&&m.candidate_refresh_evaluations==0
            &&m.candidate_refresh_admitted==0&&m.candidate_refresh_contacts==0
            &&m.peak_candidate_witnesses==0&&m.candidate_pool_peak_bytes==0,
            "removed candidate pool still performs work or owns storage");
    require(std::isfinite(m.max_position_correction_m)
            &&m.max_position_correction_m<=config.max_position_correction_m+1e-12,
            "scalar position correction exceeds declared cap");
    require(std::isfinite(m.max_position_surface_motion_m)
            &&m.max_position_surface_motion_m<=config.max_position_surface_motion_m+1e-12,
            "surface position correction exceeds declared cap");
}
void configurationState() {
    const WorldConfig base;
    const auto baseline_hash=World(base).stateHash();
    using Field=double WorldConfig::*;
    for(Field field:{&WorldConfig::penetration_slop_m,&WorldConfig::position_relaxation,
                     &WorldConfig::max_position_correction_m,&WorldConfig::max_position_surface_motion_m}) {
        WorldConfig changed=base;changed.*field*=.8;
        require(World(changed).stateHash()!=baseline_hash,"new solver parameter omitted from canonical state");
        changed=base;changed.*field=std::numeric_limits<double>::quiet_NaN();
        bool rejected=false;
        try{World invalid(changed);}catch(const std::invalid_argument&){rejected=true;}
        require(rejected,"nonfinite new solver parameter accepted");
    }
}
void singleCornerCap() {
    // One tilted voxel presents exactly one corner within the 5 mm margin.
    // One substep/one position sweep isolates one actual solver correction.
    WorldConfig config;config.gravity={};config.sleep_enabled=false;
    config.substeps=1;config.velocity_iterations=1;config.position_iterations=1;
    World world(config);world.addStaticPlane();
    const Quat orientation=axisAngle({1,0,1},.6);
    Vec3 corner{};double lowest=std::numeric_limits<double>::infinity();
    for(unsigned k=0;k<8;++k) {
        const Vec3 p{(k&1U)*.1,((k>>1U)&1U)*.1,((k>>2U)&1U)*.1};
        const double y=rotate(orientation,p).y;
        if(y<lowest){lowest=y;corner=p;}
    }
    const auto id=world.addBody(box({1,1,1}),{{0,-.020-lowest,0},orientation});
    world.captureBaseline();const auto initial_hash=world.stateHash();
    const Body before=world.body(id);
    const auto m=world.step();const Body& after=world.body(id);
    architecture(m,config);
    require(m.contacts==1&&m.position_correction_count==1,
            "single-corner fixture did not isolate one correction");
    require(m.sdf_queries==0&&m.analytic_queries>0,"single plane contact unexpectedly used SDF");
    const Vec3 translation=after.position-before.position;
    const Vec3 rotation=rotationChange(before.orientation,after.orientation);
    const double surface_motion=length(translation)+shapeRadius(before)*length(rotation);
    require(surface_motion<=config.max_position_surface_motion_m+1e-12
            &&surface_motion>=config.max_position_surface_motion_m-1e-10,
            "observed surface motion does not reach and obey the active cap");
    require(std::abs(surface_motion-m.max_position_surface_motion_m)<1e-11,
            "reported surface cap metric disagrees with independent pose change");
    // Independent torque/translation identity for a single position impulse.
    // Independent clipping of translation and rotation violates this equality.
    const Mat3 r=rotationMatrix(before.orientation);
    const Mat3 inertia=r*before.inertia_local*transpose(r);
    const Vec3 lever=before.gridTransform().apply(corner)-before.position;
    require(length(inertia*rotation-cross(lever,translation*before.mass))<1e-12,
            "surface cap changed the common mass/inertia impulse scaling");
    require(translation.y>0&&std::abs(translation.x)<1e-14&&std::abs(translation.z)<1e-14,
            "plane correction has an incorrect translation sign/direction");
    require(lengthSquared(after.linear_velocity)==0&&lengthSquared(after.angular_velocity)==0,
            "split position correction manufactured physical velocity");
    const Quat q=after.orientation;
    require(finite(q)&&std::abs(q.w*q.w+q.x*q.x+q.y*q.y+q.z*q.z-1)<1e-12,
            "bounded angular correction is not a finite unit quaternion");
    require(-cornerMinimumY(after)<=.025,"independent floor intrusion exceeds 25 mm");
    const auto corrected_hash=world.stateHash();
    world.setSleepingEnabled(true);world.resetBaseline();
    require(world.stateHash()==initial_hash&&!world.config().sleep_enabled,
            "reset did not restore the exact correction/configuration baseline");
    world.step();require(world.stateHash()==corrected_hash,"capped correction replay differs");
    std::cout<<"cycle4_solver single_corner_surface_motion_m="<<surface_motion
             <<" rotation_rad="<<length(rotation)<<" physical_velocity_zero=true exact_replay=true\n";
}
void pairedCorrectionConservesCenter() {
    WorldConfig config;config.gravity={};config.friction=0;config.sleep_enabled=false;
    config.substeps=1;config.velocity_iterations=1;config.position_iterations=1;
    config.max_position_surface_motion_m=.0005;
    World world(config);
    const auto a=world.addBody(box({3,2,2}),{{0,1,0},{}});
    const auto b=world.addBody(box({2,2,2}),{{.285,1,0},{}});
    const double mass_a=world.body(a).mass,mass_b=world.body(b).mass;
    const Vec3 start=world.body(a).position*mass_a+world.body(b).position*mass_b;
    const auto m=world.step();architecture(m,config);
    require(m.position_correction_count>0&&m.dynamic_contact_pairs==1,
            "two-body fixture did not exercise capped dynamic correction");
    const Vec3 finish=world.body(a).position*mass_a+world.body(b).position*mass_b;
    require(length(finish-start)<1e-11,
            "paired surface caps violate mass-weighted center conservation");
    for(const auto& body:world.bodies())
        require(finite(body.orientation)&&lengthSquared(body.linear_velocity)==0
                &&lengthSquared(body.angular_velocity)==0,
                "dynamic position correction generated nonfinite rotation or physical velocity");
    require(validateDynamicOverlap(world).max_overlap<=.025,
            "paired correction exceeds unchanged independent SAT tolerance");
}
void smallSlopAndNoQueries() {
    WorldConfig config;config.gravity={};config.sleep_enabled=false;
    World world(config);world.addStaticPlane();
    const auto body=world.addBody(box({4,4,4}),{{.6,-.01,.6},{}});
    world.captureBaseline();const auto initial=world.stateHash();
    std::vector<std::uint64_t> hashes;
    std::uint64_t algebraic_updates=0;
    for(unsigned tick=0;tick<60;++tick) {
        const auto m=world.step();architecture(m,config);
        algebraic_updates+=m.position_anchor_updates+m.final_anchor_updates;
        require(m.sdf_queries==0,"exact flat floor used an SDF query");
        const auto& b=world.body(body);
        require(finite(b.orientation)&&finite(b.position)&&!b.sleeping,
                "small-slop fixture is nonfinite or hidden by sleeping");
        require(lengthSquared(b.linear_velocity)==0&&lengthSquared(b.angular_velocity)==0,
                "small-slop position stabilization manufactured physical velocity");
        require(-cornerMinimumY(b)<=.025,"floor recovery exceeds unchanged 25 mm limit");
        hashes.push_back(world.stateHash());
    }
    const double intrusion=std::max(0.0,-cornerMinimumY(world.body(body)));
    require(algebraic_updates>0,"fixed anchors were never updated");
    require(intrusion<=config.penetration_slop_m+1e-6&&intrusion<=.002,
            "sleep-disabled exact-plane rest does not recover to 1–2 mm slop");
    world.resetBaseline();require(world.stateHash()==initial,"small-slop baseline reset differs");
    for(const auto hash:hashes){world.step();require(world.stateHash()==hash,"small-slop replay differs");}
    std::cout<<"cycle4_solver floor_intrusion_m="<<intrusion
             <<" no_mid_solver_geometry=true exact_replay=60/60\n";
}
} // namespace

int main() {
    try {
        std::cout<<std::setprecision(17);
        configurationState();singleCornerCap();pairedCorrectionConservesCenter();smallSlopAndNoQueries();
        std::cout<<"PASS cycle4_solver: correction caps, common inertia scaling, fixed anchors, millimeter slop, finite rotation, exact reset/replay\n";
        return 0;
    }catch(const std::exception& error){std::cerr<<"FAIL cycle4_solver: "<<error.what()<<'\n';return 1;}
}
