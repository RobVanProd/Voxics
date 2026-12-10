# Cycle 5: six-cube prerequisite and regression contract

## Scope and order

The user authorized up to three physical candidates for contact coherence,
penetrating normal admission and persistent witness matching. The root engineer
approved this contract before the first candidate executes. These checks are
diagnostic prerequisites; they cannot qualify the 216-body Gate 1 benchmark.

Execute each frozen candidate in this order:

1. Run the unchanged six-cube scene and archived geometry regressions.
2. Require the six-cube criteria below and every existing component executable
   to pass. Preserve any new dedicated contact-coherence tests as additional
   checks, not replacements for the original suite.
3. Only then run the full, unchanged 360-tick `infinite-plane-v2` 216-body gate.

No general narrowphase optimization, multithreading, solver retuning, reduced
substep count, alternate sleep threshold or extra geometry pass belongs to this
cycle. Observer changes must never supply impulses or collision constraints.

## Exact six-cube fixture

The scene is copied from the `regular` branch of
`reports/cycle4-final-convergence-observer.cpp`:

| Item | Fixed value |
|---|---|
| Dynamic geometry | Six solid 5 by 5 by 5 voxel maps, 125 occupied voxels each |
| Voxel edge / body edge | 0.1 m / 0.5 m |
| Plane | Explicit infinite analytical plane, world y = 0 |
| Initial grid origin | `(0, 0.55 + 0.75 * level, 0)`, level 0 through 5 |
| Initial center of mass | `(0.25, 0.80 + 0.75 * level, 0.25)` |
| Initial orientation / velocity | Identity quaternion / zero linear and angular velocity |
| Material | Friction 0.7, restitution zero; voxel material 1 |
| Gravity | `(0, -9.81, 0)` m/s² |
| Fixed tick / substeps | 1/60 s / 4 |
| Velocity / position sweeps | 4 / 2 per substep |
| Penetration slop / position relaxation | 0.0015 m / 0.25 |
| Scalar / per-body surface-motion correction caps | 0.005 m / 0.005 m |
| Base contact margin | 0.05 voxel = 0.005 m |
| Motion guard | 2 voxels per substep, active |
| Sleep thresholds | 0.05 m/s, 0.05 rad/s, 0.4 s quiet time |
| Duration | 360 ticks = 6 s, plus exact reset and 360-tick replay |

This is a falling column with initial 0.25 m gaps between cubes and 0.55 m
clearance below the bottom cube. It is not an initially touching equilibrium
stack. Changing those gaps would change the physical test.

## Predeclared acceptance

`reports/cycle5-column-check.cpp` enforces all of these:

| Criterion | Requirement |
|---|---|
| Completion | All 360 ticks, no exception or nonfinite state |
| Independent occupied-voxel SAT | Maximum after every tick **strictly below 0.015 m** |
| Exact occupied-corner floor intrusion | Maximum after every tick **strictly below 0.025 m** |
| Persistent sleep | All six asleep by tick 149 or earlier, and remain asleep through tick 360 |
| Warm-start rate | Sum of actual cache hits / sum of actual generated solver rows **strictly above 0.90** |
| Geometry budget | Exactly four discoveries per tick; zero position/final SDF or analytical refresh queries; zero candidate refresh passes |
| Correction bounds | Unchanged scalar and body-surface limits checked after every tick |
| Snapshot / replay | Exact captured initial hash restored; all 360 replay hashes match |

The sleep deadline is the user's less-than-2.5-second target expressed on the
fixed 60 Hz clock. The checker records the first all-sleep tick separately from
the first all-sleep tick that persists to the end. A transient all-sleep frame
followed by a wake does not pass persistent sleep.

The SAT oracle in `tests/overlap_oracle.hpp` reads occupied voxels and uses all
15 oriented-box separating axes. It never reads collision SDF output or supplies
response. The floor observer directly transforms all occupied voxel corners.
These remain sampled-state checks; neither claims a universal continuous-motion
collision proof. SAT, floor checks, CSV output, canonical hashes and the replay
run are excluded from `World::step` timing.

The checker also records discovery-envelope exceedances without suppressing
them. Those diagnostics are distinct from the hard 2-voxel travel abort and
already participate in the unchanged engine's sleep policy.

## Warm-start denominator and interpretation

The qualification rate is:

`sum(StepMetrics.warm_hits) / sum(StepMetrics.total_contact_rows)`

It covers every generated solver row in every substep of the full 360-tick
first run. The engine counts these rows after filtering wholly sleeping
constraints. A zero-row sleeping tick contributes neither successes nor failures.
The checker never replaces this denominator with only successful persistent
pairs, only support normals, the final tail or an observer's newly queried rows.

The report separately shows ticks 1–60, ticks 61–120, the last 100 ticks, ticks
with actual contact wakes, and the 30-tick window beginning at the first frame
when all six bodies are physically quiet. These are diagnostic windows, not
alternative acceptance metrics. A physically quiet frame can precede a later
tilt or fall and does not establish equilibrium.

The frozen baseline's public `StepMetrics` exposes total hits and total rows.
It does not separate dynamic/plane contacts, optimized witness contacts, nonzero
transferred impulses, genuinely new contacts or rejected old correspondences.
The baseline JSON explicitly labels those breakdowns unsupported. The baseline
source is preserved unchanged as `reports/cycle5-baseline-column-observer.cpp`;
`reports/cycle5-baseline-column-harness-source.json` verifies its SHA-256 against
the manifest's original source path.

The Cycle 5 candidate interface adds actual solver counters. The current checker
records exact and geometric matches, dynamic and optimized rows/hits, accepted
positive-impulse hits, and mutually exclusive cold classifications: no prior
pair, revision, separation, kind, normal, anchor and one-to-one conflict. Every
tick must satisfy `exact_hits + geometric_hits == warm_hits` and
`sum(cold) + warm_hits == total_contact_rows`. Each reported subset must fit its
own actual row denominator. The checker also records maximum accepted anchor
drift and the sum of copied scalar normal impulses. That sum has units kg m/s;
it is not a net column impulse or force. These metrics come from the solver's
actual correspondence path, never from a fresh external manifold.

The same per-tick CSV reports rejected penetrating normals, compatible-exit
recoveries and compatible-exit failures. No counter is silently omitted.
Timing includes complete-run statistics, contact-active ticks and ticks with
at least one final awake body or solver row, so sleeping frames cannot hide
contact-work cost.

This distinction corrects an important interpretation of the earlier evidence:
the **0%** statistic concerned exact optimized-witness IDs between external
tick-end observations. The existing engine still warm-started many ordinary
rows. The current baseline's actual internal all-row rate is **59.8973448%**,
not zero. The old Attempt 1 audit's 60.261% denominator belongs to its earlier
sleep/wake trajectory; the final-engine figure below is measured separately.

## Frozen baseline reproduced before engine edits

The new observer ran against unchanged engine `b7853470860729a88fc20f7ca617a00122eb5614`
on checkout `d1c8d621c9b26a533be0555c1477178060b741dc`. Before execution, all engine
source/header and five object-file hashes matched
`reports/cycle4-final-regular-manifest.json`. This was a baseline observation,
not a physical candidate.

| Measured result | Baseline |
|---|---:|
| Completed ticks | 360/360 |
| Maximum independent SAT | 41.471531690254818 mm, tick 245, bodies 1/2 |
| Maximum floor intrusion | 14.762954434126951 mm, tick 247, body 1 |
| Sleeping at five / six seconds | 0/6 / 6/6 |
| Persistent all-sleep tick / time | 351 / 5.85 s |
| Internal warm hits / solver rows | 30,341 / 50,655 |
| Internal all-row warm-start rate | 59.897344783338269% |
| Physics median / nearest-rank P99 | 4.5544845 / 6.077524 ms |
| Peak simultaneous contacts | 44 |
| Engine-accounted peak memory | 1,593,386 bytes |
| Reset / replay | Exact / 360 of 360 matching hashes |

The complete 2,160-row body CSV is **byte identical** to the archived final
Cycle 4 six-cube trace. Its SHA-256 is
`26d88002e4276b1ecc069b180b4af102791619445182d1faadccfc9c34f408bb`.
The observer therefore preserves the existing fixture and trajectory while
adding explicit qualification and provenance output. The expected exit status
is 1 because SAT, early persistent sleep and warm-start rate fail.

Evidence is in `reports/cycle5-baseline-column.json`, `.manifest.json`, `.log`,
`-ticks.csv`, `-bodies.csv`, and `-equivalence.json`. The preserved baseline
observer SHA-256 is
`2af1542332e37f9b0945bccfb3998b4aa7297552d5508f648fc5417b909a2875`.

## Archived geometry obligations

### Tick 329, original bodies 5/41

Use the immutable occupancy and transforms in `tests/fixtures/cycle2_pair.hpp`.
The initial independent SAT must remain 0.038723826412194365 m. The existing
`test_cycle2_geometry` checks physical zero surfaces, a broad planar support
polygon, finite unit contact normals, exact target-boundary anchors for
penetrating contacts, 60-tick recovery to the unchanged 25 mm bound, no relapse
after reaching that bound, and exact reset/replay.

`reports/repro_remaining_overlap.cpp` deliberately asserts the old failing
10.339414967915704 mm SDF contact depth. It archives the original defect; it must
not be used as a current-engine pass/fail test after a geometry fix.

### Tick 131, original bodies 24/60

Use `final_failure_fixture::staticWorst131` from
`reports/cycle3-final-failure-fixture.hpp`, without stepping the world. Its initial
independent SAT is 0.04064034094060309 m. Check the new finite, capped manifold
and physical contact anchors against this unchanged pose. Preserve real edge
and corner contacts; a filtered empty manifold is a failure.

The static pose is already overlapping. It cannot establish dynamic recovery,
and it must not be required to have less than 15 mm initial SAT. Its archived
36.96048727526141 mm fresh SDF depth is a measurement from the old engine, not
a compulsory post-fix answer. Point-to-boundary distance and maximum voxel-pair
SAT translation are different quantities.

The whole `cycle3-final-failure-public-repro.cpp` program also executes a legacy
free-fall guard continuation whose exact abort depends on the Cycle 3 substep
configuration. Running that old program unchanged is not the Cycle 5 static
coverage check. Extract only the immutable pose factory for current tests.

## All 18 existing component executables

Keep the original Makefile suite intact:

| Executable | Principal protected behavior |
|---|---|
| `test_math` | Tensor/transform math, angular integration, invalid normals |
| `test_brickmap` | Occupancy, summaries, surfaces, mass/inertia, incremental edits, dirty reset |
| `test_collision` | Quantized field, physical boundary, contacts, reduction, cones, degeneracies |
| `test_world` | Fixed gravity, impulses, queued edits, motion guards, contacts, cache, island wake/sleep, replay |
| `test_overlap` | Independent 15-axis SAT, exact fixtures, sparse holes, culling versus brute force |
| `test_cycle2_geometry` | Tick-329 geometry/recovery, broad support, physical anchors, replay |
| `test_manifold_priority` | Deepest penetrating buckets, exact alias rules, deterministic reduction, explicit capacity failure |
| `test_plane` | Finite-plane support, domain fallback, deepest corner, edit invalidation |
| `test_cycle3_floor` | Captured Body 26 floor recovery with unchanged geometry budget |
| `test_cycle3_cluster` | Captured incoming pair, SAT, finite state, replay |
| `test_sdf_boundary` | Physical planar normals, reentrant cones, seams and oblique support |
| `test_cycle3_incoming` | Archived incoming pair/column cases with independent geometry and replay |
| `test_candidate_pool` | Public raw-candidate witness identity, geometry, reduction and API consistency |
| `test_infinite_plane` | Exact full-plane support, outside-pad landing, snapshot semantics, active motion guard |
| `test_cycle4_solver` | Bounded split position corrections, fixed anchors, one-discovery architecture |
| `test_projection_cache` | Exact cached versus uncached query equivalence, edits/reset, ordered errors |
| `test_cycle4_wake` | Actual-contact wake connectivity, disconnected sleepers, incoming interactions |
| `repro_floor` | Original independent physical floor-penetration regression |

## Reproduction commands

After the root engineer freezes a physical candidate and builds its engine:

```sh
make -j2
g++ -Iinclude -Itests -O3 -DNDEBUG -std=c++20 -Wall -Wextra -Wpedantic -ffp-contract=off reports/cycle5-column-check.cpp build/brickmap.o build/collision.o build/manifold.o build/plane.o build/world.o -o build/cycle5_column_check
python3 scripts/run_cycle5_column.py --label cycle5-attempt1-column
```

The wrapper refuses to overwrite an evidence label. It saves source, object and
binary hashes, exact command, compiler/platform, wall time, exit status and
output hashes. It also verifies that engine source and executable bytes stayed
unchanged during the run. Do not reuse the baseline label for a candidate.

Then preserve the complete component suite:

```sh
python3 scripts/run_suite.py --label cycle5-attempt1
```

Only if every prerequisite passes:

```sh
python3 scripts/run_gate.py --label cycle5-attempt1-gate1
```

The main gate's 25 mm geometry tolerances, 216-body sleeping deadline and
4.5 ms timing target remain unchanged. Cycle 5 tracks timings but does not
authorize claiming performance qualification from a six-body result.
