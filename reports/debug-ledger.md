# Gate 1 debugging ledger

## Research and component baseline

Three research agents studied brick storage/mass/reset, SDF collision/manifolds,
and rigid-body solver/islands before implementation. All five component suites
passed before the first complete fixture attempt. Primary references and limits
are in `docs/research/`.

## Initial run — setup rejected

Source: `11629c7`. Evidence: `baseline.log`, `baseline.manifest.json`, `baseline.csv`.
The independent occupied-voxel SAT check found overlapping bodies in the initial
fixture, so the benchmark rejected setup before any physics tick. There are no
pile timing, sleep, penetration or replay acceptance measurements for this run.

Root cause: the authored lattice translated each body's original grid origin and
then rotated it. Opposite yaw angles shifted neighboring geometric centers toward
one another despite adequate nominal center spacing.

## Fix attempt 1 of 3 — correct the initial fixture rotations

Rotate each 5^3 grid about its geometric center, then place that center on the
same 0.70 m horizontal / 0.75 m vertical lattice. Keep all 216 irregular chunks,
all shapes, rotations, random seed, height levels, material parameters, fixed
steps and acceptance thresholds unchanged. The independent initial-overlap
check remains mandatory. A rejected setup also now prints the offending body
IDs and measured overlap.

This is counted conservatively against the user's three-fix limit even though
the first run never reached physics. The next complete run is `fix1`.

Result: FAIL after 229 completed ticks. P99 25.529996 ms, max 57.131325 ms,
0/216 sleeping, maximum independent dynamic-voxel overlap 0.112515749 m.
The run stopped explicitly at body 199's travel budget (2.008633 voxels per
substep against a limit of 2). Reset was exact, and all 229 completed ticks
replayed bit-for-bit; a complete 360-tick replay was therefore unverified.

The original floor detector conflated falling outside the finite pad with
crossing through it. Diagnostic replay established that body 199 left the pad
at tick 130. It also independently confirmed real covered-floor penetration:
body 7 penetrated 41.9955 mm at tick 21. Subsequent reports distinguish pad
escape from covered-floor intrusion and fail on either condition.

## Fix attempt 2 of 3 — prevent speculative normals from starving real supports

Evidence: `repro-floor.json` and `repro_floor.cpp` reduce the earliest failure to
one body, one floor and one tick. Of eight retained contacts, only one used the
vertical floor normal. Seven diagonal reverse-query contacts were still
21.6–72.1 mm apart and displaced the other extremal floor supports.

Store each physical boundary sample's incident exposed-face normal cone. For
positive-separation speculative contacts, require compatibility with this cone.
The explicitly named 5-degree allowance is an approximation for sampled field
normals, not a proven spatial-error bound. Keep penetrating contacts, SDF-derived
response normals, symmetric sampling, the same reducer, and the eight-contact
cap. Count rejected speculative candidates. No damping, solver-iteration
change, geometry offset or acceptance relaxation is introduced.

One-body/one-tick result: actual floor penetration 0.042059812 m -> 0.000194335 m;
raw candidates 104 -> 53; retained contacts 8 -> 4; omitted normal groups 1 -> 0.

Full fixture result: FAIL (`fix2`). 261 ticks completed; 4/216 bodies asleep at
termination (9 at tick 240). Median 8.086854 ms, P99 17.779856 ms, max 89.058053 ms.
Peak simultaneous contacts fell from 2,961 to 1,706. Maximum independent overlap
was 0.098475446 m, while the solver's maximum cached residual was 0.015989870 m.
Covered-floor intrusion reached 0.056410111 m; no complete floor crossing was
detected. Bodies escaped the finite pad and body 199 later exceeded the unchanged
travel limit. Exact reset and all 261 completed replay hashes passed.

## Fix attempt 3 of 3 — rediscover contacts as the poses advance

Direct evidence is in `fix2-repro-notes.md`, `fix2-repro-tick-25.json`, and
`fix2-repro-tick-31.json`; every exported state matches the recorded run hash.

At tick 31, pair 106/142 has only one admitted old contact. At the final poses,
that very source point still has positive SDF distance (+33.0932 mm), while
newly discovered features have -55.9734 mm distance. At tick 25, all four old
features still have positive distance while new features reach -50.6900 mm.
Updating the normals of the old rows cannot recover an absent feature.

The final candidate regenerates full SDF manifolds at each substep start and
before each of the existing two position sweeps. Positional constraint visits
re-query their physical source points; a final fresh narrowphase supplies
residuals, contact links and sleep eligibility. Actual broadphase bounds update
for the new poses. This may require seven geometry passes per outer tick.

The two substeps, six velocity iterations, two position iterations, material,
travel bounds, sleep thresholds, fixture and acceptance values stay fixed.
No additional physical warm-start application or velocity damping is allowed.
The performance cost must be measured, and general CCD remains unproved.

Full fixture result: FAIL (`fix3`), after all 360 ticks. Source
`84b4ab644d91dd43ebca0508f03793f4e71fcbb2`. Median 29.658795 ms, P99 56.052752 ms,
max 100.274996 ms. Sleeping: 36/216 at tick 300, 48/216 at tick 360. Maximum
independent dynamic voxel overlap: 0.038723826 m. Covered-floor intrusion:
0.022698334 m. No complete floor crossing was detected, but five body centers
left the finite pad. All state remained finite. Reset took 0.046991 ms and
all 360 replay hashes matched exactly.

The targeted missing-feature pair now passes its component regression: fresh
SDF penetration and reported penetration both 5.348 mm, SAT overlap 9.913 mm.
The full fixture still fails geometry, sleep and timing. Final snapshot/pair
exports reproduce the unchanged failed run; they are documentation, not a
fourth candidate or a new physical experiment.

**STOP: the three distinct fix attempts are exhausted. No further engine
changes are authorized by the current mandate.** Reporting, exporting the
required minimal reproduction, and delivering the branch continue. Gates 2
and 3 remain unstarted.

## Cycle 2 authorization and frozen diagnosis

The user authorized a NEW three-attempt cycle focused on contact geometry,
followed by one full discovery per substep, on 9 December 2026. The preceding
STOP remains the historical Cycle 1 decision; it does not prohibit the newly
authorized work. Gates 2 and 3 remain blocked. See `docs/cycle2-plan.md`.

Before any new engine candidate, the restored baseline reproduced the exact
archived static pair and passed its component suite. Three independent agents
audited source sampling, the scalar field, and solver/cache semantics.
The diagnostic confirmed that original surface corners were already present,
but the target field reconstructed +50 mm at a true isolated-cube corner and
+31.25 mm at an edge midpoint. In the archived pair, one true interior original
sample was field-positive and discarded by the speculative cone test. Dense
surface sampling did not remove the field's geometric bias. Evidence:
`cycle2-baseline-static.log`, `cycle2-geometry-audit.json`.

### Cycle 2, attempt 1 of 3 — preserve the voxel zero surface and search faces

Hypothesis and regression contract were recorded before implementation in
`docs/cycle2-plan.md`: boundary-aligned h/2 field nodes, unchanged signed int8
storage and physical h/4 quantization, derivative-consistent constraint rows,
bounded continuous face/edge witness search. No acceptance or fixture changes.
The unchanged static SAT overlap must remain unchanged; an isolated normal
solver run measures whether the new contacts actually reduce overlap.

Result: FAIL at source `1a194b7`. The corrected cube boundary and scalar-gradient
checks passed, but the existing collision suite rejected horizontal normals in
the flat-support case. The independent Cycle 2 regression also failed because
the broad planar patch lacked three upward support contacts. Neither check
reached the moving two-body test, and no full-pile run occurred.

Read-only contact export (`cycle2-attempt1-planar-audit.*`) found 139 candidates
reduced to eight rows: exact-zero horizontal/diagonal contacts occupied multiple
normal buckets and displaced floor supports. The old compatibility filter ran
only at positive separation; newly exact-zero field contacts bypassed it.
The candidate and local-check source/binary hashes are preserved in
`cycle2-attempt1-local.manifest.json`. No post-failure method change was hidden
inside attempt 1.

### Cycle 2, attempt 2 of 3 — validate zero-gap contact compatibility

Extend the existing source normal-cone check from strictly positive separation
to all nonpenetrating separation (`q.distance >= 0`). Preserve every negative
contact, the same cone angle, field representation, search bounds, contact cap,
solver settings, and acceptance thresholds. No epsilon or geometry padding is
introduced. This is counted as the second distinct fix, before any pile run.

Result: FAIL at source `5a2515c`. The static boundary and broad-support tests now
pass. The archived pair has six contacts; its SAT overlap falls from 38.723826 mm
to 27.915606 mm after one tick and 25.514603 mm after 60 ticks. It never reaches
the unchanged 25 mm bound. The final four contacts report a maximum normalized
field residual of exactly 12.5 mm, so the solver stops at its existing slop.
Exact replay is not claimed for this failed check, which stops before replay.
See `cycle2-attempt2-local.*` for source/binary hashes and raw measurements.

The component suites passed math, brickmap, collision, independent SAT, and the
previous floor reproduction. World tests additionally failed the existing
sleep-disabled stack stability requirement. There was no discovery-pass change
and no full-pile run.

An unchanged-code pair diagnosis reproduced the tick-60 SAT result and found
the deepest row's nominal target anchor 6.225081 mm inside actual geometry.
Its phi/|gradient| length is 12.5 mm, while the same field-normal ray reaches
the real zero surface after 20.465230 mm. The next row's nominal anchor remains
6.435255 mm inside. See `cycle2-attempt2-pair-diagnosis.*`. This is failure
analysis, not another physical candidate.

### Cycle 2, attempt 3 of 3 — project interior witnesses to the field zero surface

Final authorized hypothesis: retain the boundary-aligned quantized field and
its current query-point normal, but find the first actual exit along that normal
for negative field queries. Traverse the half-grid within the existing six-voxel
band; undefined field data, a non-exiting zero touch, or an exhausted budget must
fail explicitly. The resulting separation is a directional ray distance, not
Euclidean signed distance or SAT minimum translation. Positive queries retain
their existing rule. No penetration-slop, fixture, iteration, or acceptance
threshold changes are allowed.

Patch search continues to minimize raw phi using its analytic derivative.
Every projection probe is counted, including position-row refresh work. The
paired regression additionally checks returned negative-query target anchors
against independent exposed voxel rectangles. Seven discovery passes remain
until the isolated recovery AND existing component tests pass.

Geometry stage: source `bda261e`. The implementation passes the unchanged physical
zero-surface, derivative and broad-support checks. The archived pair falls from
38.723826 mm SAT overlap to 15.986507 mm after one response tick, remains there
through tick 60, and returns six initial contacts and three final contacts. Its
initial exit-ray constraint depth is 40.740853 mm; this is a different quantity
from raw phi or SAT. Independent rectangle checks validate target anchors.

Two test-contract defects were corrected without changing physics or thresholds:

- `ec47f00`: the new replay test had taken its reference hash before
  `captureBaseline()`, which intentionally clears dirty-brick metadata included
  in canonical state. Capture first, then check immediate reset equality and
  unchanged geometry. The original failed log and corrected run are preserved.
- `1ee8cd7`: an older flat-contact assertion equated a 10 mm vertical intrusion
  with the new oblique ray length (10.392 mm). Check actual vertical anchor gap
  instead, preserving normal direction, unit length and anchor consistency.
  Analytical solid-box boundary assertions were also added to the final source.

The seven-discovery geometry candidate then passed all prerequisites, including
60/60 pair replay and the existing sleep-disabled stack test. Evidence is in
`cycle2-attempt3-local-snapshot-corrected.*`,
`cycle2-attempt3-collision-contract-corrected.*`, and the component logs. Its
two-body median was 0.515356 ms; no full-pile timing was taken at this stage.

As authorized in the frozen plan, the same third candidate then reduced geometry
discovery to exactly once per substep. Final implementation is
`95100aeb7142123f23e12d4de225908e1a2c4587`. Retained rows query current fields during
each position visit and final reporting; final residuals are explicitly scoped
to retained witnesses. Warm-start impulses apply once per substep. Cumulative
integration and position motion are checked against the existing two-voxel limit.
Discovery-envelope excess is counted and blocks sleep; it is not a proof of
contact-feature coverage and does not trigger an extra geometry pass.

The two-pass local pair still reaches 15.986507 mm after tick 1, has six initial
contacts and three final contacts, passes exact reset plus 60/60 replay, and
measures a 0.149130 ms two-body median. All seven component executables pass.
The earlier missing-feature case has zero independent overlap. The no-sleep
stack's tail speeds are 9.64742e-15 m/s and 2.06584e-14 rad/s, with 1.3982e-7 m
lower-body drift. The two-pass component evidence is preserved under
`cycle2-attempt3-two-pass-*` with source and binary manifests.

### Cycle 2 final full-pile outcome — FAIL; stop after attempt 3

The unchanged 216-body, 23,368-voxel fixture completes only 40/360 ticks. The
second substep of tick 41 throws:

```text
CCD_BUDGET_EXCEEDED: actual body=28 substep=1 stage=position
cumulative_surface_travel=2.03697 voxels/substep; limit=2
```

This is accumulated translation length plus radius-weighted rotation, including
the proposed correction before it is applied. It is not a 203.697 mm measured
center displacement. The abandoned tick has no completed-tick metric row.

The independent dynamic overlap already fails at tick 37: 48.535154 mm for pair
156/192. Covered-floor intrusion reaches 37.147117 mm at tick 40. Maximum final
retained-feature residual is 28.723404 mm. Sleeping at five seconds is not
measured; zero of 216 bodies sleep at tick 40 (0.666667 s). All completed states
are finite; no complete floor crossing or pad escape is observed in this prefix.

Prefix physics median / P95 / P99 / max: 10.336294 / 72.880311 / 74.541835 /
74.541835 ms. Eighteen ticks have no contacts. The 22 contact-bearing ticks have
median 34.474416 ms and all exceed 4.5 ms. Narrowphase is 94.35% of aggregate
physics time. This run's EPYC 7763 differs from Cycle 1's EPYC 9V74, so the cycle
medians are not a controlled speedup comparison. Independent validation runs
outside the physics timer.

Reset is exact in 0.081603 ms; all 40 completed replay hashes match. Full
360-tick replay remains unqualified. Peak contact rows: 1,643; peak process RSS:
61,120,512 bytes; engine-accounted memory: 59,002,664 bytes. Exactly two full
discoveries occur in each completed tick. The prefix contains 6,179,941 field
probes, 968,368 included projection probes, 496,448 patch searches, 131,019 search
limit/stall hits, 65 omitted normal groups and 508 discovery-envelope excesses.
Search-limit and envelope counts expose limitations; they do not themselves
prove the cause of a particular overlap. Reported projection failures are zero
over completed ticks, not a completeness certificate.

Raw evidence: `cycle2-attempt3-gate1.{json,csv,log,manifest.json}`. Final failure
exports and replay verification are linked from `cycle2-remaining-failure.md`.
The current status explains the measured scopes and remaining hypotheses.

The unchanged-code failure export matches all 40 archived state hashes and every
per-tick SAT value exactly, then reproduces the same tick-41 exception. Fresh
discovery at the worst completed pose (tick 37, pair 156/192) finds 109 candidates
and retains eight, with 52.737614 mm maximum exit-ray depth and no omitted normal
groups for that pair. All eight returned anchors lie on exact voxel boundaries
and their exit-ray lengths match independent geometry along their normals.
The world-global retained-witness maximum at that tick was 20.399820 mm. Fresh
discovery can therefore detect a deeper constraint than the retained set reports;
this case is not the earlier false-anchor defect. The evidence does not yet show
when that feature appeared or which coupled correction lost sufficient coverage.
By tick 40, even retained rows have 28.723404 mm residual. Fixing missing features
alone has not been shown sufficient to restore coupled convergence, though
missed earlier contacts could still cause the final residual. No physical change
follows this diagnosis.

The final read-only `cycle2-floor-support-audit.{md,json}` also records an absent
deepest floor corner and a final vertical support with positive separation,
despite zero omitted normal groups. Candidate admission before reduction was
not captured, so the exact selection stage remains a hypothesis. This is algebra
on the exported state and source inspection only: no engine queries or steps.

**STOP: Cycle 2's three distinct fix attempts are exhausted. No fourth physical
repair, threshold relaxation, or Gate 2/3 implementation is authorized.** Only
read-only failure reproduction, documentation and delivery continue. Further
physics work requires the user's direction under the bounded-debugging mandate.

## Cycle 3 authorization and diagnosis

The user authorized a NEW maximum of three fixes and selected keep local/private,
with no push until Gate 1 passes. Read `docs/cycle3-plan.md`. Three agents traced
candidate selection, retained contact identity/motion, and finite analytical
floor geometry before implementation. The frozen Body 26 trace matches every
archived manifold field exactly. The floor corner is admitted but loses within
bucket area selection to a separated extremum. The per-bucket/global minimum
rules already hold in that pose; penetration priority does not.

The frozen trajectory trace matches all 40 hashes and reproduces the same
tick-41 guard. Pair 156/192 loses nearby speculative witnesses to distant
shoulder points before integration. A cold two-body one-tick case reproduces
zero initial SAT becoming 38.228603 mm, with fresh constraint 45.909657 mm but
retained residual zero. Nine penetrating buckets also genuinely occur in the
old trajectory; the new eight-row/deepest-preservation conflict will be explicit.

### Cycle 3, attempt 1 of 3 — contact priority and certified floor support

Hypothesis: penetration first, then candidates inside the unchanged base contact
margin, then farther motion-envelope candidates. Area selection stays within
the highest remaining class. Preserve every penetrating bucket minimum/global
minimum and fail explicitly if more than eight such buckets demand slots.
Combine this with the user's permitted exact floor-top path inside a certified
finite static slab domain, preserving analytical refresh, edits and reset.

No solver iterations, material settings, acceptance tolerance, sleeping criteria
or fixture changes. No general optimization or threading. Keep exactly one full
world discovery per substep. See the plan for regression order and exact API.
Status: implementation beginning; measured outcome will be appended without
changing this hypothesis after a failure.

The assembled candidate now builds cleanly with the recorded release flags
(`cycle3-attempt1-build.log`). New implementation files are `src/manifold.cpp`
and `src/plane.cpp`. World includes contact kind in cache identity and canonical
hashing, dispatches the certified finite plane, and refreshes its exact anchors
without field queries. Benchmark counters distinguish analytical work. The
existing collision test's nine-penetrating-bucket case now expects the explicit
capacity error required by the user's invariant; speculative-only omission
remains visible and bounded. This changes the asserted contract, not an
acceptance threshold. No executable test or candidate physics run has happened
at this checkpoint. The candidate will be committed before validation.

Measured candidate `14669aa`: eight priority properties and the dedicated plane
suite pass. Body 26 intrusion falls from 37.147117 mm to 12.499987 mm after one
tick and remains within that bound through 60 ticks; reset/replay is 60/60 exact,
and the interior floor case uses zero SDF probes. The incoming two-body case has
zero SAT after its first tick, maximum 0.584692 mm SAT over 60 ticks, maximum
fresh depth 0.275628 mm, and 60/60 exact replay hashes. The prior Cycle 2 pair
recovery and independent overlap-oracle tests also pass.

The first `make test` stops at an obsolete error-type assertion: a chunk fully
embedded in a certified solid 4 m box now reaches the exact analytical path and
throws `CCD_BUDGET_EXCEEDED: actual ... stage=position` at 25.5623 voxels proposed
motion, rather than the old SDF `NARROWPHASE_` error. The read-only diagnostic
copy `cycle3-attempt1-world-error-trace.*` records that exact exception. The
correction was rejected, so this is not a silent loss of collision response.
No production method changes follow this result. Update that assertion to the
specific analytical motion-guard contract and preserve the SDF error contract
with an additional genuinely edited-box case, which is ineligible for the
analytical certificate. This is a test-path correction within attempt 1, not
a new physical repair or relaxed tolerance. Archive and rerun the full suite.

The final attempt-1 suite passes at `6d853fe` with unchanged production physics
from `14669aa` (`cycle3-attempt1-suite-final.*`). The unchanged 216-body gate
then FAILS: 28 completed ticks, exception during tick 29 for pair 72/108:
`MANIFOLD_PENETRATING_BUCKET_OVERFLOW: required=9 capacity=8`. The nine active
penetrating buckets are 0, 1, 3, 4, 5, 8, 9, 12 and 13. No bucket minimum is
silently evicted to continue. This is the first measured physical failure of
Cycle 3 and consumes attempt 1. Two physical fixes remain authorized.

The completed prefix already exceeds independent overlap tolerance: 32.301441
mm at tick 28, pair 55/91. Maximum covered-floor intrusion is 17.065920 mm;
maximum retained-contact residual is 12.557928 mm. Zero bodies sleep at tick 28;
five-second sleeping and six-second persistence are unmeasured. Prefix state is
finite with no recorded full-floor crossing or pad escape. Reset is exact in
0.026369 ms and all 28 completed replay hashes match. This is not a 360-tick
replay pass.

Completed-prefix median/P99/max physics: 0.321095 / 23.329293 / 23.329293 ms.
Eighteen of 28 ticks have no contacts. The ten contact-bearing ticks have median
8.699102 ms, and the six dynamic-contact ticks have median 13.154541 ms.
Narrowphase occupies 86.744064% of aggregate physics time. CPU is EPYC 9V74,
different from Cycle 2's final run; these are not a controlled speedup measure.
Peak contacts 528; engine memory 58,896,496 bytes; process RSS 60,616,704 bytes.
There are two full discoveries per completed tick, 754,209 SDF probes, 120,416
analytical evaluations (6,600 refresh evaluations included), 2,627 analytical
discovery rows, and 33 discovery-envelope excesses. Aborted-tick work is outside
these completed-tick counters. Full evidence is `cycle3-attempt1-gate1.*`.

Next work is read-only diagnosis of the new pair overflow and preceding
independent overlap. Two agents share a frozen replay and must match all 28
hashes and the exact exception before interpreting their instrumentation. No
second physical hypothesis has been selected or implemented yet.

### Cycle 3, attempt 2 of 3 — unique constraints and consistent SDF boundary normals

The shared diagnostic replay now matches all 28 state hashes, all archived SAT
values, and the exact overflow including nine deepest feature IDs. Both overlap
failures develop during integration, with no preceding position correction on
either pair. Pair 55/91's four negative rows have exactly identical geometry
under different IDs; the reducer retains one and then blocks all 123 separated
supports because three duplicate IDs remain unselected. Pair 72/108 has twelve
distinct negative geometries, so deduplication alone is not a sufficient repair.
All nine later overflow features were already admitted with 1.651355–8.902194 mm
positive gaps and were discarded. The recorded cold two-body inputs and a
four-body column reproduce the failure with public APIs and exact replay.

The geometry audit finds all 132 negative overflow samples inside real occupied
voxels and all ray anchors on actual exposed rectangles. The interior field ray
directions are nevertheless inconsistent with their boundary normals: the
required bucket minima differ from their exit-face directions by 6.87–44.37
degrees. This is not a false sign and does not justify deleting negative rows.
The pre-integration bucket-12 witness already has 44.53-degree target-face
disagreement. See `cycle3-attempt1-overflow-report.md` and
`cycle3-attempt1-overflow-world.md` for the full independent diagnosis.

Attempt 2 first canonicalizes exact contact geometry before priority counting:
same kind, A/B anchors, normal and separation, lowest feature ID wins. No epsilon
merges; distinct normals or lever arms remain distinct constraints. The original
raw candidate counter stays raw; a separate duplicate counter reports aliases.

Second, replace the inconsistent interior ray direction by a local closest
boundary query on the same quantized SDF zero set. Use the existing verified
first-exit ray as a finite distance upper bound. Enumerate half-grid face tiles
within that bound, admit only four-zero-node tiles with opposite signed field
probes across their interiors, and compute the closest point on each finite
tile. The normal points from the interior query to the closest zero-surface
point. Sharp-edge normals then follow the point-to-edge direction rather than
an arbitrary single tangent plane. Recheck the actual emitted anchor and the
first outward exit along the selected normal. Missing field data, no certified
tile, inconsistent exit, or a violated reliable band remains an explicit
ProjectionUnresolved error. Every scalar probe is counted inside narrowphase.

This query uses quantized-field nodes and signs, not occupancy-derived response
normals or dynamic bounding-box response. The h/2 grid alignment means each
half-grid cell lies inside one physical voxel; its nonzero samples share a sign
and its physical boundary consists of zero face tiles. Validation will check
that assumption against independent exact occupied-face geometry, including a
reentrant corner, before dynamic tests. A tangent-plane iteration was considered
but rejected before implementation because a single derivative at a reentrant
corner need not represent its valid normal cone.

Fourteen buckets, eight-row cap, per-bucket deepest preservation, strict priority
over unique geometry, four support rows per bucket, solver sweeps, two full
discoveries, materials, slop and all gate thresholds remain unchanged. Exterior
field linearization is unchanged. Freeze and test the assembled candidate before
making any physical follow-up. No attempt-2 physics has run at this entry.

Attempt 2 measured at `fa99ac9`: all eleven priority properties and all five
independent SDF boundary cases pass. The formerly oblique frozen support now
has distance -0.976566942 mm and exact local normal (0,1,0), agreeing with the
independent exposed-face reference. Concave edge/corner cases produce their
correct point-to-boundary cone normals. Existing component regressions pass,
including the original tick-329 pair (now 12.5 mm SAT after one tick), the floor
case and the earlier tick-37 two-body case. Pair 55/91 passes 60 ticks with
maximum SAT/fresh depth 2.100799 mm and 60/60 exact replay hashes.

Attempt 2 FAILS its new small prerequisites: pair 72/108 reaches 34.209783 mm
SAT after one tick (fresh depth 32.134629 mm, retained residual zero); the
four-body column reaches 31.402154 mm SAT (fresh 29.159244 mm). The full suite
reproduces these failures. No full 216-body gate is run on this candidate because
the required small-scene prerequisites fail. This consumes physical attempt 2;
one final physical fix remains authorized. Evidence is
`cycle3-attempt2-{priority,sdf-boundary,incoming,suite}.*`.

### Cycle 3, attempt 3 of 3 — refresh the admitted witness pool

The remaining failure is now demonstrated with geometrically consistent
interior normals. Previously admitted near witnesses become penetrating while
the selected support points separate. Requerying only those selected points
cannot introduce the missing witnesses. The final hypothesis retains each
pair's raw admitted source witnesses from its ordinary discovery and refreshes
and re-reduces that pool during position solving. It does not add source points,
search source patches again, or rebuild broadphase during a pool refresh.

Keep exactly two full geometry discoveries per tick and the existing two
position sweeps per substep. Before each position sweep, re-evaluate the stored
pool against current transforms, admit current distances within the unchanged
base margin, and apply the unchanged reducer. A final pool refresh supplies
telemetry, contact links and the cache. This gives five explicit pool-refresh
sweeps per completed tick, separately counted from full discoveries. Each active
pair still has at most eight solver rows, with the same fourteen normal buckets,
deepest preservation and strict priority over unique geometries. No velocity
iterations or warm impulse applications are added. Current-pose row refresh
within each solve continues to account for intervening corrections.

All pool/node/field queries and reduction work stay inside the physics timer.
Record pool evaluations, generated active rows, peak pool size and allocated
pool memory. Cache identity remains source feature, shape revisions and contact
kind; a re-admitted position row must not reapply a velocity impulse. Snapshot
state and fixed timestep remain unchanged. The pool is ephemeral within one
substep, not a replacement for a full next-substep discovery or general CCD.
New pairs/features outside the admitted pool remain a known coverage limit.

The frozen one-body, two-body and four-body regressions, all existing component
tests and independent SAT thresholds stay unchanged. Run the full pile only if
all prerequisites pass. If this final physical candidate fails, stop engine
development and preserve the result under the user's three-attempt mandate.

Attempt 3 measured at `9fd6f79`: all fourteen component executables pass.
Body 26's isolated floor intrusion is reduced from 37.147117 mm to 12.500000 mm
after one tick and stays within that bound for sixty ticks. The original
tick-37 pair has maximum SAT overlap 0.584791 mm over sixty ticks. Pair 55/91,
pair 72/108 and the floor/36/72/108 column now pass their unchanged small-scene
criteria, with maximum SAT overlaps 2.100799, 15.094110 and 14.191399 mm. All
recorded sixty-tick replays match exactly. This qualifies the prerequisites for
one unchanged full-pile acceptance run, not Gate 1 itself.

The final 216-body run FAILS: 260/360 completed ticks, then the predicted-travel
guard during tick 261 reports body 185 at 2.003869 voxels/substep against the
unchanged limit 2. Maximum independent SAT overlap is 40.640341 mm at tick 131,
pair 24/60. Maximum covered-floor intrusion is 28.851895 mm. Five simulated
seconds are not reached; zero of 216 bodies sleep at the final completed state
at 4.333333 seconds. A body center first leaves the finite pad at tick 148.
Nearest-rank P50/P99 physics times are 674.062237/929.219427 ms; the conventional
midpoint median is 675.371733 ms. Narrowphase accounts for 99.199908% of the
completed-prefix physics time. Reset takes 0.079239 ms and restores the exact
initial state; all 260 completed replay hashes match. The incomplete prefix
does not qualify the requested 360-tick replay or five-second sleeping result.

Evidence is `cycle3-attempt3-{candidate-pool,incoming,suite,gate1}.*`, with an
offline counter/timing reconciliation in `cycle3-final-metrics.{md,json}`.
The measured source and benchmark binary hashes are frozen in the gate manifest.
This is not a threading-only gap: geometry, containment, completion and sleeping
remain unqualified. No general performance optimization was attempted.

**STOP: all three authorized Cycle 3 physical fixes are exhausted.** No fourth
repair, threshold change, Gate 2/3 implementation or GitHub push is authorized.
Only read-only frozen failure reproduction, documentation and a local/private
checkpoint continue before asking the user for the next direction.

Read-only final diagnosis: the separate instrumented replay persisted 248
exactly validated ticks before an external execution interruption. It was not
restarted. Its complete tick-130/131 contact trace survives. All fourteen
recorded reductions obey the protected-minimum, priority and capacity rules.
In the final sweep, floor corrections change the selected corner's normal from
vertical to lateral and make a previously omitted, already admitted vertical
point deepest. The pair does not reselect before its turn. Upper-neighbor
corrections deepen it further. Final reporting reselects the 37.100778 mm point
after the last correction, with SAT overlap 40.640341 mm. Fresh full geometry
finds 36.960487 mm, so missing pool coverage does not explain this peak.

A public static two-body pose reproduces those SAT/fresh values exactly. Cold
two/four-body continuations from ticks 129/130 recover or remain below 25 mm;
they do not reproduce the full warm dynamic peak. Original impulse-cache state
and omitted Body 102 remain unresolved context. This limit is explicit in the
contact and world reports rather than treated as a passing minimal dynamic repro.

Body 185 leaves the finite pad and has no final links with gravity-only linear
motion from ticks 176 through 248. A single-body continuation from that captured
state completes twelve ticks and repeats the exact 2.003869-voxel predicted guard
at equivalent tick 261/substep zero. Reset repeats all twelve hashes and the
exception. The original production run's 260/260 replay remains separate valid
evidence; the interrupted diagnostic is not reported as a full 260-tick replay.
The peak covered-floor body/tick attribution was not persisted and is explicitly
unavailable. No production source or threshold changed during this diagnosis.

## Gate 1 Cycle 4 — user-authorized solver/fixture redirect

The user authorizes at most three new physical candidates and rejects further
mid-solver geometry/candidate-pool reselection. Research and a frozen90-tick
profile precede this candidate. The profile matches all90 archived hashes and
all53 non-timing columns. Its top exclusive sampled CPU costs are interior SDF
projection76.38%, field evaluation14.75%, contact reduction2.72%; these are CPU
sample shares, not uninstrumented wall-time shares or predicted speedups.

### Attempt 1 of 3 — explicit infinite floor and bounded fixed-anchor solve

Implement the coherent redirected candidate described in `docs/cycle4-plan.md`:
explicit infinite floor fixturev2, four substeps,4velocity/2position sweeps,
1.5mm slop,.25 correction strength,5mm scalar and common-multiplier surface
caps,5mm base speculative margin. Remove all in-solver/final geometry queries
and raw candidate pools. Freeze discovered world normals/local anchors and use
algebraic gap updates. Retain independent SAT/floor verification and motion
guards; label anchor residuals honestly. Add position-motion quietness to island
sleep so numerical position movement cannot be hidden by unchanged velocities.

The original tick131 floor correction has been reconstructed independently:
5.530331mm center translation,1.851369degrees rotation and19.735719mm surface
motion bound from a12.314559mm full-strength constraint correction. Its mass
and inertia signs are correct. Reducing slop alone would strengthen that update;
the relaxation and caps must accompany it. No assertion that these values
qualify the full pile is made before running the frozen candidate.

The new plane is an explicit static geometry kind with empty voxel storage;
ordinary finite editable floors remain finite. The benchmark changes geometry
by user authorization and records that revision. No Gate2/3 implementation or
GitHub push is authorized. No modified physics has run at this ledger entry.

Attempt 1 result: **FAIL**, measured source
`49cec93cf706625f66e5d4b007020b1d49ae5080`. All 16 component executables pass.
The versioned infinite-plane fixture completes 360/360 ticks, with finite state,
no complete floor crossing, exact reset in 0.059750 ms, and all 360 replay hashes
matching. Four discoveries per tick and zero position/final geometry queries or
candidate refreshes satisfy the architectural contract. Both 5 mm correction
caps hold; the maximum per-row rotation is 0.008761752 rad.

Independent maximum SAT overlap is 32.460272 mm at tick 339, pair 64/100. Global
floor intrusion reaches 14.691421 mm at tick 332, Body 25. Only 1/216 bodies sleep
at tick 300 and 3/216 at tick 360; final maximum physical linear/angular speeds
are 3.491238 m/s and 7.653828 rad/s. Fixed-anchor residual peaks at 19.674031 mm
and must not be substituted for independent geometry. Physics midpoint median,
nearest-rank P99 and maximum are 411.238535, 474.797819 and 729.904341 ms.
Narrowphase accounts for 98.346803% of total physics wall time. Peak retained
contacts: 1,533; peak engine memory: 55,458,252 bytes. Full evidence is
`cycle4-attempt1-{suite,gate1}.*` plus individual check manifests.

### Attempt 2 of 3 — cache immutable quantized-field boundary certificates

The frozen profile identifies repeated interior zero-tile enumeration and
certification as the dominant CPU cost. Build those same tile certificates once
after a shape's SDF bake, and index them in the original axis/plane/row order.
Preserve unavailable-sign failures, exact tie order, both first-exit traces,
field-derived corner/edge normals and final anchor validation. Include cache
allocation in memory and count actual work, not simulated old query counts.

This is a semantics-preserving cost hypothesis, not a claim to repair the
remaining physical failure. It conservatively consumes the second candidate.
No solver constants, discovery count, contact reducer or acceptance limits may
change in this candidate. Require representative query equivalence and all 360
physical state hashes to match Attempt 1, alongside the component suite and
full acceptance report. If equivalence fails, report it explicitly; no hidden
physics revision is allowed. Source will be frozen before its first execution.

Attempt 2 result: **FAIL Gate 1; PASS exact cost-change equivalence**, measured
source `804f7cdb0f1cd9e32ac71fc3e98c18ff235ad013`. All 17 component executables
pass, including 1,724 differential query checks, 777 independent physical
interior distance/anchor checks, ordered errors and edit/reset coverage.
The full fixture completes 360/360 ticks with exact reset (0.057827 ms) and
360/360 matching replay hashes. Against Attempt 1, all 360 state hashes and
all 21,960 checked non-cost CSV observations match exactly. SAT, floor intrusion,
sleeping, contact rows and motion diagnostics are therefore unchanged.

Physics midpoint median/P99/maximum are 160.020804 / 198.580491 / 219.776201 ms;
narrowphase is 95.844997% of aggregate physics time. Runtime field probes fall
from 545,196,802 to 363,334,624. The immutable cache owns 1,706,688 bytes for
132,048 certified boundary tiles and takes 462.031852 ms to build across the
216 shapes, included in 7,377.006632 ms total setup. Engine-accounted memory
peaks at 57,208,140 bytes; process RSS at 60,215,296 bytes. Cached candidate
visits and old dense tile tests have different meanings and are not treated as
an equivalent work counter. Evidence: `cycle4-attempt2-{suite,gate1}.*` and
`cycle4-attempt2-equivalence.json`.

The new sidecars reproduce Attempt 1's exact peak state hashes, occupancy and
poses: SAT tick339/pair64/100 and floor tick332/Body25. These are sampled static
geometric reproductions, not full warm dynamic islands.

### Attempt 3 of 3 — wake through discovered contacts, preserve support queries

Frozen six-body diagnostics prove a separate false-wake defect: two quiet,
noncontacting bodies repeatedly wake each other because their expanded AABBs
overlap. The actual 5.519578 mm gap is above the 5 mm contact margin; the bodies'
poses remain unchanged and their velocities are approximately 1e-18. Their
sleep timers reset after sleeping at ticks344/347. This is a wake-policy error,
not a reason to relax speed thresholds or force sleep.

The final candidate separates conservative query components from actual wake
components inside the existing discovery. Query each eligible pair once,
including sleeping supports in a potentially active component, and stage its
at-most-eight rows. Then propagate waking only through nonempty reduced dynamic
manifolds connected to an originally awake body. Speculative rows participate
because they may receive impulses. Static floors never join dynamic islands.
Filter untouched sleeping pairs before hydration, solver metrics and residual
collection; assert no submitted row has a sleeping dynamic endpoint. Preserve
pair/row order and account for staging allocation explicitly.

No geometry, contact normal, velocity/position solver setting, sleep threshold,
motion guard or acceptance limit changes. The newly awakened body's initial
travel envelope has the same documented limitation as before; retain its
diagnostic and the actual-motion guard. New tests cover empty broadphase pairs,
shared-floor isolation, a speculative impact with an earlier floor-support
pair, exact replay and the one-discovery contract.

The diagnostics also expose an unresolved contact-model concern: the regular
stack's captured pair has five lateral penetrating rows and only three vertical
supports. Those five side rows fail the existing source-cone compatibility
check when evaluated on negative gaps, which currently bypasses that check.
This observation is not proof that pruning all such rows is safe. The irregular
column also remains physically unconverged. Do not claim the wake fix repairs
those problems or add an unmeasured sweep-order/geometry change. This is the
third and final authorized candidate; freeze before any execution and stop
physical revisions afterward if the gate still fails.

Attempt 3 result: **FAIL**, measured source
`b7853470860729a88fc20f7ca617a00122eb5614`. All 18 component executables pass.
The fixture completes 360/360 ticks without exception, with finite state,
unchanged motion guards, exact reset in 0.067241 ms and all 360 runtime replay
hash comparisons matching. The no-refresh architecture and 5 mm per-row caps
hold. Peak staged-manifold allocation is 403,760 bytes and is accounted for.

Independent SAT reaches 33.039355126 mm at tick 357, bodies 10/46; infinite-floor
intrusion reaches 14.447889962 mm at tick 337, Body 28. Fixed-anchor residual
also exceeds the gate at 30.423034684 mm. Sleeping is 4/216 at tick 300 and
5/216 at tick 360. Physics midpoint median/P99/maximum are
162.6716245 / 228.444351 / 252.143781 ms; narrowphase is 95.944361% of total
physics time. Peak retained contacts are 1,532, engine-accounted memory
57,604,892 bytes and process RSS 60,395,520 bytes. There are eight actual
contact wake events and 3,823 staged sleeping rows discarded. See
`cycle4-attempt3-{suite,gate1}.*` and the final independent audit.

**STOP: all three authorized Cycle 4 candidates are exhausted.** No fourth
engine revision, changed gate, Gate 2/3 implementation or GitHub push follows.
Only read-only frozen reproduction, documentation and private delivery continue.

Post-stop static reproduction: the final saved two-body SAT pose reproduces
33.039355125922126 mm exactly, with eight fresh contacts from 92 candidates and
30.405578045668680 mm fresh SDF depth. The saved floor case reproduces
14.447889962174077 mm exactly, with its deepest corner retained among four
contacts and zero SDF queries. All four reconstructed grid transforms are
bit-identical to their sidecars. This reproduces static geometry, not the full
warm impulse cache or dynamic causal chain. No World step runs in that program.

Post-stop minimal dynamic reproduction: one unchanged final-engine regular
six-cube run completes 360 ticks. It still reaches 41.471532 mm SAT at tick 245
and has 0/6 sleeping at five seconds. All six sleep at tick 351 (5.85 s) and
remain asleep. Body records match the earlier frozen diagnostic through tick
344; the first difference is that Body 1 stays asleep at 345, and Body 2's old
false wake at 348 also disappears. The policy defect is repaired, while the
earlier physical failure remains. No irregular rerun, configuration variant or
new engine change was made. Its diagnostic median/P99 are 4.441835/6.489580 ms,
not a 216-body qualification result. Source, object, executable and input hashes
are archived with both reproductions.

## Cycle 5 — authorized contact coherence, three-candidate limit

The user explicitly authorized a new bounded Cycle 5 and publication of completed
work. This supersedes the historical Cycle 4 implementation/no-push stop for the
specified scope. Keep four substeps, one discovery per substep and all correction,
sleep, material and motion settings. No general speed work or threading.

### Preflight — frozen baseline and negative geometry control

The new observational six-cube prerequisite reproduces the final Cycle 4 engine
exactly: 41.471531690254818 mm SAT at tick 245, 14.762954434126951 mm floor intrusion
at tick 247, 0/6 sleeping at five seconds and persistent 6/6 sleep from tick 351
(5.85 s), with all 360 reset/replay hashes matching. Actual internal warm matches
are 30,341 / 50,655 rows (59.8973448%). The previously reported 0% optimized
witness reuse was an external observer statistic, not the complete cache rate.
See `cycle5-baseline-column.*` and its immutable observer/equivalence record.

Read-only static analysis finds that blindly applying the source-cone filter to
penetration removes ALL eight raw contacts in the tick-329 repro. Four of those
witnesses instead have source-compatible raw SDF gradients, and the existing
bounded first-exit trace succeeds for all four. Reduction yields three contacts
with 40.740853 mm deepest ray separation for 38.723826 mm independent SAT. The
captured flat stack retains four vertical supports; its five laterals have no
compatible raw-gradient recovery. This is the reason for a qualified fallback,
not a license to prune the archived edge contact.

### Attempt 1 of 3 — compatible exits and guarded coherent cache

Proposed complete candidate, to be frozen before its first measured execution:

- Keep a nearest certified SDF exit only when its outward direction opposes the
  source feature cone. Otherwise, a penetrating witness with a compatible raw
  SDF gradient may use the existing bounded first genuine exit along that
  gradient, with its zero-boundary certificate. Count rejected penetrating
  rows, successful recoveries and failed recoveries separately. This recovered
  constraint is a field-derived ray constraint, not an exact common-normal MTD.
- Name optimized witnesses by their immutable local source patch. Retain the
  query-direction bit and original lattice-sample identities. Match old/new rows
  only within the same pair/revisions/kind, normal dot >0.98 and BOTH local
  anchors within min(base margin, 0.25*minimum voxel size), here 5 mm. Deterministic
  one-to-one matching prioritizes guarded exact features, then anchor proximity.
- Keep only the immediately preceding active discovery cohort; clear absent or
  empty active contacts, preserve unqueried sleeping caches with revision guards,
  and store/hash both local anchors. Apply warm impulses once per substep, never
  warm position corrections, and keep final solved impulses without rehydration.
- Report exact/geometric matches, cold causes, dynamic/optimized rows and
  positive cached impulses. The primary >90% criterion retains ALL generated
  rows in its denominator. Add two focused component executables; retain the
  original 18 and explain any replaced obsolete admission-policy assertion.

No candidate result is claimed in this preflight entry. Small-column success and
the component suite are prerequisites to any new 216-body run.

Attempt 1 result: **FAIL**, frozen engine
`530bad5fd1c7a5635b86a953eef522477921d9f2`. Release compilation succeeds. All 18
original component executables and the new cache executable pass; the new
normals executable fails, giving 19/20. The failure is a real optimized-edge
incidence bug in the immutable tick-131 pose, not an obsolete expected result:
patch 988 borrows +X from two different endpoint planes and incorrectly assigns
it to an open-edge witness. Correct incidence is mask 24; the engine uses 25.
The offending raw row is not selected into that pose's reduced manifold.

The six-cube prerequisite completes 360/360 ticks with exact reset and 360/360
replay hash matches. Independent peak SAT improves to **8.424212723 mm** at
tick 31, floor intrusion to **3.871384426 mm** at tick 37, and actual internal
warm matches to **30,405 / 31,820 = 95.5531113%**. Dynamic rows match at 94.7679709%
and optimized rows at 91.3380594%; 28,969 matches carry a positive prior normal
impulse. Accepted anchor drift stays within 4.285049 mm. Four discoveries/tick,
zero forbidden geometry refreshes and the original correction caps all hold.
Measured small-case physics median/P99 are **3.955196 / 7.831233 ms**, peak contact
count 24 and engine-accounted memory 1,590,010 bytes. These are six-body timings,
not a new full-pile result.

Settling fails: **0/6 sleeping at both five and six seconds**. The cubes remain
in a column, but the top COM drifts horizontally by as much as 153.54 mm. Read-only
instrumented replays preserve every state hash and all body records. They show
that the last 49 ticks are physically quiet, while sequential position-correction
angular path rates keep resetting the lower bodies' timers. At tick 360 those
rates are 0.0818483 / 0.0666997 / 0.0553433 rad/s for bodies 1/2/3, above the
unchanged 0.05 limit; physical angular speeds and other late sleep predicates
pass. No sleep criterion is relaxed.

The 331 late cold-anchor rows represent real feature changes: closest previous
anchors are 36.8–133.9 mm away, not small continuous drift inside the 5 mm guard.
Widening that guard would incorrectly reuse another location's impulse. The
remaining correction work needs a separate coherent-constraint diagnosis.
The 216-body benchmark is **not run**, because both the small-case settling
prerequisite and one component check fail. All original Attempt 1 evidence is
preserved under `cycle5-attempt1-*`.

### Attempt 2 of 3 — exact edge incidence and coherent split-position sweeps

Proposed complete candidate, to be frozen before its first measured execution.
The read-only Attempt 1 observers reproduce all 360 hashes and all 2,160 body
rows. Their timing is not a performance comparison. Cache misses are legitimate
feature jumps; the 5 mm match guard remains unchanged. The correction-vector
trace locates cancellation primarily BETWEEN adjacent body pairs: at tick 360,
Body 1's row angular path is 0.0818483 rad/s, per-pair accumulated path remains
0.0674752 rad/s, but accumulation across a complete sweep gives 0.00242508 rad/s.
Bodies 2 and 3 show the same pattern. This evidence rejects a per-pair block
solve as the proposed repair and does not justify changing a sleep threshold.

The candidate contains two related contact-coherence repairs:

- Construct exact open-edge normal incidence from exposed faces using doubled
  lattice edge-midpoint keys. An endpoint direction shared by faces on different
  planes no longer becomes a false open-edge normal. Keep actual corner cones,
  all existing collision samples, five-degree admission tolerance, witness IDs
  and the certified SDF-exit rules unchanged. The archived patch-988 regression
  checks the independent mask 24 instead of the old erroneous 25.
- During each of the existing two position sweeps, freeze body transforms,
  inverse inertias and contact Jacobians. Accumulate the existing deterministic
  unilateral Gauss-Seidel corrections in temporary translations and rotations;
  later rows evaluate their affine gap using these accumulated displacements.
  Apply one real pose update per body at the end of the sweep. Use a common
  factor per actual dynamic constraint island to keep every accumulated body
  update within the existing 5 mm surface-motion cap; static floors do not join
  independent dynamic islands. Keep the original per-row caps as well.

This changes the integration algorithm, not just the motion counter. Frozen
Jacobian sweeps are a bounded linear approximation, not an exact nonlinear or
complementarity solve. Later rows can reopen earlier rows, as in the previous
solver. A common scale preserves an initially slack affine constraint only when
the unscaled final proposal also satisfies it. Recompute Jacobians at the next
existing sweep and keep independent SAT as the geometry authority. Report the
virtual row path and actual applied path separately, including island scaling
and temporary memory. Every actual pose update remains motion-guarded. Sleep
uses the unchanged predicates on actual applied motion.

Keep all four substeps, four velocity iterations, two position iterations,
1.5 mm slop, 0.25 relaxation, both 5 mm caps, material parameters, physical
velocities, discovery budgets, cache guards and acceptance thresholds unchanged.
Do not warm-start position impulses or query geometry during the position
solver. Add analytical row response/full-inertia tests and an actual World
velocity/replay check. The original 18 checks and both previous new tests remain.
The six-cube prerequisite still must pass before any 216-body benchmark.
The GitHub Actions workflow now enforces that same sequence after the component
suite and preserves the column evidence if the prerequisite fails.

Pre-freeze test-contract repair: the original `test_world` actual-motion guard
fixture assumed a flat cube's intermediate corner rotation was applied. Replace
that fixture with one tilted corner against the exact plane, retaining the
same custom 1 mm motion limit, zero slop and unit relaxation. Its 0.9 mm initial
penetration stays inside discovery; the independent homogeneous-cube formula
predicts 1.4948343065 mm of actual surface path, below both 5 mm correction caps
but above the motion guard. The next exposed lattice corner is 39.926252 mm
higher. This preserves the actual-transform guard assertion without requiring
a virtual row excursion to be mistaken for physical motion. No engine or
candidate execution was used to choose this test change.

Attempt 2 result: **FAIL against the recorded <2.5 s column target**, frozen
engine `7726c0f39c82afab04daab132de6cce87c437824`. Release compilation succeeds and
all **21/21** component executables pass, including all 18 original executables,
the repaired edge-incidence regression, cache guards, virtual displacement/full
inertia checks and the actual-motion guard. The six-cube scene completes all
360 ticks with exact reset and **360/360** matching replay hashes. All six first
sleep at tick **194 = 3.233333 s** and remain asleep through tick 360, so both the
five-second and six-second sleeping populations are 6/6. That meets five-second
settling but does not meet this cycle's recorded <2.5 s prerequisite.

Peak independent SAT is **13.488735230 mm** at tick 34 (bodies 4/5); floor
intrusion is **5.265014556 mm** at tick 37. Actual cache matches are
**14,701 / 15,888 = 92.5289527%**, including 14,283 positive-impulse matches.
Dynamic matches are 91.3129771%, optimized matches 78.3707865%. Correction caps,
four discoveries/tick and zero forbidden refreshes hold. One common island
scale event uses 0.98460527; actual body updates total 7,805, versus 28,049
temporary row corrections. Peak contacts are 24 and reported engine memory is
1,603,474 bytes, including 1,176 bytes of named position workspace.

All-tick physics median/P99 are **0.036505 / 14.210370 ms**. The low median
includes 166 entirely asleep ticks and 19 free-flight/no-contact ticks; it is
not evidence of a narrowphase optimization. Contact-active median/P99 are
**4.433682 / 19.771224 ms** over 175 ticks. These remain six-body measurements.

The remaining settling delay now involves real physical motion in the upper
bodies. The whole column's final uninterrupted physical quiet period starts at
tick 170; Body 6's last speed failure is tick 169. Ticks 95/96, 102/103/104 and
112 fail speed despite 96/96 cache matches, so a same-tick miss is not necessary
for the remaining motion. Read-only predicate/constraint traces will distinguish
contact-induced excitation from an ordinary decay transient before choosing
the third and final candidate. The full 216-body run remains **not run**.

### Attempt 3 of 3 — persistent fresh support and stable solver-row order

This is the FINAL authorized physical candidate; freeze before its first test.
The exact Attempt 2 predicate replay shows no correction-motion, overlap,
support or discovery-envelope failure during ticks 60–194. Real upper-body
motion causes every interruption. A separate exact velocity trace shows later
neighbor pairs reopening previously solved floor constraints, including fully
warm intervals. These observations reject another sleep/correction adjustment
and do not justify a local normal-block solve as the final repair.

The independent saved-pose manifold audit finds 78/555 deepest-feature changes.
They account for 134/178 newly selected rows lacking a nearby old row, despite
a median winning-depth advantage of only 0.001383 mm. Of 2,220 previous support
rows, 2,195 still have valid nearby fresh raw geometry; reduction nevertheless
loses 153. Matching directly against current raw hull vertices preserves 145
of those 153 cases under the existing correspondence guards. These are static
outer-tick observations, not replacement measurements of the internal cache.

The proposed bounded persistence policy leaves the fresh raw discovery and
current geometric reducer available as its reference and fallback. It receives
only pair/revision-valid hints from the immediately preceding solver cohort.
Every selected response row must still be a fresh admitted SDF/plane candidate:
history never supplies geometry or another projection. Reuse requires the same
kind, normal dot >0.98, fresh separation <= the base margin and BOTH local
anchors within the unchanged min(base margin, 0.25*voxel size), here 5 mm.
Matching is deterministic and one-to-one. Nonmandatory hint rows must be current
projected-hull vertices; the exact mandatory deepest row may be interior.

For each eligible two-dimensional normal bucket, enumerate the bounded union
of its fresh reference rows and guarded fresh matches. Preserve the reference's
cardinality, per-priority-class counts and mandatory deepest point. Keep at
most FOUR rows per normal cluster and EIGHT per pair, as Doc 02 requires. Choose
the candidate with the most guarded previous-row matches, then largest area,
then canonical identities, only within the explicit area-quality allowance

    A_reference - A_candidate <= P_reference*rho + pi*rho*rho,

where rho is the existing correspondence distance. This is a declared bounded
quality allowance, not proof that the old and new hulls are identical. Leave
the current fresh result unchanged for point/line supports, deficient rank,
ineligible/truncated buckets, or a budget at least as large as the reference
area. Record matching, tested subsets, replacements, area rejections, fallback
counts, actual accepted area loss/budget ratios and extra workspace explicitly.

After ordinary cache hydration, sort the World solver constraints by their
existing canonical ContactKey. This stops a deepest-rank change from reordering
unchanged rows in the four-iteration solver. Public manifold priority ordering
and admission invariants remain intact. The two changes address support
membership and solver order, respectively; neither changes a normal, distance,
cache radius, impulse equation, iteration count, sleep criterion or gate.

No new persistent state, geometry pass, damping, force, physical parameter,
benchmark fixture or acceptance limit is authorized. Compile and run all 22
component executables, then the same column. Only if both pass run the unchanged
216-body gate. If this third candidate fails, stop physical revisions, archive
the exact result, publish the checkpoint and ask for direction.

#### Attempt 3 measured outcome — prerequisite PASS; full gate FAIL

Frozen engine `2b21edcf97fcdddf23c7404e686efdb93a9fd7fd` builds and passes 22/22
component executables, including all original 18. The unchanged column passes:
360/360 ticks, 7.340305 mm independent SAT, 4.421018 mm floor intrusion,
persistent 6/6 sleep from tick 112 (1.866667 s), 7,337/7,998 actual warm matches
(91.7354%), exact reset and 360/360 replay hashes. Overall median/P99 is
0.014822/4.786353 ms; 93 contact-active ticks measure 4.096922/6.648452 ms.
Do not present the sleeping-tick median as a narrowphase speedup.

Only after these passes, the unchanged 216-body infinite-plane-v2 gate runs
all 360 ticks. It FAILS: SAT 26.870541 mm at tick 34, bodies 137/173, exceeds
25 mm; 210/216 sleep at both 5 s and 6 s. Floor intrusion is 6.022347 mm at
35/Body 26. Warm matching is 435,155/471,118 rows (92.3665%). Physics
median/P99/maximum is 41.033283/180.709089/198.809268 ms, versus the unchanged
maximum-step budget <4.5 ms. Narrowphase is 96.757236%. Reset is exact in
0.042514 ms; 360/360 replay hashes match. Peak contacts: 875; engine peak:
57,851,494 bytes; process RSS: 60,387,328 bytes.

Architecture/caps pass: four discoveries/tick and zero candidate, position-SDF
or final-SDF refreshes. State is finite; no tunneling occurs under the declared
floor test. Maximum actual motion is 0.363891 voxels/substep. The separate
sufficient discovery envelope records 791 exceedances; preserve that limitation.

GCC's 12 bounds warnings remain in the log and receive a reachable-index audit.
Focused persistence ASan/UBSan passes on the same source. Default LeakSanitizer
fails under ptrace; its failure is preserved. The successful retry disables
leak checks only, with no full-engine sanitizer or memory-leak pass claimed.

Frozen read-only observers reproduce the SAT peak exactly, with 23.735771 mm
fresh SDF depth and six contacts. Independent floor depth equals the analytical
plane result. The final awake island is 25/61/97/133/169/205. At tick 360 all
instantaneous predicates pass, but Body 205 has 0.366667 s quiet time after a
tick-338 speed failure, below 0.4 s. At tick 300 its speed is 0.0931460 m/s.
The sleep observer matches all 360 official hashes and non-timing CSV fields.
No exported static pose is claimed to restore causal cache/impulse history.

**STOP: all three Cycle 5 candidates are exhausted.** Overlap, complete timely
sleep and physics time still fail. No fourth repair, changed threshold, extra
discovery sweep, Cycle 6 or Gate 2/3 work is authorized. Publish completed code
and evidence as already authorized, then request the next bounded direction.
See `docs/cycle5-status.md`, the attempt3 column/gate JSON/CSV/manifests and the
final overlap, sleep and independent result audits. Evidence commits preserve
the identity of the original measured engine.

## Cycle 6 — user-authorized performance redirect

The user authorizes three new performance candidates, provisionally accepting
Cycle 5 correctness under SAT <=27 mm, sleeping >=97% at 5 s, exact reset and 360/360
replay. The historical strict gate remains unchanged as evidence. Profile the
frozen baseline first, then single-thread query/culling savings, deterministic
parallel pair discovery, and a separately counted two-substep evaluation.
No correctness micro-tuning or extra discovery sweeps is authorized. See
`docs/cycle6-plan.md`. Research/profile work begins before engine edits.

### Cycle 6 candidate 1 of 3 — scalar probes and ordered projection pruning

Frozen profile established patch walk 50.496%, surface walk 31.606% and reduction
15.679% of instrumented narrowphase; CPU sampling attributes 47.493% to field
evaluation and 23.334% to projection/exit excluding field evaluation. Both
profile runs match all 360 Cycle 5 hashes and non-timing CSV fields. Fresh
uninstrumented median/P99/maximum is 43.466228/197.885571/236.734792 ms.

Candidate 1 leaves the full field evaluator unchanged, computes scalar-only
patch/exit probes where derivatives are unused, and materializes full queries
for selected optimization points and emitted witnesses. Clamp-dependent
availability falls back to the original full evaluator. Projection certificates
have immutable row indexing and same-order monotone plane/row lower bounds;
strict axis/plane/j/k ties and unsupported-sign behavior remain intact. Patch
axis rotation is reused with identical expressions and final witness arithmetic.

New counters expose actual scalar/full probe dispatches (including duplicated
scalar/full work on selected points), pruned planes/rows, actual summed pair
calls and per-pair steady-clock elapsed durations. The latter are not CPU times.
Row-index memory is included. Physics defaults, output contact caps, discovery
counts, solver equations and thresholds are unchanged. The benchmark now accepts
an explicit 2/4 substep option for the later separately counted experiment; only
four substeps belong to this candidate's execution.

A separate assessor applies the user's Cycle 6 floor without replacing the
legacy pass field. It checks exact reference initial/config identity and all
360 post-step hashes, labels five/six-second observations by actual CSV ticks,
and preserves missing observations as null on incomplete runs. Its focused
Python contract tests do not execute physics.

Compile succeeded before freeze; existing GCC manifold bounds warnings remain
archived. Freeze all source before executing 23 components, the assessment
contract tests, the original column and the full 216-body four-substep run.
No execution or speedup result is claimed by this pre-run entry.

#### Candidate 1 measured result — exact trajectory preserved; performance improved

Frozen ab92efcc82e9f94a2f2f0eda8104c02172846229 passes 23/23 component executables,
10 assessment-contract tests and the unchanged column (sleep at tick112,
7.340305 mm SAT, 91.7354% warm, 360/360 replay). The full216-body run completes
360 ticks, matches the initial state and all360 Cycle5 hashes, and passes the
explicit Cycle6 regression floor. SAT26.870541 mm, floor6.022347 mm, sleep210/216
at5/6 seconds and warm92.3665% are unchanged exactly in the physical trajectory.

Single-thread median/P99/maximum is36.970508/141.705466/154.368992 ms, compared
with the fresh43.466228/197.885571/236.734792 ms reference. Narrowphase is
95.869825% and17,051.640568 ms total, down from22,509.923348 ms. Actual calls
remain129,980 (108,202 SDF;21,778 plane), so inclusive narrowphase wall cost falls
from173.179900 to131.186648 us/call on identical work/trajectory. Timing remains
far above4.5 ms; this is not an order-of-magnitude speedup.

Counters expose125,036,458 scalar and45,999,872 full probes. Total logical field
calls rise because selected patch probes receive scalar and full evaluations;
full derivative work falls. All360 pair-count and scalar+full accounting
identities hold. Ordered culling prunes51,129,102 plane ranges and31,291,486 row
ranges. Peak engine capacities58,909,222 bytes; processRSS61,296,640 bytes; peak
retained contacts875. Reset is exact in0.076105 ms. Proceed to the already
planned deterministic-parallel candidate; no scalar or physics revision is made
after this measurement. See cycle6-attempt1-results.json and raw artifacts.


### Cycle 6 candidate 2 of 3 — deterministic parallel pair discovery

Candidate 1 passed the explicit Cycle 6 regression floor and matched the initial
state plus all 360 Cycle 5 hashes. This candidate keeps its collision arithmetic,
query-active support closure, four substeps and solver settings unchanged.

A persistent pool uses N total threads including the caller. Workers read frozen
body/shape/history state and fill presized pair-local result and exception slots.
Pair validity checks run inside each task; after all tasks drain, the earliest
failing sorted pair determines the error. Successful results merge in sorted pair
order before serial wake closure, cache hydration, contact sorting and solve.
Default N=1 retains a direct serial path. Shared executor ownership preserves World
copy behavior, with complete dispatches serialized between copies; reset and
physical hashes exclude execution-only worker configuration.

Tests cover unique task execution, exception ordering/reuse, shared dispatch,
World copy/reset and physical hash equality across worker counts. The planned
full benchmark matrix is four substeps with 1, 2, 4 and 8 total threads, measured
sequentially. Each run must complete 360 ticks and match Candidate 1's initial
state and all 360 forward hashes, in addition to its own reset/replay checks.
No two-substep run or physical repair belongs to this candidate.

Report batch wall time separately from summed individual task elapsed time.
Memory reports include owned executor/result capacities and an observed
per-pair history maximum multiplied by possible concurrency as a capacity
bound. OS stacks, allocator overhead and other untracked collision temporaries
are excluded from that accounting; process peak RSS remains separate.


Candidate 2 measured source: `7c0a60e4c18e8c38d25c75f6fac8beb8d9594dfd`.
Forced compilation succeeds. All 24 C++ components and all 10 Python assessment
tests pass. The unchanged six-cube column again passes: 7.340305 mm SAT,
4.421018 mm floor, 91.7354% warm matches, persistent sleep at tick 112
(1.866667 s), exact reset and 360/360 replay.

All four 216-body runs complete 360 ticks, pass the explicit Cycle 6 regression
floor, reset exactly and replay 360/360. Initial state and all 360 hashes match
across 1/2/4/8 threads and Candidate 1, hence also frozen Cycle 5. SAT remains
26.870541 mm; floor 6.022347 mm; sleeping 210/216 at 5 and 6 s; warm matches
92.3665%. No physical or query-work regression is accepted.

| Total threads | Median ms | P99 ms | Maximum ms | Narrowphase % | Narrowphase wall us/call |
|---:|---:|---:|---:|---:|---:|
| 1 | 35.012675 | 131.675195 | 148.175604 | 95.823837 | 126.614192 |
| 2 | 18.059477 | 78.713676 | 93.454421 | 92.336423 | 66.741323 |
| 4 | 12.502544 | 43.174859 | 46.404231 | 86.816990 | 39.164799 |
| 8 | 8.196379 | 32.692717 | 44.227276 | 79.167294 | 22.937082 |

Each row is one sequential run on the same shared host with CPUs 0–8 available.
There is no competing compilation or physics run. Narrowphase wall cost per call
is batch throughput, not individual query latency. Eight-thread summed individual
pair elapsed time averages 147.032299 us versus 125.230162 us at one thread.
Scheduling/contention is included in those elapsed values; they are not CPU time.
The maximum-step performance target still fails. See the complete raw matrix,
assessments, manifests and `cycle6-attempt2-results.json`.


### Cycle 6 candidate 3 of 3 — two-substep evaluation

Freeze the explicit experiment in `reports/cycle6-attempt3-plan.json` before its
first execution. Engine code and executable remain Candidate 2's tested source
`7c0a60e4c18e8c38d25c75f6fac8beb8d9594dfd`; only the requested runtime substep
count changes from four to two. Run the unchanged 216-body fixture for 360 ticks
at one and eight total threads. Eight was the fastest measured Candidate 2
configuration by median, P99 and maximum; one supplies the serial reference.

All other physical settings, per-substep iteration counts and guards remain
unchanged. Evaluate two-substep reset/replay and cross-thread equality within
that configuration, not against the intentionally different four-substep hash.
Do not retune slop, damping, margins, sleeping or contact geometry after observing
its result. A regression-floor failure rejects two substeps and retains the
qualified four-substep default. This is the final authorized candidate; after
recording it, stop engine changes and publish evidence before requesting direction.


Candidate 3 experiment freeze: `9b31c2810d7a2ffccf0a359a6069241abc04d9b4`.
The retained engine and executable remain Candidate 2's measured source/binary;
no algorithm or physical parameter except substeps changed. Both one- and
eight-thread two-substep runs complete all 360 ticks, reset exactly and replay
360/360, with exact initial/cross-thread hashes. The configuration is REJECTED:
SAT 81.236104 mm, floor 17.123801 mm, retained contact penetration 54.734559 mm,
sleeping 1/216 at five seconds and 15/216 at six seconds, warm reuse 83.962844%.
Pair work increases to 269,420 calls because the pile does not settle.

Two-substep one-thread median/P99/maximum is 69.671113/89.606591/98.844866 ms;
eight-thread is 13.939107/19.490902/21.434985 ms. These failing-workload timings
cannot qualify as a speedup over the accepted four-substep trajectory. No
follow-up physical revision, extra discovery sweep or threshold adjustment occurs.

A read-only static repro exports the saved two-body poses with hexadecimal
binary64 literals and performs zero World::step calls. Tick 47 bodies 153/189
reproduce 81.236104193241 mm SAT exactly; a fresh base-margin query returns only
one contact at 2.664111827423 mm. Tick 38 floor/body 26 reproduce 17.123801197488 mm
exactly with four plane contacts. This documents poor geometric coverage at the
deep pose but does not restore historical cache, travel-expanded margin or
surrounding bodies, so it is not a causal dynamic reconstruction. See the peak
sidecars, `cycle6-attempt3-peak-repro.cpp` and `cycle6-attempt3-peak-geometry.log`.
The first wrapper call refused a label already used by the exported .cpp file;
no test executed or evidence was overwritten. The distinct geometry-check label
then ran successfully on the unchanged engine.

**STOP: all THREE Cycle 6 candidates are complete.** Retain Candidate 2 at four
substeps. All 24 components and 10 assessment tests pass, as do the column and
explicit full-pile regression floor. Narrowphase throughput improves 7.550x
against the fresh frozen Cycle 5 run. Eight-thread median/P99/maximum is
8.196379/32.692717/44.227276 ms; the 4.5 ms maximum target remains unqualified.
Measured time outside narrowphase also reaches 7.031 ms on this shared host,
including a 6.252 ms serial solver sample, so further performance work should not
be described as only adding workers. No Gate 2/3 work begins.

Publish the retained implementation, rejected experiment, exact provenance,
research, test/benchmark evidence and updated status as already authorized.
Request further bounded direction only after delivery. Current source defaults
remain four substeps and one total thread; worker count is explicitly selectable.

## PRP-02 research cycle: first physical freeze (R4A, not measured)

A new bounded research authorization on Dec 11 at 22:33 EST reopens Gate 1
in the Dot cloud checkout on a separate branch. It does not alter the
production build, accepted thresholds or Cycle 6 record. See the
[brief](../docs/prp02-voxics-brief.md) and [research ledger](../docs/research/prp02-log.md).
Candidate 1/3 is default-off. Two disjoint mechanisms were first checked
on detached stock records: [fully closing cold patch turnover](../docs/research/prp02-native.md)
and [slow loaded supports](../docs/research/prp02-load.md).
The question is whether those improvements survive feedback on the
original physical trajectory. A failed component falls back atomically
to the complete original warm data. No row, threshold, timing target or
speed limit has been removed. No gate result is claimed at freeze.

R4A prerequisite update: [live results](../docs/research/prp02-live.md).
All 54 research correctness tests plus 10 assessment tests pass. The
regular six-cube prerequisite and the two original reduced reproductions
now meet the small-case thresholds. Full-pile checks pending.

R4A [full matrix](../docs/research/prp02-r4a.md): original pile
correctness checks clear (sleep tick 140; SAT 22.510046 mm; all hashes
across 1/2/4/8 workers per configuration). Gate 1 still fails on timing:
8-thread median/P99/max 0.884/35.037/45.735 ms; active median 12.493 ms.
Full warm falls to 89.78%, six additional incoming-envelope overruns,
no hard motion violation. Next: cross-fixture controls and active-cost
analysis. No promotion or later gate authorized.

R4A [cross-fixture check](../docs/research/prp02-controls.md):
**rejected for transfer**. In the original repeat-rubble test with the
opt-in active the second hit moves only one old piece over 25 mm.
The divergent support history begins at tick 67 on a two-link stack.
[Travel audit](../docs/research/prp02-motion.md) found no unqueried
overlap over the first 40 ticks of the independent 216-body check.
R4B pre-registered in the research ledger; no live trial yet.

## PRP-02 candidate 2/3, R4B (frozen before measurement)

New explicit `--research-load-horizon` enables contact blocks with the
slow preconditioner restricted to chains longer than the configured
number of velocity sweeps. It is a second option, not a redefinition of
the R4A switch. It leaves turnover and all physical limits alone.
Test the dispatch cutoff on chain lengths 2–6 and an independent
turnover before the ordinary and opt-in suites. Predict unchanged short
rubble histories, sustained long-chain stabilization and retained
impact benefit. [Plan and vetoes](../docs/research/prp02-log.md).

R4B [prerequisites](../docs/research/prp02-horizon.md) clear:
both 54-test suites plus their 10 assessment checks; repeat rubble
matches the original dynamic response and the long load controls
still stabilize. Full 216-body check not inferred from these results.

R4B [full matrix and falsification checks](../docs/research/prp02-r4b.md):
first joint full-pile correctness and original transfer pass. Remains
default-off. All 216 sleep from 140; 22.510046 mm, reset, 1/2/4/8 and
no-sleep controls clear. Eight-worker P99 29.235 and max 35.708 ms
FAIL timing; no qualification. Retain a single remaining slot for
optimization only after detached attribution and exact comparison.

## PRP-02 candidate 3/3, R9 (frozen before measurement)

R4B clears the original 216-piece physical check but fails timing.
[Opt-in execution switch](../docs/research/prp02-fixed-work.md)
combines exact query reuse, ordered cache work and dynamic-component
velocity ownership. Retain all original acceptance and repeat-hit
controls and the R4B physics. Check every hash at 1/2/4/8 against
the pre-native engine, not just the final score. Fresh paired timings
test the primary cost hypothesis; expect a reduction but not a
4.5 ms maximum. [Precommitted checks and vetoes](../docs/research/prp02-log.md).
Do not use failed timing to justify a fourth repair or a later gate.

R9 [preconditions](../docs/research/prp02-fixed-prereq.md) cleared.
Both Make observer policies, all 55 CTests and ten assessments in
each of three builds, six-cube and reduced controls, direct wake/
miss and sanitizer checks passed. No 216-body timing claim yet.

R9 [serial timing and physical matrix](../docs/research/prp02-r9.md):
the last revision preserves R4B and wins 4/4 eight-worker comparisons
overall and on ticks 36–65. **No strict timing pass.** 120/120 crowded
F observations miss, and even the solver at tick 34 alone exceeds the
budget four times. Stop fixes at 3/3. Finish the planned falsification
controls and document options, no next-gate work.

R9 [transfer and independent controls](../docs/research/prp02-r9-controls.md)
reproduce all the previous additional-seed outcomes (R4B 5/8,
stock 0/8 physical passes). Original mandatory physics passes with
R4B; timing fails even after the fixed-work speedup. A [burst
check](../docs/research/prp02-bursts.md) rejects single-spike-only
explanations on these four passes. Fresh rebuild and full checked
replay agree. No fourth candidate or promotion.

## PRP-03 • Physics • A (1/3), frozen before live measurement

Authorization: [separate Physics scope](../docs/research/prp03-physics.md),
not an extension of the R9 performance attempts. [P0–P2 observations
and discarded projections](../docs/research/prp03-physics-log.md).
Baseline is the PRP-02 fixed-work horizon build. Neither that option
nor the default changes physical rules. Gate 2/3 and production remain
out of scope.

* Failure: i1/113:149 at tick 34 reaches 25.217914 mm despite a
  modest retained-contact depth estimate. A blind escalation also
  breaks the i5 control. Earlier loading in i4 and i7 links several
  stacks long before either misses 216 asleep by tick 300.
* A hypothesis: escalate a fully closed patch only on a hidden free
  witness **and** a warm-opening/cold-closing turnover. As a cheap
  admission screen, require established pair history and free
  center + angular reach over h plus the base margin above one field
  quantum. Separately, seed the complete slow, multiply supported
  component beyond the R4B chain capacity. Use the P2 graph predictor
  including side rows, with prior reaction paths and the existing
  energy screen. Retain all gaps, all subsequent sweeps, physical
  guards, sleep tests, thresholds and wake links. No extra geometry
  discovery. New mode only: `--research-linked-rubble`.
* Vetoes: the mandatory pile or any of eight R6F layouts still miss
  physical requirements, repeat hits fail, misses move, sleep hides
  instability, perturbation is ignored, worker/reset diverges, or suite
  regression. A smaller impulse residual cannot overrule geometry or
  late motion. Timing is reported, not certified by this track.
* Run: `make -j2 research-fixed`, `make -j2 && make test`,
  `python3 scripts/run_cycle5_column.py --label prp03-a-column
  --research-fixed-work --research-linked-rubble` and
  `python3 reports/gate1-columns/prp03_live.py build/live-a
  mandatory i1 i5 i4 i7 i0 i2 i3 i6 --workers 8`.
  Run paired no-sleep checks and challenge a qualifying full candidate
  on 1/2/4/8 and fresh held-outs. No criteria changed.

### PRP-03 Physics A result • 12 Dec 2026

[Full frozen receipts and limits](../docs/research/prp03-physics-A.md).
Three named failures resolved with one live revision. Original and
prior eight layouts all meet the original physical predicates with
1/2/4/8 workers; exact native reset and worker parity, non-forced rest,
perturbation wakes and repeat impacts checked separately. The sealed
eight remain 4/8 in both arms. In h6 no solver row exists for the worst
pair despite 26.75 and 52.28 mm of occupied-cell overlap at discovery.
No post-challenge tuning. Physical qualification is scoped to the
original set; timing fails. Research flag remains off. No promotion.
