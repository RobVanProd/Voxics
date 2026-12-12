# PRP-02 R4A — both original pile failures clear; timing still fails

**Research branch only. Gate 1 fails.** At the original four substeps and
solver limits the 216-body test first reaches all asleep at tick 140
(2.333 s), persists through tick 360 and peaks at **22.510046 mm** of
independently observed occupied-voxel overlap. The fresh stock control
reproduces 210/216 at five and six seconds and 26.870541 mm. This is one
frozen seed under a discrete observer, not general rubble or building-scale
validation. No timings here meet the original maximum-step requirement.

[Candidate and prerequisite tests](prp02-live.md) ·
[Matrix receipt](../../reports/prp02/r4a-matrix.json) ·
[Study ledger](prp02-log.md)

## What reproduced

The first live candidate, committed before measurement, changes neither
sleep tests nor contact geometry. It seeds the existing solver from two
disjoint, bounded whole-component calculations. It is **off by default**.
The four stock worker counts matched the 360 archived physical hashes,
contact counts and SAT samples. Separately all four opt-in runs matched
each other: 360/360 state hashes **and** all non-timing, non-storage
physical CSV measurements. Every run reset exactly and reproduced itself
over 360 ticks. The opt-in configuration deliberately has its own hash
domain. A second driver at four workers matched the benchmark trajectory
and exact original-ID projections of the reduced candidate: problem six
and peer for 360 ticks; the neighboring columns for the first 34. These
compare body state and pair cache summaries, not merely final positions.

| Frozen 216-body test | Stock | R4A |
|---|---:|---:|
| Sleeping at ticks 300 and 360 | 210, 210 | 216, 216 |
| All asleep from | never | 140 |
| Worst SAT, tick 34 | 26.870541 mm (137/173) | 22.510046 mm (156/120) |
| Worst plane intrusion, tick 35 | 6.022347 mm | 6.022347 mm |
| Worst solver depth, tick 34 | 10.687298 mm | 10.687298 mm |
| Maximum actual substep travel, voxels (limit 2) | 0.363891 | 0.363891 |
| Pre-solve discovery envelope exceeded | 791 in 13 ticks | 797 in 14 ticks |
| Cache correspondences / total solver rows | 435155/471118 (92.37%) | 208008/231689 (89.78%) |
| Narrowphase pair calls | 129980 | 63952 |

The actual peak was 18.2% of the hard motion limit. `max_motion_ratio`
counts voxels per substep, including predicted and actual motion, not
a fraction of that limit. Its peak was 0.365594.

The six extra envelope exceedances are a **diagnostic regression**.
This is a forecast using the incoming velocity, not the two-voxel hard
motion limit. Its worst ratio remains 4.588869. Neither that guard nor
the finite-state, interaction, tunneling, position caps, one-discovery
and zero-refresh checks failed. This does not rule out every inter-tick
intrusion. Warm correspondence declined; the above-90% prerequisite
applies to the separate regular six-cube column, where R4A had 90.98%.
The full test should not be described as achieving 90% warm reuse.
134,600 solver rows received computed seeds, including 132,508 cache
matches. That count does not imply their prior impulses were preserved.

Five of six impact jobs succeeded (two at tick 25, one at 31 and two at
34); one fell back at 37 for capacity. 5,609 of 5,630 load jobs succeeded;
21 exhausted their bounded solve, reverting as a component. No invalid
or residual failure was counted. Later sleep comes from the original
timers and guards. The reduced five-body control sleeps seven ticks later
than its stock counterpart, although within its limit.

## Cost

One sequential fresh matched pair at each worker count, alternating
order, with the independent observer **outside** the physics timer.
Milliseconds, all 360 ticks; percentiles are nearest-rank and median
averages the two middle observations. Shared cloud EPYC, GCC 14.2.0.
These maxima are observations, not predictions.

| Workers | Mode | Median | P95 | P99 | Max | Active median | Ticks ≥4.5 ms |
|---:|---|---:|---:|---:|---:|---:|---:|
| 1 | stock | 34.896 | 126.721 | 139.560 | 157.089 | 34.896 | 275 |
| 1 | R4A | 0.688 | 120.418 | 129.769 | 135.529 | 55.996 | 118 |
| 2 | stock | 18.549 | 66.912 | 78.051 | 88.952 | 18.549 | 276 |
| 2 | R4A | 0.707 | 63.712 | 72.829 | 95.385 | 35.337 | 117 |
| 4 | stock | 11.611 | 37.630 | 43.038 | 51.378 | 11.611 | 276 |
| 4 | R4A | 0.746 | 36.191 | 40.239 | 53.050 | 17.387 | 98 |
| 8 | stock | 8.789 | 24.636 | 30.579 | 83.017 | 8.789 | 238 |
| 8 | R4A | 0.884 | 23.874 | 35.037 | 45.735 | 12.493 | 98 |

The all-tick median largely measures a sleeping pile. Even the active
windows differ (360 vs 139 post-step active ticks); 8-worker active R4A
P99 was 39.199 ms. Over the **same first 100 ticks** at 8 workers the
total fell only from 1675.47 to 1640.14 ms, with 77 misses of 4.5 ms in
each. Narrowphase time fell 1379.30 → 1235.48 ms alongside fewer pair
calls (64,053 → 56,392), but solver time rose 248.01 → 350.44 ms.
The 360-tick total fell 4028.80 → 2087.29 ms from doing less work;
this is **not** a tenfold faster contact kernel. At eight workers R4A's
P99 is worse than stock and its maximum is over ten times the requirement.
The next performance question is how much proven redundant work both
phases contain, not whether to loosen the criterion.

## Reproduction

Run [the reduced prerequisites](prp02-live.md#reproduce) first. Then in a
clean checkout with its ignored build directory, no other measurements
or builds, and a fresh label:

```sh
f=reports/gate1-columns
python3 "$f/live_matrix.py" prp02-r4a
build/r4-observe full 4 --research-contact-blocks > build/r4-reduced/full-4.trace
python3 "$f/live_gate.py" build/prp02-r4a --observations build/r4-reduced > build/r4a.json
```

The runner invokes the unchanged gate's pass/fail logic with and without
the mode. Exit 1 on each individual complete timing failure is preserved.
The receipt script reads the raw outputs, cross-checks the legacy
provisional assessment **and** separately computes strict pass/fail and
raw percentiles. Its negative controls inject a late wake, excessive
depth, excess speed, hidden refresh, dropped row and NaN into copies.
Individual raw-file digests and the physical-sequence digest are in the
receipt. Timings and single-run artifact hashes will vary on rerun.

Measured tree `aab7e4dffab94050b14fcbb3ddfcc1cced1d1f23`:
[published source](https://github.com/RobVanProd/Voxics/commit/7d46217cee6b707456cd291e80e9f12144448ca1),
local research identity `c9757397c51ec0ed2ed252c5cbfe28e397d284c7`.
Bench SHA-256 `48b5e8db9ea76fb49d83c4ecea3b12c42d2e1d88fb20a684c1d7627c900b0231`.
Independent reviewer recomputed the key sleep, depth, guard, reset and
worker checks from all eight raw datasets. This is an independent data
check, not an independent reimplementation of the simulation.
