#include "voxics/world.hpp"
#include "overlap_oracle.hpp"

#include <cmath>
#include <iostream>
#include <limits>
#include <stdexcept>
#include <string>
#include <vector>

using namespace voxics;
namespace {
void require(bool condition, const char* message) {
    if (!condition) throw std::runtime_error(message);
}
BrickMap solid(IVec3 dims, double h = .1) {
    BrickMap map(dims, h);
    for (int z=0; z<dims.z; ++z) for (int y=0; y<dims.y; ++y) for (int x=0; x<dims.x; ++x)
        map.setVoxel(x,y,z,1);
    return map;
}
void freeFall() {
    WorldConfig config;
    config.sleep_enabled=false;
    World world(config);
    const BodyId id=world.addBody(solid({4,4,4}), {{0,5,0},{}});
    const double start_y=world.body(id).position.y;
    for (int i=0;i<60;++i) world.step();
    const double step=config.fixed_dt/config.substeps;
    const double count=60.0*config.substeps;
    const double expected=start_y+config.gravity.y*step*step*count*(count+1)/2;
    require(std::abs(world.body(id).position.y-expected)<1e-10,"free fall position matches fixed semi-implicit integration");
    require(std::abs(world.body(id).linear_velocity.y-config.gravity.y)<1e-10,"free fall has no hidden damping");
    require(!world.body(id).sleeping,"unsupported falling body cannot sleep");
}
void impulseAndAngularMomentum() {
    WorldConfig config;
    config.gravity={}; config.sleep_enabled=false;
    World world(config);
    const auto id=world.addBody(solid({3,5,7}), {{0,0,0},axisAngle({1,2,3},.6)});
    const Vec3 r{.08,.1,-.05}, j{.3,-.2,.15};
    const Body& before=world.body(id);
    const Vec3 expected_v=j/before.mass;
    const Vec3 expected_w=before.worldInverseInertia()*cross(r,j);
    world.applyImpulse(id,j,before.position+r);
    require(length(world.body(id).linear_velocity-expected_v)<1e-12,"off-center impulse linear momentum");
    require(length(world.body(id).angular_velocity-expected_w)<1e-12,"off-center impulse full rotated inertia");
    const Vec3 expected_L=cross(r,j);
    for (int i=0;i<60;++i) world.step();
    const Body& after=world.body(id);
    const Mat3 R=rotationMatrix(after.orientation);
    const Vec3 L=R*after.inertia_local*transpose(R)*after.angular_velocity;
    require(length(L-expected_L)<1e-10,"torque-free world angular momentum");
    require(length(after.linear_velocity-expected_v)<1e-12,"free-flight momentum has no damping");
}
void resetAndEvents() {
    WorldConfig config;
    config.gravity={}; config.sleep_enabled=false;
    World world(config);
    const auto id=world.addBody(solid({4,4,4}), {{1,2,3},axisAngle({1,1,0},.2)}, false, {}, {.1,.2,.3});
    world.scheduleImpulse(0,id,{.5,0,0},world.body(id).position);
    world.scheduleCut(2,id,{0,0,0});
    world.scheduleImpulse(3,id,{0,.2,0},world.body(id).position);
    world.captureBaseline();
    const auto initial=world.stateHash();
    std::vector<std::uint64_t> hashes;
    for(int i=0;i<20;++i) { world.step(); hashes.push_back(world.stateHash()); }
    require(world.body(id).map.solidVoxelCount()==63,"queued cut executes at designated tick");
    world.addBody(solid({4,4,4}),{{20,20,20},{}});
    world.resetBaseline();
    require(world.bodies().size()==1,"reset removes post-snapshot bodies");
    require(world.body(id).map.solidVoxelCount()==64,"dirty reset restores removed voxel");
    require(world.stateHash()==initial,"reset restores exact body, map, event and solver state");
    for(int i=0;i<20;++i) { world.step(); require(world.stateHash()==hashes[static_cast<std::size_t>(i)],"event replay matches per-tick hash"); }

    World carve(config);
    const auto c=carve.addBody(solid({4,4,4}),{{2,3,4},axisAngle({1,2,0},.5)},false,{1,2,3},{.2,.3,.4});
    const Transform old_grid=carve.body(c).gridTransform();
    const Vec3 point=old_grid.apply({.35,.35,.35});
    const Vec3 old_v=carve.body(c).linear_velocity+cross(carve.body(c).angular_velocity,point-carve.body(c).position);
    carve.cutVoxel(c,{0,0,0});
    require(length(carve.body(c).gridTransform().apply({.35,.35,.35})-point)<1e-12,"carve preserves remaining world geometry");
    const Vec3 new_v=carve.body(c).linear_velocity+cross(carve.body(c).angular_velocity,point-carve.body(c).position);
    require(length(new_v-old_v)<1e-12,"carve COM rebase preserves retained point velocity");
}
void explicitFailures() {
    WorldConfig invalid;
    invalid.friction=std::numeric_limits<double>::infinity();
    bool rejected=false;
    try { World bad(invalid); } catch(const std::invalid_argument&) { rejected=true; }
    require(rejected,"nonfinite solver settings are rejected");
    World world;
    const auto id=world.addBody(solid({4,4,4}),{{0,10,0},{}},false,{0,-100,0});
    rejected=false;
    try { world.step(); } catch(const std::runtime_error& e) {
        rejected=std::string(e.what()).find("CCD_BUDGET_EXCEEDED")!=std::string::npos;
    }
    require(rejected,"unsupported travel reports explicit CCD budget failure");
    require(world.body(id).linear_velocity.y==-100,"motion failure does not silently clamp velocity");

    WorldConfig correction_config;
    correction_config.gravity={};
    correction_config.sleep_enabled=false;
    correction_config.max_motion_voxels_per_substep=.01;
    // One tilted corner keeps the discovery penetration below 1 mm while its
    // first REAL combined pose update must exceed that same motion budget.
    // The previous flat four-corner fixture depended on intermediate row
    // excursions; virtual position rows no longer apply those separate poses.
    // This is an adversarial guard test, not the default relaxation/slop.
    correction_config.penetration_slop_m=0;
    correction_config.position_relaxation=1;
    World correction(correction_config);
    correction.addStaticPlane();
    const Quat tilt=axisAngle({1,0,1},.6);
    const Vec3 lowest_corner{0,0,.4};
    const double lowest_y=rotate(tilt,lowest_corner).y;
    const Vec3 lever=rotate(tilt,lowest_corner-Vec3{.2,.2,.2});
    const double r_perpendicular=length(cross(lever,Vec3{0,1,0}));
    const double inertia_over_mass=.4*.4/6;
    const double surface_path=.0009*(1+std::sqrt(.12)*r_perpendicular/inertia_over_mass)
        /(1+r_perpendicular*r_perpendicular/inertia_over_mass);
    require(surface_path>.001&&surface_path<.005,
            "single-corner guard fixture must exceed 1 mm before reaching the 5 mm cap");
    // Analytic surface path is 1.4948343065 mm. The next exposed lattice corner
    // is 39.926252 mm higher, so no second row can cancel this correction.
    const auto correcting_body=correction.addBody(solid({4,4,4}),{{.2,-.0009-lowest_y,.2},tilt});
    rejected=false;
    try { correction.step(); } catch(const std::runtime_error& e) {
        const std::string message=e.what();
        rejected=message.find("CCD_BUDGET_EXCEEDED: actual")!=std::string::npos
            &&message.find("stage=position")!=std::string::npos;
    }
    require(rejected,"zero-speed overlap correction enforces actual surface-travel budget");
    require(lengthSquared(correction.body(correcting_body).linear_velocity)==0
            &&lengthSquared(correction.body(correcting_body).angular_velocity)==0,
            "position-budget failure does not manufacture or clamp physical velocity");

    World embedded;
    embedded.addBody(solid({40,40,40}),{{0,0,0},{}},true);
    embedded.addBody(solid({4,4,4}),{{1.8,1.8,1.8},{}});
    rejected=false;
    try { embedded.step(); } catch(const std::runtime_error& e) {
        const std::string message=e.what();
        rejected=message.find("CONTACT_PENETRATION_DOMAIN_EXCEEDED")!=std::string::npos;
    }
    require(rejected,"deep embedded analytical contact reports its unsupported domain before capped correction");

    // The certified solid slab now has an exact analytical path. Keep the
    // original narrow-band failure contract covered with a real occupancy edit
    // that makes that path ineligible, without changing the embedded chunk.
    World sdf_embedded;
    auto edited_box=solid({40,40,40});edited_box.setVoxel(0,0,0,0);
    sdf_embedded.addBody(std::move(edited_box),{{0,0,0},{}},true);
    sdf_embedded.addBody(solid({4,4,4}),{{1.8,1.8,1.8},{}});
    rejected=false;
    try { sdf_embedded.step(); } catch(const std::runtime_error& e) {
        rejected=std::string(e.what()).find("NARROWPHASE_")!=std::string::npos;
    }
    require(rejected,"unsupported embedded SDF contact reports explicit narrowphase failure");
}
void missingContactRediscovery() {
    // Recorded fix2 seed 0x564f5849, tick31, original body IDs106/142.
    // The old manifold had one separated feature; the eventual penetrating
    // feature was absent. Re-querying that old row alone cannot solve this case.
    WorldConfig config;config.friction=.7;World world(config);
    BrickMap map_a({5,5,5},.1);
    const std::uint32_t masks_a[5]={0x6fbbc0U,0x1ffffffU,0x1fffffeU,0x1efffefU,0xefffeeU};
    for(int z=0;z<5;++z)for(int y=0;y<5;++y)for(int x=0;x<5;++x)
        if(masks_a[z]&(1U<<(x+5*y)))map_a.setVoxel(x,y,z,1);
    const auto id_a=world.addBody(std::move(map_a),{{2.065650911477629,0.9780893648863584,3.5534720130058775},{0.995201425751442,-0.014134021944809798,0.0915615217943884,0.03147760049076874}},false,{-0.1939937010891404,0.4336047543515147,-0.13375728772736567},{-2.0720706473181645,-0.9508332313084524,0.5522508317626192});
    BrickMap map_b({5,5,5},.1);
    const std::uint32_t masks_b[5]={0xcfbfeeU,0x1ffffeeU,0x1ffffffU,0xefffffU,0x2ffdceU};
    for(int z=0;z<5;++z)for(int y=0;y<5;++y)for(int x=0;x<5;++x)
        if(masks_b[z]&(1U<<(x+5*y)))map_b.setVoxel(x,y,z,1);
    const auto id_b=world.addBody(std::move(map_b),{{2.03218473834624,1.6046745161211067,3.5331212070752858},{0.9937124589488416,0.037235955806352396,0.08738479505180624,-0.059269976537772766}},false,{0.0,-4.905000000000005,0.0},{0.0,0.0,0.0});

    world.captureBaseline();
    const double free_fall_velocity=world.body(id_b).linear_velocity.y+config.gravity.y*config.fixed_dt;
    const auto m=world.step();
    const auto state=world.stateHash();
    const Body& a=world.body(id_a);const Body& b=world.body(id_b);
    NarrowphaseStats stats;
    const auto fresh=collide({a.shape.get(),a.gridTransform()},{b.shape.get(),b.gridTransform()},.025,stats);
    double penetration=0;
    for(unsigned i=0;i<fresh.count;++i)penetration=std::max(penetration,-fresh.contacts[i].separation);
    require(stats.invalid_gradients==0&&stats.saturated_queries==0&&stats.outside_band_queries==0
            &&stats.projection_failures==0,"fresh missing-feature reference has no invalid field queries");
    require(penetration<=.025,"newly active surface features receive position correction");
    const double overlap=validateDynamicOverlap(world).max_overlap;
    require(std::isfinite(overlap)&&overlap<=.025,"independent occupied-voxel overlap stays within 25 mm");
    require(m.geometry_refreshes==config.substeps,"exactly one full geometry discovery per substep");
    require(m.position_sdf_queries==0&&m.final_sdf_queries==0&&m.analytic_refresh_queries==0,
            "position solving and final reporting perform no geometry queries");
    require(m.candidate_refresh_passes==0&&m.candidate_refresh_evaluations==0,
            "position solving does not refresh or reselect a candidate pool");
    require(m.position_anchor_updates>0&&m.final_anchor_updates>0,
            "current poses update fixed contact anchors algebraically");
    std::cout<<"missing_feature retained_constraint_residual_m="<<m.max_penetration
             <<" fresh_manifold_constraint_residual_m="<<penetration
             <<" independent_voxel_overlap_m="<<overlap
             <<" full_geometry_passes="<<m.geometry_refreshes
             <<" actual_motion_voxels="<<m.max_actual_motion_ratio
             <<" discovery_envelope_exceedances="<<m.discovery_envelope_exceedances<<'\n';
    require(b.linear_velocity.y>free_fall_velocity+1e-6,"previously missing collision transfers momentum");
    require(!a.sleeping && !b.sleeping,"moving collision cannot be concealed by sleep");
    world.resetBaseline();world.step();
    require(world.stateHash()==state,"rediscovered contact state replays exactly");
}
void contactAndSleep() {
    WorldConfig config;
    config.friction=.7;
    World world(config);
    const auto floor=world.addBody(solid({16,1,16}),{{0,-.1,0},{}},true);
    const auto lower=world.addBody(solid({4,4,4}),{{.6,.2,.6},{}});
    const auto upper=world.addBody(solid({4,4,4}),{{.6,.7,.6},{}});
    world.captureBaseline();
    const auto initial=world.stateHash();
    std::vector<std::uint64_t> replay;
    std::uint64_t contacts=0,dynamic_pairs=0,warm=0;
    double max_penetration=0;
    for (int i=0;i<240;++i) {
        const auto metrics=world.step();
        contacts+=metrics.contacts; dynamic_pairs+=metrics.dynamic_contact_pairs; warm+=metrics.warm_hits;
        max_penetration=std::max(max_penetration,metrics.max_penetration);
        replay.push_back(world.stateHash());
    }
    require(contacts>0 && dynamic_pairs>0,"voxel bodies generate floor and body-body contacts");
    require(warm>0,"stable manifold features reuse impulses");
    require(world.body(lower).sleeping && world.body(upper).sleeping,"two-body contact island reaches natural sleep");
    require(world.body(lower).position.y>0 && world.body(upper).position.y>.35,"bodies do not pass through floor or one another");
    require(max_penetration<.05,"contact penetration remains below half a voxel");
    const Vec3 lower_position=world.body(lower).position;
    for (int i=0;i<60;++i) world.step();
    require(world.body(lower).position==lower_position,"sleep persists without jitter");
    world.setSleepingEnabled(false);
    double tail_speed=0,tail_angular=0;
    for (int i=0;i<120;++i) {
        const auto m=world.step();
        if(i>=90) { tail_speed=std::max(tail_speed,m.max_linear_speed); tail_angular=std::max(tail_angular,m.max_angular_speed); }
    }
    std::cout<<"stack_no_sleep tail_linear_m_s="<<tail_speed
             <<" tail_angular_rad_s="<<tail_angular
             <<" lower_drift_m="<<length(world.body(lower).position-lower_position)<<'\n';
    require(tail_speed<.05 && tail_angular<.05,"settled stack remains stable with sleeping disabled");
    require(length(world.body(lower).position-lower_position)<.025,"sleep does not hide continued pile drift");
    world.setSleepingEnabled(true);
    for(int i=0;i<60;++i) world.step();
    world.applyImpulse(upper,{.2,0,0},world.body(upper).position);
    require(!world.body(lower).sleeping && !world.body(upper).sleeping,"impact wakes complete contact island");
    world.resetBaseline();
    require(world.stateHash()==initial,"contact-history reset restores exact baseline");
    for (int i=0;i<240;++i) {
        world.step(); require(world.stateHash()==replay[static_cast<std::size_t>(i)],"contact and sleeping replay is bit-identical");
    }
    // Snapshot after contact history exists, not only before the first drop.
    World warm_snapshot=world;
    warm_snapshot.setSleepingEnabled(false);
    warm_snapshot.step();
    warm_snapshot.scheduleImpulse(warm_snapshot.tick()+1,upper,{.1,0,0},warm_snapshot.body(upper).position);
    warm_snapshot.captureBaseline();
    const auto warm_hash=warm_snapshot.stateHash();
    std::vector<std::uint64_t> warm_replay;
    for(int i=0;i<30;++i) { warm_snapshot.step(); warm_replay.push_back(warm_snapshot.stateHash()); }
    warm_snapshot.resetBaseline();
    require(warm_snapshot.stateHash()==warm_hash,"snapshot restores nonempty contact cache and pending events");
    for(int i=0;i<30;++i) {
        warm_snapshot.step(); require(warm_snapshot.stateHash()==warm_replay[static_cast<std::size_t>(i)],"warm-contact snapshot replay matches every tick");
    }
    world.addBody(solid({4,4,4}),{{.6,1.5,.6},{}},false,{0,-.5,0});
    bool impact_woke=false;
    for(int i=0;i<60;++i) {
        const auto m=world.step();
        if(!world.body(upper).sleeping) {
            require(!world.body(lower).sleeping,"falling-body contact wakes entire pile in same tick");
            if(!impact_woke) require(m.warm_hits>0 && m.contacts>=8,"first wake tick retains real floor and stack support contacts");
            impact_woke=true;
        }
        require(world.body(lower).position.y>0,"impact on sleeping pile retains floor support");
    }
    require(impact_woke,"falling projectile reaches sleeping pile");
    world.cutVoxel(floor,{6,0,6});
    require(!world.body(lower).sleeping && !world.body(upper).sleeping,"editing static support wakes every connected island member");
}
} // namespace

int main() {
    try {
        freeFall(); impulseAndAngularMomentum(); resetAndEvents(); explicitFailures(); missingContactRediscovery(); contactAndSleep();
        std::cout<<"PASS world: gravity, full-inertia impulses, angular momentum, queued cuts, dirty reset/replay, motion failures, contacts, warm start, island sleep/wake\n";
        return 0;
    } catch(const std::exception& e) {
        std::cerr<<"FAIL world: "<<e.what()<<'\n';
        return 1;
    }
}
