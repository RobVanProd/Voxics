# Frozen experiment: independent collision fields before serial native application

Base `095805a2d8e9825efb6d8da8248b496c46c110c5`. Measure the
already verified same-tick native support batch. Only abstract voxel
game pieces; no default change, new fracture, scene/UI, general
structure, weapon, or historical timing-gate work.

## Ownership and scope

The existing deterministic executor accepts one synchronous batch
of indexed jobs, with the caller included in the configured total
workers. Its failure contract drains parallel work before rethrowing
the earliest failing index. The caller of the native World still
owns all graph decisions, topology, body IDs, wake/contact updates,
journal state, rollback and the single stock physics step.

Try preparing only the field builds: begin from already verified
disjoint-source batch choices, serially build owned retained and
child BrickMaps in canonical source/island order, and prepare
immutable collision shapes in predetermined slots before applying
any chosen edit. Each job must read only its **own** map; even a
const BrickMap can update its surface cache. No job may touch the
native World, share a map cache, append an ID, change topology,
or recursively dispatch. Drain all jobs before canonical serial
apply. Preserve the outer native transaction and existing error
semantics; a failure before or after preparation cannot commit
caller state. Keep the original/one-worker policies reachable.
Use a bounded number of slots (at most six ownership fragments
per one-cell cut, at most eight source requests).

## Frozen comparison

Pin both measured policies to the same allowed four-CPU set,
configured four total native workers for both (executor creation
and authored setup outside the clock). Use the optional exact
halo+bounds field builder in both policies. Test/referee geometry,
capacities and graph decisions must remain fixed. In each of a
22-cell reference puzzle and a substantially larger synthetic
jagged/holed token puzzle, run no, single and double release
controls by capacity only, from exactly the same already-edited
native boundary at tick 20. Warm both modes, alternate their
within-case order, and retain at least 12 timed pairs per case.
Record actual jobs, release/physics decisions, exact output hashes
and medians/P95. Do not infer frame-rate, real machine scaling,
or guaranteed tails from this cloud experiment. No-release does
zero field jobs; its microsecond relative ratios are not speedups.

Require exact signed-field bytes and projection certificates,
canonical child IDs and full native output hashes, one shared
stock step, identical previous single/batch/staggered/replay
tapes, reverse request/rollback and one/four-worker equality.
Verify supported staged failures cannot alter caller state or
leave unusable executor state. Diagnostic worker assignment may
be observed outside the simulation, never persisted in state.

Publish a bounded opt-in implementation only if both the normal
and larger **double-release** cases show at least a 15% median
paired benefit, with identical single-release/no-release controls
and no convincing correctness/atomicity defect. A single case
slower or high tails must be reported plainly. If pinning/ownership
or contention makes the result unreliable, preserve the measured
blocker and leave the published runtime unchanged.
