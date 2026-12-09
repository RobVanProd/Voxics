#include "voxics/world.hpp"
#include "fixtures/cycle3_attempt1_incoming.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <iomanip>
#include <iostream>
#include <limits>
#include <stdexcept>

using namespace voxics;
namespace {
void require(bool value,const char* message) {
    if(!value)throw std::runtime_error(message);
}
void near(double value,double expected,double tolerance,const char* message) {
    if(!std::isfinite(value)||std::abs(value-expected)>tolerance)throw std::runtime_error(message);
}
BrickMap solid(IVec3 size) {
    BrickMap map(size,.1);
    for(int z=0;z<size.z;++z)for(int y=0;y<size.y;++y)for(int x=0;x<size.x;++x)
        map.setVoxel(x,y,z,1);
    return map;
}
struct Reference {Vec3 point{};double squared{std::numeric_limits<double>::infinity()};};
Reference closestBoundary(const BrickMap& map,Vec3 p) {
    constexpr std::array<IVec3,6> offsets{{{1,0,0},{-1,0,0},{0,1,0},{0,-1,0},{0,0,1},{0,0,-1}}};
    Reference result;
    const double h=map.voxelSize();
    // Independent validation only: exact exposed occupied-voxel rectangles.
    // Production queries never read this oracle or the map's occupancy here.
    for(IVec3 voxel:map.solidVoxels())for(unsigned face=0;face<6;++face) {
        if(map.occupied(voxel+offsets[face]))continue;
        const unsigned axis=face/2;
        Vec3 q;
        for(unsigned k=0;k<3;++k)q[k]=std::clamp(p[k],voxel[k]*h,(voxel[k]+1)*h);
        q[axis]=(voxel[axis]+(face%2==0?1:0))*h;
        const double squared=lengthSquared(q-p);
        if(squared<result.squared){result.squared=squared;result.point=q;}
    }
    return result;
}
void check(const BrickMap& map,Vec3 p,Vec3 expected_normal,const char* label) {
    const CollisionShape shape(map);
    const auto reference=closestBoundary(map,p);
    const auto query=shape.querySdf(p);
    std::cout<<std::setprecision(17)<<"sdf_boundary case="<<label
        <<" status="<<static_cast<unsigned>(query.status)<<" distance_m="<<query.distance
        <<" expected_distance_m="<<-std::sqrt(reference.squared)
        <<" normal="<<query.normal_local.x<<','<<query.normal_local.y<<','<<query.normal_local.z
        <<" field_probes="<<query.field_probes<<" projection_probes="<<query.projection_probes
        <<" face_tests="<<query.projection_face_tests<<'\n';
    require(query.status==SdfStatus::Valid,"interior boundary query unresolved");
    near(query.distance,-std::sqrt(reference.squared),1e-12,"SDF closest boundary differs from exact exposed rectangles");
    near(length(query.normal_local-expected_normal),0,1e-11,"response normal does not match physical boundary/cone");
    near(length(query.normal_local),1,1e-12,"interior normal is not unit length");
    const Vec3 emitted=p-query.normal_local*query.distance;
    const auto boundary=closestBoundary(map,emitted);
    near(std::sqrt(boundary.squared),0,1e-12,"emitted anchor is not on physical boundary");
    near(shape.querySdf(emitted).field_value,0,1e-12,"emitted anchor is not on quantized field zero set");
    require(query.projection_face_tests>0&&query.projection_probes>0
            &&query.field_probes==query.projection_probes+1,"interior field/tile work is not fully counted");
    const auto repeat=shape.querySdf(p);
    require(query.distance==repeat.distance && query.normal_local==repeat.normal_local
            &&query.field_probes==repeat.field_probes && query.projection_face_tests==repeat.projection_face_tests,
            "interior query is not deterministic");
}
}

int main() {
    try {
        check(solid({1,1,1}),{.012,.018,.027},{-1,0,0},"convex_corner_nearest_face");
        check(solid({17,2,2}),{.799,.181,.11},{0,1,0},"field_brick_seam");
        auto edge=solid({2,2,2});
        for(int z=0;z<2;++z)edge.setVoxel(1,1,z,0);
        check(edge,{.08,.09,.11},normalized(Vec3{2,1,0}),"reentrant_edge");
        auto corner=solid({2,2,2});corner.setVoxel(1,1,1,0);
        check(corner,{.08,.09,.07},normalized(Vec3{2,1,3}),"reentrant_corner");

        // Exact pre-integration query behind the spurious bucket-12 row in
        // Attempt 1: pair72/108, tick28/substep1, raw call52 candidate119.
        World fixture;
        const auto id=fixtures::addCycle3Attempt1Body(fixture,72);
        check(fixture.body(id).map,{.47696085269820604,.49902343305755115,.100993523983301},
              {0,1,0},"frozen_oblique_support");
        std::cout<<"PASS sdf_boundary: exact independent distances, planar normals, reentrant cones, field seams, frozen oblique support\n";
        return 0;
    }catch(const std::exception& error){std::cerr<<"FAIL sdf_boundary: "<<error.what()<<'\n';return 1;}
}
