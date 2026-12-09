# Historical Cycle 1 report

This is the unchanged status report delivered before Cycle 2. For the current
result, see [status.md](status.md).

# Voxics baseline status — 9 December 2026

**Gate 1 is NOT QUALIFIED. Engine development is paused after the three allowed
fix attempts. Gates 2 and 3 have not started.**

The repository now contains a researched, runnable C++20 physics baseline,
automated component tests, an independent geometric reference, deterministic
replay, and measured failure evidence. It is not a playable demo or a qualified
real-time demolition engine.

The final measured engine source is
`84b4ab644d91dd43ebca0508f03793f4e71fcbb2`, on `research/gate1-baseline`.
Subsequent commits document and export that result; they do not constitute a
fourth physical fix. The full result is [fix3.json](../reports/fix3.json), with
[per-tick data](../reports/fix3.csv) and a [source/binary manifest](../reports/fix3.manifest.json).

## Final Gate 1 result

The frozen scene contains 216 irregular chunks, each with 102–115 occupied
0.1 m voxels: 23,368 dynamic voxels in total. A 48 by 4 by 48 floor uses 0.15 m
voxels. Chunks occupy six height levels, start with varied rotations and no
occupied-voxel overlap, and collide with one another. The simulation uses 60 Hz
outer ticks, two substeps, six velocity sweeps and two position sweeps. Friction
is 0.7 and restitution is zero. There is no global velocity damping, angular
locking, forced sleep, deletion of active rubble or bounding-box contact response.

| Check | Required | Final observation | Result |
|---|---:|---:|---|
| Tier-1 bodies | At least 200, at least 64 voxels each | 216, 102–115 voxels each | Pass |
| Sleeping at 5 seconds | 216 / 216 | **36 / 216 (16.7%)** | **Fail** |
| Sleeping at 6 seconds | Persistent settled pile | 48 / 216 (22.2%) | Still incomplete |
| Full physics tick | Less than 4.5 ms | Median **29.6588 ms**, P99 **56.0528 ms**, max **100.2750 ms** | **Fail** |
| Finite transforms and velocities | No NaNs/infinities | All 360 completed ticks finite | Pass in this run |
| Independent dynamic voxel overlap | At most 0.025 m in the frozen test | **0.0387238 m** | **Fail** |
| Covered-floor intrusion | At most 0.025 m | 0.0226983 m | Pass in this run |
| Complete floor crossing | None observed | None detected | Pass in this run; not general CCD proof |
| Bodies escaping the finite pad | None | Five centers outside at the end | **Fail** |
| Exact reset | Initial canonical state restored | Yes, **0.046991 ms** | Pass |
| Full replay | All per-tick hashes match | **360 / 360 bit-identical** | Pass |
| Peak simultaneous contact rows | No more than eight per body pair | 1,094 across all active pairs; pair cap enforced | Descriptive |
| Peak process resident memory | Report actual usage | **17.621 MiB** | Descriptive |

Measurements use one simulation thread on the sandbox's AMD EPYC 9V74 CPU,
GCC 14.2, and `-O3 -DNDEBUG -std=c++20 -ffp-contract=off` without fast math.
These are CPU measurements in a shared execution environment, not a benchmark
on the user's workstation and not GPU/frame-time measurements. The strict
maximum-time gate includes observed scheduling outliers; the P99 and median
also exceed the target substantially.

Timing covers the complete outer tick, including every broadphase/narrowphase
pass, both substeps, constraints, caches, island bookkeeping and telemetry.
The independent occupied-voxel validator runs outside that timer and its cost
is recorded separately. Active-phase timings are reported independently so
sleeping frames cannot conceal expensive impacts.

The 0.025 m penetration tolerance is an explicit acceptance-harness addition,
not a value supplied in the draft and not a proved bound on SDF error. It was
frozen before the measured pile runs. The user's original timing and sleeping
requirements also fail independently of this added geometry check.

## What is implemented

### Brick storage, edits and reset

`BrickMap` has a dense coarse index table and sparse 8 by 8 by 8 leaves. Each
leaf stores eight 64-bit exact occupancy words and one 64-bit summary of its
2 by 2 by 2 subcells. Occupancy, material payloads and surface masks occupy
separate arrays. A voxel edit updates local surfaces, including neighbors
across brick boundaries, rather than rescanning all interior voxels.

Raw mass, first moments and second moments update additively in O(k) for k
edits. COM and the full inertia tensor derive from those sums, including each
cube's own inertia. Tests compare heterogeneous-material results with an
independent direct integral and analytical cuboids.

Snapshots journal each existing dirty brick on its first write and discard
bricks created after the baseline. World reset also restores body transforms,
velocities, sleep state, geometry identity, warm-start impulses, contact links,
queued actions, IDs and tick counters. It reuses immutable baseline collision
representations instead of baking them again.

The final component run removed 5,000 voxels from a 262,144-voxel body in
**0.659524 ms**, including local surface updates, journaling and mass evaluation.
Restoring 64 dirty bricks copied 75,264 bytes in **0.002143 ms**. This measures
brickmap work; it does not include a collision-field rebuild.

### Collision geometry and contacts

Runtime collision uses signed 8-bit local SDF data at h/4 increments, explicitly
clamped to +/-16h. The bake measures the exposed boundary of the voxel union;
internal voxel faces do not become collision surfaces. Sparse field bricks
include two-sample halos, using 1,728 bytes per field brick rather than the
draft's 512-byte core-only estimate.

Physical exposed-face centers and boundary vertices query the opposing field
in both directions. Fourteen normal buckets and extremal selection reduce
contacts to at most eight per body pair. Response normals come from the SDF.
The source-feature normal cone only filters incompatible *speculative*
positive-distance candidates; actual penetrations bypass that filter.

The five-degree compatibility allowance is explicit and approximate. It is
not conservative for future dynamic contact and does not establish a spatial
error bound. Quantization, interpolation and finite sample coverage remain
material limitations.

### Dynamics and action sequencing

The solver uses full rotated inertia, accumulated normal impulses, a
two-dimensional Coulomb friction disk, warm starting, and separate nonlinear
position correction. Whole contact islands sleep and wake together; a shared
static floor does not merge unrelated dynamic islands.

The final candidate refreshes geometry seven times per outer tick: at each
substep start, before each position sweep, and once after all corrections.
Each position constraint also re-queries its source sample. Fresh final
contacts drive residual reporting and sleep eligibility. This repairs the
demonstrated missing-feature cases but is too costly for the gate.

The action queue uses integer ticks and stable insertion order for impulses
and voxel cuts. A 0.35-second delay maps to 21 ticks at 60 Hz. Blast propagation,
structural failure and contact-driven refracture are not implemented yet.

## Why the three attempts did not qualify

Full chronology and exact hypotheses are in the
[debugging ledger](../reports/debug-ledger.md).

| Run | Change | Completed ticks | Sleeping at end | Physics median / P99 | Maximum independent overlap |
|---|---|---:|---:|---:|---:|
| Initial | Original fixture | 0 | Not measured | Not measured | Setup rejected initial overlaps |
| Fix 1 | Rotate chunks around their centers | 229 | 0 / 216 | 14.526 / 25.530 ms | 112.516 mm |
| Fix 2 | Filter incompatible speculative normals | 261 | 4 / 216 | 8.087 / 17.780 ms | 98.475 mm |
| Fix 3 | Rediscover contacts as poses advance | 360 | 48 / 216 | 29.659 / 56.053 ms | 38.724 mm |

The fixture repair counts against the three-fix limit, even though the original
run never reached physics. No acceptance threshold changed afterward.

**First demonstrated defect: support contacts were displaced.** One body and
one tick reproduced 42.06 mm of floor penetration. Seven separated diagonal
candidates consumed slots, leaving only one vertical floor support. Fix 2
reduced that case to 0.194 mm. The latest implementation gives 0.192 mm, and
the regression is part of the automated suite.

**Second demonstrated defect: new contact features were absent.** In two
recorded cases, all old contact samples remained separated at the final poses
while different features penetrated by 50–56 mm. Refreshing only the old
normals could not discover those features. Fix 3 regenerates the manifolds.
Its two-body, one-tick regression now has 5.348 mm fresh SDF penetration and
9.913 mm independent voxel overlap, with exact reset/replay.

**Remaining defect: the collision representation and samples do not enforce
the chosen exact-voxel overlap bound.** The final worst case appears at tick
329, pair 5/41. Its actual occupied voxels overlap by about 38.724 mm while the
fresh pair SDF manifold reports only 10.339 mm. These distances describe
different geometric quantities; their difference must not be labeled a pure
quantization error. The final exported two-body case demonstrates the mismatch
without advancing the simulation. The [minimal reproduction guide](../reports/repro_remaining_overlap.md)
includes its standalone build command; the [source](../reports/repro_remaining_overlap.cpp),
[recorded output](../reports/repro_remaining_overlap.log), and
[provenance checks](../reports/final-repro-verification.json) are preserved.

The full pile also fails sleeping and timing. Forty million SDF queries across
the final run and seven geometry passes per tick explain the substantial
additional collision work; they do not identify every remaining cost or
establish a future speedup.

## Reproduce and inspect

The verified path requires GCC/Clang with C++20 and GNU Make:

```sh
make -j2
make test
make repro
python3 scripts/run_gate.py --label local-gate1
```

The last command intentionally returns nonzero while the gate is unqualified.
It preserves raw CSV, JSON, stdout and source/binary hashes. Use a new label for
each run; the evidence runner refuses to overwrite a previous manifest.

CMake files are also supplied. CMake itself was unavailable in this sandbox,
so that alternate build path has not been executed here. The source is tested
on GCC/Linux; cross-platform bit identity is unverified.

For pair exports, the existing diagnostic preserves archived reports:

```sh
make build/diagnose_gate1
./build/diagnose_gate1 329 reports/my-pair-export
```

This diagnostic is not a new acceptance fixture. It replays the same scene and
exports geometry. The individual repro programs in `reports/` isolate recorded
conditions from that scene.

## Known incomplete areas and next decision

The baseline uses deterministic single-threaded sweep broadphase rather than
the draft's dynamic BVH and job system. Collision fields rebuild for an entire
edited body, not an incremental dirty band. Empty bricks retain allocation
slots during an attempt; there is no live compactor. Final-voxel body removal
raises an explicit unsupported-operation error. General swept/rotational CCD,
structural connectivity splitting, equilibrium/failure, blasts, stress-render
buffers, Vulkan rendering and the interactive map are not implemented.

The recommended next bounded cycle would first address **conservative contact
coverage and an explicit relationship between the sampled SDF and exact voxel
geometry**. Candidate work includes surface-element contact search, a bounded
motion/CCD contract, and contact persistence that matches the current fresh
geometry reference without rebuilding everything. Then measure stable support
and sleeping, followed by performance work. Optimizing the seven-pass version
alone would leave the demonstrated geometry discrepancy unresolved.

The user's three-fix stop condition is reached. Continuing that research cycle
requires new direction; advancing to Gate 2 would violate the current gate order.
