# Attempt 1: world context, lost support, and minimal dynamic reproductions

## Result and scope

Attempt 1's nine-bucket exception is preceded by a new loss of support during
velocity integration. Both investigated pairs have near speculative contacts
available at discovery. The reducer suppresses these contacts because it counts
unselected raw penetrating candidates, including duplicate geometry, as a reason
to block the entire lower-priority class. The retained contacts lie on the side
already touching. They separate as the bodies rotate, while the other side moves
deeply into the opposing body.

The source for these diagnostics is frozen physics commit `14669aa`, whose
measured gate ran at `6d853fe`. A single shared instrumented replay reproduced
**28/28 archived state hashes**, **every independent SAT value exactly**, and the
**complete original tick-29 overflow string**. Raw geometry hooks and World hooks
ran in the same isolated copy. Production engine files were not changed.

The original failure is:

```text
NARROWPHASE_CONTACT_FAILURE: pair=72,108 MANIFOLD_PENETRATING_BUCKET_OVERFLOW: required=9 capacity=8 deepest_features=0:9223372036854776776,1:474,3:9223372036854776778,4:9223372036854776172,5:9223372036854776784,8:9223372036854776534,9:9223372036854776782,12:1204,13:716
```

Instrumentation adds observation only. It does not change normals, buckets,
contact limits, admission, priority, solver iterations, or physical thresholds.
Fresh diagnostic discovery calls are tagged separately from actual solver calls.
Their cost is not a performance measurement.

## Pair 55/91: four duplicate rows block the remaining support

The first full-fixture SAT tolerance failure occurs at completed tick 28 for
pair 55/91: **32.301441209 mm**. It is already present immediately after
integration in substep 1.

| Tick 28 stage | Pair SAT, mm | Fresh depth, mm | Retained depth, mm | Retained rows |
| --- | ---: | ---: | ---: | ---: |
| Substep 0 discovery | 0 | 0 | 0 | 4 |
| Substep 0 after integration | 0.017788 | 0.017788 | 0 | 4 |
| Substep 1 discovery | 0.017788 | 0.017788 | 0.017788 | 1 |
| Substep 1 after integration | 32.301441 | 42.798736 | 0 | 1 |
| After both position iterations | 32.301441 | 42.798736 | 0 | 1 |

Substep 1 admits 127 candidates: four penetrating, 121 near speculative, and two
farther speculative. The four penetrating rows have **exactly identical contact
geometry**: the same source location, both anchors, normal, contact kind, and
separation. Only their feature IDs differ.

| Feature ID | Source on body 91 | Separation, mm |
| --- | --- | ---: |
| `9223372036854775814` | `(0.30000000000000004, 0, 0)` | -0.017787680 |
| `14130759154780364757` | Same | -0.017787680 |
| `15589727894503478031` | Same | -0.017787680 |
| `14514862242504220701` | Same | -0.017787680 |

The area selector correctly gains no support area from retaining a duplicate.
It keeps one row. The subsequent strict raw-count condition sees one selected
row versus four penetrating candidates, then prevents *all* lower-priority rows
from using the remaining capacity. This leaves one point instead of a support
polygon even though all independent penetrating geometry has already survived.

After integration, the retained source point has positive separation
**+0.648203598 mm**. It therefore causes no positional correction. Other source
points penetrate deeply. Five exact final penetrating features were already
admitted before integration:

| Feature | Earlier positive gap, mm | Later depth, mm | Retained |
| --- | ---: | ---: | --- |
| `9223372036854776780` | 11.977779 | 34.042155 | No |
| `9223372036854776658` | 9.304694 | 30.847448 | No |
| `958` | 8.513932 | 18.621492 | No |
| `1322` | 14.729513 | 8.858905 | No |
| `9223372036854776174` | 2.367999 | 4.958680 | No |

The maximum fresh point is an optimized source minimum at
`(0.1, 0, 0.3501430068203905)` on body 91; its feature ID changes as the minimum
moves. The exact original features above already establish that admission was
not the limiting step. All five were within the existing 25 mm base margin.

The exact expanded discovery margin for this substep is **87.236973490 mm**.
Body 91's angular velocity changes from approximately
`(2.647933, -0.934700, 3.627905)` to
`(5.930016, -1.298719, 5.519411)` rad/s across the velocity solve and integration.
The changed orientation makes contact at the other side necessary. Refreshing
the one retained source point does not discover that side.

## Pair 72/108: all nine eventual minima were admitted and discarded earlier

This pair has no independent overlap at the start of tick 28. Its state changes
as follows:

| Tick 28 stage | Pair SAT, mm | Fresh result | Retained depth, mm | Retained rows |
| --- | ---: | --- | ---: | ---: |
| Substep 0 discovery | 0 | No penetration | 0 | 4 |
| Substep 0 after integration | 1.397544 | 1.369965 mm depth | 0.004122 | 4 |
| Substep 1 discovery | 1.397544 | 1.369965 mm depth | 1.369965 | 5 |
| Substep 1 after integration | 31.698896 | Nine penetrating buckets | 0 | 5 |
| After both position iterations | 31.698896 | Same nine-bucket exception | 0 | 5 |

The fresh diagnostic detects the full original overflow immediately after
tick-28 substep-1 integration. The actual solver reports it at the next scheduled
discovery, tick 29 substep 0. The delayed report does not mean the invalid
geometry first developed in tick 29.

The last successful discovery admits 141 candidates: **18 penetrating rows**
forming **12 exact distinct contact geometries**, plus **123 near speculative
rows**. There are two penetrating normal buckets. Reduction retains five points:
four in the main vertical bucket and one in an oblique bucket. All lie on the
already touching side of the pair. Seven distinct penetrating geometries remain
unrepresented, so exact deduplication alone does not remove this case's
lower-class suppression.

Every source feature that becomes a deepest point of one of the nine overflow
buckets was already in that preceding admitted list. Each had a small positive
gap, and every one was discarded:

| Eventual bucket | Feature | Earlier gap, mm | Later depth, mm |
| --- | --- | ---: | ---: |
| 0 | `9223372036854776776` | 8.902194 | 18.251443 |
| 1 | `474` | 7.326816 | 11.352825 |
| 3 | `9223372036854776778` | 7.089484 | 29.927130 |
| 4 | `9223372036854776172` | 6.203740 | 2.439503 |
| 5 | `9223372036854776784` | 1.651355 | 5.663224 |
| 8 | `9223372036854776534` | 8.185354 | 39.529173 |
| 9 | `9223372036854776782` | 3.464065 | 17.503791 |
| 12 | `1204` | 4.979459 | 24.709305 |
| 13 | `716` | 7.804307 | 30.718582 |

Their earlier normals were all close to vertical. The exact expanded discovery
margin was **70.351223893 mm**, but each missing point was already within the
25 mm base margin. Enlarging the discovery margin alone cannot recover points
that reduction suppresses.

After the velocity solve and integration, the five retained witnesses have
positive gaps of approximately **4.072372, 3.763976, 1.898795, 0.300675, and
0.322396 mm**. Thus each retained query is locally separated while the independent
occupied-voxel oracle measures 31.698896 mm overlap elsewhere. Body 108's angular
velocity changes from approximately `(-0.579333, -0.273228, 0.247757)` to
`(2.009727, 0.717334, 8.141981)` rad/s over that stage.

The shared raw-geometry report separately audits whether the nine field-normal
buckets correspond to real boundary features. This World trace establishes the
preceding support loss; it does not substitute normal bucketing for physical
geometry or justify dropping a required bucket minimum.

## Coupled correction is not the immediate cause here

The observation hook records every position correction touching body 55, 91,
72, or 108 during ticks 26–28. There are **zero such events**. The after-integration
poses, SAT results, and fresh-contact results remain unchanged through both
position iterations. The retained points are separated or inside the existing
slop, so the correction loop never visits an active constraint at the deeper
locations.

Other bodies and velocity constraints still matter. The floor and body below
each pair affect the lower body's velocity response, which is why a captured
four-body column reproduces the exact full-pile trajectory while a free two-body
pair gives a different magnitude. The absence of position correction should not
be read as absence of coupling through velocity impulses.

## Small dynamic reproductions

The replay saves full selected body states at completed ticks 26, 27, and 28.
For each of two columns it tries two, three, and four bodies, with and without
internal warm-cache entries: 36 short trajectories in total. These use unchanged
physics and end by attempted tick 29. Exact initial body maps and poses are in
the maps, states, and clusters JSON files.

### Two-body inputs with zero initial overlap

Both cold pairs from completed tick 27 start at **zero SAT overlap** and create
new excessive penetration in one tick:

| Original pair | SAT after one tick, mm | Fresh depth, mm | Retained depth, mm |
| --- | ---: | ---: | ---: |
| 72/108 | 34.469589 | 44.873917 | 0 |
| 55/91 | 26.706661 | 31.843664 | 0.446428 |

These are genuine dynamic reproductions of contact loss. Neither requires a
floor or imported warm cache. They do not reproduce the exact full-pile normal
overflow, because removing the support changes the velocity response.

### Exact four-body trajectory and guard

The warm subset `{floor 0, body 36, body 72, body 108}` from completed tick 26
or tick 27 reproduces **31.698895891 mm SAT**, then the original nine-bucket
exception with the **same nine deepest features**, apart from remapped body IDs.
The pair initially has zero overlap; the lower support pair already has roughly
5.3 mm overlap, within the unchanged 25 mm tolerance. Warm cache preservation is
explicit, not approximated.

The cold version from tick 27 also develops nine buckets and aborts on its
second tick. Its first-tick SAT is **31.538495712 mm** and one optimized deepest
feature differs. It verifies an equivalent dynamic failure without private
cache import. The cold four-body column from tick 26 does not reproduce the
exception within this window, showing that its longer lead-in is sensitive to
the captured warm support state.

For pair 55/91, warm `{0,19,55,91}` from tick 26 or 27 reproduces the exact
**32.301441209 mm** SAT and **42.798736334 mm** fresh depth. The cold column from
tick 27 gives 32.449211156 mm SAT and 43.136475223 mm fresh depth instead.

### Static failure is labeled separately

Two-body 72/108 extracted after completed tick 28 already has 31.698895891 mm
overlap. Its first discovery throws the original nine-bucket exception. This is
a useful static geometry fixture, **not** evidence that the two-body dynamics
caused that exact pose. The preceding warm four-body trajectory supplies that
causal reproduction.

## Verified public-API fixtures

`tests/fixtures/cycle3_attempt1_incoming.hpp` reconstructs recorded tick-27 cold
inputs through the public `World` API. The frozen failure executable
`cycle3-attempt1-overflow-world-public-repro.cpp` was compiled against
**uninstrumented 14669aa** and verified:

- Both two-body inputs begin at zero SAT and reproduce the tabled one-tick
  overlap/fresh-depth failures within 1e-9 m.
- The four-body 72 column reproduces 31.538495712 mm SAT, then a required-nine
  overflow in its second tick.
- Both pairs and the column reset exactly and replay their first-tick hashes.
  The column also reproduces the same exception on replay.

Reconstruction through `addBody` normalizes the recorded quaternion and performs
the grid-origin/COM round trip. The resulting distance differences are below
1e-9 m, but one optimized feature hash changes because it includes source-position
bits. The public cold-column exception is therefore an equivalent reproduction,
not a claim to preserve the full warm trajectory's exact feature identities.
Its own repeat execution is deterministic. The initial source and log for this
failure reproducer must remain distinct from a future correctness test.

## Implications for a second hypothesis

Exact geometry deduplication has direct evidence in pair 55/91: all independent
penetrating geometry is already represented before the raw count blocks useful
support. Deduplication by feature ID would not fix this, because the duplicates
have different IDs.

Pair 72/108 is a separate constraint on the hypothesis. It has 12 distinct
penetrating geometries, only five retained points, and useful admitted near
supports on the other side. A duplicate-only change cannot be claimed to repair
that case. Normal geometry, representation of a contact patch, and validity of
retained contacts under the actual integrated rotation require explicit
treatment and regression evidence. Raising the cap, weakening the required
deepest-point invariant, hiding excess motion, or relaxing the SAT tolerance
would not address the measured loss.

No second physics method was implemented in this diagnostic work. No complete
pile, sleep, or performance success follows from it.

## Evidence inventory

- `cycle3-attempt1-overflow-raw.jsonl`: shared raw candidates, field queries,
  normal buckets, and reduced contact geometry.
- `cycle3-attempt1-overflow-world.jsonl`: current pair poses, exact discovery
  margins, current retained witnesses, fresh results, SAT, and movement charges.
- `cycle3-attempt1-overflow-world-maps.json`: original-ID keyed occupancy maps.
- `cycle3-attempt1-overflow-world-states.json`: completed ticks 26–28 and aborted
  partial tick state, plus selected support links.
- `cycle3-attempt1-overflow-world-clusters.json`: all 36 captured subset results.
  Warm impulses are reconstructed by the verified replay and subset copier;
  they are not serialized in this JSON.
- `cycle3-attempt1-overflow-world-analysis.json`: counts, exact duplicate groups,
  nine-feature history, and extracted stage/cluster tables.
- `cycle3-attempt1-overflow-world-verification.json`: exact 28-tick/fault checks.
- `cycle3-attempt1-overflow-world-provenance.json`: frozen/instrumented source,
  binary and artifact hashes, compiler, reproduction commands, and run counts.
- `cycle3-attempt1-overflow-world-public-repro.log`: measured public cold fixtures.

The fixture, contact limits, normal-bucket definition, and acceptance tolerance
remain unchanged throughout these measurements.
