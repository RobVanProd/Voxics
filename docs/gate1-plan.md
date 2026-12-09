# Gate 1 implementation and acceptance contract

The user mandate supersedes the draft roadmap. Gate 1 must pass before structural
implementation (Gate 2), graphics, map dressing, or the showcase (Gate 3).
The three supplied drafts are preserved in `docs/specs/`.

## Build and ownership

C++20, standard library only. GCC 14.2 and GNU Make 4.4.1 are available in the
execution sandbox; CMake is supplied as an alternate build but was not initially
installed there. Release uses `-O3 -DNDEBUG -ffp-contract=off`, without fast math.
One deterministic CPU thread establishes the initial baseline. This is not a
GPU benchmark or a measurement on the user's target gaming hardware.

```
include/voxics/math.hpp         double precision vector, tensor and pose math
include/voxics/brickmap.hpp     sparse 8^3 bricks, moments, dirty reset
include/voxics/collision.hpp    local quantized SDF, surface contacts, reduction
include/voxics/world.hpp        fixed tick, contact solver, islands and actions
src/                           implementations
tests/test_*.cpp               independent component regression executables
apps/gate1_bench.cpp            reproducible pile, replay and timing gate
docs/research/                  primary sources and design limitations
reports/                       raw timings, acceptance output, debug ledger
```

## Corrections established by research before implementation

* An 8^3 brick requires eight 64-bit exact occupancy words. Its additional
  64-bit summary describes 64 subcells, each containing 2^3 voxels.
* A 96-byte member layout aligned to 64 bytes occupies 128 bytes. Memory reports
  use actual allocation sizes rather than the draft's nominal header size.
* Voxel centers alone miss physical boundary contact. Exposed boundary samples
  and symmetric SDF queries are required; finite samples still do not prove
  complete edge-edge coverage.
* The SDF is distance to exposed faces of the voxel union, including neighboring
  bricks. Internal faces must never become collision surfaces. Quantization at
  h/4 with a +/-16h clamp uses signed codes -64..64.
* Neither smooth interpolation nor quantization preserves every sharp edge
  exactly. The error and invalid-query diagnostics must be visible.
* Two substeps alone cannot prevent arbitrary high-speed tunneling. Supported
  motion and speculative contacts need a stated bound; exceeding that bound
  must fail explicitly rather than silently clipping velocity.
* Snapshot/reset includes allocator identity, mass moments, body state, contact
  cache, island state, counters and queued actions. Bricks restore through a
  first-write journal, not an entire scene reload.
* Graph connectivity and a max-flow solver cannot establish bending equilibrium.
  Gate 2 needs moment balance, rotations, stiffness and analytical reactions.

## Frozen main acceptance fixture

The initial fixture uses 216 independent Tier-1 bodies, each with at least 64
occupied voxels and deterministic irregular boundary edits. Voxel edge is 0.1 m.
Bodies start in a 6 by 6 by 6 volume over one continuous voxel floor, with varied
orientation and no initial overlap. The drop region produces body-body contacts
and a multilayer pile. Material friction and restitution are explicit fixture
data. No global velocity damping, angular locking, forced settling, body deletion,
or conversion to bounding boxes is allowed.

The authoritative tick is 1/60 s. The initial solver uses two substeps, six
velocity iterations and two separate position iterations. Numerical correction
does not inject physical velocity. Any change to these values is reported.

Acceptance requires all 216 bodies sleeping by 300 ticks (5 s), no nonfinite
state, no body crossing the floor, no perpetual jitter, and complete physics
ticks below 4.5 ms. Report median, p95, p99 and maximum; timing includes broadphase,
narrowphase, both substeps, caches and islands. Active-only timing is reported
separately so sleeping frames cannot conceal expensive impact frames.

Record raw per-tick times, counts, penetration, sleep population and memory.
Require body-body contacts so a set of isolated floor drops cannot pass this gate.
An independent 15-axis separating-axis reference checks occupied voxel cubes
between dynamic bodies after each tick. It does not use SDF results or feed any
collision response back into the engine. Its cost is reported separately from
the timed engine tick. More than 0.025 m of floor, solver-reported, or independently
measured voxel penetration fails this fixture. This is a test tolerance, not a
claim that h/4 quantization bounds all trilinear spatial error. Discrete overlap
checks do not constitute a universal continuous-collision proof.
Continue for 60 ticks to test persistent sleep. Independent tests cover no-sleep
stability, perturbation wake, floor seams, thin obstacles, mass and reset.
Replay compares canonical full-state hashes on every tick using the same build.
Cross-platform bit identity is unclaimed until tested.

## Bounded debugging

The first complete implementation establishes the measured baseline. Thereafter
the root engineer owns a maximum of three distinct gate-fix attempts. Each entry
records the observed failure, hypothesis, source change and rerun metrics. Routine
compile errors/component-test development before the first gate run are not
misrepresented as measured gate fixes. If the third distinct fix still fails,
stop gate development, preserve code and the minimal reproduction, document
root-cause options, and ask the user for direction. Do not proceed to Gate 2.
