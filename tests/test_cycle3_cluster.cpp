#include "voxics/world.hpp"
#include "overlap_oracle.hpp"
#include "fixtures/cycle3_incoming_pair.hpp"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <iomanip>
#include <iostream>
#include <stdexcept>
#include <string>
#include <vector>

using namespace voxics;

namespace {
constexpr double penetration_limit = .025; // Unchanged Gate 1 acceptance limit.
constexpr unsigned replay_ticks = 60;

void require(bool condition, const std::string& message) {
    if (!condition) throw std::runtime_error(message);
}

void requireFinite(const World& world, unsigned tick) {
    for (const auto& body : world.bodies()) {
        require(finite(body.position) && finite(body.orientation)
                    && finite(body.linear_velocity) && finite(body.angular_velocity)
                    && finite(body.inertia_local) && finite(body.inv_inertia_local)
                    && std::isfinite(body.mass) && std::isfinite(body.inv_mass),
                "nonfinite body state at tick " + std::to_string(tick));
    }
}

void incomingPair() {
    // Exact Cycle 2 tick-36 geometry and motion for original bodies 156/192.
    // This is a dynamic cold-cache reproduction, with no imported constraints,
    // floor, or surrounding load. Frozen 95100ae starts at zero SAT overlap and
    // reaches 38.228603 mm SAT / 45.909657 mm fresh depth in its first tick.
    WorldConfig config;
    config.friction = .7;
    config.restitution = 0;
    World world(config);
    const auto [id_a, id_b] = fixtures::addCycle3IncomingPair(world);
    requireFinite(world, 0);
    const double initial_overlap = validateDynamicOverlap(world).max_overlap;
    require(std::isfinite(initial_overlap) && initial_overlap <= 1e-12,
            "captured incoming pair must begin without occupied-voxel overlap");
    world.captureBaseline();
    const auto initial_hash = world.stateHash();

    std::vector<std::uint64_t> replay_hashes;
    replay_hashes.reserve(replay_ticks);
    double maximum_sat = 0, maximum_fresh = 0, maximum_retained = 0;
    double maximum_motion = 0;
    std::uint64_t envelope_excesses = 0;
    for (unsigned tick = 1; tick <= replay_ticks; ++tick) {
        const auto metrics = world.step();
        requireFinite(world, tick);
        const double overlap = validateDynamicOverlap(world).max_overlap;
        const Body& a = world.body(id_a);
        const Body& b = world.body(id_b);
        NarrowphaseStats stats{};
        const auto fresh = collide({a.shape.get(), a.gridTransform()},
                                   {b.shape.get(), b.gridTransform()},
                                   penetration_limit, stats);
        double fresh_depth = 0;
        for (unsigned i = 0; i < fresh.count; ++i) {
            const auto& contact = fresh.contacts[i];
            require(std::isfinite(contact.separation) && finite(contact.normal),
                    "nonfinite fresh contact at tick " + std::to_string(tick));
            fresh_depth = std::max(fresh_depth, -contact.separation);
        }
        maximum_sat = std::max(maximum_sat, overlap);
        maximum_fresh = std::max(maximum_fresh, fresh_depth);
        maximum_retained = std::max(maximum_retained, metrics.max_penetration);
        maximum_motion = std::max(maximum_motion, metrics.max_actual_motion_ratio);
        envelope_excesses += metrics.discovery_envelope_exceedances;
        const bool acceptable = std::isfinite(overlap) && overlap <= penetration_limit
                             && fresh_depth <= penetration_limit
                             && std::isfinite(metrics.max_penetration);
        if (tick == 1 || tick == replay_ticks || !acceptable) {
            std::cout << std::setprecision(17)
                      << "cycle3_incoming_pair tick=" << tick
                      << " initial_sat_m=" << initial_overlap
                      << " sat_m=" << overlap
                      << " fresh_depth_m=" << fresh_depth
                      << " retained_depth_m=" << metrics.max_penetration
                      << " fresh_contacts=" << unsigned(fresh.count)
                      << " actual_motion_voxels=" << metrics.max_actual_motion_ratio
                      << " envelope_excesses=" << metrics.discovery_envelope_exceedances
                      << '\n';
        }
        require(acceptable,
                "incoming pair exceeds unchanged 25 mm SAT/fresh limit at tick "
                    + std::to_string(tick));
        replay_hashes.push_back(world.stateHash());
    }

    world.resetBaseline();
    require(world.stateHash() == initial_hash, "incoming pair reset restores exact initial state");
    for (unsigned tick = 1; tick <= replay_ticks; ++tick) {
        world.step();
        require(world.stateHash() == replay_hashes[tick - 1],
                "incoming pair replay differs at tick " + std::to_string(tick));
    }
    std::cout << "cycle3_incoming_pair max_sat_m=" << maximum_sat
              << " max_fresh_depth_m=" << maximum_fresh
              << " max_retained_depth_m=" << maximum_retained
              << " max_actual_motion_voxels=" << maximum_motion
              << " envelope_excesses=" << envelope_excesses
              << " exact_reset=true replay_hashes=" << replay_ticks << '/' << replay_ticks
              << '\n';
}
} // namespace

int main() {
    try {
        incomingPair();
        std::cout << "PASS cycle3_cluster: captured incoming pair, independent SAT, fresh contacts, finite state, exact reset/replay\n";
        return 0;
    } catch (const std::exception& e) {
        std::cerr << "FAIL cycle3_cluster: " << e.what() << '\n';
        return 1;
    }
}
