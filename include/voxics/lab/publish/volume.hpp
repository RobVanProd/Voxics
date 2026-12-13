#pragma once

#include "voxics/lab/publish/hierarchy.hpp"
#include "voxics/lab/publish/products.hpp"

#include <cstdint>
#include <map>

namespace voxics::lab::publish {

// A capture describes the immutable sources and the solver's decisions.
// No output faces, boxes, velocities, impulses or precomputed mass properties.
struct Layout {
    IVec3 extent; // padded x,y,z dimensions. X is fastest, then Z, then Y
    IVec3 origin; // coordinates of padded cell zero in lattice units
    double pitch;
    int tile=24;
    std::array<double,256> mass{}; // kg per occupied cell by tag. 0 is air
    int capacity() const;         // throws for invalid dimensions
};
struct Source {
    int first,length,tag,owner;
};
struct Transfer {
    int first,length,from,to;
    // 0 = fixed. Positive = rigid member. -1 is reserved for air.
    // <= -2 identifies a unique secondary recipient. Class 0..3 on
    // secondary transfers lets a host distinguish four material sinks.
    int cause{};
};
struct Event {
    std::uint64_t previous,revision;
    std::vector<Transfer> runs;
};
using Tag=std::uint8_t;
using Geometry=std::shared_ptr<const Skin<Tag>>;
using Tree=std::shared_ptr<const Hierarchy<>>;
struct Resident {
    std::vector<int> cells;
    Geometry skin;
    Tree tree;
};
struct Secondary {
    int parent,cause,count;
    double mass;
};
using Balance=std::array<std::array<int,6>,256>; // fixed, rigid, four secondary classes
struct Receipt {
    int transfers{},dirtyTiles{},dirtyMembers{};
    Totals rebuilt;
    double ownershipMs{},productsMs{},indexMs{};
};

// Single writer. Read after apply() returns and before the next mutation.
// Retain individual shared geometry and trees across revisions as needed.
// A failed event leaves the published state and revision unchanged.
class Volume {
public:
    Volume(Layout,std::span<const Source>,unsigned workers=1);
    ~Volume();
    Volume(const Volume&)=delete;
    Volume& operator=(const Volume&)=delete;
    Receipt apply(const Event&);

    const Layout& layout() const;
    std::uint64_t revision() const;
    std::span<const int> owners() const;
    std::span<const Tag> materials() const;
    const Balance& inventory() const;
    std::span<const Geometry> tiles() const;
    const Tree& fixedTree() const;
    const std::map<int,std::shared_ptr<const Resident>>& members() const;
    const std::map<int,Secondary>& secondary() const;
private:
    struct Impl;
    std::unique_ptr<Impl> impl_;
};
} // namespace voxics::lab::publish
