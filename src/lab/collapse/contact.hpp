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

Shape transform(Cuboid box,Vec3 position,Quat orientation);
// The first span is empty only for the analytical ground.
Patch discover(std::span<const Shape> a,std::span<const Shape> b,double margin);
} // namespace voxics::lab::collapse::collision
