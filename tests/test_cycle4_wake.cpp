// Cycle 4 Attempt 3: public-state and geometry checks for contact-based waking.
// Uses default solver parameters; no sleep override or manufactured quiet state.
#include "voxics/world.hpp"
#include "overlap_oracle.hpp"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <iostream>
#include <limits>
#include <stdexcept>
#include <vector>

using namespace voxics;
namespace {
void require(bool condition,const char* message) {
    if(!condition)throw std::runtime_error(message);
}
BrickMap cube() {
    BrickMap map({4,4,4},.1);
    for(int z=0;z<4;++z)for(int y=0;y<4;++y)for(int x=0;x<4;++x)
        map.setVoxel(x,y,z,1);
    return map;
}
std::pair<double,double> occupiedYRange(const Body& body) {
    double lo=std::numeric_limits<double>::infinity(),hi=-lo;
    const auto pose=body.gridTransform();const double h=body.map.voxelSize();
    for(const auto v:body.map.solidVoxels())for(unsigned k=0;k<8;++k) {
        const Vec3 p=pose.apply({(v.x+(k&1U))*h,(v.y+((k>>1U)&1U))*h,
                                (v.z+((k>>2U)&1U))*h});
        require(finite(p),"nonfinite occupied corner");
        lo=std::min(lo,p.y);hi=std::max(hi,p.y);
    }
    return {lo,hi};
}
void architecture(const StepMetrics& m,const WorldConfig& c) {
    require(m.geometry_refreshes==c.substeps,"wake handling added a second discovery");
    require(m.position_sdf_queries==0&&m.final_sdf_queries==0&&m.analytic_refresh_queries==0,
            "wake handling queried geometry inside/following the solver");
    require(m.candidate_refresh_passes==0&&m.candidate_refresh_evaluations==0
            &&m.candidate_refresh_admitted==0&&m.candidate_refresh_contacts==0
            &&m.peak_candidate_witnesses==0&&m.candidate_pool_peak_bytes==0,
            "wake handling recreated a geometry refresh pool");
    require(m.ccd_budget_failures==0,"wake handling exceeded the active motion guard");
}
void physicalBounds(const World& world) {
    for(const auto& b:world.bodies())if(!b.is_static) {
        require(finite(b.position)&&finite(b.orientation)&&finite(b.linear_velocity)&&finite(b.angular_velocity),
                "wake regression produced a nonfinite body");
        require(-occupiedYRange(b).first<=.025,"wake regression exceeded independent 25 mm floor limit");
        // A direct internal invariant must additionally reject any submitted
        // solver row with a sleeping dynamic endpoint. Public state checks
        // alone cannot observe a transient internal impulse that later cancels.
        if(b.sleeping)
            require(lengthSquared(b.linear_velocity)==0&&lengthSquared(b.angular_velocity)==0,
                    "sleeping body retained a solver velocity");
    }
    require(validateDynamicOverlap(world).max_overlap<=.025,
            "wake regression exceeded independent 25 mm SAT limit");
}
void settleOne(World& world,BodyId id) {
    const unsigned budget=static_cast<unsigned>(std::ceil(5./world.config().fixed_dt));
    unsigned ticks=0;
    while(!world.body(id).sleeping&&ticks<budget) {
        architecture(world.step(),world.config());physicalBounds(world);++ticks;
    }
    require(world.body(id).sleeping,"isolated supported cube failed to sleep within the existing five-second budget");
}
bool samePose(const Body& a,const Body& b) {
    return a.position.x==b.position.x&&a.position.y==b.position.y&&a.position.z==b.position.z
        &&a.orientation.w==b.orientation.w&&a.orientation.x==b.orientation.x
        &&a.orientation.y==b.orientation.y&&a.orientation.z==b.orientation.z;
}
void replay(World& world,std::uint64_t initial,const std::vector<std::uint64_t>& hashes) {
    world.resetBaseline();require(world.stateHash()==initial,"wake baseline reset differs");
    for(const auto hash:hashes) {
        architecture(world.step(),world.config());physicalBounds(world);
        require(world.stateHash()==hash,"wake transition replay differs");
    }
}

void separatedNeighborDoesNotWake() {
    World world;const auto plane=world.addStaticPlane();
    const auto sleeper=world.addBody(cube(),{{0,0,0},{}});
    settleOne(world,sleeper);
    const Body sleeping_state=world.body(sleeper);
    const double margin=world.config().contact_margin_voxels*sleeping_state.map.voxelSize();
    // The gap is above the pair's actual 5 mm contact margin but below the
    // broadphase's two per-body expansions (10 mm). No solver value is changed.
    const double gap=1.5*margin;
    const auto neighbor=world.addBody(cube(),{{.4+gap,0,0},{}});
    require(plane<sleeper&&sleeper<neighbor,"fixture IDs do not put floor support first");
    const Body& awake=world.body(neighbor);
    const auto aabb_a=transformed(sleeping_state.shape->localBounds(),sleeping_state.gridTransform());
    const auto aabb_b=transformed(awake.shape->localBounds(),awake.gridTransform());
    require(!aabb_a.overlaps(aabb_b)&&aabb_a.expanded(margin).overlaps(aabb_b.expanded(margin)),
            "fixture lacks separated geometry with overlapping expanded AABBs");
    NarrowphaseStats stats;
    const auto contact=collide({sleeping_state.shape.get(),sleeping_state.gridTransform(),false},
                               {awake.shape.get(),awake.gridTransform(),false},margin,stats,margin);
    require(contact.count==0,"false-wake fixture has a real retained contact");
    require(validateDynamicOverlap(world).max_overlap==0,"false-wake fixture begins in occupied overlap");
    require(world.body(sleeper).sleeping&&!world.body(neighbor).sleeping,
            "false-wake fixture does not begin with one sleeper and one awake body");

    world.captureBaseline();const auto initial=world.stateHash();
    std::vector<std::uint64_t> hashes;
    const unsigned budget=static_cast<unsigned>(std::ceil(5./world.config().fixed_dt));
    const auto step=[&] {
        const bool both_asleep=world.body(neighbor).sleeping;
        const auto m=world.step();architecture(m,world.config());physicalBounds(world);
        require(m.contact_wake_events==0,"empty broadphase pair produced a contact wake event");
        if(both_asleep)
            require(m.total_contact_rows==0&&m.sdf_queries==0&&m.analytic_queries==0,
                    "isolated sleeping components still queried or solved contacts");
        require(world.body(sleeper).sleeping,"an empty broadphase pair woke a supported sleeper");
        require(samePose(sleeping_state,world.body(sleeper)),"separated sleeper was integrated or position-corrected");
        require(m.dynamic_contact_pairs==0&&m.dynamic_impulse_pairs==0,
                "separated bodies acquired a dynamic response constraint");
        require(validateDynamicOverlap(world).max_overlap==0,"separated bodies drifted into occupied overlap");
        hashes.push_back(world.stateHash());
    };
    for(unsigned i=0;i<budget&&!world.body(neighbor).sleeping;++i)step();
    require(world.body(neighbor).sleeping,"separated awake neighbor failed to settle normally");
    // Observe another two hysteresis periods, rather than assuming a particular
    // sleep tick, to reject staggered wake/reset cycles.
    const unsigned persistence=static_cast<unsigned>(std::ceil(2.*world.config().sleep_quiet_time/world.config().fixed_dt));
    for(unsigned i=0;i<persistence;++i) {
        step();require(world.body(neighbor).sleeping,"settled neighbor did not remain asleep");
    }
    replay(world,initial,hashes);
    std::cout<<"cycle4_wake separated_neighbor sleeping_preserved=true both_sleep=true replay="
             <<hashes.size()<<'/'<<hashes.size()<<'\n';
}

void speculativeImpactRetainsEarlierFloor() {
    World world;const auto plane=world.addStaticPlane();
    const auto sleeper=world.addBody(cube(),{{0,0,0},{}});
    const auto separate=world.addBody(cube(),{{4,0,0},{}});
    settleOne(world,sleeper);
    settleOne(world,separate);
    const Body sleeping_state=world.body(sleeper);
    const Body separate_state=world.body(separate);
    const auto lower_grid=sleeping_state.gridTransform();
    const double margin=world.config().contact_margin_voxels*sleeping_state.map.voxelSize();
    // Begin in positive separation, already inside the declared speculative
    // margin. A 1 m/s approach crosses this half-margin in the first substep;
    // there is no guessed falling time or initial occupied overlap.
    const Vec3 initial_velocity{0,-1,0};
    const auto incoming=world.addBody(cube(),{{lower_grid.position.x,
        occupiedYRange(sleeping_state).second+.5*margin,lower_grid.position.z},{}},false,initial_velocity);
    require(plane<sleeper&&sleeper<incoming,"floor pair must sort before the incoming pair");
    require(world.body(sleeper).sleeping&&!world.body(incoming).sleeping,"impact fixture state is invalid");
    require(validateDynamicOverlap(world).max_overlap==0,"impact fixture begins in occupied overlap");
    NarrowphaseStats initial_stats;
    const Body& upper=world.body(incoming);
    const auto initial_manifold=collide({sleeping_state.shape.get(),sleeping_state.gridTransform(),false},
                                       {upper.shape.get(),upper.gridTransform(),false},margin,initial_stats,margin);
    bool vertical_speculative=false;
    for(unsigned i=0;i<initial_manifold.count;++i) {
        const auto& c=initial_manifold.contacts[i];
        vertical_speculative|=c.separation>0&&c.separation<=margin&&c.normal.y<-.9;
    }
    require(vertical_speculative,"impact fixture lacks an admitted speculative support row");
    require(.5*margin<length(initial_velocity)*world.config().fixed_dt/world.config().substeps,
            "impact fixture would not reach its speculative surface in one substep");

    world.captureBaseline();const auto initial=world.stateHash();
    std::vector<std::uint64_t> hashes;
    const auto first=world.step();architecture(first,world.config());physicalBounds(world);
    require(!world.body(sleeper).sleeping&&!world.body(incoming).sleeping,
            "genuine incoming constraint failed to wake the sleeper before solving");
    require(first.contact_wake_events==1,"impact did not wake exactly its contacted sleeper");
    require(world.body(separate).sleeping&&samePose(separate_state,world.body(separate)),
            "shared static floor incorrectly propagated an impact to another island");
    require(first.dynamic_impulse_pairs==1,"incoming speculative constraint transferred no dynamic impulse");
    require(first.analytic_pairs==world.config().substeps,
            "newly awakened lower body's earlier floor support was skipped in a discovery");
    require(first.analytic_contacts>=world.config().substeps,
            "newly awakened lower body lacks a retained floor support row");
    const double free_fall_velocity=initial_velocity.y+world.config().gravity.y*world.config().fixed_dt;
    require(world.body(incoming).linear_velocity.y>free_fall_velocity,
            "incoming body did not slow against the supported body");
    require(occupiedYRange(world.body(incoming)).first>.1,
            "upper body hit the floor directly, invalidating floor-pair accounting");
    hashes.push_back(world.stateHash());
    // Follow the actual response for half a second. This is an observation
    // window, not an assertion of a predetermined sleep/wake tick.
    const unsigned follow=static_cast<unsigned>(std::ceil(.5/world.config().fixed_dt));
    for(unsigned i=0;i<follow;++i) {
        architecture(world.step(),world.config());physicalBounds(world);
        require(world.body(separate).sleeping&&samePose(separate_state,world.body(separate)),
                "unrelated sleeping island moved after an impact elsewhere on its floor");
        hashes.push_back(world.stateHash());
    }
    replay(world,initial,hashes);
    std::cout<<"cycle4_wake speculative_impact woke=true earlier_floor_retained=true replay="
             <<hashes.size()<<'/'<<hashes.size()<<'\n';
}
} // namespace

int main() {
    try {
        separatedNeighborDoesNotWake();
        speculativeImpactRetainsEarlierFloor();
        std::cout<<"PASS cycle4_wake\n";
    } catch(const std::exception& e) {
        std::cerr<<"FAIL cycle4_wake: "<<e.what()<<'\n';return 1;
    }
}
