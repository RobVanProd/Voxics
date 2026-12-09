#include "overlap_oracle.hpp"

#include <cmath>
#include <iostream>
#include <stdexcept>

using namespace voxics;
namespace {
void require(bool condition,const char* message) {
    if(!condition)throw std::runtime_error(message);
}
void near(double actual,double expected,const char* message) {
    require(std::abs(actual-expected)<1e-11,message);
}
BrickMap one(double h=.1) {
    BrickMap map({1,1,1},h);
    map.setVoxel(0,0,0,1);
    return map;
}
void analyticalCubes() {
    const auto overlap=orientedVoxelOverlap({}, {}, .1, {.075,0,0}, {}, .1);
    require(overlap.has_value(),"known voxel overlap missed");
    near(*overlap,.025,"known 25 mm penetration depth");
    require(!orientedVoxelOverlap({}, {}, .1, {.1001,0,0}, {}, .1),"separated cubes overlap");
    const auto touching=orientedVoxelOverlap({}, {}, .1, {.1,0,0}, {}, .1);
    require(touching.has_value(),"touching cubes unexpectedly separated");
    near(*touching,0,"touching cubes have penetration");
    const auto contained=orientedVoxelOverlap({}, {}, .1, {}, {}, .2);
    require(contained.has_value(),"contained cube missed");
    near(*contained,.15,"containment must report exit translation, not intersection interval width");
    const auto rotated=orientedVoxelOverlap({}, {}, 1, {1.1,0,0}, axisAngle({0,0,1},std::acos(-1.0)/4), 1);
    require(rotated.has_value(),"rotated face overlap missed");
    near(*rotated,.5+std::sqrt(.5)-1.1,"rotated overlap uses normalized projection distance");
    const auto almost_parallel=orientedVoxelOverlap({}, {}, .1, {.075,0,0}, axisAngle({1,2,3},1e-10), .1);
    require(almost_parallel&&std::abs(*almost_parallel-.025)<1e-9,"nearly parallel cross axes are unstable");
}
void crossAxisSeparation() {
    // A fixed analytical regression found by searching pose space, then frozen.
    // All six face axes overlap >= 0.074 m; an edge cross axis separates by 0.0588 m.
    const Quat q{0.6707690249453513,0.23260680442024478,-0.5641369271156941,0.4215596246982467};
    const Vec3 center{1.041526006473665,0.13936844472049303,-1.111693028213442};
    const auto a=overlap_oracle_detail::boxAxes({}),b=overlap_oracle_detail::boxAxes(q);
    for(const auto& frame:{a,b})for(Vec3 direction:frame) {
        double radius=0;
        for(Vec3 axis:a)radius+=.5*std::abs(dot(axis,direction));
        for(Vec3 axis:b)radius+=.5*std::abs(dot(axis,direction));
        require(radius-std::abs(dot(center,direction))>.07,"edge case no longer requires cross axes");
    }
    require(!orientedVoxelOverlap({}, {}, 1, center, q, 1),"six-axis shortcut misses edge-edge separating axis");
    require(!orientedVoxelOverlap(center, q, 1, {}, {}, 1),"SAT separation is asymmetric");
}
void sparseHoleAndStaticExclusion() {
    WorldConfig config;config.gravity={};config.sleep_enabled=false;
    World world(config);
    BrickMap perforated({3,1,1},.1);
    perforated.setVoxel(0,0,0,1);perforated.setVoxel(2,0,0,1);
    world.addBody(std::move(perforated),{{0,0,0},{}});
    world.addBody(one(.05),{{.125,.025,.025},{}});
    auto stats=validateDynamicOverlap(world);
    require(stats.max_overlap==0&&stats.overlapping_voxel_pairs==0,"body bounds filled an empty voxel hole");
    // A static collider can overlap either dynamic body; this oracle is explicitly dynamic-only.
    world.addBody(one(),{{0,0,0},{}},true);
    stats=validateDynamicOverlap(world);
    require(stats.max_overlap==0&&stats.overlapping_voxel_pairs==0,"static overlap polluted dynamic-only metric");

    World touching(config);
    touching.addBody(one(),{{0,0,0},{}});
    touching.addBody(one(),{{.075,0,0},{}});
    const auto known=validateDynamicOverlap(touching);
    near(known.max_overlap,.025,"world oracle missed known occupied-voxel overlap");
    require(known.voxel_pairs==1&&known.overlapping_voxel_pairs==1,"voxel-pair diagnostics count incorrectly");
    require(known.max_overlap_body_a==0&&known.max_overlap_body_b==1,"maximum-overlap body IDs are incorrect");
}
void candidateCullingAgainstBruteForce() {
    WorldConfig config;config.gravity={};config.sleep_enabled=false;
    World world(config);
    BrickMap first({4,3,5},.1),second({3,4,3},.075);
    for(int z=0;z<5;++z)for(int y=0;y<3;++y)for(int x=0;x<4;++x)
        if((x+2*y+3*z)%3!=0)first.setVoxel(x,y,z,1);
    for(int z=0;z<3;++z)for(int y=0;y<4;++y)for(int x=0;x<3;++x)
        if((x+y+z)%2==0)second.setVoxel(x,y,z,1);
    world.addBody(std::move(first),{{-.05,.025,.08},axisAngle({1,2,3},.37)});
    world.addBody(std::move(second),{{.08,.09,.16},axisAngle({2,-1,1},-.52)});
    world.addBody(one(),{{100,100,100},{}});
    const auto stats=validateDynamicOverlap(world);
    double brute_max=0;
    std::uint64_t brute_count=0,all_pairs=0;
    const auto& bodies=world.bodies();
    for(std::size_t i=0;i<bodies.size();++i)for(std::size_t j=i+1;j<bodies.size();++j) {
        const Body& a=bodies[i];const Body& b=bodies[j];
        const double ha=a.map.voxelSize(),hb=b.map.voxelSize();
        for(IVec3 p:a.map.solidVoxels())for(IVec3 q:b.map.solidVoxels()) {
            ++all_pairs;
            const Vec3 ca=a.gridTransform().apply({(p.x+.5)*ha,(p.y+.5)*ha,(p.z+.5)*ha});
            const Vec3 cb=b.gridTransform().apply({(q.x+.5)*hb,(q.y+.5)*hb,(q.z+.5)*hb});
            const auto value=orientedVoxelOverlap(ca,a.orientation,ha,cb,b.orientation,hb);
            if(value&&*value>0) {++brute_count;brute_max=std::max(brute_max,*value);}
        }
    }
    require(brute_count>0,"rotated culling fixture has no real overlaps");
    require(stats.overlapping_voxel_pairs==brute_count,"target-grid culling discarded a true rotated overlap");
    near(stats.max_overlap,brute_max,"culling altered maximum pairwise penetration");
    require(stats.voxel_pairs<all_pairs/2,"oracle regressed to all-pairs voxel testing");
}
} // namespace

int main() {
    try {
        analyticalCubes();crossAxisSeparation();sparseHoleAndStaticExclusion();candidateCullingAgainstBruteForce();
        std::cout<<"PASS overlap oracle: 15-axis SAT, analytic depth, containment, rotated edge separation, sparse holes, dynamic-only, culling vs brute force\n";
        return 0;
    } catch(const std::exception& e) {
        std::cerr<<"FAIL overlap oracle: "<<e.what()<<'\n';
        return 1;
    }
}
