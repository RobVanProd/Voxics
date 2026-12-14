#pragma once
// Read-only timers for the Mill support graph. Linked only into the
// diagnostic driver in place of build/mill/support.o.
#include <cstdint>
#include <thread>
#include <vector>
namespace voxics::lab::mill::probe {
struct Solve {std::uint64_t tick;int nodes,active,ground,joined,springs,iters;double ms,cg_ms,bend_ms;bool main,parallel;int cold_iters;double cold_ms;long faces;};
struct Rebuild {std::uint64_t tick;int dirty,nodes_after;double ms;};
struct Walk {std::uint64_t tick;int groups;double ms;};
struct Advance {std::uint64_t tick;int scanned,broke;double ms;};
extern std::vector<Solve> solves;extern std::vector<Rebuild> rebuilds;
extern std::vector<Walk> walks;extern std::vector<Advance> advances;
extern std::thread::id main;extern bool parallel,shadow;
}
