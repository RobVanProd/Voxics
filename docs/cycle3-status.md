# Gate 1 Cycle 3 result — 9 December 2026

**Gate 1 FAILED. All three authorized physical fixes are exhausted. Physics
development is stopped pending the user's direction.** Gates 2 and 3 remain
blocked. The branch stays local/private; nothing from Cycle 3 was pushed.

Final measured engine: `9fd6f79` on `research/gate1-baseline`. Later commits
preserve its evidence and reproduction. The complete component suite passes,
including all isolated failures identified before this cycle. The unchanged
216-body acceptance fixture still fails completion, penetration and timing
requirements; five-second sleeping remains unqualified.

## Acceptance result

Source evidence: [raw result](../reports/cycle3-attempt3-gate1.json),
[per-tick measurements](../reports/cycle3-attempt3-gate1.csv),
[source/binary manifest](../reports/cycle3-attempt3-gate1.manifest.json), and
[component suite](../reports/cycle3-attempt3-suite.log).

| Criterion | Measured result | Status |
|---|---:|---|
| Complete unchanged 216-body scene | 260/360 ticks; 4.333333 simulated seconds | FAIL |
| No motion-budget abort | Predicted travel guard for Body 185 during tick 261 | FAIL |
| Maximum independent voxel-SAT overlap | 40.640341 mm at tick 131, pair 24/60; limit 25 mm | FAIL |
| Maximum covered-floor intrusion | 28.851895 mm; limit 25 mm | FAIL |
| Final admitted-pool penetration maximum | 37.100778 mm at tick 131 | FAIL |
| Sleeping by tick 300 / five seconds | Not reached; zero of 216 asleep at tick 260 | UNMEASURED / unqualified |
| Sleeping persists through tick 360 | Not reached | UNMEASURED |
| Completed-prefix physics P50 / P99 / maximum, benchmark convention | 674.062237 / 929.219427 / 980.800600 ms | FAIL against 4.5 ms |
| Finite body state | All 260 completed states finite | Prefix only |
| Complete slab crossing while over the pad | None observed in completed prefix | Prefix only |
| Remain inside the finite pad | A body center first exits at tick 148 | FAIL |
| Exact initial reset | Pass, 0.079239 ms | PASS |
| Replay | 260/260 completed state hashes match | Prefix PASS; 360-tick replay unqualified |

The exception is:

```text
CCD_BUDGET_EXCEEDED: body 185 surface travel=2.003869 voxels/substep; limit=2.000000
```

The benchmark uses nearest-rank percentiles and labels P50 as `median` in its
JSON. Averaging the two central samples instead gives a conventional midpoint
median of **675.371733 ms**. Both values describe the same immutable 260 samples;
the timing conclusion is unchanged. Contact-bearing medians below use the
midpoint convention.

This is the **predicted travel check during discovery**, not Cycle 2's actual
position-correction-path guard. The guard does not silently clamp velocity or
enlarge the motion budget. Work performed during the aborted tick is excluded
from the completed-tick counters and timing distribution.

The JSON's `sleep_persisted=true` does not establish persistence here: the run
never reaches the relevant interval. `sleeping_pass=false`, incomplete status,
and the unmeasured five-second result are authoritative. Similarly,
`replay_prefix_identical=true` is not `replay_bit_identical=true` for the full gate.

## What the three fixes changed

| Attempt | Physical change | Small-scene result | Gate result |
|---|---|---|---|
| 1 — `14669aa`, measured at `6d853fe` | Penetrating/near/far contact priority, mandatory bucket minima, explicit overflow, certified finite analytical floor | Body 26 and original tick-37 pair pass; full component suite passes after correcting a test's expected error category | 28 ticks, then nine penetrating buckets exceed cap eight; independent overlap already fails at tick 28 |
| 2 — `fa99ac9` | Exact geometric duplicate canonicalization and closest certified SDF-zero boundary projection | Duplicate case 55/91 passes; boundary normals and concave feature tests pass; 72/108 and its column still fail | Full pile not run because required small cases fail |
| 3 — `9fd6f79` | Refresh and reselect from previously admitted source witnesses during position solving and final reporting | All component tests and all recorded small dynamic cases pass | 260 ticks, then predicted-travel exception; penetration, escape and timing also fail |

The frozen count, seed, maps, gravity, material settings, fixed timestep, two
substeps, six velocity sweeps, two position sweeps, eight-contact cap, fourteen
normal buckets, sleep thresholds and 25 mm acceptance limits were not changed.
No damping, forced sleeping, dynamic AABB collision substitute, or rendering
work was added.

### Body 26: the floor-support defect is repaired

The old Body 26 pose has 37.147117 mm physical floor intrusion. Its deepest
vertical corner was admitted, then lost during support-area selection while a
separated +1.871096 mm point survived. The original global/per-bucket deepest
rules did not prevent this because a longer oblique ray was that bucket's
numerical minimum.

The certified analytical path now retains the exact deepest physical corner
in a four-point manifold. It applies only to a fully occupied static cuboid
whose finite footprint/bottom domain contains the source and its permitted
substep movement. Edits invalidate the certificate; reset restores it.

On the final engine, the isolated body recovers to 12.500000 mm intrusion after
one tick and remains within that bound through 60 ticks. It uses zero SDF probes
in this certified interior-floor case and matches all 60 replay hashes. The
whole pile's later floor failure is therefore a separate coupled-scene result,
not evidence that this isolated regression still fails.

### Tick 37: discarded speculative supports were the direct cause

The frozen Cycle 2 trace matches all 40 archived hashes and its exact exception.
At tick 37/substep 1, pair 156/192 admitted 110 candidates inside the base 25 mm
margin but retained separated support points roughly 101–109 mm away. The
eventual penetrating source features were already admitted at 3–9 mm gaps and
were discarded. The overlap appeared during integration before any position
correction involving the pair.

The final cold two-body regression has zero first-tick SAT overlap, maximum
0.584791 mm over 60 ticks, and 60/60 exact replay hashes. This distinguishes
verified contact-selection failure from the earlier hypothesis that coupled
position correction directly created this particular gap.

### Exact aliases and inconsistent interior normals were additional defects

Attempt 1 exposed four IDs for one exactly identical negative contact on pair
55/91. The reducer counted the duplicate IDs as omitted constraints and blocked
123 speculative supports. Canonicalization now merges only exactly equal kind,
anchors, normal and separation; the lowest feature ID provides stable identity.
Different normals or lever arms are not merged by proximity.

The same diagnosis found real interior points whose first-exit ray directions
were 6.87–44.37 degrees away from the actual boundary-face normals. The points
and boundary anchors were real; the response direction was inconsistent.

The new interior query searches finite zero-valued tiles certified by the same
8-bit field and opposite signed probes, within a verified exit-radius bound.
It derives the direction from the interior point to the closest certified
boundary. Independent tests check flat faces, field-brick seams, concave edges,
concave corners and the exact frozen oblique contact. The implementation and
limits are documented in [the SDF note](research/cycle3-interior-sdf.md).
Exterior field linearization remains an approximation; strict grazing/exit
conditions can still produce explicit unsupported queries.

### Stored-witness refresh repairs the remaining isolated coverage loss

The final engine retains the raw source witnesses admitted by each genuine
discovery. Before each existing position sweep and final reporting, it queries
those same source points at current poses and reselects an active manifold.
It does not discover a new body pair or run another source-patch search during
these refreshes.

| Final regression | Maximum SAT over 60 ticks | Maximum fresh depth | Exact replay |
|---|---:|---:|---:|
| Cold pair 55/91 | 2.100799 mm | 2.100799 mm | 60/60 |
| Cold pair 72/108 | 15.094110 mm | 12.499957 mm | 60/60 |
| Floor/36/72/108 column | 14.191399 mm | 12.534880 mm | 60/60 |

The column's maximum floor intrusion is 12.499983 mm. These fixtures retain their
recorded starting geometry and motion. Their passing status does not qualify
the full 216-body scene.

## Cost and remaining limits

The final completed prefix contains two full discoveries and five explicit
stored-candidate refresh sweeps per tick. Active manifolds remain capped at
eight contacts per pair. The maximum simultaneous solver-row count is 1,970.

| Runtime work over 260 completed ticks | Measurement |
|---|---:|
| Narrowphase share of aggregate full physics time | 99.199908% |
| Total field probes | 516,582,431 |
| Included projection probes | 374,414,639 |
| Tested zero-face tiles | 63,762,215 |
| Stored-candidate evaluations | 22,690,634 |
| Stored-candidate refresh sweeps | 1,300 |
| Peak stored witnesses | 25,332 |
| Peak named witness-pool allocation | 2,451,264 bytes / 2.338 MiB |
| Peak engine-accounted memory, including pool allocation | 61,451,056 bytes / 58.604 MiB |
| Peak process RSS | 64,561,152 bytes / 61.570 MiB |
| Discovery-envelope excesses | 36,037 |

There are 18 no-contact ticks. The 242 contact-bearing ticks have median
707.579753 ms. The benchmark runs one thread with GCC 14.2.0 on an AMD EPYC 9V74
in the shared sandbox. Independent SAT validation runs outside the physics
timer. Cycle 2's final host was an EPYC 7763, so the two cycle timing results
are not a controlled hardware comparison.

**This is not solely a threading problem.** Independent overlap and floor
intrusion fail, a body escapes, and five-second sleeping is not reached. The
large witness/projection workload also requires algorithmic cost analysis before
promising that parallelism can meet 4.5 ms. No general performance optimization
was attempted during the user's correctness-focused Cycle 3.

The refresh pool cannot recover source features or body pairs absent from the
initial discovery. Its final sweep observes residuals without another correction.
These remain general limits; the frozen trace below distinguishes the dominant
mechanism at the measured worst frame.

## Frozen worst-frame trace: selection becomes stale within a sweep

Detailed evidence is in the [contact diagnosis](../reports/cycle3-final-contact-report.md)
and [world/reproduction report](../reports/cycle3-final-failure.md), with
[source and artifact provenance](../reports/cycle3-final-failure-provenance.json).

The read-only trace of tick 131, pair 24/60, identifies the same pair as the
source of the 37.100778 mm final pool residual. The trace queries unchanged
production geometry after individual position corrections; these extra
observations are not included in the benchmark timings above.

All fourteen recorded reductions for this pair retain the global and each
penetrating bucket's deepest point, obey the eight-per-pair/four-per-bucket caps,
and satisfy strict priority over distinct contact geometries. The failure occurs
after those selections: subsequent body motion changes which point is deepest.

| Tick 131, second substep, final position sweep | Independent SAT overlap | Deepest stored-pool query | Deepest query among selected rows |
|---|---:|---:|---:|
| At the sweep's pool refresh | 25.730359 mm | 23.731296 mm | 23.731296 mm |
| After the floor corrects Body 24 | 38.341542 mm | 34.864067 mm | 20.792542 mm |
| After the selected 24/60 rows are corrected | 37.568581 mm | 34.327132 mm | 16.516549 mm |
| After corrections between Bodies 60/96 | 40.640341 mm | 37.100778 mm | 18.307351 mm |
| Final reporting refresh, with no subsequent correction | 40.640341 mm | 37.100778 mm | 37.100778 mm |

A full fresh geometry query at the final pose finds 36.960487 mm penetration.
The existing pool therefore already contains a witness deeper than that fresh
query. Missing pool coverage is not needed to explain this peak. The floor and
upper-neighbor corrections change which source point is deepest after the sweep
has already selected its rows. Requerying only those selected rows updates their
own geometry but cannot switch to the newly deepest point until the next pool
reduction. The final refresh detects it after the last correction opportunity.

The originally protected corner changes its closest-boundary normal from
vertical to lateral after the floor moves the body. The selected vertical rows
then lie inside the unchanged 12.5 mm slop or become separated, while the omitted
vertical point is more than 34 mm deep. The pair's applied corrections during
that final sweep are lateral. The contact report preserves the exact feature
IDs and normal changes.

This establishes within-sweep selection staleness and coupled correction order
as concrete remaining defects for this case. It does not establish that one
change to refresh scheduling will fix the entire pile or its performance. A
further physical method requires a new authorized cycle and a small recorded
cluster before another full acceptance run.

The later instrumented diagnostic run was interrupted by the workspace after
248 fully written, validated ticks. It had matched each of those archived body
state hashes, SAT overlaps, ground minima and escaped-center counts. The complete
tick-130/131 contact records survived; the partial diagnostic files are preserved
with their interruption marked. This is separate from the original completed
benchmark and its independently saved 260/260 matching replay hashes. No second
full diagnostic run was started to replace the interruption.

### Small reproductions and their limits

The public-API diagnostic reconstructs the captured voxel maps and body states
against unchanged production source. At the frozen tick-131 pose, a static query
of just Bodies 24/60 reproduces **40.640340941 mm SAT overlap** and
**36.960487275 mm fresh SDF depth**. No World step is needed for that exact
geometric reproduction.

Dynamic scenes with cleared contact caches do not reproduce the same peak.
From completed tick 130, the pair starts at 24.229580 mm SAT overlap and reaches
14.012885 mm after one tick. The floor/24/60/96 column reaches 24.887153 mm.
Their reset/replay checks pass, but they omit the full world's cached impulses
and some neighboring contacts, including Body 102. They are diagnostic controls,
not a validated minimal dynamic reproduction of the 40.640341 mm event. A next
cycle must preserve the needed warm-contact and neighbor state before choosing
a coupled-solver repair.

### Body 185: the late guard has a one-body reproduction

The saved history shows Body 185's first corner leaving the finite pad at tick
146, its center at tick 156, and its entire projected bounds at tick 164. Its
last recorded contact link is with Body 149 at tick 175. Ticks 176 through 248
have no contact links and linear velocity changes agree with gravity alone to
within 1e-12 m/s. Angular velocity follows the engine's angular-momentum update.

A single-body continuation from the recorded tick-248 state completes twelve
ticks, then reproduces the exact **2.003869 voxels/substep** exception at
equivalent tick 261, substep 0. The rejecting check leaves its state unchanged.
All twelve completed replay hashes and the exception match. The body ID is zero
in this one-body scene; the equivalent full-scene body is 185.

The guard's voxel-travel terms are 1.739279535 linear + 0.257777252 angular +
0.006812500 gravity. The resulting linear speed at equivalent tick 260 is
20.871354415 m/s, matching the archived full run's maximum. Thus the final abort
can be reproduced by an escaped body continuing to fall; it does not require
a new contact explosion at tick 261. The earlier interaction that drove its
escape remains unresolved. Increasing the travel limit would not establish
containment, sleeping, or acceptable overlap.

The full run's 28.851895 mm maximum covered-floor intrusion remains a separate
measured failure. Its exact body/tick attribution was not written before the
diagnostic interruption and is not inferred from off-pad fall coordinates.

## Build and reproduce

```sh
make -j2
make test
python3 scripts/run_gate.py --label local-cycle3-gate1
```

The complete component suite passes on the final measured engine. The full gate
returns nonzero and preserves the failure instead of changing tolerances.
CMake definitions were updated but CMake execution remains unverified in this
sandbox. The supplied tests and benchmark need no API key or external physics
engine. Evidence labels cannot overwrite an existing archived run.

To build the captured-pose and single-body diagnostics, use the unchanged
production sources. Run the executable in a new output directory to preserve
the archived result, since its output filename is fixed:

```sh
g++ -O3 -DNDEBUG -std=c++20 -ffp-contract=off -Wall -Wextra -Wpedantic \
  -Iinclude -Itests -Ireports \
  src/brickmap.cpp src/collision.cpp src/manifold.cpp src/plane.cpp src/world.cpp \
  reports/cycle3-final-failure-public-repro.cpp \
  -o /tmp/voxics-cycle3-final-public-repro
voxics_repro_dir=$(mktemp -d)
mkdir "$voxics_repro_dir/reports"
(cd "$voxics_repro_dir" && /tmp/voxics-cycle3-final-public-repro)
```

The diagnostic's successful exit means its captured measurements, resets and
guard replay match. Its static tick-131 pose deliberately remains above the
acceptance tolerance, and this executable does not qualify Gate 1.

## Stop and next decision

The user's three-attempt limit requires a stop here. Only read-only failure
reproduction, documentation and private checkpoint delivery continue. No fourth
repair, Gate 2/3 work, or public push is authorized by this cycle. The final
failure exports now supply the next decision. A proposed new bounded cycle
would first preserve the original warm cache and necessary neighboring loads
in a small dynamic reproduction. It would then target contact reselection after
shared-body motion and convergence of the coupled island's residual, keeping
the existing caps, geometry and acceptance limits. The off-pad escape remains
a separate completion/sleeping issue. General performance work cannot qualify
the remaining correctness failures. Approval for another cycle must precede
any new physical method.
