#pragma once

#include "voxics/lab/mill/material.hpp"

#include "voxics/lab/publish/geometry.hpp"

#include <functional>
#include <memory>
#include <span>

namespace voxics::lab::mill {

using Panel=publish::Panel<Material>;
using Box=publish::Box;
using Skin=publish::Skin<Material>;
struct Instance {
    int id;
    std::shared_ptr<const Skin> skin;
    Transform pose; // intact building coordinates -> world
    bool sleeping;
};
struct Edit {
    Vec3 point{},normal{};
    double radius{};
};
struct Hit {
    bool valid{};
    int id{};
    Vec3 point{},normal{};
    Material material{};
    Edit brush(double radius) const {return valid?Edit{point,normal,radius}:Edit{};}
};
struct Chip {
    Vec3 position;
    Quat rotation;
    Vec3 half;
    Material material;
    unsigned seed;
};
struct Smoke {
    Vec3 position;
    double size,opacity;
    unsigned seed;
};
struct Frame {
    std::uint64_t tick{};     // published step
    std::uint64_t poseTick{}; // completed integrations
    std::uint64_t revision{}; // tick of last material change
    std::vector<Instance> parts;
    std::vector<Chip> chips;
    std::vector<Smoke> dust;
    Inventory inventory{};
    double retained{},drop{};
    int loose{},awake{};
    Hit pick(Vec3 eye,Vec3 direction) const;
};

// Optional synchronous handoff on the stepping thread. The frame holds
// the new material and the poses at which integration starts. Readers
// wait for ready(). Do not reenter the stepping world.
struct Publication {
    Frame& frame;
    std::function<void()> ready;
    double snapshotMs{};
    // Optional early handoff of frame.chips alone. This immutable span
    // may be projected while the rest of the SAME frame is being built.
    std::function<void()> chipsReady{};
    // Optional renderer-only barrier. The entire snapshot is immutable
    // now. Projecting into private buffers may overlap the collision
    // index build. Display and capture output still wait for ready().
    std::function<void()> surfacesReady{};
};

struct Metrics {
    double edit_ms{},structure_ms{},build_ms{},collision_ms{},solve_ms{},chips_ms{};
    // Cumulative from step entry, through ownership and all new shapes
    // respectively. ready_ms includes building collision hierarchies.
    double ownership_ms{},ready_ms{},tree_ms{},tree_caller_cpu_ms{-1};
    double surfaces_ms{}; // optional time to start private projection
    // Private preparation near the end of this step is charged to this
    // step. Reuse is counted only on the subsequent live publication.
    double prepare_ms{};
    int prepared_cells{},reused_cells{};
    int transfers{},rebuilt_cells{},rebuilt_tiles{},new_boxes{},new_panels{};
    int removed{},crushed{},shed{},released{},fractures{},bonds_failed{},bodies{},awake{},debris{};
    int fixed{},detached{},grains{},patches{},pairs{},witnesses{},rubble_hits{},impacts{};
    int substeps{},retries{},active_chips{};
    int shattered{}; // glass cells converted to shards this step
    double overlap{},travel{},max_speed{},stress{},vertical_loss{};
};
struct Settings {
    unsigned workers{1};
    double strength{1};
    Vec3 gravity{0,-9.81,0};
    bool sleep{true};
    bool prepareReleases{true};
    // Brittle glass (docs/research/mill-glass.md): a pane fails as a whole
    // on a tool cut, on any counted impact of the body that carries it, or
    // when debris strikes standing material within 0.5 m, and breaks into
    // shards about two cells across. Off by default: the demonstration
    // take's collapse check and the archived hashes assume the old rule.
    bool brittleGlass{false};
};
struct Engine;

class World {
public:
    explicit World(const Site&,Settings={});
    ~World();
    void reset();
    Metrics step(Edit edit={},Publication* publication=nullptr);
    void capture(Frame&) const;
    std::uint64_t tick() const;
    std::uint64_t hash() const;
    // One owner per occupied rest cell. 0 is the structure, positive is a
    // detached rigid body, negative means empty or converted to debris.
    std::span<const int> owners() const;
    // The complementary relation for every cell outside the rigid solver.
    // Indices are stable until reset. Read spans before advancing again.
    std::span<const Contribution> contributions() const;
    Fragment fragment(std::size_t chip) const;
    const Inventory& inventory() const;
private:
    const Site& site_;
    Settings settings_;
    std::unique_ptr<Engine> engine_;
};
} // namespace voxics::lab::mill
