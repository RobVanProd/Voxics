#pragma once

#include "voxics/math.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <vector>

namespace voxics {
namespace lab {struct RetainedFragmentGuard;}

struct Material {
    double density{2400.0}; // kg/m^3; slot zero is air and must have zero density.
};

struct RawMoments {
    double mass{};
    Vec3 first{};
    Mat3 second{}; // Sum m*r*r^T about the fixed local grid origin.
    std::uint64_t voxel_count{};
};

struct MassProperties {
    double mass{};
    double inverse_mass{};
    Vec3 center{}; // Local grid coordinates in metres, not a shifted grid origin.
    Mat3 inertia{};
    Mat3 inverse_inertia{};
};

struct BrickMapDiagnostics {
    std::uint64_t voxel_mutations{};
    std::uint64_t moment_updates{};
    std::uint64_t full_mass_scans{};
    std::uint64_t surface_voxel_tests{};
    std::uint64_t journal_copies{};
};

struct RestoreStats {
    std::size_t restored_bricks{};
    std::size_t discarded_bricks{};
    std::size_t copied_bytes{};
};

class BrickMap {
public:
    static constexpr int brick_edge = 8;
    static constexpr std::uint16_t material_mask = 0x03ff;
    static constexpr std::uint32_t empty_brick = std::numeric_limits<std::uint32_t>::max();

    explicit BrickMap(IVec3 voxel_dims = {1, 1, 1}, double voxel_size = 0.1,
                      std::vector<Material> materials = {{0.0}, {2400.0}});

    IVec3 dimensions() const { return dims_; }
    IVec3 brickDimensions() const { return brick_dims_; }
    double voxelSize() const { return h_; }
    bool inBounds(IVec3 p) const;
    bool occupied(int x, int y, int z) const;
    bool occupied(IVec3 p) const { return occupied(p.x, p.y, p.z); }
    std::uint16_t voxel(int x, int y, int z) const;
    std::uint16_t voxel(IVec3 p) const { return voxel(p.x, p.y, p.z); }
    std::uint16_t get(int x, int y, int z) const { return voxel(x, y, z); }
    std::uint16_t get(IVec3 p) const { return voxel(p); }
    bool setVoxel(int x, int y, int z, std::uint16_t packed_value);
    bool setVoxel(IVec3 p, std::uint16_t value) { return setVoxel(p.x, p.y, p.z, value); }

    const Material& material(std::uint16_t id) const;
    MassProperties massProperties() const;
    const RawMoments& rawMoments() const { return moments_; }
    const BrickMapDiagnostics& diagnostics() const { return diagnostics_; }
    std::uint64_t solidVoxelCount() const { return moments_.voxel_count; }
    std::vector<IVec3> solidVoxels() const;
    const std::vector<IVec3>& surfaceVoxels() const;
    std::vector<IVec3> allocatedBricks() const;
    std::uint64_t summaryMask(IVec3 brick_coord) const;
    std::array<std::uint64_t, 8> occupancyWords(IVec3 brick_coord) const;

    // Snapshot is a first-write preimage journal. New pool slots are discarded on reset.
    // Body transforms, contact caches, events and sleep timers belong to World snapshots.
    void captureBaseline();
    RestoreStats resetBaseline();
    bool hasBaseline() const { return has_baseline_; }
    std::size_t dirtyBrickCount() const { return dirty_ids_.size(); }
    std::size_t allocatedBrickCount() const { return occupancy_.size(); }
    std::size_t activeBrickCount() const;
    std::size_t memoryBytes() const;
    std::uint64_t revision() const { return revision_; }
    std::uint64_t stateHash() const;

private:
    friend struct lab::RetainedFragmentGuard;
    // Shared exact accumulation kernel for the native map and lab's cropped
    // validation. Keeping the same arithmetic/order is part of replay.
    static void addRawMoment(RawMoments& moments,IVec3 p,double signed_mass,double h) {
        const Vec3 center{(static_cast<double>(p.x) + 0.5) * h,
                          (static_cast<double>(p.y) + 0.5) * h,
                          (static_cast<double>(p.z) + 0.5) * h};
        moments.mass += signed_mass;
        moments.first += center * signed_mass;
        moments.second += outer(center, center) * signed_mass;
    }
    static MassProperties deriveMassProperties(const RawMoments&,double h);

    struct alignas(64) Occupancy {
        std::array<std::uint64_t, 8> words{};
    };
    static_assert(sizeof(Occupancy) == 64);
    struct BrickMetadata {
        std::uint64_t summary{};
        std::uint16_t solid_count{};
        std::uint16_t dirty_flags{};
        IVec3 coord{};
    };
    using Payload = std::array<std::uint16_t, 512>;
    struct Preimage {
        std::uint32_t slot{};
        Occupancy occupancy{};
        Payload payload{};
        Occupancy surface{};
        BrickMetadata metadata{};
    };

    std::size_t gridIndex(IVec3 b) const;
    std::uint32_t slotFor(IVec3 p) const;
    std::uint32_t allocateBrick(IVec3 b);
    void journalBeforeWrite(std::uint32_t slot);
    void updateSummary(std::uint32_t slot, IVec3 p);
    void updateSurfaceAt(IVec3 p);
    void updateMoments(IVec3 p, double signed_mass);
    std::vector<IVec3> coordinatesFromMasks(const std::vector<Occupancy>& masks) const;

    IVec3 dims_{};
    IVec3 brick_dims_{};
    double h_{};
    std::vector<Material> materials_;
    std::vector<std::uint32_t> grid_;
    std::vector<Occupancy> occupancy_;
    std::vector<Payload> payloads_;
    std::vector<BrickMetadata> metadata_;
    std::vector<Occupancy> surface_masks_;
    std::vector<std::uint8_t> dirty_;
    std::vector<std::uint32_t> dirty_ids_;
    RawMoments moments_{};
    mutable bool surface_cache_valid_{};
    mutable std::vector<IVec3> surface_cache_;
    std::uint64_t revision_{};
    BrickMapDiagnostics diagnostics_{};

    bool has_baseline_{};
    std::size_t baseline_slot_count_{};
    RawMoments baseline_moments_{};
    std::uint64_t baseline_revision_{};
    std::vector<Preimage> journal_;
};

} // namespace voxics
