#pragma once

#include "voxics/brickmap.hpp"
#include "voxics/math.hpp"
#include <array>
#include <cstdint>
#include <limits>
#include <optional>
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
    // Inside: closest certified zero-face tile within a verified exit radius.
    // Outside: linearized phi/|grad(phi)|. This is not a body-pair MTD bound.
    double distance{};
    Vec3 normal_local{};
    SdfStatus status{SdfStatus::OutsideBand};
    double field_value{};
    Vec3 field_gradient{};
    bool boundary_normal{};
    std::uint32_t field_probes{1};
    std::uint32_t projection_probes{};
    // Cached tile candidates evaluated, including radius/depth rejections.
    // Cached certificates do not count as node reads or scalar field probes.
    std::uint32_t projection_face_tests{};
    // Actual probe-path dispatches. A near-clamp scalar fallback counts both
    // its scalar lookup and the original full query. Full queries can return
    // unavailable before evaluating derivatives; these are not FLOP counters.
    std::uint32_t scalar_field_probes{};
    std::uint32_t full_field_probes{1};
    std::uint32_t projection_pruned_planes{};
    std::uint32_t projection_pruned_rows{};
};

struct ProjectionCacheStats {
    std::uint64_t considered_tiles{};
    std::uint64_t field_node_reads{};
    std::uint64_t scalar_queries{};
    std::uint64_t boundary_tiles{};
    std::uint64_t unavailable_sign_tiles{};
    std::size_t owned_capacity_bytes{}; // Excludes the embedded vector objects.
    double build_ms{}; // Measured once at rebuild; never used by physics/hash.
};

struct SurfaceSample {
    Vec3 local_position{};
    std::uint64_t feature_id{};
    // Incident exposed voxel-face directions: +X,-X,+Y,-Y,+Z,-Z. This is
    // used to validate the source feature for both signs of separation, never
    // as its response normal.
    std::uint8_t incident_normal_mask{};
    bool is_corner{}; // Integer lattice vertex, not a face-center or optimized witness.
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
    // Exact open-edge incidence, ordered u=0, u=1, v=0, v=1.
    // Endpoint masks can share a direction supplied by different face planes.
    std::array<std::uint8_t,4> edge_masks{};
};

struct CollisionBodyView;
struct Contact;
struct ContactManifold;
struct NarrowphaseStats;
struct ManifoldHistory;

class DeterministicPairExecutor;
namespace lab {struct StaticSplitExperiment;}

enum class CollisionFieldBuild : std::uint8_t { Reference, ReuseCompletedHalos, ReuseHalosAndTreeBounds };

// An immutable collision representation between voxel edits. SDF samples are
// signed int8 at h/4 increments, clamped to [-16h,+16h]. Field nodes have spacing
// h/2 and align with voxel boundaries. Each FIELD brick owns an 8^3 core and a
// two-sample halo; geometric occupancy bricks remain 8^3 VOXELS.
class CollisionShape {
public:
    explicit CollisionShape(const BrickMap& map) { rebuild(map); }
    CollisionShape(const BrickMap& map,CollisionFieldBuild mode) { rebuild(map,mode); }
    void rebuild(const BrickMap& map);
    void rebuild(const BrickMap& map,CollisionFieldBuild mode);
    SdfQuery querySdf(Vec3 grid_local) const;
    Aabb localBounds() const { return bounds_; }
    double voxelSize() const { return h_; }
    std::uint64_t revision() const { return revision_; }
    bool solidCuboid() const { return solid_cuboid_; }
    Vec3 gridExtents() const {
        return {dimensions_.x*h_,dimensions_.y*h_,dimensions_.z*h_};
    }
    std::size_t memoryBytes() const;
#if defined(VOXICS_PRP03_STENCIL_ATLAS) && VOXICS_PRP03_STENCIL_ATLAS
    static bool stencilAtlasAvailable();
#endif
    ProjectionCacheStats projectionCacheStats() const;
    std::size_t sdfBrickCount() const { return sdf_bricks_.size(); }
    const std::vector<SurfaceSample>& surfaceSamples() const { return samples_; }
    const std::vector<SurfaceSampleGroup>& surfaceGroups() const { return groups_; }
    const std::vector<SurfacePatch>& surfacePatches() const { return patches_; }
    static constexpr double reliable_band_voxels = 6.0;
    static constexpr double quantization_voxels = 0.25;
    // Explicit compatibility approximation; not a bound on SDF quantization error.
    static constexpr double speculative_normal_cone_tolerance_degrees = 5.0;

private:
    // Differential reference and malformed-field coverage live only in the
    // projection-cache test translation unit, never in the production solver.
    friend struct ProjectionCacheTestAccess;
    friend struct QueryOptimizationTestAccess;
    friend struct CollisionFieldReuseTestAccess;
    friend struct lab::StaticSplitExperiment;
    // Internal only. Called on the executor submitter, never from a job.
    CollisionShape(const BrickMap& map,CollisionFieldBuild mode,DeterministicPairExecutor& field_workers) {
        rebuild(map,mode,&field_workers);
    }
    struct RetainedFieldSource {
        const CollisionShape& before;
        IVec3 first_removed,last_removed;
    };
    // The caller proves this is the same grid with only the enclosed cells
    // removed, and owns the old immutable source for this call's lifetime.
    CollisionShape(const BrickMap& map,CollisionFieldBuild mode,const RetainedFieldSource& old) {
        rebuild(map,mode,nullptr,&old);
    }
    void rebuild(const BrickMap&,CollisionFieldBuild,DeterministicPairExecutor*,const RetainedFieldSource* old=nullptr);
    friend ContactManifold collide(const CollisionBodyView&,const CollisionBodyView&,
                                   double,NarrowphaseStats&,double,std::vector<Contact>*,
                                   const ManifoldHistory*);
    SdfQuery evaluateField(Vec3 grid_local) const;
    // Scalar value and availability only; normal/gradient are not supplied.
    // Callers requiring either must use the unchanged full evaluator.
    SdfQuery evaluateScalar(Vec3 grid_local) const;
    SdfQuery projectInside(Vec3 grid_local,const SdfQuery& raw) const;
    // Internal calls may use projection shortcuts and report different
    // work. Standalone public query accounting keeps its original contract.
    template<bool pair_work>
    SdfQuery projectFor(Vec3 grid_local,const SdfQuery& raw) const;
    struct SignedProbe {double field_value;SdfStatus status;};
    SignedProbe projectionProbe(Vec3 point,SdfQuery& result) const;
    bool hasBoundaryTile(unsigned axis,int plane,int j,int k) const;
    SdfQuery traceFirstExit(Vec3 grid_local,const SdfQuery& raw) const;
    std::optional<std::int8_t> fieldNode(IVec3 cell) const;
    void rebuildProjectionCache();
    std::size_t projectionCacheBytes() const;
    struct SdfBrick { std::array<std::int8_t,1728> values{}; };
    enum class ProjectionTileKind : std::uint8_t { Boundary, UnavailableSign };
    struct ProjectionTile { int j{},k{}; ProjectionTileKind kind{}; };
    struct ProjectionRow { int j{}; std::size_t first{},count{}; };
    struct ProjectionPlane {
        int plane{};
        std::size_t first{},count{},row_first{},row_count{};
    };
    double h_{};
    double field_spacing_{};
    std::uint64_t revision_{};
    IVec3 dimensions_{};
    IVec3 table_dimensions_{};
    IVec3 occupancy_table_dimensions_{};
    Aabb bounds_{};
    bool solid_cuboid_{}; // Checked occupancy certificate, never inferred from bounds alone.
    bool nearest_binary64_field_{}; // Round-to-nearest construction certificate.
    std::vector<std::int32_t> sdf_table_;
    std::vector<SdfBrick> sdf_bricks_;
    std::vector<SurfaceSample> samples_;
    std::vector<SurfaceSampleGroup> groups_;
    std::vector<SurfacePatch> patches_;
#if defined(VOXICS_PRP03_STENCIL_ATLAS) && VOXICS_PRP03_STENCIL_ATLAS
    std::vector<std::uint64_t> bank_;
#endif
    // Strict original order is (axis, plane, j, k), with u=(axis+1)%3 and
    // v=(axis+2)%3. Unavailable-sign entries preserve ordered query failures.
    std::array<std::vector<ProjectionTile>,3> projection_tiles_;
    std::array<std::vector<ProjectionPlane>,3> projection_planes_;
    std::array<std::vector<ProjectionRow>,3> projection_rows_;
    ProjectionCacheStats projection_cache_stats_;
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
    bool is_static{};
};

enum class ContactKind : std::uint8_t { QuantizedSdf, AnalyticTop, InfinitePlane };

struct Contact {
    Vec3 local_a{};
    Vec3 local_b{};
    Vec3 normal{}; // Unit world normal, always B -> A.
    double separation{}; // Negative means penetration.
    std::uint64_t feature_id{};
    ContactKind kind{ContactKind::QuantizedSdf};
};

struct ContactManifold {
    std::array<Contact,8> contacts{};
    std::uint8_t count{};
};

// Selection hints from the immediately preceding discovery only. The caller
// certifies the ordered body pair and both geometry revisions. No old contact
// geometry becomes a response row: the reducer can select only fresh admitted
// candidates. Old separation is unused; kind, normal, both anchors and identity
// are correspondence data. The radius must not exceed the base priority margin.
struct ManifoldHistory {
    ContactManifold previous;
    double match_distance_m{};
};

struct NarrowphaseStats {
    std::uint64_t sdf_queries{};
    std::uint64_t candidate_contacts{};
    std::uint64_t duplicate_contacts{}; // Exact geometric aliases, before priority accounting.
    std::uint64_t reduced_contacts{};
    std::uint64_t invalid_gradients{};
    std::uint64_t saturated_queries{};
    std::uint64_t outside_band_queries{};
    std::uint64_t omitted_normal_groups{};
    std::uint64_t rejected_speculative_normals{};
    std::uint64_t rejected_penetrating_normals{};
    std::uint64_t compatible_exit_recoveries{};
    std::uint64_t compatible_exit_failures{};
    std::uint64_t optimized_patches{};
    std::uint64_t patch_search_limit_hits{};
    std::uint64_t boundary_normal_queries{};
    std::uint64_t projection_probes{};
    std::uint64_t projection_face_tests{};
    std::uint64_t scalar_field_probes{};
    std::uint64_t full_field_probes{};
    std::uint64_t projection_pruned_planes{};
    std::uint64_t projection_pruned_rows{};
    std::uint64_t projection_failures{};
    std::uint64_t analytic_pairs{}; // Eligible discovery calls, including empty manifolds.
    std::uint64_t analytic_queries{}; // All plane-distance evaluations, including refresh.
    std::uint64_t analytic_refresh_queries{}; // Subset of analytic_queries.
    std::uint64_t analytic_contacts{}; // Reduced analytical rows produced by discovery.
    std::uint64_t manifold_history_buckets{}; // Reference buckets examined with nonempty history.
    std::uint64_t manifold_history_matched_hints{}; // Distinct fresh hull rows mapped one-to-one to old rows.
    std::uint64_t manifold_history_subsets{}; // Same-cardinality/class, mandatory-minimum subsets examined.
    std::uint64_t manifold_history_replacements{}; // Buckets whose selected fresh row set changes.
    std::uint64_t manifold_history_retained_rows{}; // Guarded one-to-one matches in the chosen full manifold; no impulse copied here.
    std::uint64_t manifold_history_area_rejections{}; // Candidate sets outside the declared area budget.
    std::uint64_t manifold_history_degenerate_fallbacks{}; // Reference count<4, rank<2, or area budget>=reference area.
    double max_manifold_history_area_loss_m2{}; // Accepted row-set replacements only.
    double max_manifold_history_area_budget_m2{};
    double max_manifold_history_area_loss_ratio{};
    // Peak explicitly owned helper vector capacities and fixed work arrays;
    // excludes input/raw storage and allocator bookkeeping. Count once in World.
    std::size_t manifold_history_workspace_peak_bytes{};
    std::uint64_t first_invalid_feature{};
    Vec3 first_invalid_query{};
    double first_invalid_distance{};
    SdfStatus first_invalid_status{SdfStatus::Valid};
    bool first_invalid_reverse{};
};

ContactManifold reduceContacts(const std::vector<Contact>& candidates,
                               const Transform& transform_a,
                               NarrowphaseStats& stats,
                               double priority_margin=std::numeric_limits<double>::infinity(),
                               const ManifoldHistory* history=nullptr);

// AABBs only cull queries. All response contacts come from surface samples and
// quantized SDF queries in BOTH directions. Finite sampling is not general CCD.
// Optional output copies every admitted witness before reduction, retaining its
// source-local anchor and feature ID. A valid empty result clears the output.
ContactManifold collide(const CollisionBodyView& a, const CollisionBodyView& b,
                        double margin, NarrowphaseStats& stats,
                        double priority_margin=std::numeric_limits<double>::infinity(),
                        std::vector<Contact>* candidates_out=nullptr,
                        const ManifoldHistory* history=nullptr);

// Exact top-face specialization only when a certified static solid cuboid and
// the source's whole-substep movement envelope fit the finite interior domain.
// nullopt means ineligible: use collide. An empty value is an exact empty result.
// Eligible calls copy all admitted corners before reduction, including an empty
// pool. Ineligible calls leave candidates_out untouched for the SDF fallback.
std::optional<ContactManifold> tryCollideAnalyticTop(
    const CollisionBodyView& a,const CollisionBodyView& b,double margin,
    double motion_bound_a,double motion_bound_b,NarrowphaseStats& stats,
    double priority_margin=std::numeric_limits<double>::infinity(),
    std::vector<Contact>* candidates_out=nullptr,
    const ManifoldHistory* history=nullptr);

// Keep the source corner fixed in its body's coordinates and re-evaluate the
// current plane distance/anchor. Invalid type, certificate or domain throws;
// this never silently changes a retained row to the general SDF representation.
void refreshAnalyticTopContact(Contact& contact,const CollisionBodyView& a,
                               const CollisionBodyView& b,NarrowphaseStats& stats);

// Exact static infinite half-space, with local y=0 and positive Y above.
// The plane has no voxel shape or finite-domain certificate. voxel must name
// real dynamic voxel geometry. plane_is_a chooses pair/anchor/normal ordering;
// all source points remain exposed occupied-voxel lattice corners. Discovery
// only: the solver subsequently uses stored anchors, without geometry refresh.
ContactManifold collideInfinitePlane(
    const CollisionBodyView& voxel,Transform plane_pose,bool plane_is_a,
    double margin,NarrowphaseStats& stats,
    double priority_margin=std::numeric_limits<double>::infinity(),
    const ManifoldHistory* history=nullptr);

} // namespace voxics
