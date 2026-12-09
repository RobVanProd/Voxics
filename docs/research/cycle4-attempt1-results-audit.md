# Cycle 4 Attempt 1: independent report audit

Audit date: 2026-12-09. This audit reads saved reports and frozen source. It does not run another simulation or change engine code.

## Verdict

**Gate 1 still fails geometry, sleeping, and time.** The infinite-floor fixture, complete execution, exact reset/replay, bounded correction rows, and one-discovery architecture pass their recorded checks. The results do not support treating the remaining gap as a threading problem alone.

## Evidence and provenance

The measured source is commit `49cec93cf706625f66e5d4b007020b1d49ae5080`. Inputs are:

- `reports/cycle4-attempt1-gate1.csv`, `.json`, `.manifest.json`, and `.log`.
- `reports/cycle4-attempt1-suite.json`, `.log`, and all 16 check manifests.
- Frozen `apps/gate1_bench.cpp`, `src/world.cpp`, `src/plane.cpp`, and `tests/overlap_oracle.hpp` at that commit.

All 32 source hashes in the benchmark manifest match the corresponding Git blobs. All 16 test manifests report the same commit, match those 32 source hashes, and record exit code zero. The suite records 16/16 passing programs. Its source hashes also contain diagnostic/script files; the 32 shared files are the benchmark's complete include/source/test/app manifest, not a claim that every manifest entry is a committed source file.

The benchmark records GCC 14.2.0, `-O3 -DNDEBUG -std=c++20 -Wall -Wextra -Wpedantic -ffp-contract=off`, one simulation thread, and an AMD EPYC 9V74. Its binary SHA-256 is `910f2ef0d3e8ca09e28923e08615879fec68317e69908220ff81b2c02031b97f`. The manifest's nonzero exit code agrees with the failed gate rather than indicating an interrupted run.

## Independently recomputed report checks

The CSV contains exactly 360 rows, ticks 1 through 360 in order, and 360 unique state hashes. Every numeric cell is finite. All 19 checked cumulative integer counters reproduce their summary totals. Physics, narrowphase, and oracle sums, timing statistics, peak depths and their attributions, sleeping counts, and per-row correction caps reproduce the JSON results.

| Check | Saved measurement | Assessment |
| --- | ---: | --- |
| Completed ticks | 360/360, no fault | Pass |
| Exact initial reset | `true`; 0.059750 ms | Pass in recorded execution |
| Forward/replay hash comparisons | 360/360; first mismatch -1 | Pass in recorded execution |
| Physics median / P99 / maximum | 411.238535 / 474.797819 / 729.904341 ms | Fail below-4.5-ms requirement |
| Physics total / narrowphase total | 136572.639068 / 134314.824084 ms | 98.3468028447% narrowphase |
| Maximum independent SAT depth | 32.4602721507284 mm, tick 339, bodies 64/100 | Fail 25 mm limit |
| Maximum occupied-corner floor intrusion | 14.691420656744694 mm, tick 332, body 25 | Within 25 mm limit |
| Maximum stored-anchor residual | 19.67403131896658 mm, tick 354 | Not an independent geometry bound |
| Sleeping at tick 300, five seconds | 1/216, 0.462962963% | Fail |
| Sleeping at tick 360 | 3/216, 1.388888889% | Not a settled pile |
| Whole-body floor crossing | None reported | Sampled-state test passes |
| Discovery passes | 4 on every tick; 1440 total | Exactly one per substep |
| Forbidden refresh/SDF-query/pool counters | Zero on every tick | Architecture check passes |
| Maximum scalar correction / surface-motion bound per row | 5 mm / 5 mm | Caps pass including documented roundoff allowance |
| Peak contact count / peak raw candidates per tick | 1533 / 95109 | Recorded workload |
| Peak owned engine memory / process RSS | 55458252 / 58793984 bytes | Distinct accounting scopes |

The reset and replay assertions are runtime evidence, corroborated by source that resets once and compares each re-run state hash against the stored forward vector. The CSV alone contains only forward hashes; this offline audit does not independently repeat the simulation or reconstruct all states from hashes. The hash includes body kind, map state/revision, pose, velocities, sleep state, mass data, solver configuration, impulse cache, links, events, and tick.

## Fixture and independent observers

The RNG, irregular chunk generator, and dynamic setup blocks are byte-identical between commits `11e3787` and `49cec93`. Seed 1448040521 still creates 216 dynamic bodies, 23368 occupied voxels, and 102–115 voxels per chunk at 0.1 m voxel size. Dynamic seed consumption, initial poses, and materials did not change. The geometric fixture change is the explicit static infinite plane at world y=0. The separate solver changes are reported in full in the result: four substeps, four velocity iterations, two position iterations, 1.5 mm slop, 0.25 position relaxation, and two 5 mm per-row caps.

The infinite-plane floor observer derives positions from occupied surface-voxel corners and checks every horizontal location. It does not consult the collision shape, its SDF, or selected contact manifold. Its maximum intrusion equals `max(0,-lowest_surface_y_m)` on all 360 rows. Checking boundary-voxel corners suffices for the extrema of this finite occupied geometry against a plane. The legacy rectangle is diagnostic only; a body first leaves it at tick 172, and six centers lie outside it at tick 360. Those bodies retain plane support, so rectangle exit is correctly excluded from the new fixture's containment gate. Legacy finite-pad mode remains explicit.

The SAT observer builds cube geometry directly from occupancy, uses the 3+3+9 separating axes, and excludes static bodies; the separate floor observer handles the plane. AABBs only cull oracle work. The maximum is the greatest minimum-translation depth of an overlapping occupied cube pair, not a whole-union minimum translation distance. The overlap suite checks analytical, rotated, hole, and culling-versus-brute-force cases. The 687.366133 ms of oracle work sits outside the physics timer.

The floor crossing flag means the entire occupied body lies below the plane at a sampled completed tick. Partial intrusion still faces the independent 25 mm gate. Neither this flag nor per-tick SAT proves continuous collision detection between observations. The actual-motion guard remains live and rejects excessive integrated/corrected travel; it is not a swept intersection oracle. Reports should preserve that distinction when describing “zero tunneling.”

## Remaining concrete concerns

1. **Geometric overlap remains real.** Nineteen ticks exceed 25 mm independent SAT depth; the first is tick 289. At tick 339, pair 64/100 reaches 32.460272 mm while the largest retained-anchor residual anywhere in that tick is only 16.142102 mm. That residual is not pair-specific, but the discrepancy confirms that retained rows alone cannot certify physical overlap. The global 19.674031 mm residual maximum occurs on tick 354, so it must not be presented as the pair's residual at tick 339.

2. **Corrective motion repeatedly leaves its discovery envelope.** There are 158462 exceeded body/substep envelopes out of 311040 possible dynamic body/substeps, about 50.9459%. The peak ratio is 10.5585536053 at tick 336. Maximum actual travel is only 0.473729 voxels/substep, below the 2-voxel guard. Passing the travel guard therefore does not establish that the original discovery margin covers all coupled correction paths.

3. **Per-row caps do not bound a body's whole tick path.** The largest accumulated positional correction rates are 1.82159353589 m/s and 10.9449130987 rad/s, both at tick 336. At 60 Hz these represent 30.359892 mm of accumulated translation length and 0.182415 radians of accumulated rotation length within a tick. They are diagnostic correction path rates, not physical velocities injected into bodies. They can still prevent the solver's explicit sleep conditions from becoming true. The peak single-row rotation is only 0.008761752 radians, so the old single violent shove has been bounded without proving coupled convergence.

4. **Floor intrusion is below acceptance but above rest slop.** Body 25 reaches 14.691421 mm, about 9.79 times the 1.5 mm slop. The isolated floor checks pass: frozen body 26 recovers from 37.147117 mm to 5.876957 mm after one tick and to 1.5 mm at tick 60; the beyond-old-pad test peaks at 1.072012 mm over 120 ticks. These tests localize the remaining uncertainty to the coupled pile, but they do not identify its root cause without the relevant poses/contact rows.

5. **Timing comparisons need their scopes stated.** Removing five refresh sweeps restores the requested architecture. The current benchmark also uses an infinite floor, a different trajectory, four substeps, and a complete 360-tick sample. A ratio against Cycle 3's incomplete finite-pad run is not a controlled measurement of the refresh removal alone. Counts such as 545196802 SDF queries and 304031192 projection probes indicate substantial work, but do not by themselves assign CPU percentages to the three requested hotspots.

## Minimal reproducible evidence

Attempt 1's peak states can be identified by exact whole-world hashes:

| Sample | Tick | Bodies | World state hash |
| --- | ---: | --- | --- |
| Maximum SAT depth | 339 | 64, 100 | `16151113862993512662` |
| Maximum floor intrusion | 332 | plane 0, body 25 | `3730305680115486030` |

These hashes are identifiers, not serialized poses. The original Attempt 1 reports do not save the full peak poses. A static geometry reproduction needs full occupied coordinates and packed values, voxel size, local COM, grid transform, exact COM pose, velocities, and original body order. A dynamic reproduction also needs the relevant earlier full state, impulse cache, neighboring loads, and each substep's actual discovered rows; a two-body pose export cannot establish those histories.

`apps/diagnose_gate1.cpp` is not a valid shortcut for this cycle without changes. It hardcodes the finite floor and the old initial hash `9926884330063492863`, so the current configuration fails its fixture check before stepping. Its speculative travel uses the outer tick duration instead of the current substep duration, its contact calls omit the current priority-margin argument, and its “before” pose is before the entire outer tick. It also overwrites its running maximum pair file. These are specific reproduction mismatches; the app has not been executed or edited in this audit.

The separately authorized benchmark-only change now serializes the next measured run's peak SAT pair and peak floor body to `<output>-peak-sat.json` and `<output>-peak-floor.json`, using 17-digit doubles and string hashes. It captures existing observer maxima, performs no additional collision query, and writes each file once before reset. It explicitly labels them “static geometric reproduction only; impulse cache and surrounding bodies not captured.” This prepares useful future evidence; it does not retroactively recover Attempt 1's lost poses. Attempt 2 could link a captured pose to Attempt 1 only if the corresponding whole-world hash also matches.

The sidecar change passed warning-free C++ syntax checking and `git diff --check`. No new physical run was made as part of this audit.
