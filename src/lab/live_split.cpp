#include "voxics/lab/live_split.hpp"
#include "voxics/lab/fragments.hpp"

#include <algorithm>
#include <stdexcept>
#include <type_traits>
#include <utility>

namespace voxics::lab {
bool StaticSplitExperiment::hasQueuedSourceEvents(const World& world, BodyId source) {
    return std::any_of(world.events_.begin(),world.events_.end(),[&](const auto& event){return event.id==source;});
}
std::vector<BodyId> StaticSplitExperiment::cut(World& world, BodyId source,
        IVec3 voxel, std::span<const IVec3> anchors) {
    return cutWithFieldBuild(world,source,voxel,anchors,CollisionFieldBuild::Reference);
}
std::vector<BodyId> StaticSplitExperiment::cutWithFieldBuild(World& world,BodyId source,IVec3 voxel,
        std::span<const IVec3> anchors,CollisionFieldBuild field_build) {
    const auto& parent = world.body(source);
    if (parent.kind != BodyKind::Voxel || !parent.is_static)
        throw std::invalid_argument("split lab needs a static voxel parent");
    if (!parent.map.inBounds(voxel) || !parent.map.occupied(voxel))
        throw std::invalid_argument("split lab needs an occupied cut cell");
    if (anchors.empty() || std::any_of(anchors.begin(), anchors.end(), [&](IVec3 a) {
            return a == voxel || !parent.map.inBounds(a) || !parent.map.occupied(a);
        }))
        throw std::invalid_argument("split lab needs occupied, uncut anchors");
    if (hasQueuedSourceEvents(world,source))
        throw std::invalid_argument("queued source edits must be resolved before split");
    if (analyzeConnectivity(parent.map).islands.size() != 1)
        throw std::invalid_argument("split lab needs one initial island");

    const auto pose = parent.gridTransform();
    BrickMap retained = parent.map; // Preserve the parent's rollback journal and revision.
    retained.setVoxel(voxel, 0);
    auto fragments = prepareFragments(retained, anchors, pose);
    if (std::count_if(fragments.begin(), fragments.end(), [](const auto& f) {
            return f.anchored_cells != 0;
        }) != 1)
        throw std::invalid_argument("split lab needs exactly one retained island");
    for (const auto& f : fragments) if (!f.anchored_cells)
        for (auto c : f.map.solidVoxels()) retained.setVoxel(c + f.source_grid_offset, 0);

    const auto mass = retained.massProperties();
    auto shape = std::make_shared<CollisionShape>(retained,field_build);

    // Copy for failure atomicity; not an allocation- or latency-bounded path.
    // Later optimize only after measuring a live integration, not this lab.
    World staged = world;
    staged.wakeIsland(source); // Wake old contact neighbors before dropping stale links.
    const auto touches = [source](const auto& key) { return key.a == source || key.b == source; };
    std::erase_if(staged.cache_, [&](const auto& row) { return touches(row.first); });
    std::erase_if(staged.links_, touches);
    auto& b = staged.mutableBody(source);
    b.map = std::move(retained);
    b.shape = std::move(shape);
    b.local_com = mass.center;
    b.position = pose.apply(mass.center);
    b.mass = mass.mass;
    b.inertia_local = mass.inertia;

    std::vector<BodyId> children;
    children.reserve(fragments.size() - 1);
    for (auto& f : fragments) if (!f.anchored_cells)
        children.push_back(staged.addBodyWithFieldBuild(std::move(f.map),f.grid_to_world,false,
                                                         f.center_velocity,f.angular_velocity,field_build));
    staged.validateFinite();
    static_assert(std::is_nothrow_move_assignable_v<World>);
    world = std::move(staged);
    return children;
}
} // namespace voxics::lab
