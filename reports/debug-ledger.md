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

Status: implementation in progress. If this third candidate fails a physical
prerequisite, stop; no fourth repair or full-pile run is authorized in this cycle.
