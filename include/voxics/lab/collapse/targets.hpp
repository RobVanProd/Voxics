#pragma once

#include "voxics/lab/collapse/building.hpp"

namespace voxics::lab::collapse {
// Shortcuts are just selectors for existing pieces. A mouse cut on the
// same piece goes through exactly the same Simulation::step path.
enum class Target { None, Pier, Bay, Trim, Corner };
inline int target(const Building& b,Target t) {
    switch(t) {
    case Target::Pier:   return b.cells[node(2,1,0)].pier;
    case Target::Bay:    return b.cells[node(0,1,2)].slab;
    case Target::Trim:   return b.cells[node(3,1,3)].trim;
    case Target::Corner: return b.cells[node(0,1,0)].slab;
    default:             return -1;
    }
}
} // namespace voxics::lab::collapse
