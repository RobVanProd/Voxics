#pragma once

#include "voxics/lab/mill/site.hpp"

#include <memory>
#include <span>

namespace voxics::lab::mill {

// A quad stores two extents along the cyclic axes after normal/2.
// Even faces point outwards on the positive axis. Scar means the
// adjacent rest voxel belonged to the building before the fracture.
struct Panel {
    IVec3 origin;
    int width,height;
    int normal;
    Material material;
    bool scar;
};
struct Box { Vec3 center,half; };
struct Skin {
    std::vector<Panel> panels;
    std::vector<Box> solids;
    Aabb bounds;
    int count{};
    double mass{};
    Vec3 center{};
    Mat3 inertia{},inverse{};
    double radius{};
};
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
    std::uint64_t tick{};
    std::vector<Instance> parts;
    std::vector<Chip> chips;
    std::vector<Smoke> dust;
    double retained{},drop{};
    int loose{},awake{};
    Hit pick(Vec3 eye,Vec3 direction) const;
};

struct Metrics {
    double edit_ms{},structure_ms{},build_ms{},collision_ms{},solve_ms{},chips_ms{};
    int removed{},crushed{},shed{},released{},fractures{},bonds_failed{},bodies{},awake{},debris{};
    int fixed{},detached{},grains{},patches{},pairs{},witnesses{},rubble_hits{},impacts{};
    int substeps{},retries{},active_chips{};
    double overlap{},travel{},max_speed{},stress{},vertical_loss{};
};
struct Settings {
    unsigned workers{1};
    double strength{1};
    Vec3 gravity{0,-9.81,0};
    bool sleep{true};
};
struct Engine;

class World {
public:
    explicit World(const Site&,Settings={});
    ~World();
    void reset();
    Metrics step(Edit edit={});
    void capture(Frame&) const;
    std::uint64_t tick() const;
    std::uint64_t hash() const;
    // One owner per occupied rest cell. 0 is the structure, positive is a
    // detached rigid body, negative means empty or converted to debris.
    std::span<const int> owners() const;
private:
    const Site& site_;
    Settings settings_;
    std::unique_ptr<Engine> engine_;
};
} // namespace voxics::lab::mill
