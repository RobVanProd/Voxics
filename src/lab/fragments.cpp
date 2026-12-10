#include "voxics/lab/fragments.hpp"

#include <algorithm>
#include <stdexcept>
#include <utility>

namespace voxics::lab {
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
}

std::vector<PreparedFragment> prepareFragments(const BrickMap& source,
        std::span<const IVec3> anchors, Transform pose, RigidMotion motion) {
    if (!finite(pose.position)||!finite(pose.rotation)||!finite(motion.reference_point)||
        !finite(motion.velocity_at_reference)||!finite(motion.angular_velocity))
        throw std::invalid_argument("nonfinite fragment transform or motion");
    pose.rotation=normalized(pose.rotation);
    const auto topology=analyzeConnectivity(source,anchors);
    std::vector<PreparedFragment> result;
    if (topology.islands.empty()) return result;
    auto palette=sourcePalette(source);
    const double h=source.voxelSize();
    result.reserve(topology.islands.size());
    for (const auto& island:topology.islands) {
        auto lo=island.cells.front(),hi=lo;
        for (auto p:island.cells) for(int a=0;a<3;++a) {
            lo[a]=std::min(lo[a],p[a]); hi[a]=std::max(hi[a],p[a]);
        }
        BrickMap map(hi-lo+IVec3{1,1,1},h,palette);
        for (auto p:island.cells) map.setVoxel(p-lo,source.voxel(p));
        const Transform child{pose.apply(Vec3{lo.x*h,lo.y*h,lo.z*h}),pose.rotation};
        const Vec3 com=child.apply(map.massProperties().center);
        const Vec3 velocity=motion.velocity_at_reference+
            cross(motion.angular_velocity,com-motion.reference_point);
        if (!finite(child.position)||!finite(com)||!finite(velocity))
            throw std::domain_error("nonfinite prepared fragment state");
        result.push_back({lo,std::move(map),child,velocity,motion.angular_velocity,island.anchored_cells});
    }
    return result;
}
} // namespace voxics::lab
