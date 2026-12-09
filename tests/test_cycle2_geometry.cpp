// Cycle 2 frozen local gate. This is not the full 216-body acceptance fixture.
#include "voxics/world.hpp"
#include "overlap_oracle.hpp"
#include "fixtures/cycle2_pair.hpp"
#include <algorithm>
#include <array>
#include <cmath>
#include <iomanip>
#include <iostream>
#include <limits>
#include <stdexcept>
#include <vector>

using namespace voxics;
namespace {
void require(bool condition,const char* message) {
    if(!condition)throw std::runtime_error(message);
}
void near(double a,double b,double tolerance,const char* message) {
    require(std::isfinite(a)&&std::abs(a-b)<=tolerance,message);
}
BrickMap box(IVec3 dimensions,double h=.1) {
    BrickMap map(dimensions,h);
    for(int z=0;z<dimensions.z;++z)for(int y=0;y<dimensions.y;++y)for(int x=0;x<dimensions.x;++x)
        map.setVoxel(x,y,z,1);
    return map;
}
void validManifold(const ContactManifold& m,const NarrowphaseStats& s) {
    require(m.count>0&&m.count<=8,"contact manifold absent or over budget");
    require(s.invalid_gradients==0&&s.saturated_queries==0&&s.outside_band_queries==0&&s.projection_failures==0,
            "relevant manifold has an invalid SDF query");
    for(unsigned i=0;i<m.count;++i) {
        const Contact& c=m.contacts[i];
        require(finite(c.local_a)&&finite(c.local_b)&&finite(c.normal)&&std::isfinite(c.separation),
                "nonfinite contact geometry");
        near(lengthSquared(c.normal),1,1e-9,"contact normal is not unit length");
    }
}
void boundaryAndPlanarSupport() {
    const CollisionShape cube(box({1,1,1}));
    const std::array<Vec3,3> physical_boundary{{{.1,.05,.05},{.1,.1,.05},{.1,.1,.1}}};
    for(Vec3 p:physical_boundary) {
        const auto q=cube.querySdf(p);
        require(q.status==SdfStatus::Valid,"physical cube boundary has invalid gradient");
        near(q.distance,0,1e-12,"physical cube face/edge/corner moved away from field zero surface");
    }

    const CollisionShape floor(box({16,4,16})),chunk(box({4,4,4}));
    const CollisionBodyView a{&chunk,{{.55,.39,.55},{}}},b{&floor,{}};
    NarrowphaseStats stats;
    const auto m=collide(a,b,0,stats);
    validManifold(m,stats);
    std::vector<Vec3> supports;
    for(unsigned i=0;i<m.count;++i) {
        const Contact& c=m.contacts[i];
        if(c.separation<=0&&c.normal.y>.5)supports.push_back(a.transform.apply(c.local_a));
    }
    require(supports.size()>=3,"broad flat patch lacks three valid upward support contacts");
    Aabb footprint;
    for(Vec3 p:supports)footprint.include(p);
    near(footprint.min.x,.55,1e-9,"flat patch lost its minimum x support extent");
    near(footprint.max.x,.95,1e-9,"flat patch lost its maximum x support extent");
    near(footprint.min.z,.55,1e-9,"flat patch lost its minimum z support extent");
    near(footprint.max.z,.95,1e-9,"flat patch lost its maximum z support extent");
    double double_area=0;
    for(std::size_t i=0;i<supports.size();++i)for(std::size_t j=i+1;j<supports.size();++j)
        for(std::size_t k=j+1;k<supports.size();++k) {
            const Vec3 u=supports[j]-supports[i],v=supports[k]-supports[i];
            double_area=std::max(double_area,std::abs(u.x*v.z-u.z*v.x));
        }
    require(double_area>=.08-1e-12,"flat-patch support triangle covers too little of the known footprint");
}
double exactBoundaryDistance(const BrickMap& map,Vec3 point) {
    double nearest=std::numeric_limits<double>::infinity();
    const double h=map.voxelSize();
    for(const IVec3 voxel:map.surfaceVoxels())for(unsigned axis=0;axis<3;++axis)for(int side:{-1,1}) {
        IVec3 neighbor=voxel;
        if(axis==0)neighbor.x+=side;
        else if(axis==1)neighbor.y+=side;
        else neighbor.z+=side;
        if(map.occupied(neighbor))continue;
        Vec3 closest{};
        for(unsigned k=0;k<3;++k)
            closest[k]=std::clamp(point[k],voxel[k]*h,(voxel[k]+1)*h);
        closest[axis]=(voxel[axis]+(side>0?1:0))*h;
        nearest=std::min(nearest,length(point-closest));
    }
    return nearest;
}
struct ContactDistances {
    double linearized_penetration{};
    double minimum_raw_phi=std::numeric_limits<double>::infinity();
    std::uint64_t source_requeries{};
};
ContactDistances measureContactDistances(const World& world,BodyId a,BodyId b,const ContactManifold& manifold) {
    ContactDistances result;
    for(unsigned i=0;i<manifold.count;++i) {
        const Contact& c=manifold.contacts[i];
        result.linearized_penetration=std::max(result.linearized_penetration,-c.separation);
        // The top bit identifies the physical source point. Attempt 3 requires
        // each penetrating target anchor to lie on the actual voxel boundary.
        const bool reverse=(c.feature_id>>63)!=0;
        const Body& source=world.body(reverse?b:a);
        const Body& target=world.body(reverse?a:b);
        const Vec3 source_local=reverse?c.local_b:c.local_a;
        const Vec3 p=target.gridTransform().inverse(source.gridTransform().apply(source_local));
        const auto q=target.shape->querySdf(p);
        require(q.status==SdfStatus::Valid&&std::isfinite(q.field_value)&&finite(q.field_gradient),
                "retained contact source has an invalid raw field query");
        if(c.separation<0) {
            const Vec3 target_anchor=reverse?c.local_a:c.local_b;
            near(exactBoundaryDistance(target.map,target_anchor),0,1e-10,
                 "penetrating target anchor is not on the independent exact voxel boundary");
        }
        result.minimum_raw_phi=std::min(result.minimum_raw_phi,q.field_value);
        ++result.source_requeries;
    }
    return result;
}
void printRawPhi(const ContactDistances& distances) {
    if(distances.source_requeries)std::cout<<distances.minimum_raw_phi;
    else std::cout<<"null";
}
void fixedPairRecovery() {
    using namespace cycle2_fixture;
    WorldConfig config;
    config.gravity={};
    config.sleep_enabled=false;
    config.friction=.7;
    require(config.fixed_dt==1.0/60.0&&config.substeps==4&&config.velocity_iterations==4
            &&config.position_iterations==2&&config.restitution==0
            &&config.penetration_slop_m==.0015&&config.contact_margin_voxels==.05
            &&config.position_relaxation==.25&&config.max_position_correction_m==.005
            &&config.max_position_surface_motion_m==.005,
            "authorized Cycle 4 solver configuration changed");
    World world(config);
    const BodyId a=world.addBody(mapA(),pose_a),b=world.addBody(mapB(),pose_b);
    const double initial_sat=validateDynamicOverlap(world).max_overlap;
    near(initial_sat,expected_sat,1e-12,"initial independent overlap differs from archived pair");
    const auto fresh=[&](NarrowphaseStats& stats) {
        const auto& ba=world.body(a);const auto& bb=world.body(b);
        return collide({ba.shape.get(),ba.gridTransform()},{bb.shape.get(),bb.gridTransform()},
                       acceptance_overlap_limit,stats);
    };
    NarrowphaseStats initial_stats;
    const auto initial_manifold=fresh(initial_stats);
    validManifold(initial_manifold,initial_stats);
    const auto initial_distances=measureContactDistances(world,a,b,initial_manifold);
    const auto pre_capture_hash=world.stateHash();
    world.captureBaseline();
    // Establishing a baseline clears edit dirty flags. The saved initial state
    // is the state AFTER capture, as in the original world tests and pile gate.
    const auto initial_hash=world.stateHash();
    world.resetBaseline();
    require(world.stateHash()==initial_hash,"immediate reset changed captured canonical state");
    near(validateDynamicOverlap(world).max_overlap,expected_sat,1e-12,
         "baseline capture/reset changed the archived physical geometry");
    std::cout<<"cycle2_snapshot pre_capture_hash="<<pre_capture_hash
             <<" captured_hash="<<initial_hash<<" immediate_reset_exact=true\n";
    std::vector<std::uint64_t> hashes;
    std::vector<double> timings;
    double sat_tick1=initial_sat,final_sat=initial_sat,max_sat=initial_sat,max_after_reaching=0;
    int first_within=-1;
    std::uint64_t peak_rows=0,max_passes=0;
    for(int tick=1;tick<=60;++tick) {
        const auto metrics=world.step();
        hashes.push_back(world.stateHash());
        timings.push_back(metrics.tick_ms);
        peak_rows=std::max(peak_rows,metrics.contacts);
        max_passes=std::max(max_passes,metrics.geometry_refreshes);
        require(metrics.geometry_refreshes==config.substeps,
                "isolated pair performs more than one discovery per substep");
        require(metrics.position_sdf_queries==0&&metrics.final_sdf_queries==0
                &&metrics.analytic_refresh_queries==0&&metrics.candidate_refresh_passes==0
                &&metrics.candidate_refresh_evaluations==0,
                "isolated pair performs forbidden in-solver geometry work");
        const double sat=validateDynamicOverlap(world).max_overlap;
        require(std::isfinite(sat),"independent overlap is not finite");
        max_sat=std::max(max_sat,sat);
        if(tick==1)sat_tick1=sat;
        if(first_within<0&&sat<=acceptance_overlap_limit+1e-12)first_within=tick;
        if(first_within>=0)max_after_reaching=std::max(max_after_reaching,sat);
        final_sat=sat;
        for(const auto& body:world.bodies())
            require(finite(body.position)&&finite(body.orientation)&&finite(body.linear_velocity)
                    &&finite(body.angular_velocity)&&!body.sleeping,"nonfinite state or hidden sleeping in isolated repro");
    }
    NarrowphaseStats final_stats;
    const auto final_manifold=fresh(final_stats);
    // A fully separated pair may legitimately have no final contacts.
    if(final_manifold.count)validManifold(final_manifold,final_stats);
    else require(final_stats.invalid_gradients==0&&final_stats.saturated_queries==0&&final_stats.outside_band_queries==0&&final_stats.projection_failures==0,
                 "invalid final SDF query concealed by empty manifold");
    const auto final_distances=measureContactDistances(world,a,b,final_manifold);
    std::sort(timings.begin(),timings.end());
    std::cout<<std::setprecision(17)
       <<"cycle2_pair initial_sat_m="<<initial_sat<<" tick1_sat_m="<<sat_tick1<<" tick60_sat_m="<<final_sat
       <<" max_sat_including_initial_m="<<max_sat<<" first_within_25mm_tick="<<first_within
       <<" max_sat_after_reaching_m="<<max_after_reaching
       <<" initial_contact_count="<<unsigned(initial_manifold.count)<<" final_contact_count="<<unsigned(final_manifold.count)
       <<" initial_optimized_patches="<<initial_stats.optimized_patches
       <<" initial_patch_search_limit_hits="<<initial_stats.patch_search_limit_hits
       <<" initial_boundary_normal_queries="<<initial_stats.boundary_normal_queries
       <<" final_patch_search_limit_hits="<<final_stats.patch_search_limit_hits
       <<" initial_projection_probes="<<initial_stats.projection_probes
       <<" final_projection_probes="<<final_stats.projection_probes
       <<" initial_raw_candidate_count="<<initial_stats.candidate_contacts<<" final_raw_candidate_count="<<final_stats.candidate_contacts
       <<" initial_sdf_query_count="<<initial_stats.sdf_queries<<" final_sdf_query_count="<<final_stats.sdf_queries
       <<" initial_constraint_penetration_m="<<initial_distances.linearized_penetration
       <<" final_constraint_penetration_m="<<final_distances.linearized_penetration
       <<" initial_raw_field_min_phi_m=";
    printRawPhi(initial_distances);
    std::cout<<" final_raw_field_min_phi_m=";
    printRawPhi(final_distances);
    std::cout<<" initial_source_requeries="<<initial_distances.source_requeries<<" final_source_requeries="<<final_distances.source_requeries
       <<" peak_rows="<<peak_rows<<" max_geometry_passes="<<max_passes
       <<" physics_median_ms="<<timings[timings.size()/2]<<'\n';
    require(first_within>=1&&final_sat<=acceptance_overlap_limit+1e-12,
            "isolated pair did not recover within frozen 25 mm overlap bound by tick 60");
    require(max_after_reaching<=acceptance_overlap_limit+1e-12,"isolated pair relapsed after reaching overlap bound");
    world.resetBaseline();
    require(world.stateHash()==initial_hash,"isolated pair reset changed initial canonical state");
    for(std::size_t i=0;i<hashes.size();++i) {
        world.step();
        require(world.stateHash()==hashes[i],"isolated pair replay diverged");
    }
    std::cout<<"cycle2_pair exact_reset=true replay_hashes=60/60\n";
}
} // namespace
int main() {
    try {
        boundaryAndPlanarSupport();
        fixedPairRecovery();
        std::cout<<"PASS cycle2 local geometry: physical zero surface, planar support, frozen pair recovery, exact replay\n";
        return 0;
    }catch(const std::exception& e){std::cerr<<"FAIL cycle2 local geometry: "<<e.what()<<'\n';return 1;}
}
