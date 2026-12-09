# Cycle 4 convergence audit: frozen Attempt 1

## Conclusion and scope

The strongest isolated defect is inconsistent wake and sleep connectivity.
Expanded AABB overlap wakes bodies that have no retained contact, while sleep
uses only retained contacts. Two physically motionless bodies can therefore
reset each other's sleep timers indefinitely. Repairing that policy is a
specific, evidenced candidate; it is not a relaxation of the sleep criteria.

The six-body experiments also expose a separate contact-model concern. A flat
regular stack develops penetrating side-exit constraints that do not oppose
the source surface normal cone. These consume five of eight rows in a captured
pair. The stack later leans and falls. This establishes the contact geometry
and loss of support-row capacity, but does **not** prove those particular rows
carry a harmful impulse or are the sole cause of the toppling. No alternate
solver ordering, contact filter, damping, or parameter setting was tested.

All simulations here used unchanged engine commit
`49cec93cf706625f66e5d4b007020b1d49ae5080`, exported with `git archive` and built
separately. The current working tree's later projection-cache work was not
linked. Only public observation calls were added in a separate driver. The
engine source, solver configuration and response were not instrumented or
changed. These small scenes are diagnostics, not Gate 1 qualification runs.

## Reproduction and measurements

`reports/cycle4-convergence-observer.cpp` creates either of two six-body scenes:

- `regular`: six solid 5-by-5-by-5 cubes, 100 mm voxels, identity rotations,
  initial center heights 0.80 + 0.75 * level metres, over the infinite plane.
- `irregular`: precisely the six original seeded chunks and initial poses
  whose original benchmark IDs are 28, 64, 100, 136, 172 and 208. RNG draws for
  all original chunks are consumed in their original order. The other 210
  bodies are omitted; interaction with their neighboring columns is therefore
  intentionally absent.

Both use the frozen benchmark configuration: friction .7, restitution zero,
four substeps, four velocity and two position sweeps, 1.5 mm slop, .25 position
relaxation, both 5 mm correction caps, 5 mm base margin and sleeping enabled.
No configuration variants were run.

Every tick records existing engine counters, every dynamic pose and velocity,
physical kinetic/potential energy, the independent occupied-voxel SAT result,
and an exact exposed-corner floor measurement. Fresh 5 mm-margin manifolds are
queried **after** `World::step`, outside its timer and without feeding anything
back. Their feature retention is a tick-to-tick observer statistic, not an
internal per-substep cache-hit statistic. The driver saves detailed contact
rows every ten ticks, and on ticks one through five.

| Diagnostic | Regular column | Original irregular column |
|---|---:|---:|
| Completed ticks | 360 | 360 |
| Sleeping at tick 300 | 0/6 | 0/6 |
| Sleeping at tick 360 | 4/6 | 0/6 |
| Physically quiet bodies at tick 360 | 6/6 | 1/6 |
| Maximum independent SAT overlap | 41.471532 mm, tick 245 | 12.636106 mm, tick 122 |
| Maximum floor intrusion | 14.762954 mm | 8.587157 mm |
| Final maximum linear speed | 1.25e-18 m/s | .278863 m/s |
| Final maximum angular speed | 3.88e-18 rad/s | .196127 rad/s |
| Internal warm hits / generated rows | 60.261% | 71.543% |
| Observer optimized rows / exact ID matches | 2,842 / 0 | 2,980 / 0 |
| Measured physics median / P99 | 17.587876 / 24.241111 ms | 12.387098 / 24.204226 ms |

Timings are actual measurements on the shared development host, not a
performance comparison with the full pile. Setup, diagnostic geometry, SAT,
CSV output and energy calculations are outside the existing physics timer.
The summary JSON records compiler flags, binary/driver hashes and all frozen
engine source hashes. The two logs, tick CSVs, body CSVs and contact CSVs retain
the raw evidence under `reports/cycle4-convergence-*`.

## Proven false wake sequence

The regular column has fallen into six floor-supported pieces by the end of
the run. Bodies 1 and 2 are motionless but close in their broadphase bounds:

| Tick | Body | Previous state | New state | New timer |
|---|---:|---|---|---:|
| 344 | 1 | Awake, quiet for .400000 s | Sleeping | .416667 s |
| 345 | 1 | Sleeping | Awake | .016667 s |
| 347 | 2 | Awake, quiet for .400000 s | Sleeping | .416667 s |
| 348 | 2 | Sleeping | Awake | .016667 s |

The two poses are unchanged across these transitions. Their unexpanded AABB
gap on Z is **5.519578111793294 mm**. Each AABB receives the body's 5 mm base
expansion, so the broadphase pair exists. The fresh 5 mm narrowphase observation
contains the six separate floor manifolds and no dynamic/dynamic contact.
All six bodies meet the physical velocity thresholds. Speeds on the wake ticks
are at floating-point zero, approximately 1e-18 m/s and rad/s.

In frozen `src/world.cpp`, discovery first unions all prior dynamic links and
all expanded-AABB dynamic pairs in `wake_uf`. It marks a component moving when
any member is merely `!sleeping`, then wakes every sleeper in that component.
The final `sleep_uf` instead unions only retained contact links. Hence the two
disconnected floor islands can sleep on different ticks, wake the other via
the broadphase graph, and restart hysteresis without physical interaction.

There is also a legitimate earlier contact in this diagnostic: body 1 wakes
at tick 314 while other bodies are still moving, and receives real motion at
319. The later 344/345 and 347/348 transitions isolate the false-positive
policy; the earlier wake must not be used as evidence for suppressing impacts.

### Minimal consistent one-discovery design

Use conservative connectivity to decide **what to query**, and contact
connectivity to decide **what to wake**:

1. Build potential query components from dynamic/dynamic broadphase pairs plus
   prior dynamic contact links. Exclude static bodies from the unions. Mark
   components containing an already-awake body. This operation does not change
   any body's sleep state.
2. Query each broadphase pair in a marked component exactly once and stage its
   reduced manifold. Include sleeper/sleeper pairs and static/sleeper supports
   in that component. A static plane's eligibility comes from its dynamic
   partner's component; the common floor must not merge unrelated islands.
3. Construct a wake graph from staged contact rows that will enter the solve,
   seeded by already-awake bodies. Wake sleepers only through these actual
   constraint connections. Speculative contacts count when they are retained
   solver rows; mere expanded-AABB overlap does not.
4. Once wake propagation completes, omit staged rows whose two endpoints
   remain static or sleeping. Every sleeper receiving impulses must already
   have joined the active integration set. Preserve old cache/links for wholly
   sleeping components that were not queried, using the existing revision
   checks. Final sleep connectivity remains based on retained contact rows.

This ordering handles the important late-wake case: floor/lower-body may sort
before active-upper/lower-body. The lower body's floor support was already
queried and staged through the potential query component, so it is available
when the upper contact wakes the lower body. No second collision pass is
required. Likewise, query the potential sleeping chain before actual contact
propagation wakes its members. Querying only pairs with an awake endpoint
would miss those support rows.

Keep motion guards, discovery-envelope accounting, physical quiet thresholds,
position-path quiet thresholds, residual checks and .4 s hysteresis unchanged.
A newly awakened body's response can still exceed the available envelope;
that remains explicit. The conservative query graph may do extra geometry
work near a sleeper, but it must not manufacture a wake or a constraint.

This follows the standard distinction that islands are connected by actual
constraints, with wake propagation through touching bodies. See Erin Catto,
[Simulation Islands](https://box2d.org/posts/2023/10/simulation-islands/), sections
"What are islands?" and "Sleeping and waking". The proposed implementation is
an application of that rule to this engine's single-discovery restriction.

## Captured lateral-contact geometry

The regular six-cube column gradually tilts before falling. At tick 120 the
bottom pair is still almost axis aligned. Its fresh reduced manifold contains
eight penetrating rows: three near-vertical support normals and five almost
horizontal normals. All five horizontal rows fail the engine's existing
source-cone test when that same test is evaluated on their negative gaps.

`reports/cycle4-convergence-tick120-pair.json` stores both bodies' full occupancy,
COM positions, quaternions, velocities, all eight rows and the independent
source-cone calculation. `reports/cycle4-convergence-repro-tick120.cpp` restores
only this geometry and prints the fresh manifold and SAT overlap, without
stepping physics. The original IDs are 1/2; the file does not claim this is the
full pile's pair 64/100 or its tick-339 failure.

The contact convention is **normal from B toward A**. For a forward sample
from A querying B, that normal is B's outward exit direction; the proposed
opposing outward direction on A is `-R_A^T n`. For a reverse sample from B,
the engine flips the target normal, so the opposing outward direction on B is
`R_B^T n`. These signs matter: checking the same outward direction on the two
surfaces would approve a same-side exit.

One forward optimized row has:

- Source A point `(0.099923692215389867, .5, 0)` metres.
- B-to-A normal `(-.0016067076167801213, -.0018140717502201239,
  -.99999706381284903)`.
- Signed gap **-1.3807518045359255 mm**.
- Source exterior incident directions **+Y and -Z**, mask 36.
- Opposing target normal expressed in A's frame
  `(-.00026596440955530866, .0014997501835031454, .9999988400054871)`.

The opposing direction is almost **+Z**, while the source's exposed side is
**-Z**. Its squared projection onto the source cone is **.0000022492506**;
the existing five-degree compatibility threshold is approximately .992404.
The four other lateral rows are similarly incompatible. The three support
rows have projected squared length approximately .999989874 and pass.

Frozen `collision.cpp` deliberately evaluates `sourceConeCompatible` only
when `q.distance >= 0`. Every negative-distance exit is admitted, including
these same-side exits; the manifold reducer must then protect every active
penetrating normal bucket. This explains how the five lateral rows survive
the cap. It does not violate the reducer's priority contract.

Do **not** simply apply the speculative filter to every penetrating row as an
unrecorded fix. General nonconvex penetration can be ambiguous; rejecting a
nearest exit could remove a necessary constraint, particularly in edge-edge
or deeply intersecting configurations. Any new admission rule needs a
well-defined contact model and the existing independent SAT/floor regressions.
This audit measured geometry, not per-row impulses, so it has not proved that
all five rows exert force at this pose. In fact their depths are below 1.5 mm
position slop; any effect at this exact pose would involve velocity constraints
or prior state, not an active position correction on those five rows.

Catto's [Contact Manifolds, GDC 2007](https://box2d.org/files/ErinCatto_ContactManifolds_GDC2007.pdf)
describes the importance of coherent contact normals and identities as overlap
makes the manifold ambiguous. This supports investigating the captured
geometry; it does not establish a voxel/SDF filtering rule or authorize a
bounding-box response fallback.

## Warm starting and solver audit

The source does not reveal an impulse-unit or Jacobian-sign defect:

- Normal and tangential velocity impulses have units kg m/s. Their effective
  mass inverse has units 1/kg. Each cached velocity impulse is applied once per
  substep, and the accumulated normal impulse can decrease as well as increase.
- The substep duration is constant, so reuse does not require a changing-step
  impulse rescale. Cached position impulses are not present.
- Tangential velocity is solved in two orthogonal directions using the full
  two-by-two tangent effective-mass matrix, then clamped to the Coulomb disk.
- Positive-gap rows use the speculative target `-gap / h`, allowing just enough
  closing velocity to reach the surface. Negative gaps use the restitution
  target; restitution is zero in this fixture. This is not a hidden velocity
  Baumgarte bias.
- Split position correction has units kg m, updates poses only, scales the
  same multiplier for both bodies and leaves physical velocities unchanged.
- The frozen-normal scalar gap and current rotated anchor lever arms are a
  consistent derivative for that chosen local constraint. They are not a new
  geometric penetration estimate. Large feature changes remain a limitation.

Those observations agree with the basic accumulated-impulse and separate NGS
rules in Catto's [Solver2D](https://box2d.org/posts/2024/02/solver2d/). They do not
prove convergence with four velocity sweeps or the current changing manifolds.

There is measurable loss of identity coherence. Optimized patch witnesses hash
their exact floating-point position along with the patch ID. Any continuous
slide changes the key. Across the 360-tick observer traces, zero of 2,842 regular
or 2,980 irregular optimized rows match an optimized ID from the preceding
tick. Before the regular column falls, optimized witnesses occupy roughly
21–24% of rows. The internal substep warm-hit rates remain about 60% and 72%,
respectively, so this is partial cache churn, not a total warm-start failure.

Changing to a patch-only key would be unsafe: distinct witnesses or changed
normals must not reuse one impulse blindly. A future persistence design needs
one-to-one geometric matching, revision/normal checks, explicit motion limits
and preserved impulse accounting. No such design was tried here.

## Physical motion versus sleep eligibility

The irregular column remains standing through tick 360 and still has five
bodies above the physical quiet thresholds. The verified false-wake fix alone
cannot make it settled. The regular column's later high velocities accompany
falling center heights and lost gravitational potential energy; they are not,
by themselves, evidence of invented kinetic energy. Position correction can
also change potential energy, so an outer-tick total-energy trace does not
isolate a faulty impulse without a more detailed work balance.

Sleep has separate conservative blockers: accumulated positional path rates,
last-discovery penetration, final anchor residual and any discovery-envelope
exceedance during the tick. `discovery_penetration` is reset inside each
substep discovery, so its final value is from the last substep. Conversely,
`envelope_valid_tick` remains false after any substep exceedance. Do not change
these thresholds to turn an unconverged column green.

For the last allowed candidate, the supported recommendation is the isolated
query-versus-wake graph repair above. Keep the unresolved physical convergence,
source-cone ambiguity and warm-start identity churn visible. A same-cost
forward/reverse sweep may be a future experiment, but the current evidence does
not establish it as a repair for the captured contact-model problem.
