#pragma once

#include <iosfwd>
#include <optional>

// Private to the optional voxics_replay executable. This is deliberately a
// small preset, not an interface for arbitrary authored structural geometry.
struct SupportReplayProgram {
    unsigned until{},capacity_b{};
    std::optional<unsigned> cut_a_tick;
};
void executeSupportReplay(const SupportReplayProgram&,unsigned threads,bool cache,std::ostream&);
