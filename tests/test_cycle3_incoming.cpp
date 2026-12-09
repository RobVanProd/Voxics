#include "voxics/world.hpp"
#include "overlap_oracle.hpp"
#include "fixtures/cycle3_attempt1_incoming.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <iomanip>
#include <iostream>
#include <limits>
#include <stdexcept>
#include <string>
#include <vector>

using namespace voxics;

namespace {
constexpr unsigned test_ticks = 60;
constexpr double penetration_limit = .025; // Frozen Gate 1 acceptance tolerance.
constexpr BodyId no_body = std::numeric_limits<BodyId>::max();

enum class Scene { Pair5591, Pair72108, Column72 };
const char* name(Scene scene) {
    if (scene == Scene::Pair5591) return "pair55_91";
    if (scene == Scene::Pair72108) return "pair72_108";
    return "floor36_72_108";
}
void require(bool condition, const std::string& message) {
    if (!condition) throw std::runtime_error(message);
}

void requireFinite(const World& world) {
    for (const auto& body : world.bodies()) {
        require(finite(body.position) && finite(body.orientation)
                    && finite(body.linear_velocity) && finite(body.angular_velocity)
                    && finite(body.inertia_local) && finite(body.inv_inertia_local)
                    && std::isfinite(body.mass) && std::isfinite(body.inv_mass)
                    && std::isfinite(body.sleep_timer),
                "nonfinite body state");
    }
}

struct FloorMeasurement {
    double intrusion{};
    BodyId body{no_body};
    std::uint64_t covered_corners{}, outside_corners{};
};

FloorMeasurement measureFloor(const World& world) {
    // The frozen fixture has a finite, unrotated floor top at y=0, covering
    // [-1.6,5.6] in x/z. Derive source corners from occupied voxel geometry;
    // neither SDF distances nor solver contact anchors enter this measurement.
    FloorMeasurement result;
    for (const auto& body : world.bodies()) if (!body.is_static) {
        const double h = body.map.voxelSize();
        const Transform transform = body.gridTransform();
        for (const IVec3 p : body.map.solidVoxels()) {
            for (unsigned corner = 0; corner < 8; ++corner) {
                const Vec3 point = transform.apply({(p.x + (corner & 1U))*h,
                    (p.y + ((corner >> 1U) & 1U))*h, (p.z + ((corner >> 2U) & 1U))*h});
                require(finite(point), "nonfinite independent floor corner");
                if (point.x < -1.6 || point.x > 5.6 || point.z < -1.6 || point.z > 5.6) {
                    ++result.outside_corners;
                    continue;
                }
                ++result.covered_corners;
                if (-point.y > result.intrusion) {
                    result.intrusion = -point.y;
                    result.body = body.id;
                }
            }
        }
    }
    return result;
}

struct Sample {
    unsigned tick{};
    bool step_complete{}, geometry_measured{};
    VoxelOverlapStats sat;
    FloorMeasurement floor;
    double fresh_depth{};
    BodyId fresh_a{no_body}, fresh_b{no_body};
    std::uint64_t fresh_rows{};
    bool fresh_complete{};
    StepMetrics metrics;
};
struct Evidence {
    unsigned geometry_samples{}, fresh_samples{};
    double sat{}, floor{}, fresh{}, retained{}, motion{};
    unsigned sat_tick{}, floor_tick{}, fresh_tick{}, retained_tick{}, motion_tick{};
    BodyId sat_a{no_body}, sat_b{no_body}, floor_body{no_body};
    BodyId fresh_a{no_body}, fresh_b{no_body};
    std::uint64_t envelope_excesses{}, outside_corners{};
};

void printSample(const char* label, Scene scene, const Sample& sample) {
    std::cout << "cycle3_incoming " << label << " scene=" << name(scene)
              << " tick=" << sample.tick << " sat_m=";
    if (sample.geometry_measured) std::cout << sample.sat.max_overlap;
    else std::cout << "unavailable";
    std::cout << " sat_pair=" << sample.sat.max_overlap_body_a << ',' << sample.sat.max_overlap_body_b
              << " floor_intrusion_m=";
    if (sample.geometry_measured) std::cout << sample.floor.intrusion;
    else std::cout << "unavailable";
    std::cout << " floor_body=" << sample.floor.body << " fresh_depth_m=";
    if (sample.fresh_complete) std::cout << sample.fresh_depth;
    else std::cout << "unavailable";
    std::cout << " fresh_pair=" << sample.fresh_a << ',' << sample.fresh_b
              << " fresh_rows=" << sample.fresh_rows << " retained_depth_m=";
    if (sample.step_complete) std::cout << sample.metrics.max_penetration;
    else std::cout << "unavailable";
    std::cout << " step_complete=" << (sample.step_complete ? "true" : "false");
    if (sample.step_complete) {
        std::cout << " contacts=" << sample.metrics.contacts
                  << " full_discoveries=" << sample.metrics.geometry_refreshes
                  << " candidate_refresh_passes=" << sample.metrics.candidate_refresh_passes
                  << " candidate_refresh_evaluations=" << sample.metrics.candidate_refresh_evaluations
                  << " candidate_pool_peak_bytes=" << sample.metrics.candidate_pool_peak_bytes
                  << " actual_motion_voxels=" << sample.metrics.max_actual_motion_ratio
                  << " envelope_excesses=" << sample.metrics.discovery_envelope_exceedances;
    } else {
        std::cout << " contacts=unavailable full_discoveries=unavailable"
                     " candidate_refresh_passes=unavailable candidate_refresh_evaluations=unavailable"
                     " candidate_pool_peak_bytes=unavailable"
                     " actual_motion_voxels=unavailable envelope_excesses=unavailable";
    }
    std::cout << " floor_corners_outside_pad=";
    if (sample.geometry_measured) std::cout << sample.floor.outside_corners;
    else std::cout << "unavailable";
    std::cout << '\n';
}
void printEvidence(Scene scene, unsigned completed, const Evidence& e) {
    std::cout << "cycle3_incoming worst scene=" << name(scene) << " completed_ticks=" << completed
              << " geometry_measured_ticks=" << e.geometry_samples
              << " fresh_measured_ticks=" << e.fresh_samples << " max_sat_m=";
    if (e.geometry_samples) std::cout << e.sat;
    else std::cout << "unavailable";
    std::cout << " sat_tick=" << e.sat_tick
              << " sat_pair=" << e.sat_a << ',' << e.sat_b
              << " max_floor_intrusion_m=" << e.floor << " floor_tick=" << e.floor_tick
              << " floor_body=" << e.floor_body << " max_fresh_depth_m=";
    if (e.fresh_samples) std::cout << e.fresh;
    else std::cout << "unavailable";
    std::cout << " fresh_tick=" << e.fresh_tick
              << " fresh_pair=" << e.fresh_a << ',' << e.fresh_b
              << " max_retained_depth_m=" << e.retained << " retained_tick=" << e.retained_tick
              << " max_actual_motion_voxels=" << e.motion << " motion_tick=" << e.motion_tick
              << " envelope_excesses=" << e.envelope_excesses
              << " floor_corners_outside_pad=" << e.outside_corners << '\n';
}

void measureFresh(const World& world, Sample& sample) {
    // Fresh full geometry for every dynamic pair. The finite analytical floor
    // is checked independently above, not replaced by a general SDF floor query.
    for (const auto& a : world.bodies()) if (!a.is_static) {
        for (const auto& b : world.bodies()) if (!b.is_static && a.id < b.id) {
            NarrowphaseStats stats{};
            ContactManifold fresh;
            try {
                fresh = collide({a.shape.get(), a.gridTransform(), false},
                                {b.shape.get(), b.gridTransform(), false},
                                penetration_limit, stats, penetration_limit);
            } catch (const std::exception& error) {
                throw std::runtime_error("fresh pair=" + std::to_string(a.id) + ','
                    + std::to_string(b.id) + " " + error.what());
            }
            require(stats.invalid_gradients == 0 && stats.saturated_queries == 0
                        && stats.outside_band_queries == 0 && stats.projection_failures == 0,
                    "fresh geometry reports an unresolved SDF query");
            require(fresh.count <= 8, "fresh manifold exceeds unchanged eight-row cap");
            sample.fresh_rows += fresh.count;
            for (unsigned i = 0; i < fresh.count; ++i) {
                const auto& contact = fresh.contacts[i];
                require(std::isfinite(contact.separation) && finite(contact.normal)
                            && finite(contact.local_a) && finite(contact.local_b),
                        "nonfinite fresh contact");
                if (-contact.separation > sample.fresh_depth) {
                    sample.fresh_depth = -contact.separation;
                    sample.fresh_a = a.id;
                    sample.fresh_b = b.id;
                }
            }
        }
    }
    sample.fresh_complete = true;
}

bool runScene(Scene scene) {
    unsigned attempted_tick = 0, completed_ticks = 0;
    const char* stage = "initial fixture";
    Sample current;
    Evidence evidence;
    try {
        WorldConfig config;
        config.friction = .7;
        config.restitution = 0;
        require(config.fixed_dt == 1.0/60.0 && config.substeps == 4
                    && config.velocity_iterations == 4 && config.position_iterations == 2
                    && config.max_motion_voxels_per_substep == 2.0
                    && config.contact_margin_voxels == .05
                    && config.penetration_slop_m == .0015
                    && config.position_relaxation == .25
                    && config.max_position_correction_m == .005
                    && config.max_position_surface_motion_m == .005,
                "authorized Cycle 4 solver, discovery, or movement settings changed");
        World world(config);
        if (scene == Scene::Pair5591) fixtures::addCycle3Attempt1Pair5591(world);
        else if (scene == Scene::Pair72108) fixtures::addCycle3Attempt1Pair72108(world);
        else fixtures::addCycle3Attempt1Column72(world);

        requireFinite(world);
        const double initial_sat = validateDynamicOverlap(world).max_overlap;
        require(std::isfinite(initial_sat), "nonfinite initial SAT result");
        require(initial_sat <= (scene == Scene::Column72 ? penetration_limit : 1e-12),
                "frozen fixture initial independent overlap changed");
        if (scene == Scene::Column72)
            require(measureFloor(world).intrusion <= penetration_limit,
                    "frozen column initially exceeds floor tolerance");
        std::vector<std::uint64_t> revisions;
        for (const auto& body : world.bodies()) revisions.push_back(body.map.revision());
        world.captureBaseline();
        const auto initial_hash = world.stateHash();
        std::vector<std::uint64_t> hashes;
        hashes.reserve(test_ticks);

        for (attempted_tick = 1; attempted_tick <= test_ticks; ++attempted_tick) {
            stage = "World step";
            current = {};
            current.tick = attempted_tick;
            current.metrics = world.step();
            current.step_complete = true;
            completed_ticks = attempted_tick;
            requireFinite(world);
            require(current.metrics.geometry_refreshes == config.substeps,
                    "full geometry discovery count is not one per substep");
            require(current.metrics.candidate_refresh_passes == 0
                        && current.metrics.candidate_refresh_evaluations == 0
                        && current.metrics.candidate_refresh_admitted == 0
                        && current.metrics.candidate_refresh_contacts == 0
                        && current.metrics.peak_candidate_witnesses == 0
                        && current.metrics.candidate_pool_peak_bytes == 0,
                    "forbidden stored-candidate pool work or allocation occurred");
            require(current.metrics.position_sdf_queries == 0
                        && current.metrics.final_sdf_queries == 0
                        && current.metrics.analytic_refresh_queries == 0,
                    "position solving or final reporting performed geometry queries");
            if (attempted_tick == 1) {
                require(current.metrics.position_anchor_updates > 0,
                        "first contact tick did not update its fixed anchors algebraically");
            }
            require(current.metrics.ccd_budget_failures == 0
                        && std::isfinite(current.metrics.max_actual_motion_ratio)
                        && current.metrics.max_actual_motion_ratio <= 2.0,
                    "actual movement exceeds unchanged two-voxel substep budget");
            require(std::isfinite(current.metrics.max_penetration), "nonfinite retained depth");
            for (const auto& body : world.bodies())
                require(body.map.revision() == revisions[body.id], "fixture geometry revision changed without an edit");

            stage = "independent SAT and floor";
            current.sat = validateDynamicOverlap(world);
            require(std::isfinite(current.sat.max_overlap), "nonfinite independent SAT result");
            if (scene == Scene::Column72) current.floor = measureFloor(world);
            current.geometry_measured = true;
            ++evidence.geometry_samples;
            if (current.sat.max_overlap > evidence.sat) {
                evidence.sat = current.sat.max_overlap; evidence.sat_tick = attempted_tick;
                evidence.sat_a = current.sat.max_overlap_body_a; evidence.sat_b = current.sat.max_overlap_body_b;
            }
            if (current.floor.intrusion > evidence.floor) {
                evidence.floor = current.floor.intrusion; evidence.floor_tick = attempted_tick;
                evidence.floor_body = current.floor.body;
            }
            evidence.outside_corners = std::max(evidence.outside_corners, current.floor.outside_corners);
            if (current.metrics.max_penetration > evidence.retained) {
                evidence.retained = current.metrics.max_penetration; evidence.retained_tick = attempted_tick;
            }
            if (current.metrics.max_actual_motion_ratio > evidence.motion) {
                evidence.motion = current.metrics.max_actual_motion_ratio; evidence.motion_tick = attempted_tick;
            }
            evidence.envelope_excesses += current.metrics.discovery_envelope_exceedances;

            stage = "fresh full geometry";
            measureFresh(world, current); // A capacity/projection exception is a test failure.
            ++evidence.fresh_samples;
            if (current.fresh_depth > evidence.fresh) {
                evidence.fresh = current.fresh_depth; evidence.fresh_tick = attempted_tick;
                evidence.fresh_a = current.fresh_a; evidence.fresh_b = current.fresh_b;
            }
            if (attempted_tick == 1) printSample("first", scene, current);
            stage = "unchanged penetration limits";
            require(current.sat.max_overlap <= penetration_limit, "independent SAT exceeds 25 mm");
            require(current.floor.intrusion <= penetration_limit, "covered floor intrusion exceeds 25 mm");
            require(current.fresh_depth <= penetration_limit, "fresh manifold depth exceeds 25 mm");
            hashes.push_back(world.stateHash());
        }

        stage = "snapshot reset";
        world.resetBaseline();
        require(world.stateHash() == initial_hash, "snapshot reset differs from exact initial state");
        stage = "deterministic replay";
        for (attempted_tick = 1; attempted_tick <= test_ticks; ++attempted_tick) {
            world.step();
            require(world.stateHash() == hashes[attempted_tick-1], "replay differs from recorded state hash");
        }
        printEvidence(scene, completed_ticks, evidence);
        std::cout << "PASS cycle3_incoming scene=" << name(scene)
                  << " initial_sat_m=" << initial_sat << " exact_reset=true replay_hashes=60/60\n";
        return true;
    } catch (const std::exception& error) {
        printSample("failure", scene, current);
        printEvidence(scene, completed_ticks, evidence);
        std::cerr << "FAIL cycle3_incoming scene=" << name(scene) << " attempted_tick=" << attempted_tick
                  << " stage=" << stage << " error=" << error.what() << '\n';
        return false;
    }
}
} // namespace

int main() {
    std::cout << std::setprecision(17);
    unsigned failures = 0;
    for (const auto scene : {Scene::Pair5591, Scene::Pair72108, Scene::Column72})
        if (!runScene(scene)) ++failures;
    if (failures) return 1;
    std::cout << "PASS cycle3_incoming: both recorded cold pairs and four-body column, independent geometry, fixed motion/discovery budgets, exact reset and replay\n";
    return 0;
}
