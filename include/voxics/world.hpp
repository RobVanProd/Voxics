#pragma once

#include "voxics/brickmap.hpp"
#include "voxics/collision.hpp"

#include <array>
#include <cstdint>
#include <compare>
#include <map>
#include <memory>
#include <vector>

namespace voxics {

class DeterministicPairExecutor;
namespace lab { struct StaticSplitExperiment; }

using BodyId = std::uint32_t;
enum class BodyKind : std::uint8_t { Voxel, InfinitePlane };

struct WorldConfig {
    double fixed_dt{1.0 / 60.0};
    unsigned substeps{4};
    unsigned velocity_iterations{4};
    unsigned position_iterations{2};
    // Execution policy only, excluded from physical state hashes.
    // Total threads include the caller; one keeps direct serial discovery.
    // Supported execution-policy range is 1..64, independent of physical state.
    unsigned narrowphase_threads{1};
    Vec3 gravity{0, -9.81, 0};
    double friction{0.6};
    double restitution{0.0};
    bool sleep_enabled{true};
    double sleep_linear_speed{0.05};
    double sleep_angular_speed{0.05};
    double sleep_quiet_time{0.4};
    // Solver tolerance is independent of quantized field sample rounding.
    // Discovery still uses the field; acceptance uses an independent SAT oracle.
    double penetration_slop_m{0.0015};
    double position_relaxation{0.25};
    double max_position_correction_m{0.005}; // Scalar separation correction per row.
    // Per-body |dx| + radius*|dtheta|, for both each virtual row and the
    // actual accumulated pose update at the end of a position sweep.
    double max_position_surface_motion_m{0.005};
    double contact_margin_voxels{0.05};
    // A bounded speculative contact domain, NOT general continuous collision.
    // Exceeding it raises CCD_BUDGET_EXCEEDED; no velocity is silently clamped.
    double max_motion_voxels_per_substep{2.0};
    // Experimental isolated infinite-plane support; inactive by default.
    bool research_floor_support{false};
    // Experimental component impulses, disabled by default. No extra geometry.
    bool research_contact_blocks{false};
    // Within that experiment, seed long loads only. Impact handling
    // is unchanged. Invalid without research_contact_blocks.
    bool research_load_horizon{false};
    // PRP-03 physics A; multiplane-root load graph and mixed witness turnover.
    // Requires both PRP-02 options. Off by default, not a timing policy.
    bool research_linked_rubble{false};
    // PRP-04: isolated sharp crossing and early patch alerts.
    // Requires linked rubble. Disabled by default.
    bool research_collision_coverage{false};
};

struct Body {
    BodyId id{};
    BodyKind kind{BodyKind::Voxel};
    // InfinitePlane uses an empty map and null shape. Its local y=0 half-space
    // is explicit geometry, not an extension of any finite voxel certificate.
    BrickMap map;
    std::shared_ptr<const CollisionShape> shape;
    Vec3 position{}; // World-space center of mass.
    Quat orientation{};
    Vec3 linear_velocity{};
    Vec3 angular_velocity{};
    bool is_static{};
    bool sleeping{};
    double sleep_timer{};
    double mass{};
    double inv_mass{};
    Vec3 local_com{};
    Mat3 inertia_local{};
    Mat3 inv_inertia_local{};

    Transform gridTransform() const;
    Mat3 worldInverseInertia() const;
};

struct ContactBlockMetrics {
    std::uint64_t impact_trials{},impact_accepts{},load_trials{},load_accepts{};
    std::uint64_t capacity{},invalid{},exhausted{},residual{};
    std::uint64_t seeded_rows{},seeded_matches{},linearizations{},impact_stages{},load_lines{};
    std::uint64_t parallel_batches{};
    std::uint64_t alert_trials{},alert_accepts{},linked_trials{},linked_accepts{},linked_rows{};
    std::size_t largest_graph_heap{},largest_alert_heap{};
    std::size_t dispatch_peak_bytes{}; // Heap slots only; excludes worker stacks.
};

struct CoverageMetrics {
    std::uint64_t searches{},unsupported{},segment_pairs{},edge_rows{},fronts{};
    // First emitted row/alert in canonical input order; zero events if
    // edge_rows and fronts are both zero. Never drives the response.
    std::uint64_t first_substep{},first_a{},first_b{},event_digest{};
};

struct StepMetrics {
    ContactBlockMetrics blocks{};
    CoverageMetrics coverage{};
    double tick_ms{};
    double broadphase_ms{};
    double narrowphase_ms{};
    double solver_ms{};
    // Actual summed pair calls across substeps; candidate_pairs below is a peak.
    std::uint64_t narrowphase_pair_calls{};
    std::uint64_t narrowphase_sdf_pair_calls{};
    std::uint64_t narrowphase_plane_pair_calls{};
    // Sum of per-pair steady-clock elapsed durations, including history lookup.
    // Under parallel execution this is service elapsed time, not CPU time.
    double narrowphase_pair_elapsed_ms{};
    std::uint64_t scalar_field_probes{}, full_field_probes{};
    std::uint64_t projection_pruned_planes{}, projection_pruned_rows{};
    std::uint64_t candidate_pairs{};
    std::uint64_t dynamic_contact_pairs{};
    std::uint64_t dynamic_impulse_pairs{};
    std::uint64_t raw_contacts{}; // Total candidates processed across geometry passes.
    std::uint64_t contacts{}; // Peak simultaneous manifold rows, not the pass sum.
    std::uint64_t geometry_refreshes{}; // Exactly one discovery per configured substep.
    // Discovery stages at most eight rows per queried pair before contact-based
    // wake closure. Broadphase-only proximity never changes a sleep flag.
    std::uint64_t contact_wake_events{};
    std::uint64_t discarded_sleeping_contact_rows{};
    std::size_t staged_manifold_peak_bytes{};
    std::uint64_t floor_support_trials{};
    std::uint64_t floor_support_admissions{};
    std::uint64_t floor_support_exits{};
    std::uint64_t floor_support_overflow{};
    unsigned narrowphase_threads{1};
    std::size_t narrowphase_executor_bytes{}; // Already included in World::memoryBytes.
    std::size_t narrowphase_task_slot_peak_bytes{}; // Parallel-only indexed results.
    // Conservative concurrent bound: min(threads,pairs) times the observed
    // per-pair history-workspace maximum in each discovery, then max over tick.
    // Not a measured simultaneous allocation; excludes other collision scratch.
    std::size_t narrowphase_history_workspace_bound_bytes{};
    // Retired Cycle 3 work counters remain visible as hard zero architecture checks.
    std::uint64_t candidate_refresh_passes{};
    std::uint64_t candidate_refresh_evaluations{};
    std::uint64_t candidate_refresh_admitted{};
    std::uint64_t candidate_refresh_contacts{};
    std::uint64_t peak_candidate_witnesses{};
    std::size_t candidate_pool_peak_bytes{};
    std::uint64_t total_contact_rows{};
    std::uint64_t position_sdf_queries{};
    std::uint64_t final_sdf_queries{}; // Must remain zero: final reporting uses fixed anchors.
    std::uint64_t position_anchor_updates{};
    std::uint64_t final_anchor_updates{};
    std::uint64_t position_correction_count{};
    std::uint64_t position_body_updates{};
    std::uint64_t position_island_scale_events{};
    double min_position_island_scale{1};
    // Row corrections occur in temporary displacement variables. Actual poses
    // update once per body/sweep; keep both paths visible and distinct.
    double max_position_correction_m{};
    double max_position_surface_motion_m{};
    double max_position_virtual_surface_motion_m{};
    double max_position_rotation_rad{};
    double max_position_linear_rate{};
    double max_position_angular_rate{};
    double max_position_virtual_linear_rate{};
    double max_position_virtual_angular_rate{};
    std::size_t position_workspace_peak_bytes{};
    // Extra transient capacities in the fixed-work research build only.
    // Old + next history, query list(s) and index; velocity geometry and
    // staged motion. Component plan / jobs are counted in blocks separately.
    std::size_t fixed_history_peak_bytes{},fixed_velocity_peak_bytes{};
    std::uint64_t final_retained_contacts{};
    std::uint64_t sdf_queries{};
    std::uint64_t duplicate_contacts{};
    std::uint64_t analytic_pairs{};
    std::uint64_t analytic_queries{}; // Direct plane distances, including refresh.
    std::uint64_t analytic_refresh_queries{}; // Subset of analytic_queries.
    std::uint64_t analytic_contacts{}; // Reduced analytical rows at discovery.
    std::uint64_t projection_probes{}; // Subset of all raw field probes.
    std::uint64_t projection_face_tests{};
    std::uint64_t projection_failures{};
    std::uint64_t optimized_patches{};
    std::uint64_t patch_search_limit_hits{};
    std::uint64_t boundary_normal_queries{};
    std::uint64_t invalid_gradients{};
    std::uint64_t saturated_queries{};
    std::uint64_t outside_band_queries{};
    std::uint64_t omitted_normal_groups{};
    std::uint64_t rejected_speculative_normals{};
    std::uint64_t rejected_penetrating_normals{};
    std::uint64_t compatible_exit_recoveries{};
    std::uint64_t compatible_exit_failures{};
    // Reduction may use guarded history only to select freshly queried rows.
    // These counters are not velocity-cache hits and never enter warm_hits.
    std::uint64_t manifold_history_buckets{};
    std::uint64_t manifold_history_matched_hints{};
    std::uint64_t manifold_history_subsets{};
    std::uint64_t manifold_history_replacements{};
    std::uint64_t manifold_history_retained_rows{};
    std::uint64_t manifold_history_area_rejections{};
    std::uint64_t manifold_history_degenerate_fallbacks{};
    double max_manifold_history_area_loss_m2{};
    double max_manifold_history_area_budget_m2{};
    double max_manifold_history_area_loss_ratio{};
    std::size_t manifold_history_workspace_peak_bytes{};
    // One-to-one matches to the immediately preceding discovered manifold.
    // Denominator is total_contact_rows, including initially cold/speculative rows.
    std::uint64_t warm_hits{};
    std::uint64_t warm_exact_hits{};
    std::uint64_t warm_geometric_hits{};
    std::uint64_t warm_dynamic_hits{};
    std::uint64_t warm_optimized_hits{};
    std::uint64_t warm_positive_impulse_hits{};
    std::uint64_t dynamic_contact_rows{};
    std::uint64_t optimized_contact_rows{};
    std::uint64_t warm_cold_no_pair{};
    std::uint64_t warm_cold_revision{};
    std::uint64_t warm_cold_separated{};
    std::uint64_t warm_cold_kind{};
    std::uint64_t warm_cold_normal{};
    std::uint64_t warm_cold_anchor{};
    std::uint64_t warm_cold_conflict{};
    double warm_max_anchor_displacement_m{};
    double warm_normal_impulse_sum{};
    std::uint64_t sleeping_bodies{};
    std::uint64_t active_bodies{};
    std::uint64_t ccd_budget_failures{};
    // Once per body/substep when actual motion exceeds its sufficient initial
    // discovery envelope. This is a diagnostic, not a general CCD certificate.
    std::uint64_t discovery_envelope_exceedances{};
    std::size_t memory_bytes{};
    // Final frozen-normal/local-anchor residual; NOT a fresh geometry maximum.
    double max_penetration{};
    double max_linear_speed{};
    double max_angular_speed{};
    double max_motion_ratio{};
    double max_actual_motion_ratio{};
    double max_discovery_envelope_ratio{};
};

class World {
public:
    explicit World(WorldConfig config = {});
    BodyId addBody(BrickMap map, Transform grid_pose, bool is_static = false,
                   Vec3 linear_velocity = {}, Vec3 angular_velocity = {});
    BodyId addStaticPlane(Transform plane_pose = {});
    const Body& body(BodyId id) const;
    const std::vector<Body>& bodies() const { return bodies_; }
    const WorldConfig& config() const { return config_; }
    std::uint64_t tick() const { return tick_; }
    // Execution policy compiled into this library, not a physics flag.
    static bool fixedWorkEnabled();
    StepMetrics step();

    void applyImpulse(BodyId id, Vec3 impulse, Vec3 world_point);
    void cutVoxel(BodyId id, IVec3 voxel);
    void scheduleImpulse(std::uint64_t at_tick, BodyId id, Vec3 impulse, Vec3 world_point);
    void scheduleCut(std::uint64_t at_tick, BodyId id, IVec3 voxel);
    void setSleepingEnabled(bool enabled);
    void captureBaseline();
    void resetBaseline();
    std::uint64_t stateHash() const;
    std::size_t memoryBytes() const;

private:
    // The focused cache-contract test accesses the same matcher used by step;
    // no synthetic contact or cache API is exposed to engine clients.
    friend struct Cycle5CacheTestAccess;
    friend struct Cycle5PositionTestAccess;
    friend struct Cycle6ParallelTestAccess;
    friend struct lab::StaticSplitExperiment;
    struct ContactKey {
        BodyId a{}, b{};
        std::uint64_t revision_a{}, revision_b{}, feature{};
        ContactKind kind{ContactKind::QuantizedSdf};
        auto operator<=>(const ContactKey&) const = default;
    };
    struct CachedImpulse {
        Vec3 normal{};
        Vec3 tangent{};
        double normal_impulse{};
        Vec3 local_a{}, local_b{};
    };
    struct CachedContact {
        ContactKey key;
        CachedImpulse impulse;
    };
    enum class CacheMiss : std::uint8_t {
        None, NoPair, Revision, Separated, Kind, Normal, Anchor, Conflict
    };
    struct CacheMatches {
        std::array<int,8> previous;
        std::array<CacheMiss,8> miss{};
        std::array<double,8> anchor_distance{};
        CacheMatches() { previous.fill(-1); }
    };
    template<class Previous>
    static CacheMatches matchContactSpan(const ContactManifold& current,
        const Previous& previous,const ContactKey& pair,double match_distance,double base_margin);
    static CacheMatches matchContactCache(const ContactManifold& current,
        const std::vector<CachedContact>& previous,const ContactKey& pair,
        double match_distance,double base_margin);
    struct PositionRowCorrection {
        Vec3 translation_a{}, translation_b{}, rotation_a{}, rotation_b{};
        double virtual_separation{}, scalar_correction{}, max_surface_motion{};
        bool active{};
    };
    static PositionRowCorrection projectPositionRow(const Body& a,const Body& b,
        const Contact& contact,const Mat3& inverse_inertia_a,const Mat3& inverse_inertia_b,
        Vec3 displacement_a,Vec3 displacement_b,Vec3 rotation_a,Vec3 rotation_b,
        double radius_a,double radius_b,const WorldConfig& config);
    struct Link {
        BodyId a{}, b{};
        auto operator<=>(const Link&) const = default;
    };
    static void validateDiscoveredPair(const Link& pair,const ContactManifold& manifold,
                                      const NarrowphaseStats& stats);
    enum class EventKind : std::uint8_t { Impulse, Cut };
    struct Event {
        std::uint64_t tick{}, sequence{};
        EventKind kind{};
        BodyId id{};
        Vec3 impulse{}, point{};
        IVec3 voxel{};
    };
    struct BodyState {
        Vec3 position{}, linear_velocity{}, angular_velocity{}, local_com{};
        Quat orientation{};
        bool is_static{}, sleeping{};
        double sleep_timer{}, mass{}, inv_mass{};
        Mat3 inertia_local{}, inv_inertia_local{};
        std::shared_ptr<const CollisionShape> shape;
        BodyKind kind{BodyKind::Voxel};
    };
    struct FloorEpoch {
        BodyId plane;
        std::uint64_t voxel_revision,plane_revision;
    };
    using FloorEpochs=std::map<BodyId,FloorEpoch>;
    struct Baseline {
        FloorEpochs floor_epochs;
        bool valid{};
        WorldConfig config;
        std::uint64_t tick{}, next_sequence{};
        std::vector<BodyState> bodies;
        std::map<ContactKey, CachedImpulse> cache;
        std::vector<Link> links;
        std::vector<Event> events;
    };

    BodyId addBodyWithFieldBuild(BrickMap map,Transform pose,bool is_static,Vec3 linear,Vec3 angular,
                                 CollisionFieldBuild field_build,
                                 std::shared_ptr<const CollisionShape> prepared={});
    Body& mutableBody(BodyId id);
    void wakeIsland(BodyId id);
    void processEvents();
    void validateFinite() const;
    WorldConfig config_;
    // Copies share execution policy, never physical state. The executor
    // serializes complete dispatches from copied Worlds. Null for one thread.
    std::shared_ptr<DeterministicPairExecutor> narrowphase_executor_;
    std::uint64_t tick_{};
    std::uint64_t next_sequence_{};
    std::vector<Body> bodies_;
    std::map<ContactKey, CachedImpulse> cache_;
    std::vector<Link> links_;
    std::vector<Event> events_;
    FloorEpochs floor_epochs_;
    Baseline baseline_;
};

} // namespace voxics
