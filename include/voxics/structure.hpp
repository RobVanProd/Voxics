#pragma once

// Gate 2 structural analysis over a BrickMap (docs/gate2-structure-protocol.md).
//
// Each 6-connected component of occupied voxels inside one macro-block is a
// rigid node with six degrees of freedom at its mass centroid. Touching voxel
// faces between two nodes form an interface of fibre springs whose integral is
// exact, so the normal traction is the Navier distribution over the actual
// voxel section (a rigid-body-spring network: Kawai 1978, Bolander and Saito
// 1998). The solve is linear static and single threaded; progressive failure
// is sequentially linear (break the single worst interface, re-solve).
//
// Read-only: nothing here changes a BrickMap or a World.

#include "voxics/brickmap.hpp"

#include <cstdint>
#include <string>
#include <vector>

namespace voxics::structure {

struct StructuralMaterial {
    double youngs{30.0e9};      // Pa
    double poisson{0.2};
    double tensile{3.0e6};      // Pa, Rankine cut-off
    double compressive{30.0e6}; // Pa
    double cohesion{3.0e6};     // Pa, Mohr-Coulomb intercept
    double friction{0.0};       // Mohr-Coulomb coefficient on compression
};

struct Config {
    int block_edge{8};                           // 2, 4 or 8 voxels
    Vec3 gravity{0.0, -9.81, 0.0};               // m/s^2
    std::vector<StructuralMaterial> materials;   // by BrickMap material id; slot 0 unused
    std::vector<IVec3> anchors;                  // voxels whose node is fixed
    int max_breaks{-1};                          // -1: until every interface holds
};

enum class Mode : std::uint8_t { None, Tension, Compression, Shear };

// Utilizations: 1 is the strength. Axial uses |N/A|, bending the largest
// corner normal traction minus N/A, shear the corner Mohr-Coulomb limit.
struct Ratios {
    double axial{};
    double bending{};
    double shear{};
    double governing{};
    Mode mode{Mode::None};
};

struct Interface {
    int a{-1}, b{-1};         // nodes; a is on the lower side along axis
    int axis{};               // 0 x, 1 y, 2 z; normal points from a to b
    double plane{};           // coordinate of the interface plane, m
    Vec3 centroid{};          // area centroid, m
    Vec3 lo{}, hi{};          // bounds of the face centres, m
    double area{};            // m^2
    std::uint32_t faces{};
    // Resultants of the traction of b relative to a, about the centroid.
    Vec3 force{}, moment{};   // N, N m
    double normal{};          // N = force . n, positive in tension
    Ratios ratios;            // latest solve while intact; at the break otherwise
    Ratios initial;           // first solve
    double initial_normal{};
    Vec3 initial_force{}, initial_moment{};
    bool broken{};
    int broken_round{-1};
};

struct Node {
    IVec3 block{};
    std::uint32_t voxels{};
    double mass{};
    Vec3 centroid{};
    bool anchored{};
    bool attached{};          // connected to an anchor at the end
    int detached_component{-1};
    Ratios ratios;            // over incident interfaces, latest
    Ratios initial;
};

struct Break {
    int interface{};
    int round{};
    Mode mode{};
    double ratio{};
};

struct Detached {
    int round{};              // 0: never supported; otherwise the break that freed it
    std::vector<int> nodes;
    std::vector<IVec3> voxels;
    double mass{};
    Vec3 centroid{};
};

struct Report {
    std::vector<Node> nodes;
    std::vector<Interface> interfaces;
    std::vector<Break> breaks;
    std::vector<Detached> detached;
    int rounds{};             // linear solves performed
    std::size_t dofs{};       // first solve
    std::size_t envelope{};   // stored factor entries, first solve
    double max_initial_ratio{};
    double max_final_ratio{};
    double max_residual{};    // max |f - K u| / max |f| over solves
    double build_ms{}, solve_ms{};
    std::string failure;      // non-empty: an explicit numerical failure
    std::uint64_t hash() const;
};

Report analyze(const BrickMap& map, const Config& config);

const char* modeName(Mode mode);

} // namespace voxics::structure
