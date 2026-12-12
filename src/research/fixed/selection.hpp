#pragma once
// Build the entire library consistently. This is an execution policy, not
// a physical parameter. The ordinary build retains its original algorithms.
namespace voxics::fixed_work {
#if defined(VOXICS_PRP02_FIXED_WORK) && VOXICS_PRP02_FIXED_WORK
constexpr bool enabled=true;
#else
constexpr bool enabled=false;
#endif
}
