#include "voxics/lab/fragments.hpp"

#include <algorithm>
#include <stdexcept>
#include <utility>

namespace voxics::lab {
struct RetainedFragmentGuard {
    static MassProperties validate(const BrickMap& source,const VoxelIsland& island,IVec3 lo) {
        RawMoments moments;
        moments.voxel_count=island.cells.size();
        const double h=source.voxelSize(),air=source.material(0).density;
        // Same canonical order, cropped coordinates, packed material IDs and
        // mass arithmetic as adding these cells into an initially empty map.
        for(auto p:island.cells) {
            const auto id=static_cast<std::uint16_t>(source.voxel(p)&BrickMap::material_mask);
            const double delta=(source.material(id).density-air)*h*h*h;
            if(delta!=0.0)BrickMap::addRawMoment(moments,p-lo,delta,h);
        }
        return BrickMap::deriveMassProperties(moments,h);
    }
};
namespace {
std::vector<Material> sourcePalette(const BrickMap& source) {
    // This isolated adapter uses only the existing public engine API. Material IDs
    // are contiguous from zero; retain unused slots too, so future edits keep IDs.
    std::vector<Material> result;
    for (unsigned id=0;id<=BrickMap::material_mask;++id) {
        try { result.push_back(source.material(static_cast<std::uint16_t>(id))); }
        catch(const std::out_of_range&) { break; }
    }
    return result;
}
Vec3 checkedVelocity(Transform child,Vec3 center,const RigidMotion& motion) {
    const Vec3 com=child.apply(center);
    const Vec3 velocity=motion.velocity_at_reference+
        cross(motion.angular_velocity,com-motion.reference_point);
    if (!finite(child.position)||!finite(com)||!finite(velocity))
        throw std::domain_error("nonfinite prepared fragment state");
    return velocity;
}
detail::DetachedFragmentPlan prepareFragmentPlan(const BrickMap& source,
        std::span<const IVec3> anchors,Transform pose,RigidMotion motion,bool omit_anchor_map) {
    if (!finite(pose.position)||!finite(pose.rotation)||!finite(motion.reference_point)||
        !finite(motion.velocity_at_reference)||!finite(motion.angular_velocity))
        throw std::invalid_argument("nonfinite fragment transform or motion");
    pose.rotation=normalized(pose.rotation);
    const auto topology=analyzeConnectivity(source,anchors);
    detail::DetachedFragmentPlan plan;
    auto& result=plan.fragments;
    if (topology.islands.empty()) return plan;
    auto palette=sourcePalette(source);
    const double h=source.voxelSize();
    result.reserve(topology.islands.size());
    for (const auto& island:topology.islands) {
        auto lo=island.cells.front(),hi=lo;
        for (auto p:island.cells) for(int a=0;a<3;++a) {
            lo[a]=std::min(lo[a],p[a]); hi[a]=std::max(hi[a],p[a]);
        }
        const bool anchor=island.anchored_cells!=0;
        if(anchor)++plan.anchored_islands;
        if(anchor&&omit_anchor_map) {
            // Cropped dimensions are bounded by the already validated source.
            // Its palette/payloads are valid. Check the old cropped moments
            // and transform, not the differently framed retained moments.
            const Transform child{pose.apply(Vec3{lo.x*h,lo.y*h,lo.z*h}),pose.rotation};
            (void)checkedVelocity(child,RetainedFragmentGuard::validate(source,island,lo).center,motion);
            continue;
        }
        BrickMap map(hi-lo+IVec3{1,1,1},h,palette);
        for (auto p:island.cells) map.setVoxel(p-lo,source.voxel(p));
        const Transform child{pose.apply(Vec3{lo.x*h,lo.y*h,lo.z*h}),pose.rotation};
        const Vec3 velocity=checkedVelocity(child,map.massProperties().center,motion);
        result.push_back({lo,std::move(map),child,velocity,motion.angular_velocity,island.anchored_cells});
    }
    return plan;
}
} // namespace

std::vector<PreparedFragment> prepareFragments(const BrickMap& source,
        std::span<const IVec3> anchors, Transform pose,RigidMotion motion) {
    return prepareFragmentPlan(source,anchors,pose,motion,false).fragments;
}

detail::DetachedFragmentPlan detail::prepareDetachedAndValidateRetained(
        const BrickMap& source,std::span<const IVec3> anchors,Transform pose) {
    return prepareFragmentPlan(source,anchors,pose,RigidMotion{},true);
}
} // namespace voxics::lab
