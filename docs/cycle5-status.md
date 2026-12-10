# Gate 1 Cycle 5 — prerequisite PASS, full gate FAIL

The final candidate qualifies the unchanged six-cube falling column and passes
22 component executables. The 216-body fixture completes 360 ticks and exact
replay, but fails maximum overlap, complete sleeping by five seconds and physics
time. **All three authorized candidates have been used. Engine changes stop
here. No Cycle 6, structural solver or renderer work has begun.**

Measured engine: `2b21edcf97fcdddf23c7404e686efdb93a9fd7fd`, branch
`research/gate1-baseline`. Later commits archive observations and delivery docs.
The user has authorized publication of this checkpoint and its failure evidence.

## Controls and measurement scope

The [Cycle 5 plan](cycle5-plan.md) freezes the falling column, all 216 irregular
chunks, initial poses and seed, `infinite-plane-v2`, 1/60 s ticks, four substeps,
four velocity sweeps and two position sweeps. Slop remains 1.5 mm, relaxation
0.25, both correction caps 5 mm, base margin 5 mm at 100 mm voxels, friction 0.7,
restitution zero and gravity 9.81 m/s². Sleep limits remain 0.05 m/s, 0.05 rad/s
and 0.4 s of qualifying quiet time. The actual-motion limit is two voxels/substep.

The final run records four discoveries/tick and zero candidate refreshes,
position-solver SDF queries or final-reporting SDF queries. Correction caps and
the motion guard pass. No forced sleep, velocity damping, extra geometry sweeps,
general speed work, threading or substep reduction was introduced.

Independent occupied-voxel SAT, occupied-corner floor checks, hashing and CSV
observations run outside `World::step` timing. These are single-thread GCC 14.2.0
release measurements on an AMD EPYC 9V74 in a shared Linux environment. Each
manifest records source/binary hashes and commands. Exact replay establishes
same-build determinism for this trajectory, not portability across compilers.

## Final results

| Criterion | Six-cube prerequisite | Full 216-body gate |
|---|---:|---:|
| Completed ticks / finite state | 360/360; pass | 360/360; pass |
| Maximum independent SAT | **7.340305 mm**, <15 mm: pass | **26.870541 mm**, 25 mm limit: FAIL |
| Maximum floor intrusion | **4.421018 mm** | **6.022347 mm**, 25 mm limit: pass |
| First persistent all-body sleep | **Tick 112, 1.866667 s**, <2.5 s: pass | Not reached |
| Sleeping at five / six seconds | **6/6 / 6/6** | **210/216 / 210/216 (97.2222%)**: FAIL |
| Actual warm matches / all generated rows | **7,337 / 7,998 = 91.7354%** | **435,155 / 471,118 = 92.3665%** |
| Physics median / P99 / maximum | 0.014822 / 4.786353 / 6.648452 ms | **41.033283 / 180.709089 / 198.809268 ms** |
| Narrowphase share | 96.4828% | **96.7572%** |
| Peak retained contacts | 24 | **875** |
| Engine-accounted peak bytes | 1,620,960 | **57,851,494** |
| Process peak RSS bytes | Not a column criterion | **60,387,328** |
| Exact baseline reset | Pass | **Pass, 0.042514 ms** |
| Runtime replay | **360/360 matching hashes** | **360/360 matching hashes** |

Primary evidence: [column JSON](../reports/cycle5-attempt3-column.json),
[column manifest](../reports/cycle5-attempt3-column.manifest.json),
[full-gate JSON](../reports/cycle5-attempt3-gate1.json),
[per-tick CSV](../reports/cycle5-attempt3-gate1.csv),
[full-gate manifest](../reports/cycle5-attempt3-gate1.manifest.json), and
[independent result audit](research/cycle5-final-result-audit.md).

The executable gate tests **maximum physics step <4.5 ms**, not P99 alone.
The maximum exceeds that budget by **194.309268 ms**, a factor of **44.18**.
SAT exceeds its limit by **1.870541 mm**. Six missing sleepers still fail the
all-body criterion. The 25 mm limits and sleep requirements were not relaxed.

The column's median includes mostly sleeping ticks. Its 93 contact-active ticks
have median/P99 **4.096922 / 6.648452 ms**. Full-pile median falls from Cycle 4's
162.671625 ms as the five-second sleeping count rises from 4 to 210. Both runs
share seed, geometry, fixture and initial hash `11370402964725632251`, but active
work differs. In the first 60 ticks, with all 216 active in both, median physics
is 51.569810 ms in Cycle 4 and 55.604867 ms in Cycle 5. This cycle therefore does
not demonstrate a standalone collision-speed improvement.

The final run spends 21,289.649962 of 22,003.160557 ms in narrowphase and records
140,968,278 SDF queries and 264,026,567 projection certificate-candidate tests.
These costs remain far above budget despite improved settling.

## The three physical candidates

Independent research preceded implementation:
[normal admission](research/cycle5-normals-audit.md),
[cache correspondence](research/cycle5-warmstart-audit.md),
[test contract](research/cycle5-repro-contract.md),
[position coherence](research/cycle5-position-coherence-audit.md), and
[support persistence](research/cycle5-persistence-audit.md).
The [ledger](../reports/debug-ledger.md) preserves each frozen candidate.

### 1. Compatible normals and guarded cache matching

Penetrating contacts now undergo source-feature compatibility checks. A valid
nearest certified SDF exit is accepted. Incompatible cases can use bounded
compatible raw-field-gradient first-exit recovery to a certified boundary;
other invalid normals are rejected explicitly. This retains SDF response and
archived edge-contact coverage without occupancy-only or bounding-box normals.

Stable local feature IDs replace transient optimized-search IDs. Cache reuse
requires the same pair, geometry revisions and kind, normal dot product >0.98,
and BOTH local anchors within the unchanged 5 mm correspondence radius.
Matching is deterministic and one-to-one; stale active cohorts are cleared.
Position corrections are never copied as warm-start velocity impulses.

Column SAT improves to 8.424213 mm and warm matching to 95.5531%, but no cube
sleeps by six seconds. One new normal test exposes an edge-incidence bug;
19/20 components pass, including all original 18. No full-pile run bypasses
that failed prerequisite.

### 2. Exact edge incidence and coherent position increments

An open edge now takes its incident face directions from its exact lattice
midpoint. Intersecting endpoint directions had combined faces on different
planes. The fix preserves true corner incidence without adding samples.

Each existing position sweep holds Jacobians fixed, accumulates virtual
per-body increments across coupled rows and applies one coherent transform per
body. A common dynamic-island scale enforces the unchanged surface-motion cap.
Actual applied correction motion still controls sleep; temporary row motion
has separate diagnostics. Relaxation, sweeps and caps stay fixed. This is an
approximate linearized solve, not an exact complementarity solution.

All 21 components pass. Column SAT is 13.488735 mm, warm matching 92.5290%, and
persistent sleep 3.233333 s. That misses the <2.5 s prerequisite; the full pile
is not run. One legacy guard fixture depended on the old intermediate-transform
path. Its replacement uses an analytical single-corner travel violation with
the same guard assertion; the reason is recorded in the ledger.

### 3. Persistent fresh support and stable solver order

The preceding static audit finds valid support rows evicted after tiny changes
in which feature is deepest. The final candidate uses guarded previous rows as
selection hints; every response row still comes from fresh admitted geometry.
Eligible four-row surface groups preserve current cardinality, priority classes
and the mandatory deepest contact. Limits remain four rows per normal group
and eight per pair.

Persistence can trade a bounded amount of projected support area for previous
row matches. The declared allowance is
`A_reference - A_candidate <= P_reference * rho + pi * rho²`, using the existing
match distance `rho`. This is an area-quality allowance, not proof of identical
support hulls. Point/line, rank-deficient or truncated groups and nonrestrictive
budgets retain the fresh selection. Actual loss, budget, fallback counts and
workspace are reported.

After cache hydration, the solver processes stable `ContactKey` order. Public
manifold admission and deepest-contact priority remain intact. There is no new
persistent state or geometry refresh. All 22 components and the original column
pass, permitting the full-gate run above.

## Remaining failures and minimal reproductions

### Tick 34: transient overlap in bodies 137 and 173

The [peak pose](../reports/cycle5-attempt3-gate1-peak-sat.json) and
[minimal static repro](../reports/cycle5-final-overlap-repro.cpp) reproduce
**26.870541 mm** SAT exactly without stepping the World. At the same pose,
fresh discovery finds **23.735771 mm** deepest SDF contact: **125 admitted
candidates reduced to six rows**, four vertical and two near positive Z. No
normal group is omitted for that static pair. The SAT/SDF gap is **3.134770 mm**.

The worst voxel pair is (3,4,4)/(3,0,4), with an edge-cross-edge SAT axis.
Every normal bucket retains its deepest candidate and all admitted normals pass
the source cone. The examined source samples match exact exposed-face point
distances; they show no new boundary-alignment or quantization offset. The
3.134770 mm difference compares finite point constraints with a pairwise SAT
translation metric. It alone proves neither a missing necessary response nor
the sole dynamic cause. The fresh 23.735771 mm penetration already exceeds the
1.5 mm slop substantially. Dynamic discovery, cache and coupled-island history
are needed to explain how the solve reached this pose.

The separate floor peak at tick 35, Body 26, matches
**6.022347 mm** independent and analytical depth with four contacts. See
[static audit](../reports/cycle5-final-overlap-audit.md),
[raw output](../reports/cycle5-final-overlap-audit.json) and its manifest.

### Final awake island: 25, 61, 97, 133, 169 and 205

These six irregular bodies form a vertical island above the floor. At tick 360,
every instantaneous speed, correction-motion, depth, support and envelope
predicate passes. Body 205 has only **0.366667 s** of quiet time following its
tick-338 speed violation, below the unchanged 0.4 s requirement. The island
correctly remains awake. At tick 300 Body 205 still moves at **0.0931460 m/s**,
so the five-second failure is not just a timer boundary near the end.

The [sleep audit](research/cycle5-final-sleep-audit.md) uses an observation-only
export of the frozen engine and matches all 360 official hashes and every
non-timing CSV field. Its replay trace is identical. Over ticks 240–360 the
island matches 11,020/11,616 rows (94.8691%). All 596 cold rows exceed the
unchanged anchor radius; the nearest compatible previous anchors are
17.011–261.779 mm away. A fully warm tick 337 still exceeds the speed threshold,
so immediate cold misses are not necessary for the late motion.

The final awake pose is archived for inspection, explicitly without claiming a
causal restart with cache history. Future work should isolate coupled support
and real upper-body motion before changing sleep policy or enlarging cache guards.

## Verification limits and diagnostics

- [22/22 component executables pass](../reports/cycle5-attempt3-suite.json),
  including archived tick-329/tick-131 coverage.
- GCC 14 reports 12 array-bounds warnings in fixed-array manifold enumeration
  and `std::sort` analysis. The release log retains them. A
  [bounds audit](../reports/cycle5-attempt3-bounds-audit.md) checks reachable
  indices. The focused persistence test passes ASan and UBSan on frozen source.
  Default LeakSanitizer fails under this environment's `ptrace`; that failure
  remains archived. The successful retry disables leak detection only. This
  is neither a leak-test pass nor full-engine sanitizer coverage.
- The full run has **791 discovery-envelope exceedance diagnostics across 13
  ticks**, despite actual motion at most 0.363891 voxels/substep, below the
  two-voxel guard. These checks have distinct meanings. State stays finite and
  no floor tunneling occurs under the explicit all-occupied-corners-below-plane
  definition. That is not general continuous-collision proof.
- Memory records documented engine capacities and named workspace; process RSS
  is separate. Neither is a portable allocator bound.
- Exact reset and replay apply to this build and trajectory, not every compiler,
  platform or arbitrary scene.

## Stop and proposed next scope

**Gate 1 still fails overlap, timely complete sleeping and maximum physics time.**
Contact coherence now qualifies the regular column, but a performance-only
cycle would leave two correctness failures unresolved.

The proposed next bounded cycle should begin with the saved tick-34 pair and
last irregular six-body island, preserve all limits and capture their dynamic
history before selecting a repair. Finite sampling coverage, coupled solver
convergence and support persistence remain distinct hypotheses. Performance
needs a separate measured budget after correctness; extra geometry sweeps
remain outside the architecture.

This proposal requires the user's next direction under the three-candidate
limit. No fourth Cycle 5 fix, performance cycle or Gate 2/3 implementation has
started. All failed candidates and original measurements remain preserved.
