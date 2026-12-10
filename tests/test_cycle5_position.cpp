#include "voxics/world.hpp"

#include <cmath>
#include <cstdint>
#include <iostream>
#include <limits>
#include <stdexcept>
#include <vector>

namespace voxics {
struct Cycle5PositionTestAccess {
    using Correction=World::PositionRowCorrection;
    static Correction project(const Body& a,const Body& b,const Contact& c,
        const WorldConfig& config={},Vec3 dx_a={},Vec3 dx_b={},Vec3 angle_a={},Vec3 angle_b={},
        double radius_a=.25,double radius_b=.25) {
        return World::projectPositionRow(a,b,c,a.worldInverseInertia(),b.worldInverseInertia(),
            dx_a,dx_b,angle_a,angle_b,radius_a,radius_b,config);
    }
};
} // namespace voxics

using namespace voxics;
namespace {
using Access=Cycle5PositionTestAccess;
void require(bool condition,const char* message) {
    if(!condition)throw std::runtime_error(message);
}
bool close(double a,double b,double tolerance=1e-13) {return std::abs(a-b)<=tolerance;}
bool close(Vec3 a,Vec3 b,double tolerance=1e-13) {return length(a-b)<=tolerance;}
Body mass(double value) {
    Body b;b.mass=value;b.inv_mass=value>0?1/value:0;b.is_static=value==0;
    b.inertia_local=Mat3::identity()*value;
    b.inv_inertia_local=value>0?Mat3::identity()/value:Mat3{};
    return b;
}
Contact contact(Vec3 normal,double separation,Vec3 local_a={},Vec3 local_b={}) {
    Contact c;c.normal=normal;c.separation=separation;c.local_a=local_a;c.local_b=local_b;return c;
}
BrickMap box(IVec3 dimensions) {
    BrickMap map(dimensions,.1);
    for(int z=0;z<dimensions.z;++z)for(int y=0;y<dimensions.y;++y)for(int x=0;x<dimensions.x;++x)
        map.setVoxel(x,y,z,1);
    return map;
}
void analyticalRows() {
    const WorldConfig config;
    const Body a=mass(2),b=mass(0);
    const Contact c=contact({0,1,0},-.0035);
    const auto d=Access::project(a,b,c);
    const double expected=config.position_relaxation*(.0035-config.penetration_slop_m);
    require(d.active && close(d.scalar_correction,expected) && close(d.translation_a,{0,expected,0}),
        "single COM row disagrees with analytical relaxed separation correction");
    require(lengthSquared(d.translation_b)==0 && lengthSquared(d.rotation_a)==0
        && lengthSquared(d.rotation_b)==0,"COM/static row manufactured torque or moved static endpoint");
    require(a.position==Vec3{} && a.orientation==Quat{} && a.linear_velocity==Vec3{}
        && a.angular_velocity==Vec3{},"temporary row projection modified physical state");

    const Body moving_b=mass(5);
    const auto paired=Access::project(a,moving_b,c);
    require(close(paired.translation_a-paired.translation_b,{0,expected,0}),
        "two dynamic masses did not share analytical separation correction");
    require(close(paired.translation_a*a.mass+paired.translation_b*moving_b.mass,{}),
        "two dynamic position responses changed mass-weighted center");
    require(close(length(paired.translation_a)/length(paired.translation_b),moving_b.mass/a.mass),
        "position response does not follow inverse mass");

    // The second row has the opposite normal and sees the first row's virtual
    // displacement although neither physical pose has moved.
    const Contact opposite=contact({0,-1,0},-.0035);
    const auto coupled=Access::project(a,b,opposite,config,d.translation_a);
    require(close(coupled.virtual_separation,-.004)
        && close(coupled.translation_a,{0,-.000625,0}),
        "incident rows ignore another row's temporary displacement");
    const Contact initially_separated=contact({0,-1,0},.0001);
    const auto closed=Access::project(a,b,initially_separated,config,{0,.003,0});
    require(closed.active && close(closed.virtual_separation,-.0029)
        && close(closed.translation_a,{0,-.00035,0}),
        "base-separated row was skipped before evaluating its closed virtual gap");
    require(!Access::project(a,b,contact({0,1,0},.001)).active
        && !Access::project(a,b,contact({0,1,0},-config.penetration_slop_m)).active,
        "unilateral row pulls separated/slop-satisfied anchors together");
    bool rejected=false;
    try {(void)Access::project(a,b,c,config,{0,std::numeric_limits<double>::quiet_NaN(),0});}
    catch(const std::runtime_error&){rejected=true;}
    require(rejected,"nonfinite virtual separation was silently skipped");
    std::cout<<"cycle5_position analytical_relaxation=true virtual_gap_coupling=true unilateral=true\n";
}
void fullInertiaAndPairedCap() {
    Body a=mass(2),b=mass(5);
    a.orientation=axisAngle({1,2,3},.47);
    b.orientation=axisAngle({2,-1,1},-.38);
    a.inertia_local={{.12,.018,0,.018,.23,.013,0,.013,.32}};
    b.inertia_local={{.31,-.019,.008,-.019,.47,0,.008,0,.28}};
    a.inv_inertia_local=inverse(a.inertia_local);
    b.inv_inertia_local=inverse(b.inertia_local);
    const Contact c=contact(normalized(Vec3{.2,1,-.3}),-.04,{.19,-.08,.13},{-.11,.17,.09});
    const Vec3 ra=rotate(a.orientation,c.local_a),rb=rotate(b.orientation,c.local_b);
    const Mat3 ia=a.worldInverseInertia(),ib=b.worldInverseInertia();
    const Vec3 ja=cross(ra,c.normal),jb=cross(rb,c.normal);
    const double k=a.inv_mass+b.inv_mass+dot(ja,ia*ja)+dot(jb,ib*jb);
    WorldConfig config;config.max_position_surface_motion_m=.0001;
    const auto d=Access::project(a,b,c,config,{}, {}, {}, {},.3,.3);
    const double lambda=dot(d.translation_a,c.normal)/a.inv_mass;
    require(d.active && lambda>0 && close(d.scalar_correction,lambda*k),
        "full-inertia row used inconsistent effective mass/multiplier");
    require(close(d.translation_b,-c.normal*(lambda*b.inv_mass))
        && close(d.rotation_a,ia*ja*lambda) && close(d.rotation_b,-(ib*jb)*lambda),
        "paired surface cap independently clamped an endpoint/translation/rotation");
    require(close(d.translation_a*a.mass+d.translation_b*b.mass,{}),
        "paired surface cap changed mass-weighted center");
    require(close(d.max_surface_motion,config.max_position_surface_motion_m,1e-14)
        && d.scalar_correction<config.max_position_correction_m,
        "off-center response failed to reach and obey the active surface cap");
    const Mat3 world_inertia_a=inverse(ia),world_inertia_b=inverse(ib);
    require(close(world_inertia_a*d.rotation_a,cross(ra,d.translation_a*a.mass))
        && close(world_inertia_b*d.rotation_b,cross(rb,d.translation_b*b.mass)),
        "position torque does not obey full world-space inertia");
    std::cout<<"cycle5_position full_inertia=true paired_surface_cap=true mass_center=true\n";
}
void architecture(const StepMetrics& m,const WorldConfig& c,std::size_t dynamic_bodies) {
    require(m.geometry_refreshes==c.substeps && !m.position_sdf_queries && !m.final_sdf_queries
        && !m.analytic_refresh_queries && !m.candidate_refresh_passes,
        "temporary position solve added discovery/geometry work");
    require(m.position_body_updates<=dynamic_bodies*c.substeps*c.position_iterations,
        "position stage committed more than once per body/sweep");
    require(std::isfinite(m.max_position_virtual_surface_motion_m)
        && m.max_position_virtual_surface_motion_m<=c.max_position_surface_motion_m+1e-12
        && m.max_position_surface_motion_m<=c.max_position_surface_motion_m+1e-12
        && m.max_position_correction_m<=c.max_position_correction_m+1e-12,
        "virtual or committed position correction exceeds frozen caps");
    require(std::isfinite(m.min_position_island_scale) && m.min_position_island_scale>0
        && m.min_position_island_scale<=1,"invalid common island scale telemetry");
    require(std::isfinite(m.max_position_virtual_linear_rate)
        && std::isfinite(m.max_position_virtual_angular_rate)
        && m.max_position_virtual_linear_rate+1e-12>=m.max_position_linear_rate
        && m.max_position_virtual_angular_rate+1e-12>=m.max_position_angular_rate,
        "applied path exceeds unscaled virtual path or has nonfinite telemetry");
    require(m.position_workspace_peak_bytes>0 && m.memory_bytes>=m.position_workspace_peak_bytes,
        "temporary position workspace missing from memory report");
}
void integrationAndIndependentIslands() {
    // Two perpendicular analytical planes force a genuine combined-motion cap.
    // The distant shallow body touches the same floor, but it must keep its own
    // island scale. An otherwise identical one-body world is its control.
    WorldConfig config;config.gravity={};config.sleep_enabled=false;
    World world(config),control(config);
    const auto planes=[](World& w) {
        w.addStaticPlane();
        w.addStaticPlane({{},axisAngle({0,0,1},-std::acos(-1.0)/2)});
    };
    planes(world);planes(control);
    const auto corner=world.addBody(box({2,2,2}),{{-.03,-.03,0},{}});
    const auto distant=world.addBody(box({2,2,2}),{{10,-.002,0},{}});
    const auto isolated=control.addBody(box({2,2,2}),{{10,-.002,0},{}});
    world.captureBaseline();const auto initial=world.stateHash();
    std::vector<std::uint64_t> hashes;
    bool scaled=false,opposing_work_visible=false;
    for(unsigned tick=0;tick<12;++tick) {
        const auto m=world.step();architecture(m,config,2);
        const auto isolated_m=control.step();architecture(isolated_m,config,1);
        scaled|=m.position_island_scale_events>0 && m.min_position_island_scale<1;
        opposing_work_visible|=m.max_position_virtual_angular_rate>m.max_position_angular_rate+1e-6;
        const auto& observed=world.body(distant);const auto& alone=control.body(isolated);
        require(close(observed.position,alone.position,1e-13)
            && observed.orientation==alone.orientation,
            "unrelated bodies share a correction scale through a static plane");
        for(const auto id:{corner,distant}) {
            const auto& body=world.body(id);
            require(finite(body.position) && finite(body.orientation)
                && lengthSquared(body.linear_velocity)==0 && lengthSquared(body.angular_velocity)==0,
                "temporary position solve injected physical velocity/energy or nonfinite pose");
        }
        hashes.push_back(world.stateHash());
    }
    require(scaled,"perpendicular-plane fixture did not exercise combined island motion cap");
    require(opposing_work_visible,"virtual row path was hidden or reported as actual committed path");
    world.resetBaseline();require(world.stateHash()==initial,"virtual solver reset changed canonical baseline");
    for(const auto hash:hashes) {
        architecture(world.step(),config,2);
        require(world.stateHash()==hash,"temporary position solver replay differs");
    }
    std::cout<<"cycle5_position combined_cap=true static_island_separation=true physical_energy_zero=true replay=12/12\n";
}
} // namespace

int main() {
    try {
        analyticalRows();fullInertiaAndPairedCap();integrationAndIndependentIslands();
        std::cout<<"PASS cycle5_position\n";
    }catch(const std::exception& error) {
        std::cerr<<"FAIL cycle5_position: "<<error.what()<<'\n';return 1;
    }
}
