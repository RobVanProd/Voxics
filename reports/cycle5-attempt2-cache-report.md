# Cycle 5 Attempt 2: contact coherence and velocity diagnosis

## Result and scope

The late sleep failure contains real horizontal motion of the upper cubes. It
is not a false cache match or the former position-path sleep blocker. A local
normal block solve would address some within-manifold error, but the measured
dominant late residual is reopened by the next body pair. This evidence does
not justify spending the final candidate on that local block alone.

This report observes frozen engine
`7726c0f39c82afab04daab132de6cce87c437824`. It introduces no physics variant,
extra iteration, new matching tolerance, damping, or performance claim. The
original [six-cube result](cycle5-attempt2-column.json) remains failed on its
strict sleep deadline: first persistent six-body sleep is tick 194, or
3.233333 seconds. Its 13.488735 mm SAT maximum, 92.528953% all-row warm rate,
and 360/360 exact replay remain unchanged.

## Certification and artifacts

Two exports add read-only logs to the frozen `world.cpp` and link the original
verified collision/brickmap/manifold/plane objects. The first records each
discovered correspondence and the pre-gravity, pre-warm, post-warm and four
post-iteration velocity states for ticks 59–194. The second adds pair-boundary
snapshots at ticks 112 and 141.

Both exports reproduce all 360 state hashes, all non-timing tick fields, and
all body CSV bytes. Their forward and replay traces are byte-identical.
Production sources remain unchanged. See the
[main certification](cycle5-attempt2-cache-trace.manifest.json) and
[pair-boundary certification](cycle5-attempt2-cache-pair-trace.manifest.json).
The observer executable returns the original prerequisite failure status; it
does not convert failure into a diagnostic pass.

The raw main trace is 118,999,938 bytes and remains under the ignored build
directory. Its deterministic gzip archive is 19,582,610 bytes:
[main trace](cycle5-attempt2-cache-trace.jsonl.gz). The
[pair trace](cycle5-attempt2-cache-pair-trace.jsonl.gz) is also compressed. Both
archives have recorded SHA-256 values and empty gzip filename/zero timestamp
headers. Their generators are
[main observer](cycle5-attempt2-cache-trace-prepare.py) and
[pair observer](cycle5-attempt2-cache-pair-trace-prepare.py).

The [offline analysis](cycle5-attempt2-cache-analysis.py) produces
[machine-readable findings](cycle5-attempt2-cache-analysis.json). Exact
substep poses and correspondence examples for the separate support-geometry
audit are in [substep poses](cycle5-attempt2-cache-substep-poses.json).

## Cold rows are genuine feature jumps

Across ticks 59–194, all 784 unmatched rows fail the existing anchor guard.
None has its exact feature identity in the immediately preceding cohort.
For each row, the nearest prior row with a compatible normal is still far
outside the 5 mm matching domain when both local anchors are checked:

| Closest prior anchor distance | Millimeters |
|---|---:|
| Minimum | 58.912609 |
| Lower quartile | 63.766256 |
| Median | 69.417757 |
| Upper quartile | 99.989460 |
| Maximum | 220.304117 |

Pair 4/5 contributes 333 of these cold rows; pair 5/6 contributes 178. The
other three dynamic interfaces contribute 85, 95 and 93. None is a floor
cache miss. The mandatory deepest row is cold in 469 cases; row 1 is cold in
239, row 2 in 35 and row 3 in 41.

These are not submillimeter drift or transient search-order IDs. Widening the
cache guard would copy impulses to materially different lever arms. Whether
the reduction unnecessarily abandons still-valid support witnesses is a
separate geometry-selection question; the matcher correctly rejects the
newly selected distant rows.

## Cold rows are not required for a later speed burst

Upper-body quiet periods end at ticks 76, 95, 101, 112, 120, 137 and 158. Most
occur near cold-row events, but the correspondence trace gives a useful
control: **ticks 102–112 contain 1,056/1,056 warm rows**. The top cube becomes
physically quiet at ticks 105–111, then exceeds the speed threshold again at
tick 112 without any new cold row during the preceding eleven ticks.

| Tick | Cold rows that tick | Top linear speed | Top angular speed |
|---|---:|---:|---:|
| 95 | 0 | 0.050299 m/s | 0.018384 rad/s |
| 101 | 9 | 0.056674 m/s | 0.032466 rad/s |
| 112 | 0 | 0.054376 m/s | 0.026067 rad/s |
| 120 | 15 | 0.060892 m/s | 0.022496 rad/s |
| 137 | 4 | 0.068840 m/s | 0.034871 rad/s |
| 158 | 5 | 0.052723 m/s | 0.039517 rad/s |

At tick 112, the top velocity is approximately
`(0.054352, 0.001015, 0.001246) m/s`; horizontal motion dominates. Its upper
three cubes have 0.833871 J of kinetic energy after the final velocity sweep.
At tick 141 this rises to 4.726390 J, with top speed 0.125956 m/s. These are
kinetic measurements, not total-energy conservation claims.

The independent [sleep diagnosis](cycle5-attempt2-sleep-summary.json) confirms
that ticks 60–194 have no correction-path, penetration, support or discovery
envelope blocker. Physical speeds alone interrupt the required quiet interval.
Persistent earlier excitation may still matter; no counterfactual physics run
was used to assign causation to a particular cold row.

## Velocity sweeps retain a coupled stack mode

For this analysis, normal residual means `abs(vn-target)` on a row carrying
positive normal impulse, otherwise its closing violation. Friction residual
means tangential speed only on a positive-impulse row strictly inside its
friction disk. Saturated physical sliding is not mislabeled as a sticking
failure. The JSON states the numerical classification tolerances explicitly.

In the fully warm tick 112, substep 0, the top x velocity starts at 49.1571
mm/s. Gravity changes only y. Warm application moves x velocity to 51.2767
mm/s; four velocity iterations leave 50.9504 mm/s. The maximum normal residual
is 3.3669 mm/s immediately after warming and 3.3734 mm/s after those four
iterations. This is a slowly changing coupled mode, rather than a missing top
support constraint.

After the final velocity iteration of tick 112, substep 3:

| Body pair | Maximum normal residual | Maximum unsaturated friction slip |
|---|---:|---:|
| Floor/1 | 3.563511 mm/s | 2.577180 mm/s |
| 1/2 | 1.765164 mm/s | 1.833919 mm/s |
| 2/3 | 1.090647 mm/s | 1.161258 mm/s |
| 3/4 | 0.543208 mm/s | 0.589588 mm/s |
| 4/5 | 0.259049 mm/s | 0.182126 mm/s |
| 5/6 | 0.083224 mm/s | 0.002196 mm/s |

The top contact is nearly coherent with the body below it while both move. The
error grows toward the floor, which the solver visits first.

## Pair-boundary trace: later neighbors reopen support

The second export measures a pair immediately after its own rows finish and
again after the remaining pairs have run, without altering row order.

| Tick/substep, final velocity iteration | Floor normal residual after its own rows | After pair 1/2 | Floor unsaturated slip, own rows → pair 1/2 |
|---|---:|---:|---:|
| 112/3 | 1.096286 mm/s | 3.563511 mm/s | 0.004708 → 2.577180 mm/s |
| 141/3 | 1.893762 mm/s | 13.126500 mm/s | 0.000699 → 7.525031 mm/s |

At tick 141/substep 3, pair 1/2's normal residual similarly grows from
1.200781 to 5.291478 mm/s after pair 2/3 runs. Subsequent pairs that do not
touch the floor body do not further change its residual.

There is measurable local normal-row error, so a direct normal patch solve
could remove part of it. However, it would not directly prevent the later
neighbor from changing the shared body's velocity. The much larger friction
slip reopening is also not an isolated normal-block defect. A final change
needs stronger evidence than "four rows are coupled" before choosing that
solver replacement.

## Engineering conclusion

Retain the present cache guard, all-row denominator, sleep limits and solver
iteration count. Do not manufacture warm hits or damp the observed physical
velocities. Investigate why mandatory-deepest-driven reduction repeatedly
changes otherwise valid support witnesses and whether an independent support
polygon can remain coherent while preserving the deepest point separately.
That selection mechanism may reduce excitation of the coupled mode; this
trace does not claim that it will meet the 2.5-second prerequisite. Only the
next frozen candidate's measured result can establish that.
