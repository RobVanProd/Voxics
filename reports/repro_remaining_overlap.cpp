// Archived remaining Gate 1 geometry failure; diagnostic only, no world stepping.
// Source engine: 84b4ab644d91dd43ebca0508f03793f4e71fcbb2.
// Original fixed fixture: tick 329, state hash 2237723250406284698, bodies 5 and 41.
// Input geometry/poses: reports/final-repro-pair.json. No parameter search or fix.
// Build from the repository root:
// c++ -std=c++20 -O3 -DNDEBUG -ffp-contract=off -fno-fast-math -Iinclude -Itests \
//     src/brickmap.cpp src/collision.cpp reports/repro_remaining_overlap.cpp \
//     -o /tmp/voxics_repro_remaining_overlap
// Running the binary returns success when the ARCHIVED FAILURE is reproduced.
#include "voxics/brickmap.hpp"
#include "voxics/collision.hpp"
#include "overlap_oracle.hpp"
#include <algorithm>
#include <cmath>
#include <iomanip>
#include <iostream>
#include <limits>
#include <stdexcept>

using namespace voxics;
namespace {
// Exact occupied voxels encoded as x + 5*(y + 5*z), not bounding-box solids.
constexpr unsigned occupied_a[]={1,2,3,5,6,7,8,9,10,11,12,13,15,16,17,18,19,21,23,25,26,27,28,29,30,31,32,33,34,35,36,37,38,39,40,41,42,43,44,46,47,48,49,50,51,52,53,55,56,57,58,59,60,61,62,63,64,65,66,67,68,69,70,71,72,73,74,76,77,78,79,80,81,82,83,84,85,86,87,88,89,90,91,92,93,94,96,97,98,99,101,102,103,105,106,107,108,109,110,111,112,113,114,115,116,117,118,119,121,123};
constexpr unsigned occupied_b[]={2,3,6,7,8,10,11,12,13,14,16,17,18,19,21,22,23,25,26,27,28,29,30,31,32,33,34,35,36,37,38,39,40,41,42,43,44,45,46,47,48,51,52,53,55,56,57,58,59,60,61,62,63,64,65,66,67,68,69,70,71,72,73,76,77,78,79,80,81,82,83,84,85,86,87,88,89,90,91,92,93,94,95,96,97,98,99,102,106,107,108,109,110,111,112,113,114,115,116,117,118,119,121,122};
const Transform pose_a={{2.7888272275971633,-0.003101903184777377,-0.015198370661553107},{0.99702249154802802,0.0025275082441175174,-0.077021533433469486,-0.0027288160427615103}};
const Transform pose_b={{2.8374424500010624,0.25480433250409557,0.045143550865579751},{0.60771881341111811,-0.7652636667153615,-0.0069931587342697702,0.21213311849510919}};
constexpr double edge=0.10000000000000001;
constexpr double expected_sat=0.038723826412194365;
constexpr double expected_manifold=-0.010339414967915704;
constexpr double expected_surface=-0.010339414967915649;
constexpr double acceptance_overlap_limit=.025;
template<std::size_t N> BrickMap makeMap(const unsigned (&indices)[N]) {
    BrickMap result({5,5,5},edge);
    for(unsigned i:indices)result.setVoxel(static_cast<int>(i%5),static_cast<int>((i/5)%5),static_cast<int>(i/25),1);
    return result;
}
void require(bool condition,const char* message){if(!condition)throw std::runtime_error(message);}
void near(double value,double expected,const char* message){require(std::abs(value-expected)<1e-12,message);}
double rawSurfaceMinimum(const CollisionShape& source,const Transform& source_pose,
                         const CollisionShape& target,const Transform& target_pose) {
    double minimum=std::numeric_limits<double>::infinity();
    for(const auto& sample:source.surfaceSamples()) {
        const Vec3 query=target_pose.inverse(source_pose.apply(sample.local_position));
        const auto sdf=target.querySdf(query);
        if(sdf.status!=SdfStatus::Valid) {
            require(sdf.distance>acceptance_overlap_limit,"invalid SDF query inside the relevant contact band");
            continue;
        }
        minimum=std::min(minimum,sdf.distance);
    }
    return minimum;
}
} // namespace
int main() {
    try {
        const BrickMap map_a=makeMap(occupied_a),map_b=makeMap(occupied_b);
        const CollisionShape shape_a(map_a),shape_b(map_b);
        double maximum=0;
        IVec3 worst_a{},worst_b{};
        for(IVec3 a:map_a.solidVoxels())for(IVec3 b:map_b.solidVoxels()) {
            const Vec3 ca=pose_a.apply({(a.x+.5)*edge,(a.y+.5)*edge,(a.z+.5)*edge});
            const Vec3 cb=pose_b.apply({(b.x+.5)*edge,(b.y+.5)*edge,(b.z+.5)*edge});
            const auto depth=orientedVoxelOverlap(ca,pose_a.rotation,edge,cb,pose_b.rotation,edge);
            if(depth&&*depth>maximum){maximum=*depth;worst_a=a;worst_b=b;}
        }
        NarrowphaseStats stats;
        const auto manifold=collide({&shape_a,pose_a},{&shape_b,pose_b},acceptance_overlap_limit,stats);
        require(manifold.count>0,"archived pair unexpectedly has no SDF contacts");
        double minimum=std::numeric_limits<double>::infinity();
        for(unsigned i=0;i<manifold.count;++i)minimum=std::min(minimum,manifold.contacts[i].separation);
        const double all_surface=std::min(rawSurfaceMinimum(shape_a,pose_a,shape_b,pose_b),
                                          rawSurfaceMinimum(shape_b,pose_b,shape_a,pose_a));
        near(maximum,expected_sat,"SAT depth differs from archived remaining failure");
        near(minimum,expected_manifold,"fresh SDF manifold differs from archived remaining failure");
        near(all_surface,expected_surface,"all-sample SDF minimum differs from archived remaining failure");
        require(maximum>acceptance_overlap_limit,"remaining exact-voxel overlap failure not reproduced");
        require(-minimum<acceptance_overlap_limit,"expected smaller SDF residual not reproduced");
        require(stats.invalid_gradients==0&&stats.saturated_queries==0&&stats.outside_band_queries==0,
                "unexpected invalid relevant narrowphase query");
        std::cout<<std::setprecision(17)
                 <<"source_commit=84b4ab644d91dd43ebca0508f03793f4e71fcbb2\n"
                 <<"original_tick=329 original_pair=5,41 simulation_steps=0\n"
                 <<"occupied_voxels_a="<<map_a.solidVoxelCount()<<" occupied_voxels_b="<<map_b.solidVoxelCount()<<'\n'
                 <<"independent_voxel_pair_sat_max_m="<<maximum<<'\n'
                 <<"fresh_sdf_manifold_min_separation_m="<<minimum<<'\n'
                 <<"all_source_samples_min_sdf_m="<<all_surface<<'\n'
                 <<"worst_voxel_a="<<worst_a.x<<','<<worst_a.y<<','<<worst_a.z
                 <<" worst_voxel_b="<<worst_b.x<<','<<worst_b.y<<','<<worst_b.z<<'\n'
                 <<"raw_candidates="<<stats.candidate_contacts<<" retained_contacts="<<unsigned(manifold.count)
                 <<" omitted_normal_groups="<<stats.omitted_normal_groups<<'\n'
                 <<"acceptance_overlap_limit_m="<<acceptance_overlap_limit<<'\n'
                 <<"REPRODUCED archived remaining overlap failure; this is not a Gate 1 pass.\n"
                 <<"SAT cube-pair translation depth and sampled point SDF distance are different quantities.\n";
        return 0;
    } catch(const std::exception& e){std::cerr<<"REPRODUCTION FAILED: "<<e.what()<<'\n';return 1;}
}
