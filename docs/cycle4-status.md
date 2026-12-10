# Gate 1 Cycle 4 result — 9 December 2026

**Gate 1 FAILED after the three authorized candidates. Engine changes are
stopped.** The redirected architecture is implemented, the 216-body fixture
completes all 360 ticks, and reset/replay passes. Overlap, five-second sleeping
and the 4.5 ms physics budget still fail. Gates 2 and 3 remain blocked. Work
is authorized for publication with its measured failure record. The earlier
local/private restriction was lifted after the user reviewed this result.

Final measured engine: `b7853470860729a88fc20f7ca617a00122eb5614`, branch
`research/gate1-baseline`. Later commits preserve evidence and documentation
without changing that engine. All **18 component executables pass**.

## Final acceptance measurements

Primary evidence: [JSON result](../reports/cycle4-attempt3-gate1.json),
[per-tick CSV](../reports/cycle4-attempt3-gate1.csv),
[source and binary manifest](../reports/cycle4-attempt3-gate1.manifest.json), and
[component results](../reports/cycle4-attempt3-suite.json).

The [independent final audit](research/cycle4-final-results-audit.md) passes
284 consistency/provenance checks, including all 34 recorded final source
hashes, all 18 component executable hashes, per-tick aggregates and independent
peak reconstruction. These checks validate the evidence; they do not change the
failed gate verdict.

| Criterion | Final measurement | Result |
|---|---:|---|
| Complete 216-body fixture | **360/360 ticks**, six simulated seconds, no exception | PASS |
| Independent maximum occupied-voxel SAT overlap | **33.039355 mm**, tick 357, bodies 10/46; limit 25 mm | FAIL |
| Maximum infinite-floor intrusion | **14.447890 mm**, tick 337, body 28; limit 25 mm | PASS |
| Maximum retained-anchor residual | **30.423035 mm**, tick 360; limit 25 mm | FAIL |
| Sleeping at five seconds, tick 300 | **4/216 = 1.851852%**; all 216 required | FAIL |
| Sleeping at tick 360 | **5/216 = 2.314815%**; persistent full-pile sleep never reached | FAIL |
| Physics midpoint median / nearest-rank P99 | **162.671625 / 228.444351 ms** | FAIL |
| Maximum measured physics step | **252.143781 ms**; every measured step must be below 4.5 ms | FAIL |
| Narrowphase share of aggregate physics time | **95.944361%** | Diagnostic |
| Exact initial reset | **0.067241 ms**, initial state hash restored | PASS |
| Runtime replay comparison | **360/360 matching state hashes** on the same build | PASS |
| Finite body state | All completed states finite | PASS |
| Complete body crossing through the infinite floor | None observed at sampled ticks | PASS for this observation |
| Discovery/refresh contract | Four discoveries per tick; zero in-solver/final geometry refreshes | PASS |
| Scalar correction and per-body surface-motion caps | Both peak at **5.000 mm per row** | PASS |

The benchmark saves the forward hash stream and records the reset/replay loop's
comparison result. It does not save a second independent replay stream or prove
cross-platform bit identity. Independent SAT and exact floor observations run
outside the physics timer. Sampled overlap checks and the active travel guard
are not a general continuous-collision proof.

These are single-thread GCC 14.2.0, `-O3 -ffp-contract=off` measurements on an
AMD EPYC 9V74 in the shared development environment. They are actual measurements,
not projected target-machine or multithreaded results. The nonzero benchmark
exit status is the expected explicit gate failure, not a hidden successful exit.

## What changed under the redirect

### 1. Explicit infinite analytical floor

The new fixture is named **`infinite-plane-v2`**. It uses a static y=0 half-space
with exact exposed-corner plane contacts. This is an explicit collider kind;
it does not extend the bounds of editable finite voxel geometry. The historical
`finite-pad-v1` fixture remains available.

The same 216 irregular chunks, 23,368 dynamic voxels, seed 1448040521, initial
poses, gravity, friction .7 and restitution zero remain. The separate research
audit verifies the RNG, chunk-generation and dynamic placement blocks against
the prior checkpoint. Bodies may pass the old pad's x/z footprint while still
receiving floor support. That historical-footprint observation is informational
for an infinite plane; no CCD speed limit was raised or disabled.

The outside-old-pad component drop completes 120 ticks, reaches at most
1.072012 mm floor intrusion, and matches all 120 replay hashes. Infinite-plane
editing is explicitly rejected; ordinary finite voxel floors retain their edit
and reset behavior. See the [fixture audit](research/cycle4-fixture-audit.md) and
[plane regression result](../reports/cycle4-attempt3-check-infinite-plane.log).

### 2. Smaller slop, bounded position correction, four substeps

The final solver uses four substeps per 60 Hz tick, four velocity sweeps and two
position sweeps per substep. Positional slop is **1.5 mm**, correction strength
is **0.25**, and scalar separation correction is capped at **5 mm per row**.
The same contact multiplier for both bodies is further scaled so each body's
translation-plus-radius-times-rotation bound is at most **5 mm per row**. Full
mass and inertia determine both responses; translation and rotation are not
clipped independently. The base speculative margin is 5 mm for the benchmark's
100 mm voxels, with the existing predicted-travel expansion retained.

This is a split position-only nonlinear Gauss–Seidel correction, not a new
XPBD compliance model or hidden damping of physical velocity. The unit tests
check the cap, torque/translation relation, unequal-mass center preservation,
zero manufactured physical velocity and exact replay. The isolated floor case
settles at the requested 1.5 mm slop. See the
[solver tests](../reports/cycle4-attempt3-check-cycle4-solver.log).

The old tick-131 correction was reconstructed before implementation: one floor
row moved the COM 5.530331 mm and rotated the body 1.851369 degrees, with a
19.735719 mm surface-path bound. Its mass and inertia signs were correct.
Lowering slop alone would have increased that correction. The relaxation and
common multiplier cap therefore accompany the smaller slop. The final full
fixture's largest per-row rotation is 0.008761752 rad, about 0.502 degrees.
The [math audit](research/cycle4-solver-audit.md) preserves the derivation.

Per-row bounds do not bound the accumulated movement of an entire coupled
solve. The final run still records maximum position-correction path rates of
1.937477 m/s and 11.665760 rad/s. These are sums of numerical correction paths,
not added physical velocities. There are 158,089 body/substep discovery-envelope
exceedances, even though the maximum accumulated actual-motion ratio is only
0.473729 voxels against the unchanged two-voxel guard. This exposes a remaining
contact-coverage/convergence limitation rather than hiding it behind the guard.

### 3. One discovery per substep, no mid-solver refresh

Each substep discovers at most eight contacts per pair once. Position solving
transforms those stored local anchors and evaluates their scalar gaps against
frozen normals. It does not sample the SDF, query the plane again, regenerate
contacts or reselect a candidate pool. Final residual reporting uses those same
anchors and labels its result accordingly. The independent observers remain
the geometric acceptance checks.

Every one of the 360 ticks records four discoveries and zero candidate-refresh,
position-SDF, final-SDF or analytical-refresh queries. The old raw witness pool
is removed. A capped list of already reduced manifolds is staged during the
single discovery only to resolve waking; it is never refreshed or reselected
inside the solver.

### 4. Immutable SDF boundary certificates

The second candidate moves repeated zero-tile certification from contact queries
to collision-shape construction. It keeps the quantized SDF, original search
bounds and tie order, unavailable-sign failures, both first-exit checks, emitted
anchor verification and field-derived normals. Voxel edits rebuild the derived
cache; reset restores the original shared immutable shape.

All 1,724 differential query checks pass, including 777 independent exposed-face
distance/anchor checks, seams, concave edges/corners, sparse owners, ordered
errors and edit/reset cases. More strongly, Attempt 2 matches **all 360 physical
state hashes and all 21,960 checked non-cost observations** from Attempt 1.
The speed improvement therefore did not change that trajectory or repair its
physical failures. See [equivalence evidence](../reports/cycle4-attempt2-equivalence.json)
and [cache checks](../reports/cycle4-attempt3-check-projection-cache.log).

The final fixture's cache owns 1,706,688 bytes for 132,048 certified tiles. Its
461.097454 ms construction cost is included in the 7,090.031120 ms setup time,
outside physics-step timing. Runtime counters count actual field reads. The
new cached-tile-visit counter and the old post-radius dense-tile-test counter
describe different operations and are not compared as equivalent work counts.

### 5. Contact-based waking

Frozen six-body diagnostics prove that empty broadphase pairs could wake
motionless bodies and repeatedly reset their sleep timers. Their 5.519578 mm
physical gap exceeded the 5 mm contact margin but lay inside two expanded AABBs.
The old wake graph used broadphase pairs while the sleep graph used contacts.

The third candidate separates query selection from waking. A conservative graph
selects all pairs to query once, including sleeping supports that may become
active after a later-sorted impact. The engine stages the reduced manifolds,
then propagates wakes only through actual retained dynamic constraints.
Speculative rows participate because they may apply impulses. Static floors
never connect separate islands. Untouched sleeping rows are filtered before
warm-start hydration and solver metrics, and an invariant rejects any submitted
constraint with a sleeping dynamic endpoint.

The focused tests preserve the separated sleeper through 73 replayed ticks,
and a speculative impact retains the earlier floor support through 31 replayed
ticks. They also verify isolation of another sleeping body on the same floor.
All thresholds remain unchanged. In the full run there are eight contact wake
events and 3,823 staged sleeping rows discarded. See the
[wake regression](../reports/cycle4-attempt3-check-cycle4-wake.log).

## Attempt comparison and cost evidence

All three Cycle 4 runs use the named infinite-floor fixture and complete
360 ticks. Attempt 2 is physically identical to Attempt 1. Attempt 3 changes
wake behavior and therefore its later trajectory; their timing difference is
not a controlled measurement of graph overhead alone.

| Candidate | Component tests | SAT max / floor max, mm | Sleep at 5 s | Median / P99, ms | Narrowphase share |
|---|---:|---:|---:|---:|---:|
| 1 — `49cec93`: floor, bounded solve, one discovery | 16/16 | 32.460272 / 14.691421 | 1/216 | 411.238535 / 474.797819 | 98.346803% |
| 2 — `804f7cd`: exact projection cache | 17/17 | 32.460272 / 14.691421 | 1/216 | 160.020804 / 198.580491 | 95.844997% |
| 3 — `b785347`: contact-based wakes | 18/18 | 33.039355 / 14.447890 | 4/216 | 162.671625 / 228.444351 | 95.944361% |

The earlier Cycle 3 median of 675.371733 ms describes a different finite-floor,
260-tick completed prefix with two discoveries plus five candidate refreshes.
It is preserved as historical evidence; it is not presented as an otherwise
identical controlled comparison with these full 360-tick runs.

Before implementing Cycle 4, the frozen old engine was profiled over 90 ticks.
All 90 state hashes and all 4,770 non-timing observations matched its archived
prefix. Its largest exclusive sampled CPU costs were:

| Rank | Function/work | Sampled self time | Share of attributed executable samples |
|---|---|---:|---:|
| 1 | `CollisionShape::projectInside`: interior zero-tile search/certification | 34.79 s | **76.38%** |
| 2 | `CollisionShape::evaluateField`: scalar/gradient field evaluation | 6.72 s | **14.75%** |
| 3 | `reduceContacts`: aliases, buckets and extremal selection | 1.24 s | **2.72%** |

These are measured pre-change function self-time shares, not estimated savings
or a profile of the final cached implementation. The 100 Hz histogram contains
4,555 samples. Setup, independent observers and replay were excluded. Optional
line-level profiling failed and is preserved as an explicit tooling limitation;
it contributes no timing claim. The [cost audit](research/cycle4-cost-audit.md)
contains raw artifacts, histogram cross-checks and methodology.

**The remaining gap is not solely threading or narrowphase.** The final median
is about 36.1 times the entire 4.5 ms budget, and overlap/sleep still fail.
Even outside narrowphase the final run averages approximately 6.125 ms/tick.
Parallelism cannot establish correct support geometry or sleep convergence.

| Final measured phase | Mean per tick | Share of aggregate physics |
|---|---:|---:|
| Narrowphase/contact discovery | 144.904267 ms | 95.944361% |
| Solver and final bookkeeping | 5.465375 ms | 3.618747% |
| Broadphase | 0.477672 ms | 0.316277% |
| Other tick overhead | 0.182163 ms | 0.120615% |

These are means and aggregate shares; phase medians must not be added to form
the full-tick median. The [machine-readable audit](../reports/cycle4-final-metrics.json)
records the calculation and exact input hashes.

| Final runtime/resource observation | Measurement |
|---|---:|
| Peak simultaneous retained contacts | 1,532 |
| Peak raw candidates processed across one tick's discoveries | 95,109 |
| Full-run raw field probes | 363,253,138 |
| Full-run included projection probes | 122,161,775 |
| Named staged-manifold peak allocation | 403,760 bytes |
| Engine-accounted peak, including named staging | 57,604,892 bytes |
| Peak process RSS | 60,395,520 bytes |
| Final maximum physical linear/angular speed | 3.413148 m/s / 7.856306 rad/s |

Engine accounting includes persistent data and the named staging allocation;
process RSS also includes general temporaries and allocator overhead.

## Exact remaining failure and reproductions

The [SAT peak](../reports/cycle4-attempt3-gate1-peak-sat.json) and
[floor peak](../reports/cycle4-attempt3-gate1-peak-floor.json) store original IDs,
whole-world state hash, exact poses, COMs, velocities, occupancy and material
data. A [standalone geometric repro](../reports/cycle4-final-peak-repro.cpp)
constructs public bodies directly from exact hexadecimal binary64 values.
It calls no World constructor or step and does not recover the historical
impulse cache, neighboring loads or retained manifold.

Its [measured output](../reports/cycle4-final-peak-repro.log) reproduces both
independent depths with zero observed numerical difference and checks the
reconstructed grid transforms bit for bit:

| Captured final-engine pose | Independent depth | Fresh base-margin contacts |
|---|---:|---|
| Tick357, bodies10/46 | SAT **33.039355125922126 mm** | 92 candidates → 8 contacts; deepest SDF contact **30.405578045668680 mm** |
| Tick337, floor/body28 | Floor **14.447889962174077 mm** | 30 candidates → 4 contacts; identical analytical depth, zero SDF queries |

The fresh query uses the declared 5 mm base/priority margin. Its rows are not
claimed to be the original substep's retained rows or predictive margin.
Successful reproduction means the failing measurements were recovered; it does
not make Gate 1 pass. Input, source, object and executable hashes are preserved.

The separate [convergence audit](research/cycle4-convergence-audit.md) supplies
small dynamic evidence from frozen Attempt 1. A regular six-cube column reaches
41.471532 mm SAT overlap and later topples. An exact irregular benchmark column
remains standing but unconverged at six seconds. At a captured regular-column
pose, five of eight penetrating rows are lateral and only three near vertical.
All five lateral rows fail the existing source-cone compatibility test when it
is evaluated on their negative gaps; negative gaps currently bypass that test.
The observer also records no tick-to-tick exact-ID reuse for its optimized patch
witnesses. Those are contact-coherence concerns, not proof that those rows alone
caused the toppling or that blindly pruning them would be safe. Fresh observer
queries never feed back into physics. A solver can only enforce the supplied
constraints; its anchor residual is not a substitute for an independent overlap
measurement.

### Minimal dynamic failure on the final engine

The same regular six-cube diagnostic was then run once against unchanged
`b785347`. Its [report](../reports/cycle4-final-regular-report.md),
[summary](../reports/cycle4-final-regular-summary.json) and
[manifest](../reports/cycle4-final-regular-manifest.json) preserve the exact
configuration, source and executable hashes. This supplies a small dynamic
failure reproduction in addition to the two-body static peak.

| Final-engine six-cube diagnostic | Result |
|---|---:|
| Completed ticks | 360/360 |
| Maximum independent SAT overlap | **41.471532 mm**, tick245 — FAIL |
| Maximum floor intrusion | **14.762954 mm**, tick247 |
| Sleeping at five seconds | **0/6** — FAIL |
| First all sleeping | **Tick351 / 5.85 seconds** |
| Persistent sleeping at tick360 | **6/6** |
| Diagnostic physics median / P99 | 4.441835 / 6.489580 ms; not 216-body qualification |

All body-state records match the earlier frozen diagnostic through tick344.
The first difference is Body1 remaining asleep at tick345; Body2's false wake
at tick348 also disappears. The earlier overlap and five-second settling failure
remain unchanged. This isolates the policy repair from the remaining physical
problem. No configuration variant, irregular-column rerun or fourth engine
candidate was used for this reproduction.

## Build, replay and next decision

```sh
make -j2
python3 scripts/run_suite.py --label local-components
python3 scripts/run_gate.py --label local-gate1 --fixture infinite-plane-v2 \
  --count 216 --frames 360 --seed 1448040521
```

`make test` also runs the same component executables. Evidence labels refuse
overwrite. The complete gate deliberately returns nonzero while unqualified.
CMake 3.20 definitions include all current sources/tests but execution remains
unverified because CMake is not installed in this environment.

The static geometric failure can be rebuilt without rerunning the full pile:

```sh
g++ -O3 -DNDEBUG -std=c++20 -ffp-contract=off -Iinclude -Itests \
  reports/cycle4-final-peak-repro.cpp build/brickmap.o build/collision.o \
  build/manifold.o build/plane.o build/world.o -o build/local-peak-repro
./build/local-peak-repro
```

The final six-cube dynamic failure has a separate deterministic driver:

```sh
g++ -O3 -DNDEBUG -std=c++20 -ffp-contract=off -Iinclude -Itests \
  reports/cycle4-final-convergence-observer.cpp build/brickmap.o \
  build/collision.o build/manifold.o build/plane.o build/world.o \
  -o build/local-regular-repro
./build/local-regular-repro regular reports/local-regular-repro
```

Use a new output prefix for that diagnostic to preserve existing CSV evidence.
Its successful exit indicates completion of observation, not gate qualification;
its recorded SAT and five-second sleep failures are the reproduction.

The implementation uses C++20 and the standard library; no graphics stack,
Claude API key or external rigid-body engine is needed. `include/voxics/` and
`src/` hold the engine, `apps/` the benchmark, `tests/` component checks and the
independent SAT oracle, `scripts/` reproducible runners/exporters, and `reports/`
immutable measurements and failure cases. Supplied specifications and research
remain in `docs/`.

The user's three-attempt bound requires the stop. No fourth physical repair,
threshold change or Gate2/3 work follows this result. The user subsequently
authorized publishing this completed checkpoint and evidence. A proposed
next bounded scope is contact coherence: preserve an actual small warm support
island; determine which penetrating normals are physically admissible without
losing edge/edge coverage; and give drifting optimized witnesses safe persistent
identities. Verify those changes against independent geometry before another
full pile. The current one-discovery cap, infinite floor, correction bounds,
failure diagnostics and research branch should remain. Further implementation
requires the user's direction.
