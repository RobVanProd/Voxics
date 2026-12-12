#pragma once
// Build the entire library consistently. This is an execution policy, not
// a physical parameter. The ordinary build retains its original algorithms.
namespace voxics::fixed_work {
#if defined(VOXICS_PRP02_FIXED_WORK) && VOXICS_PRP02_FIXED_WORK
constexpr bool enabled=true;
#else
constexpr bool enabled=false;
#endif
#if defined(VOXICS_PRP03_IMPACT_FRONT) && VOXICS_PRP03_IMPACT_FRONT
static_assert(enabled,"The impact front is an opt-in execution policy on top of R9.");
constexpr bool impact_front=true;
#else
constexpr bool impact_front=false;
#endif
}
