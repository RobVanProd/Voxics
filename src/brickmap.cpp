#include "voxics/brickmap.hpp"

#include <algorithm>
#include <bit>
#include <cmath>
#include <stdexcept>
#include <string>

namespace voxics {
namespace {
constexpr std::array<IVec3, 6> neighbors{{{1, 0, 0}, {-1, 0, 0}, {0, 1, 0},
                                       {0, -1, 0}, {0, 0, 1}, {0, 0, -1}}};
constexpr unsigned localIndex(IVec3 p) {
    return static_cast<unsigned>((p.x & 7) + 8 * (p.y & 7) + 64 * (p.z & 7));
}
constexpr IVec3 brickCoord(IVec3 p) { return {p.x / 8, p.y / 8, p.z / 8}; }
void hashWord(std::uint64_t& hash, std::uint64_t value) {
    // Canonical little-endian scalar encoding: never hash C++ padding or pointers.
    for (unsigned byte = 0; byte < 8; ++byte) {
        hash ^= (value >> (8 * byte)) & 0xff;
        hash *= 1099511628211ULL;
    }
}
void hashDouble(std::uint64_t& hash, double value) { hashWord(hash, std::bit_cast<std::uint64_t>(value)); }
} // namespace

BrickMap::BrickMap(IVec3 voxel_dims, double voxel_size, std::vector<Material> materials)
    : dims_(voxel_dims), h_(voxel_size), materials_(std::move(materials)) {
    if (dims_.x <= 0 || dims_.y <= 0 || dims_.z <= 0)
        throw std::invalid_argument("brickmap dimensions must be positive");
    if (!(h_ > 0.0) || !std::isfinite(h_))
        throw std::invalid_argument("voxel size must be finite and positive");
    if (materials_.empty() || materials_.size() > 1024 || materials_[0].density != 0.0)
        throw std::invalid_argument("material palette must contain air at index zero and at most 1024 entries");
    for (std::size_t i = 1; i < materials_.size(); ++i) {
        const double density = materials_[i].density;
        if (!(density > 0.0) || !std::isfinite(density) || !std::isfinite(density * h_ * h_ * h_))
            throw std::invalid_argument("solid material density and voxel mass must be finite and positive");
    }
    for (std::size_t axis = 0; axis < 3; ++axis)
        brick_dims_[axis] = static_cast<int>((static_cast<std::int64_t>(dims_[axis]) + 7) / 8);
    std::size_t count = 1;
    for (std::size_t axis = 0; axis < 3; ++axis) {
        const auto extent = static_cast<std::size_t>(brick_dims_[axis]);
        if (extent > std::numeric_limits<std::size_t>::max() / count)
            throw std::length_error("brick table dimensions overflow addressable memory");
        count *= extent;
    }
    grid_.assign(count, empty_brick);
}

bool BrickMap::inBounds(IVec3 p) const {
    return p.x >= 0 && p.y >= 0 && p.z >= 0 && p.x < dims_.x && p.y < dims_.y && p.z < dims_.z;
}

std::size_t BrickMap::gridIndex(IVec3 b) const {
    return static_cast<std::size_t>(b.x) + static_cast<std::size_t>(brick_dims_.x) *
        (static_cast<std::size_t>(b.y) + static_cast<std::size_t>(brick_dims_.y) * static_cast<std::size_t>(b.z));
}

std::uint32_t BrickMap::slotFor(IVec3 p) const {
    if (!inBounds(p)) return empty_brick;
    return grid_[gridIndex(brickCoord(p))];
}

bool BrickMap::occupied(int x, int y, int z) const {
    const IVec3 p{x, y, z};
    const std::uint32_t slot = slotFor(p);
    if (slot == empty_brick) return false;
    const unsigned index = localIndex(p);
    return (occupancy_[slot].words[index >> 6] & (std::uint64_t{1} << (index & 63))) != 0;
}

std::uint16_t BrickMap::voxel(int x, int y, int z) const {
    const IVec3 p{x, y, z};
    const std::uint32_t slot = slotFor(p);
    if (slot == empty_brick) return 0;
    return payloads_[slot][localIndex(p)];
}

const Material& BrickMap::material(std::uint16_t id) const {
    if (id >= materials_.size()) throw std::out_of_range("material id outside palette");
    return materials_[id];
}

std::uint32_t BrickMap::allocateBrick(IVec3 b) {
    if (occupancy_.size() >= empty_brick) throw std::length_error("brick pool exhausted 32-bit indices");
    const auto slot = static_cast<std::uint32_t>(occupancy_.size());
    occupancy_.emplace_back();
    payloads_.emplace_back();
    metadata_.push_back({0, 0, 0, b});
    surface_masks_.emplace_back();
    dirty_.push_back(0);
    grid_[gridIndex(b)] = slot;
    return slot;
}

void BrickMap::journalBeforeWrite(std::uint32_t slot) {
    if (dirty_[slot]) return;
    if (has_baseline_ && slot < baseline_slot_count_) {
        journal_.push_back({slot, occupancy_[slot], payloads_[slot], surface_masks_[slot], metadata_[slot]});
        ++diagnostics_.journal_copies;
    }
    dirty_[slot] = 1;
    dirty_ids_.push_back(slot);
}

void BrickMap::updateSummary(std::uint32_t slot, IVec3 p) {
    const int x0 = (p.x & 7) & ~1;
    const int y0 = (p.y & 7) & ~1;
    const int z0 = (p.z & 7) & ~1;
    const unsigned group = static_cast<unsigned>(x0 / 2 + 4 * (y0 / 2) + 16 * (z0 / 2));
    bool any = false;
    for (int z = z0; z < z0 + 2; ++z)
        for (int y = y0; y < y0 + 2; ++y)
            for (int x = x0; x < x0 + 2; ++x) {
                const unsigned index = static_cast<unsigned>(x + 8 * y + 64 * z);
                any |= (occupancy_[slot].words[index >> 6] & (std::uint64_t{1} << (index & 63))) != 0;
            }
    if (any) metadata_[slot].summary |= std::uint64_t{1} << group;
    else metadata_[slot].summary &= ~(std::uint64_t{1} << group);
}

void BrickMap::updateSurfaceAt(IVec3 p) {
    const std::uint32_t slot = slotFor(p);
    if (slot == empty_brick) return;
    ++diagnostics_.surface_voxel_tests;
    bool surface = false;
    if (occupied(p)) {
        for (IVec3 offset : neighbors) {
            if (!occupied(p + offset)) { surface = true; break; }
        }
    }
    // Neighbor surface masks are part of the first-write journal as well.
    journalBeforeWrite(slot);
    metadata_[slot].dirty_flags |= 2; // SDF dependency changed.
    const unsigned index = localIndex(p);
    const std::uint64_t bit = std::uint64_t{1} << (index & 63);
    if (surface) surface_masks_[slot].words[index >> 6] |= bit;
    else surface_masks_[slot].words[index >> 6] &= ~bit;
}

void BrickMap::updateMoments(IVec3 p, double signed_mass) {
    const Vec3 center{(static_cast<double>(p.x) + 0.5) * h_,
                      (static_cast<double>(p.y) + 0.5) * h_,
                      (static_cast<double>(p.z) + 0.5) * h_};
    moments_.mass += signed_mass;
    moments_.first += center * signed_mass;
    moments_.second += outer(center, center) * signed_mass;
    ++diagnostics_.moment_updates;
}

bool BrickMap::setVoxel(int x, int y, int z, std::uint16_t packed_value) {
    const IVec3 p{x, y, z};
    if (!inBounds(p)) throw std::out_of_range("voxel edit outside brickmap");
    const auto new_id = static_cast<std::uint16_t>(packed_value & material_mask);
    if (new_id == 0 && packed_value != 0)
        throw std::invalid_argument("air must have canonical zero payload");
    (void)material(new_id);
    std::uint32_t slot = slotFor(p);
    const unsigned index = localIndex(p);
    const std::uint16_t old_value = slot == empty_brick ? 0 : payloads_[slot][index];
    if (old_value == packed_value) return false;
    if (slot == empty_brick) slot = allocateBrick(brickCoord(p));
    journalBeforeWrite(slot);
    const auto old_id = static_cast<std::uint16_t>(old_value & material_mask);
    const bool was_solid = old_id != 0;
    const bool now_solid = new_id != 0;
    const std::uint64_t bit = std::uint64_t{1} << (index & 63);
    if (now_solid) occupancy_[slot].words[index >> 6] |= bit;
    else occupancy_[slot].words[index >> 6] &= ~bit;
    payloads_[slot][index] = packed_value;
    if (!was_solid && now_solid) { ++metadata_[slot].solid_count; ++moments_.voxel_count; }
    if (was_solid && !now_solid) { --metadata_[slot].solid_count; --moments_.voxel_count; }
    const double delta_mass = (materials_[new_id].density - materials_[old_id].density) * h_ * h_ * h_;
    if (delta_mass != 0.0) updateMoments(p, delta_mass);
    if (moments_.voxel_count == 0) moments_ = {}; // The exact empty set has exactly zero moments.
    metadata_[slot].dirty_flags |= 7; // Geometry upload, SDF and future structural graph.
    updateSummary(slot, p);
    if (was_solid != now_solid) {
        updateSurfaceAt(p);
        for (IVec3 offset : neighbors) updateSurfaceAt(p + offset);
        surface_cache_valid_ = false;
    }
    ++revision_;
    ++diagnostics_.voxel_mutations;
    return true;
}

MassProperties BrickMap::massProperties() const {
    MassProperties result;
    if (moments_.voxel_count == 0) return result;
    if (!(moments_.mass > 0.0) || !std::isfinite(moments_.mass))
        throw std::domain_error("nonpositive/nonfinite mass on occupied brickmap");
    result.mass = moments_.mass;
    result.inverse_mass = 1.0 / result.mass;
    result.center = moments_.first / result.mass;
    const Mat3 shifted = moments_.second - outer(result.center, result.center) * result.mass;
    result.inertia = Mat3::identity() * (trace(shifted) + result.mass * h_ * h_ / 6.0) - shifted;
    // A solid cube has positive inertia in all axes; a bad determinant is a real error.
    if (!(determinant(result.inertia) > 0.0) || !finite(result.inertia))
        throw std::domain_error("mass moments produced nonpositive/nonfinite inertia");
    result.inverse_inertia = inverse(result.inertia);
    return result;
}

std::vector<IVec3> BrickMap::coordinatesFromMasks(const std::vector<Occupancy>& masks) const {
    std::vector<IVec3> coordinates;
    for (std::size_t slot = 0; slot < masks.size(); ++slot) {
        const IVec3 b = metadata_[slot].coord;
        for (unsigned word = 0; word < 8; ++word) {
            std::uint64_t remaining = masks[slot].words[word];
            while (remaining) {
                const unsigned bit = static_cast<unsigned>(std::countr_zero(remaining));
                coordinates.push_back({8 * b.x + static_cast<int>(bit & 7),
                                       8 * b.y + static_cast<int>(bit >> 3),
                                       8 * b.z + static_cast<int>(word)});
                remaining &= remaining - 1;
            }
        }
    }
    // Creation order must not determine contact order after edits or replay.
    std::sort(coordinates.begin(), coordinates.end(), [](IVec3 a, IVec3 b) {
        if (a.z != b.z) return a.z < b.z;
        if (a.y != b.y) return a.y < b.y;
        return a.x < b.x;
    });
    return coordinates;
}

std::vector<IVec3> BrickMap::solidVoxels() const { return coordinatesFromMasks(occupancy_); }

const std::vector<IVec3>& BrickMap::surfaceVoxels() const {
    if (!surface_cache_valid_) {
        surface_cache_ = coordinatesFromMasks(surface_masks_);
        surface_cache_valid_ = true;
    }
    return surface_cache_;
}

std::vector<IVec3> BrickMap::allocatedBricks() const {
    std::vector<IVec3> coordinates;
    coordinates.reserve(metadata_.size());
    for (const BrickMetadata& meta : metadata_) coordinates.push_back(meta.coord);
    std::sort(coordinates.begin(), coordinates.end(), [](IVec3 a, IVec3 b) {
        if (a.z != b.z) return a.z < b.z;
        if (a.y != b.y) return a.y < b.y;
        return a.x < b.x;
    });
    return coordinates;
}

std::uint64_t BrickMap::summaryMask(IVec3 b) const {
    if (b.x < 0 || b.y < 0 || b.z < 0 || b.x >= brick_dims_.x || b.y >= brick_dims_.y || b.z >= brick_dims_.z)
        return 0;
    const std::uint32_t slot = grid_[gridIndex(b)];
    return slot == empty_brick ? 0 : metadata_[slot].summary;
}

std::array<std::uint64_t, 8> BrickMap::occupancyWords(IVec3 b) const {
    if (b.x < 0 || b.y < 0 || b.z < 0 || b.x >= brick_dims_.x || b.y >= brick_dims_.y || b.z >= brick_dims_.z)
        return {};
    const std::uint32_t slot = grid_[gridIndex(b)];
    return slot == empty_brick ? std::array<std::uint64_t, 8>{} : occupancy_[slot].words;
}

void BrickMap::captureBaseline() {
    has_baseline_ = true;
    baseline_slot_count_ = occupancy_.size();
    baseline_moments_ = moments_;
    baseline_revision_ = revision_;
    journal_.clear();
    dirty_ids_.clear();
    std::fill(dirty_.begin(), dirty_.end(), 0);
    for (BrickMetadata& meta : metadata_) meta.dirty_flags = 0;
}

RestoreStats BrickMap::resetBaseline() {
    if (!has_baseline_) throw std::logic_error("resetBaseline requires captureBaseline");
    RestoreStats result;
    result.restored_bricks = journal_.size();
    result.discarded_bricks = occupancy_.size() - baseline_slot_count_;
    result.copied_bytes = journal_.size() * (sizeof(Occupancy) * 2 + sizeof(Payload) + sizeof(BrickMetadata));
    for (const Preimage& before : journal_) {
        occupancy_[before.slot] = before.occupancy;
        payloads_[before.slot] = before.payload;
        metadata_[before.slot] = before.metadata;
        surface_masks_[before.slot] = before.surface;
    }
    for (std::size_t slot = baseline_slot_count_; slot < metadata_.size(); ++slot)
        grid_[gridIndex(metadata_[slot].coord)] = empty_brick;
    occupancy_.resize(baseline_slot_count_);
    payloads_.resize(baseline_slot_count_);
    metadata_.resize(baseline_slot_count_);
    surface_masks_.resize(baseline_slot_count_);
    dirty_.resize(baseline_slot_count_);
    for (std::uint32_t slot : dirty_ids_)
        if (slot < dirty_.size()) dirty_[slot] = 0;
    dirty_ids_.clear();
    journal_.clear();
    moments_ = baseline_moments_;
    revision_ = baseline_revision_;
    surface_cache_valid_ = false;
    return result;
}

std::size_t BrickMap::activeBrickCount() const {
    return static_cast<std::size_t>(std::count_if(metadata_.begin(), metadata_.end(),
        [](const BrickMetadata& meta) { return meta.solid_count != 0; }));
}

std::size_t BrickMap::memoryBytes() const {
    return sizeof(*this) + grid_.capacity() * sizeof(std::uint32_t) +
        occupancy_.capacity() * sizeof(Occupancy) + payloads_.capacity() * sizeof(Payload) +
        metadata_.capacity() * sizeof(BrickMetadata) + surface_masks_.capacity() * sizeof(Occupancy) +
        materials_.capacity() * sizeof(Material) + dirty_.capacity() * sizeof(std::uint8_t) +
        dirty_ids_.capacity() * sizeof(std::uint32_t) + journal_.capacity() * sizeof(Preimage) +
        surface_cache_.capacity() * sizeof(IVec3);
}

std::uint64_t BrickMap::stateHash() const {
    std::uint64_t hash = 14695981039346656037ULL;
    hashWord(hash, static_cast<std::uint64_t>(dims_.x));
    hashWord(hash, static_cast<std::uint64_t>(dims_.y));
    hashWord(hash, static_cast<std::uint64_t>(dims_.z));
    hashDouble(hash, h_);
    hashWord(hash, revision_);
    hashWord(hash, materials_.size());
    for (Material m : materials_) hashDouble(hash, m.density);
    for (std::uint32_t slot : grid_) hashWord(hash, slot);
    for (std::size_t slot = 0; slot < occupancy_.size(); ++slot) {
        for (std::uint64_t bits : occupancy_[slot].words) hashWord(hash, bits);
        for (std::uint16_t value : payloads_[slot]) hashWord(hash, value);
        for (std::uint64_t bits : surface_masks_[slot].words) hashWord(hash, bits);
        hashWord(hash, metadata_[slot].summary);
        hashWord(hash, metadata_[slot].solid_count);
        hashWord(hash, metadata_[slot].dirty_flags);
    }
    hashDouble(hash, moments_.mass);
    for (std::size_t axis = 0; axis < 3; ++axis) hashDouble(hash, moments_.first[axis]);
    for (double component : moments_.second.a) hashDouble(hash, component);
    hashWord(hash, moments_.voxel_count);
    return hash;
}

} // namespace voxics
