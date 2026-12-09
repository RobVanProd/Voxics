#pragma once

#include "voxics/brickmap.hpp"
#include "voxics/math.hpp"
#include <array>
#include <cstdint>
#include <vector>

namespace voxics {

enum class SdfStatus : std::uint8_t {
    Valid,
    OutsideBand,
    SaturatedInterior,
    DegenerateGradient,
    ProjectionUnresolved
};

struct SdfQuery {
    // Inside: negative length to the first field-surface EXIT along normal_local.
    // Outside: linearized phi/|grad(phi)|. Neither is a Euclidean/MTD bound.
    double distance{};
    Vec3 normal_local{};
    SdfStatus status{SdfStatus::OutsideBand};
    double field_value{};
    Vec3 field_gradient{};
    bool boundary_normal{};
    std::uint32_t field_probes{1};
    std::uint32_t projection_probes{};
};

struct SurfaceSample {
    Vec3 local_position{};
    std::uint64_t feature_id{};
    // Incident exposed voxel-face directions: +X,-X,+Y,-Y,+Z,-Z. This is
    // used to validate a speculative source feature, never as its response normal.
    std::uint8_t incident_normal_mask{};
};

struct SurfaceSampleGroup {
    Aabb bounds{};
    std::size_t first{};
    std::size_t count{};
};

struct SurfacePatch {
    Vec3 origin{}, edge_u{}, edge_v{};
    std::uint64_t feature_id{};
    std::uint8_t incident_normal_mask{};
    std::array<std::uint8_t,4> corner_masks{};
};

struct CollisionBodyView;
struct ContactManifold;
struct NarrowphaseStats;

// An immutable collision representation between voxel edits. SDF samples are
// signed int8 at h/4 increments, clamped to [-16h,+16h]. Field nodes have spacing
// h/2 and align with voxel boundaries. Each FIELD brick owns an 8^3 core and a
// two-sample halo; geometric occupancy bricks remain 8^3 VOXELS.
class CollisionShape {
public:
    explicit CollisionShape(const BrickMap& map) { rebuild(map); }
    void rebuild(const BrickMap& map);
    SdfQuery querySdf(Vec3 grid_local) const;
    Aabb localBounds() const { return bounds_; }
    double voxelSize() const { return h_; }
    std::uint64_t revision() const { return revision_; }
    std::size_t memoryBytes() const;
    std::size_t sdfBrickCount() const { return sdf_bricks_.size(); }
    const std::vector<SurfaceSample>& surfaceSamples() const { return samples_; }
    const std::vector<SurfaceSampleGroup>& surfaceGroups() const { return groups_; }
    const std::vector<SurfacePatch>& surfacePatches() const { return patches_; }
    static constexpr double reliable_band_voxels = 6.0;
    static constexpr double quantization_voxels = 0.25;
    // Explicit compatibility approximation; not a bound on SDF quantization error.
    static constexpr double speculative_normal_cone_tolerance_degrees = 5.0;

private:
    friend ContactManifold collide(const CollisionBodyView&,const CollisionBodyView&,
                                   double,NarrowphaseStats&);
    SdfQuery evaluateField(Vec3 grid_local) const;
    SdfQuery projectInside(Vec3 grid_local,const SdfQuery& raw) const;
    struct SdfBrick { std::array<std::int8_t,1728> values{}; };
    double h_{};
    double field_spacing_{};
    std::uint64_t revision_{};
    IVec3 dimensions_{};
    IVec3 table_dimensions_{};
    IVec3 occupancy_table_dimensions_{};
    Aabb bounds_{};
    std::vector<std::int32_t> sdf_table_;
    std::vector<SdfBrick> sdf_bricks_;
    std::vector<SurfaceSample> samples_;
    std::vector<SurfaceSampleGroup> groups_;
    std::vector<SurfacePatch> patches_;
    // Copied occupancy supplies only the sign of saturated/unallocated queries.
    // It never supplies contact normals.
    std::vector<std::int32_t> occupancy_table_;
    std::vector<std::array<std::uint64_t,8>> occupancy_;
    bool occupied(IVec3 p) const;
};

// transform maps the original GRID origin to world, not the center of mass.
struct CollisionBodyView {
    const CollisionShape* shape{};
    Transform transform{};
};

struct Contact {
    Vec3 local_a{};
    Vec3 local_b{};
    Vec3 normal{}; // Unit world normal, always B -> A.
    double separation{}; // Negative means penetration.
    std::uint64_t feature_id{};
};

struct ContactManifold {
    std::array<Contact,8> contacts{};
    std::uint8_t count{};
};

struct NarrowphaseStats {
    std::uint64_t sdf_queries{};
    std::uint64_t candidate_contacts{};
    std::uint64_t reduced_contacts{};
    std::uint64_t invalid_gradients{};
    std::uint64_t saturated_queries{};
    std::uint64_t outside_band_queries{};
    std::uint64_t omitted_normal_groups{};
    std::uint64_t rejected_speculative_normals{};
    std::uint64_t optimized_patches{};
    std::uint64_t patch_search_limit_hits{};
    std::uint64_t boundary_normal_queries{};
    std::uint64_t projection_probes{};
    std::uint64_t projection_failures{};
    std::uint64_t first_invalid_feature{};
    Vec3 first_invalid_query{};
    double first_invalid_distance{};
    SdfStatus first_invalid_status{SdfStatus::Valid};
    bool first_invalid_reverse{};
};

ContactManifold reduceContacts(const std::vector<Contact>& candidates,
                               const Transform& transform_a,
                               NarrowphaseStats& stats);

// AABBs only cull queries. All response contacts come from surface samples and
// quantized SDF queries in BOTH directions. Finite sampling is not general CCD.
ContactManifold collide(const CollisionBodyView& a, const CollisionBodyView& b,
                        double margin, NarrowphaseStats& stats);

} // namespace voxics
