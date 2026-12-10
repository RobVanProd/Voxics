#pragma once

#include "voxics/collision.hpp"

#include <algorithm>
#include <tuple>

namespace voxics {
struct CollisionFieldReuseTestAccess {
    static std::optional<std::int8_t> node(const CollisionShape& shape,IVec3 sample){return shape.fieldNode(sample);}
    static bool reusableArithmetic(const CollisionShape& shape){return shape.nearest_binary64_field_;}
    static bool exact(const CollisionShape& a,const CollisionShape& b) {
        if(a.h_!=b.h_||a.field_spacing_!=b.field_spacing_||a.revision_!=b.revision_||a.dimensions_!=b.dimensions_||
           a.table_dimensions_!=b.table_dimensions_||a.occupancy_table_dimensions_!=b.occupancy_table_dimensions_||
           a.bounds_.min!=b.bounds_.min||a.bounds_.max!=b.bounds_.max||a.solid_cuboid_!=b.solid_cuboid_||
           a.occupancy_!=b.occupancy_||a.occupancy_table_!=b.occupancy_table_||a.sdf_table_!=b.sdf_table_)return false;
        if(!std::ranges::equal(a.sdf_bricks_,b.sdf_bricks_,{},&CollisionShape::SdfBrick::values,
                                &CollisionShape::SdfBrick::values))return false;
        const auto tiles=[](const auto& v){return std::tie(v.j,v.k,v.kind);};
        const auto planes=[](const auto& v){return std::tie(v.plane,v.first,v.count,v.row_first,v.row_count);};
        const auto rows=[](const auto& v){return std::tie(v.j,v.first,v.count);};
        for(unsigned i=0;i<3;++i)
            if(!std::ranges::equal(a.projection_tiles_[i],b.projection_tiles_[i],{},tiles,tiles)||
               !std::ranges::equal(a.projection_planes_[i],b.projection_planes_[i],{},planes,planes)||
               !std::ranges::equal(a.projection_rows_[i],b.projection_rows_[i],{},rows,rows))return false;
        const auto samples=[](const auto& v){return std::tie(v.local_position,v.feature_id,v.incident_normal_mask,v.is_corner);};
        const auto groups=[](const auto& v){return std::tie(v.bounds.min,v.bounds.max,v.first,v.count);};
        const auto patches=[](const auto& v){return std::tie(v.origin,v.edge_u,v.edge_v,v.feature_id,v.incident_normal_mask,
                                                           v.corner_masks,v.edge_masks);};
        if(!std::ranges::equal(a.samples_,b.samples_,{},samples,samples)||
           !std::ranges::equal(a.groups_,b.groups_,{},groups,groups)||
           !std::ranges::equal(a.patches_,b.patches_,{},patches,patches))return false;
        const auto work=[](const auto& x){return std::tie(x.considered_tiles,x.field_node_reads,x.scalar_queries,
                                                          x.boundary_tiles,x.unavailable_sign_tiles,x.owned_capacity_bytes);};
        return work(a.projection_cache_stats_)==work(b.projection_cache_stats_);
    }
};
} // namespace voxics
