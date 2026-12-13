#pragma once

#include "voxics/lab/collapse/building.hpp"

#include <span>

namespace voxics::lab::collapse::collision {
struct Shape {
    std::array<Vec3,3> axis;
    Vec3 center,half;
    Aabb bounds;
};

struct Hit {
    Vec3 point,normal; // normal from A towards B
    double gap;        // negative for penetration
};

struct Patch {
    std::array<Hit,8> hits;
    int count{};
};

// Each member has up to two occupied runs. A hint identifies one of
// the 15 exact SAT features that separated a particular pair of runs.
using Hints=std::array<unsigned char,4>;

Shape transform(Cuboid box,Vec3 position,Quat orientation);
// For a compound with many runs we need the separating feature even
// if the two clipped faces have no common area at the current pose.
struct Feature { Vec3 normal; double gap; int axis; };
void clipFeature(Patch&,const Shape&,const Shape&,double margin,Feature);
// The first span is empty only for the analytical ground.
void discover(Patch& patch,std::span<const Shape> a,std::span<const Shape> b,
              double margin,Hints& hints);
} // namespace voxics::lab::collapse::collision
