// Frozen Cycle 2 failure export. No World construction or simulation steps.
// Engine source: 95100aeb7142123f23e12d4de225908e1a2c4587. Tick 37, original bodies 156/192.
// Input: reports/cycle2-remaining-failure-pair.json.
// Exit 0 means the ARCHIVED FAILURE was reproduced, not that Gate 1 passed.
// Build from repository root:
// g++ -std=c++20 -O3 -DNDEBUG -ffp-contract=off -Iinclude -Itests \
//   src/brickmap.cpp src/collision.cpp reports/cycle2-remaining-failure-static-repro.cpp \
//   -o /tmp/voxics_cycle2_remaining_static
#include "voxics/brickmap.hpp"
#include "voxics/collision.hpp"
#include "overlap_oracle.hpp"
#include <algorithm>
#include <array>
#include <cmath>
#include <iomanip>
#include <iostream>
#include <limits>
#include <stdexcept>
using namespace voxics;
namespace {
constexpr unsigned occupied_a[]={3,5,6,7,8,9,10,11,12,13,16,17,18,19,21,22,25,26,27,28,29,30,31,32,33,34,35,36,37,38,39,40,41,42,43,44,46,47,48,49,50,51,52,53,54,55,56,57,58,59,60,61,62,63,64,65,66,67,68,69,71,72,73,74,75,76,77,78,79,80,81,82,83,84,85,86,87,88,89,90,91,92,93,94,95,96,97,98,101,103,106,107,108,109,110,111,112,113,114,116,117,118,122};
constexpr unsigned occupied_b[]={3,5,6,7,8,9,10,11,12,13,14,15,16,17,18,21,23,25,26,27,28,29,30,31,32,33,34,35,36,37,38,39,40,41,42,43,44,45,46,47,48,49,51,52,53,54,55,56,57,58,59,60,61,62,63,64,65,66,67,68,69,71,72,73,75,76,77,78,80,81,82,83,84,85,86,87,88,89,90,91,92,93,94,95,96,97,98,99,101,102,105,106,107,108,110,111,112,113,114,116,117,118,119,121};
const Transform pose_a={{3.4998160574579087,1.9910415298111293,0.7175545647466379},{0.9995454003663251,0.0057902462345279584,-0.000917525304849552,-0.02957403933150698}};
const Transform pose_b={{3.503283906082324,2.4367011993647267,0.698259455392638},{0.9997318502053566,-0.00029758745256972506,-0.0011896800450951971,0.02312409540010245}};
constexpr double edge=.1;
constexpr double expected_sat=0.04853515447739302;
constexpr double expected_separation=-0.05273761448939396;
constexpr double overlap_limit=.025;
constexpr std::array<IVec3,6> directions{{{1,0,0},{-1,0,0},{0,1,0},{0,-1,0},{0,0,1},{0,0,-1}}};
void require(bool ok,const char* message){if(!ok)throw std::runtime_error(message);}
void near(double actual,double expected,const char* message){require(std::abs(actual-expected)<1e-12,message);}
template<std::size_t N> BrickMap makeMap(const unsigned (&indices)[N]){
    BrickMap map({5,5,5},edge);
    for(unsigned i:indices)map.setVoxel(i%5,(i/5)%5,i/25,1);
    return map;
}
// Independent direct exposed-face geometry, diagnostic only. None of these
// rectangle intersections or SAT results feeds the engine's contacts/response.
template<class F> void eachFace(const BrickMap& map,F visit){
    for(IVec3 cell:map.solidVoxels())for(unsigned f=0;f<6;++f){
        if(map.occupied(cell+directions[f]))continue;
        Vec3 lo{cell.x*edge,cell.y*edge,cell.z*edge},hi=lo+Vec3{edge,edge,edge};
        const std::size_t axis=f/2;
        const double plane=(cell[axis]+(f%2==0?1:0))*edge;
        lo[axis]=hi[axis]=plane;
        visit(lo,hi,axis);
    }
}
double boundaryDistance(const BrickMap& map,Vec3 point){
    double result=std::numeric_limits<double>::infinity();
    eachFace(map,[&](Vec3 lo,Vec3 hi,std::size_t){
        Vec3 closest;
        for(std::size_t axis=0;axis<3;++axis)closest[axis]=std::clamp(point[axis],lo[axis],hi[axis]);
        result=std::min(result,length(point-closest));
    });
    return result;
}
double firstBoundaryRay(const BrickMap& map,Vec3 point,Vec3 normal){
    double first=std::numeric_limits<double>::infinity();
    eachFace(map,[&](Vec3 lo,Vec3 hi,std::size_t axis){
        if(normal[axis]==0)return;
        const double t=(lo[axis]-point[axis])/normal[axis];
        if(t<0)return;
        const Vec3 at=point+normal*t;
        for(std::size_t k=0;k<3;++k)if(k!=axis && (at[k]<lo[k]-1e-12 || at[k]>hi[k]+1e-12))return;
        first=std::min(first,t);
    });
    return first;
}
}
int main(){try{
    const BrickMap map_a=makeMap(occupied_a),map_b=makeMap(occupied_b);
    const CollisionShape shape_a(map_a),shape_b(map_b);
    double sat=0;IVec3 worst_a{},worst_b{};
    for(IVec3 a:map_a.solidVoxels())for(IVec3 b:map_b.solidVoxels()){
        const Vec3 ca=pose_a.apply({(a.x+.5)*edge,(a.y+.5)*edge,(a.z+.5)*edge});
        const Vec3 cb=pose_b.apply({(b.x+.5)*edge,(b.y+.5)*edge,(b.z+.5)*edge});
        const auto depth=orientedVoxelOverlap(ca,pose_a.rotation,edge,cb,pose_b.rotation,edge);
        if(depth&&*depth>sat){sat=*depth;worst_a=a;worst_b=b;}
    }
    NarrowphaseStats stats;
    const auto manifold=collide({&shape_a,pose_a},{&shape_b,pose_b},overlap_limit,stats);
    double minimum=std::numeric_limits<double>::infinity(),max_anchor_phi=0,max_anchor_distance=0,max_ray_error=0;
    for(unsigned i=0;i<manifold.count;++i){
        const Contact& contact=manifold.contacts[i];
        minimum=std::min(minimum,contact.separation);
        const bool reverse=(contact.feature_id>>63)!=0;
        const CollisionShape& target=reverse?shape_a:shape_b;
        const BrickMap& target_map=reverse?map_a:map_b;
        const Transform& target_pose=reverse?pose_a:pose_b;
        const Transform& source_pose=reverse?pose_b:pose_a;
        const Vec3 source_local=reverse?contact.local_b:contact.local_a;
        const Vec3 anchor=reverse?contact.local_a:contact.local_b;
        const Vec3 point=target_pose.inverse(source_pose.apply(source_local));
        const SdfQuery q=target.querySdf(point);
        require(q.status==SdfStatus::Valid,"fresh retained source query failed");
        const double exact_ray=firstBoundaryRay(target_map,point,q.normal_local);
        max_ray_error=std::max(max_ray_error,std::abs(q.distance+exact_ray));
        max_anchor_phi=std::max(max_anchor_phi,std::abs(target.querySdf(anchor).field_value));
        max_anchor_distance=std::max(max_anchor_distance,boundaryDistance(target_map,anchor));
        near(q.distance,contact.separation,"stored constraint and source requery disagree");
    }
    near(sat,expected_sat,"archived independent overlap changed");
    near(minimum,expected_separation,"archived fresh manifold minimum changed");
    require(manifold.count==8,"archived retained count changed");
    require(stats.candidate_contacts==109,"archived raw candidate count changed");
    require(stats.omitted_normal_groups==0,"archived omitted normal count changed");
    require(stats.projection_failures==0&&stats.invalid_gradients==0&&stats.saturated_queries==0&&stats.outside_band_queries==0,"unexpected relevant query failure");
    require(max_anchor_phi<1e-12&&max_anchor_distance<1e-12&&max_ray_error<1e-12,"fresh ray or boundary anchor fails independent geometry check");
    require(sat>overlap_limit,"archived failure is absent");
    std::cout<<std::setprecision(17)
        <<"engine_source_commit=95100aeb7142123f23e12d4de225908e1a2c4587\n"
        <<"tick=37 original_pair=156,192 world_state_hash=3241726786892860309 simulation_steps=0\n"
        <<"occupied_a="<<map_a.solidVoxelCount()<<" occupied_b="<<map_b.solidVoxelCount()<<'\n'
        <<"independent_sat_overlap_m="<<sat<<" acceptance_limit_m="<<overlap_limit<<'\n'
        <<"worst_voxel_a="<<worst_a.x<<','<<worst_a.y<<','<<worst_a.z<<" worst_voxel_b="<<worst_b.x<<','<<worst_b.y<<','<<worst_b.z<<'\n'
        <<"fresh_constraint_min_separation_m="<<minimum<<" raw_candidates="<<stats.candidate_contacts<<" retained_contacts="<<unsigned(manifold.count)<<'\n'
        <<"omitted_normal_groups="<<stats.omitted_normal_groups<<" optimized_patches="<<stats.optimized_patches<<" patch_search_limit_hits="<<stats.patch_search_limit_hits<<'\n'
        <<"raw_field_queries="<<stats.sdf_queries<<" projection_probes="<<stats.projection_probes<<" projection_failures="<<stats.projection_failures<<'\n'
        <<"max_target_anchor_abs_phi_m="<<max_anchor_phi<<" max_exact_target_anchor_boundary_distance_m="<<max_anchor_distance<<" max_field_ray_vs_exact_ray_error_m="<<max_ray_error<<'\n'
        <<"REPRODUCED archived failure with zero simulation steps; this is not a Gate 1 pass.\n"
        <<"Fresh full-manifold ray residual and global retained-witness residual have different scopes.\n";
    return 0;
}catch(const std::exception& error){std::cerr<<"REPRODUCTION FAILED: "<<error.what()<<'\n';return 1;}}
