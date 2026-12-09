#pragma once

#include "voxics/world.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <limits>
#include <optional>
#include <stdexcept>
#include <vector>

// Validation only: never used to generate or resolve simulation contacts.
// Primary reference researched before implementation:
// Gottschalk, Lin, Manocha, OBBTree, SIGGRAPH 1996, section 5 (3+3+9 axes).
// https://www.cs.cornell.edu/courses/cs667/2005sp/readings/gottschalk96.pdf
// This measures overlap at sampled states, not continuous collision between ticks.
namespace voxics {

struct VoxelOverlapStats {
    double max_overlap{}; // Maximum pairwise minimum translation distance, metres.
    std::uint64_t voxel_pairs{}; // Occupied cube pairs actually subjected to SAT.
    std::uint64_t overlapping_voxel_pairs{}; // Strictly positive overlap; excludes touching.
    BodyId max_overlap_body_a{std::numeric_limits<BodyId>::max()};
    BodyId max_overlap_body_b{std::numeric_limits<BodyId>::max()};
};

namespace overlap_oracle_detail {
using Axes = std::array<Vec3, 3>;
inline Axes boxAxes(Quat q) {
    if (!finite(q)) throw std::invalid_argument("overlap oracle: nonfinite orientation");
    q = normalized(q);
    return {rotate(q,{1,0,0}), rotate(q,{0,1,0}), rotate(q,{0,0,1})};
}

struct PairAxes {
    std::array<Vec3,15> directions{};
    std::array<double,15> radius_sums{};
    unsigned count{};

    PairAxes(const Axes& a, double edge_a, const Axes& b, double edge_b) {
        if (!(edge_a>0) || !(edge_b>0) || !std::isfinite(edge_a) || !std::isfinite(edge_b))
            throw std::invalid_argument("overlap oracle: invalid voxel edge length");
        auto add = [&](Vec3 direction) {
            const double squared = lengthSquared(direction);
            // Exactly parallel edge pairs contribute no axis. No penetration fudge.
            if (squared==0) return;
            direction /= std::sqrt(squared);
            double r=0;
            for (Vec3 axis:a) r += 0.5*edge_a*std::abs(dot(axis,direction));
            for (Vec3 axis:b) r += 0.5*edge_b*std::abs(dot(axis,direction));
            directions[count]=direction;
            radius_sums[count]=r;
            ++count;
        };
        for (Vec3 axis:a) add(axis);
        for (Vec3 axis:b) add(axis);
        for (Vec3 axis_a:a) for (Vec3 axis_b:b) add(cross(axis_a,axis_b));
    }

    std::optional<double> overlap(Vec3 center_delta) const {
        if (!finite(center_delta)) throw std::invalid_argument("overlap oracle: nonfinite center");
        double minimum=std::numeric_limits<double>::infinity();
        for (unsigned i=0;i<count;++i) {
            const double depth=radius_sums[i]-std::abs(dot(center_delta,directions[i]));
            if (depth<0) return std::nullopt;
            minimum=std::min(minimum,depth);
        }
        return minimum;
    }
};

struct Frame {
    const Body* body{};
    Transform grid{};
    Axes axes{};
    std::vector<IVec3> occupied;
    Aabb bounds{};
};

inline Frame frame(const Body& body) {
    Frame result;
    result.body=&body;
    result.grid=body.gridTransform();
    result.axes=boxAxes(body.orientation);
    result.occupied=body.map.solidVoxels();
    // These bounds derive from occupancy, not CollisionShape, SDF or a contact cache.
    Aabb local;
    const double h=body.map.voxelSize();
    for (IVec3 p:result.occupied) {
        local.include({p.x*h,p.y*h,p.z*h});
        local.include({(p.x+1)*h,(p.y+1)*h,(p.z+1)*h});
    }
    if (!result.occupied.empty()) result.bounds=transformed(local,result.grid);
    return result;
}

inline bool candidateRange(double low, double high, double h, int dimension, int& first, int& last) {
    // Expand only the indexing interval by roundoff, never the actual SAT geometry.
    const double eps=32*std::numeric_limits<double>::epsilon()*std::max({1.0,std::abs(low),std::abs(high)});
    const double begin=std::max(0.0,std::floor((low-eps)/h));
    const double end=std::min(static_cast<double>(dimension-1),std::floor((high+eps)/h));
    if (begin>end) return false;
    first=static_cast<int>(begin);
    last=static_cast<int>(end);
    return true;
}
} // namespace overlap_oracle_detail

inline std::optional<double> orientedVoxelOverlap(Vec3 center_a, Quat orientation_a, double edge_a,
                                                  Vec3 center_b, Quat orientation_b, double edge_b) {
    const overlap_oracle_detail::PairAxes axes(overlap_oracle_detail::boxAxes(orientation_a),edge_a,
                                              overlap_oracle_detail::boxAxes(orientation_b),edge_b);
    return axes.overlap(center_b-center_a);
}

inline VoxelOverlapStats validateDynamicOverlap(const World& world) {
    using namespace overlap_oracle_detail;
    VoxelOverlapStats stats;
    std::vector<Frame> frames;
    frames.reserve(world.bodies().size());
    for (const Body& body:world.bodies()) if (!body.is_static) frames.push_back(frame(body));
    for (std::size_t i=0;i<frames.size();++i) for (std::size_t j=i+1;j<frames.size();++j) {
        if (frames[i].occupied.empty() || frames[j].occupied.empty() || !frames[i].bounds.overlaps(frames[j].bounds))
            continue;
        const Frame* source=&frames[i];
        const Frame* target=&frames[j];
        if (source->occupied.size()>target->occupied.size()) std::swap(source,target);
        const double hs=source->body->map.voxelSize(), ht=target->body->map.voxelSize();
        const IVec3 target_dims=target->body->map.dimensions();
        const PairAxes axes(source->axes,hs,target->axes,ht);
        Vec3 extent;
        for (int row=0;row<3;++row)
            for (int col=0;col<3;++col) extent[row]+=0.5*hs*std::abs(dot(target->axes[row],source->axes[col]));
        for (IVec3 p:source->occupied) {
            const Vec3 source_center=source->grid.apply({(p.x+.5)*hs,(p.y+.5)*hs,(p.z+.5)*hs});
            const Vec3 target_local=target->grid.inverse(source_center);
            IVec3 first,last;
            bool candidates=true;
            for (int axis=0;axis<3;++axis)
                candidates=candidates && candidateRange(target_local[axis]-extent[axis],target_local[axis]+extent[axis],
                                                        ht,target_dims[axis],first[axis],last[axis]);
            if (!candidates) continue;
            for (int z=first.z;z<=last.z;++z) for (int y=first.y;y<=last.y;++y) for (int x=first.x;x<=last.x;++x) {
                if (!target->body->map.occupied(x,y,z)) continue;
                ++stats.voxel_pairs;
                const Vec3 target_center=target->grid.apply({(x+.5)*ht,(y+.5)*ht,(z+.5)*ht});
                const auto overlap=axes.overlap(target_center-source_center);
                if (overlap && *overlap>0) {
                    ++stats.overlapping_voxel_pairs;
                    if (*overlap>stats.max_overlap) {
                        stats.max_overlap=*overlap;
                        stats.max_overlap_body_a=source->body->id;
                        stats.max_overlap_body_b=target->body->id;
                    }
                }
            }
        }
    }
    return stats;
}

} // namespace voxics
