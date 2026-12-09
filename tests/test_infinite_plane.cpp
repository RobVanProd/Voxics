#include "voxics/world.hpp"

#include <algorithm>
#include <cmath>
#include <iomanip>
#include <iostream>
#include <limits>
#include <stdexcept>
#include <string>
#include <vector>

using namespace voxics;

namespace {
void require(bool value,const char* message) {
    if(!value)throw std::runtime_error(message);
}
void near(double actual,double expected,double tolerance,const char* message) {
    if(!std::isfinite(actual)||std::abs(actual-expected)>tolerance)
        throw std::runtime_error(std::string(message)+": actual="+std::to_string(actual)
                                 +" expected="+std::to_string(expected));
}
BrickMap irregular() {
    BrickMap map({5,5,5},.1);
    for(int z=0;z<5;++z)for(int y=0;y<5;++y)for(int x=0;x<5;++x) {
        const int boundary=(x==0||x==4)+(y==0||y==4)+(z==0||z==4);
        if(boundary==3 || (boundary==2 && (x+2*y+3*z)%3==0))continue;
        map.setVoxel(x,y,z,1);
    }
    return map;
}
double occupiedCornerMinimum(const BrickMap& map,Transform source,Transform plane) {
    double result=std::numeric_limits<double>::infinity();
    const double h=map.voxelSize();
    // Physical occupancy reference, independent of collision samples and SDF.
    for(IVec3 v:map.solidVoxels())for(unsigned k=0;k<8;++k) {
        const Vec3 p{(v.x+((k&1)?1:0))*h,(v.y+((k&2)?1:0))*h,(v.z+((k&4)?1:0))*h};
        result=std::min(result,plane.inverse(source.apply(p)).y);
    }
    return result;
}
double minimum(const ContactManifold& manifold) {
    double result=std::numeric_limits<double>::infinity();
    for(unsigned i=0;i<manifold.count;++i)result=std::min(result,manifold.contacts[i].separation);
    return result;
}

void exactGeometry() {
    const BrickMap map=irregular();const CollisionShape shape(map);
    const Transform local_pose{{17,-.008,-23},axisAngle({0,0,1},.08)};
    for(Transform plane:{Transform{},Transform{{3,2,-4},axisAngle({1,0,0},.3)}}) {
        const Transform source{plane.apply(local_pose.position),plane.rotation*local_pose.rotation};
        const CollisionBodyView view{&shape,source,false};
        const double physical=occupiedCornerMinimum(map,source,plane);
        require(physical<0,"query fixture must penetrate its infinite plane");
        for(bool plane_is_a:{false,true}) {
            NarrowphaseStats stats;
            const auto manifold=collideInfinitePlane(view,plane,plane_is_a,.025,stats,.005);
            require(manifold.count>0 && manifold.count<=4,"one plane normal yields a bounded support manifold");
            near(minimum(manifold),physical,1e-12,"infinite plane preserves physical deepest corner beyond old pad");
            const Vec3 expected_normal=rotate(plane.rotation,{0,plane_is_a?-1.0:1.0,0});
            for(unsigned i=0;i<manifold.count;++i) {
                const auto& row=manifold.contacts[i];
                require(row.kind==ContactKind::InfinitePlane,"infinite plane contact kind must be explicit");
                const Vec3 source_local=plane_is_a?row.local_b:row.local_a;
                const Vec3 plane_local=plane_is_a?row.local_a:row.local_b;
                near(plane_local.y,0,0,"target anchor lies on actual infinite plane");
                near(length(row.normal-expected_normal),0,1e-12,"plane response normal obeys pair ordering");
                require((row.feature_id>>63)==static_cast<unsigned>(plane_is_a),"source feature direction follows pair ordering");
                const Vec3 a=plane_is_a?plane.apply(row.local_a):source.apply(row.local_a);
                const Vec3 b=plane_is_a?source.apply(row.local_b):plane.apply(row.local_b);
                near(dot(a-b,row.normal),row.separation,1e-12,"stored anchors reproduce exact plane separation");
                for(unsigned axis=0;axis<3;++axis)
                    near(source_local[axis]/map.voxelSize(),std::round(source_local[axis]/map.voxelSize()),
                         1e-12,"plane source witness is an occupied lattice corner");
            }
            require(stats.analytic_pairs==1 && stats.analytic_contacts==manifold.count,
                    "exact plane work is reported");
            require(stats.sdf_queries==0 && stats.projection_probes==0 && stats.analytic_refresh_queries==0,
                    "plane discovery must use no SDF or hidden refresh");
        }
    }
    NarrowphaseStats empty_stats;
    const CollisionBodyView high{&shape,{{30,10,-30},{}},false};
    require(collideInfinitePlane(high,{},false,.025,empty_stats,.005).count==0,
            "high separated body has an exact empty plane result");
}

void worldLandingAndReset() {
    WorldConfig config;config.friction=.7;
    World world(config);
    const auto plane=world.addStaticPlane();
    const auto body=world.addBody(irregular(),{{14,1.2,-14},axisAngle({1,0,0},.12)});
    const Body& ground=world.body(plane);
    require(ground.kind==BodyKind::InfinitePlane && ground.is_static && !ground.shape,
            "infinite floor is an explicit static non-voxel collider");
    require(ground.map.solidVoxelCount()==0 && ground.inv_mass==0,
            "infinite plane has no fake voxel mass or occupancy");
    world.captureBaseline();const auto initial=world.stateHash();
    bool rejected=false;
    try{world.cutVoxel(plane,{0,0,0});}
    catch(const std::logic_error& e){rejected=std::string(e.what()).find("NON_VOXEL_COLLIDER_EDIT")!=std::string::npos;}
    require(rejected && world.stateHash()==initial,"plane edit rejects explicitly without changing state");
    rejected=false;
    try{world.scheduleCut(world.tick(),plane,{0,0,0});}
    catch(const std::logic_error& e){rejected=std::string(e.what()).find("NON_VOXEL_COLLIDER_EDIT")!=std::string::npos;}
    require(rejected && world.stateHash()==initial,"queued plane edit rejects before creating an event");

    std::vector<std::uint64_t> hashes;
    double maximum_intrusion=0;
    std::uint64_t analytic_queries=0;
    for(unsigned tick=0;tick<120;++tick) {
        const auto metrics=world.step();const Body& b=world.body(body);
        require(finite(b.position)&&finite(b.orientation)&&finite(b.linear_velocity)&&finite(b.angular_velocity),
                "outside-pad drop remains finite");
        const double intrusion=std::max(0.0,-occupiedCornerMinimum(b.map,b.gridTransform(),world.body(plane).gridTransform()));
        maximum_intrusion=std::max(maximum_intrusion,intrusion);
        require(intrusion<=.025,"outside-pad body exceeds unchanged25mm floor intrusion limit");
        require(metrics.geometry_refreshes==config.substeps && metrics.candidate_refresh_passes==0
                && metrics.candidate_refresh_evaluations==0 && metrics.candidate_pool_peak_bytes==0,
                "World exceeds one discovery per substep or retains a refresh pool");
        require(metrics.sdf_queries==0 && metrics.position_sdf_queries==0 && metrics.final_sdf_queries==0
                && metrics.analytic_refresh_queries==0,
                "plane-only drop performs a forbidden geometry refresh");
        analytic_queries+=metrics.analytic_queries;
        hashes.push_back(world.stateHash());
    }
    require(analytic_queries>0,"falling body never contacted infinite floor");
    require(world.body(body).position.y<.6,"falling body failed to reach the floor");
    require(world.memoryBytes()>0,"plane memory accounting failed");
    world.addStaticPlane({{0,-10,0},{}});
    world.resetBaseline();
    require(world.bodies().size()==2 && world.stateHash()==initial,"reset restores plane kind, body count and state");
    for(auto hash:hashes) {
        world.step();require(world.stateHash()==hash,"infinite-plane reset replay differs");
    }
    std::cout<<std::setprecision(17)<<"infinite_plane_drop outside_legacy_pad=true ticks=120 maximum_intrusion_m="
             <<maximum_intrusion<<" analytic_queries="<<analytic_queries<<" reset_exact=true replay_hashes=120/120\n";
}

void motionGuardRemainsActive() {
    World world;world.addStaticPlane();
    world.addBody(irregular(),{{0,1,0},{}},false,{0,-1000,0});
    world.captureBaseline();const auto initial=world.stateHash();
    bool rejected=false;
    try{world.step();}
    catch(const std::runtime_error& e){rejected=std::string(e.what()).find("CCD_BUDGET_EXCEEDED")!=std::string::npos;}
    require(rejected,"infinite arena must retain the excessive-travel guard");
    require(world.stateHash()==initial,"predicted guard must reject before mutating the tested initial step");
}
} // namespace

int main() {
    try {
        exactGeometry();worldLandingAndReset();motionGuardRemainsActive();
        std::cout<<"PASS infinite_plane: exact corners, full footprint, pair ordering, snapshot/edit contract, query budget, live motion guard\n";
        return 0;
    } catch(const std::exception& e) {
        std::cerr<<"FAIL infinite_plane: "<<e.what()<<'\n';return 1;
    }
}
