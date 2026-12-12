#pragma once

#include "voxics/math.hpp"

#include <iosfwd>
#include <optional>
#include <vector>

// Private to the optional voxics_replay executable. This is deliberately a
// set of bounded presets, not an interface for arbitrary authored structural geometry.
struct SupportReplayProgram {
    struct Edit {unsigned tick;voxics::IVec3 cell;};
    bool building{},three_story{};
    std::vector<Edit> edits;
    unsigned until{},capacity_b{};
    std::optional<unsigned> cut_a_tick;
};
void executeSupportReplay(const SupportReplayProgram&,unsigned threads,bool cache,std::ostream&);
