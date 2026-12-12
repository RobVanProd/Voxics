# R9 | Less work for the same physics, still above 4.5 ms

**The new implementation saves time. It does not qualify Gate 1.**
In four fresh 8-worker pairs, it took **35.54% less time** over
the whole 360-tick replay and **37.56% less** during ticks 36–65
(medians of paired changes). The same 216 bodies slept from tick
140 through 360, and the maximum occupied-voxel overlap stayed
22.510046 mm. All 120 crowded observations still missed the 4.5 ms
deadline. This is a single pile in a cloud sandbox, not a building
or a playable frame rate.

[Original controls](prp02-r4b.md) · [R9 policy](prp02-fixed-work.md) ·
[Matched clocks](../../reports/prp02/r9-primary.csv) ·
[All measurements](../../reports/prp02/r9-matrix.json)

## Primary test

The predeclared performance comparison required a median ratio
of at most 0.80 and at least three wins in each of the first two
windows, plus no one-worker mean regression (observed F/B 0.57425).
It passes that **relative** test. None of the 30 processes passed
**absolute** timing. The per-run worst inner tick at eight workers
increased from 37.656 to 39.626 ms, taking the median of maxima.
The worst individual F measurement across those four runs was
74.315 ms inside the step and 77.680 ms through return at tick 79.
No run or outlier was trimmed.

| Window (ticks) | F/B ratios, chronological | Median | Paired wins |
|---|---|---:|---:|
| all (360) | 0.6411, 0.6480, 0.7125, 0.6179 | 0.6446 | 4/4 |
| crowded (30) | 0.6144, 0.6376, 0.6136, 0.6344 | 0.6244 | 4/4 |
| active (139) | 0.6426, 0.6291, 0.7083, 0.6118 | 0.6358 | 4/4 |

Median of the four per-run statistics in ms. A half miss here
means the two middle runs had different integer counts.
R is the caller clock for the same F ticks.

| Window | Clock | Mean | Median | P95 | P99 | Max | Misses |
|---|---|---:|---:|---:|---:|---:|---:|
| all | B | 5.354 | 0.733 | 22.924 | 29.159 | 37.656 | 95 |
| all | F | 3.451 | 0.524 | 13.626 | 23.023 | 39.626 | 89 |
| all | R | 3.465 | 0.528 | 13.673 | 23.053 | 39.699 | 89 |
| crowded | B | 23.881 | 22.538 | 28.575 | 35.337 | 35.337 | 30 |
| crowded | F | 15.139 | 12.555 | 25.337 | 34.747 | 34.747 | 30 |
| crowded | R | 15.215 | 12.584 | 25.384 | 34.817 | 34.817 | 30 |
| active | B | 12.670 | 11.340 | 26.132 | 35.071 | 37.656 | 95 |
| active | F | 8.056 | 7.540 | 17.563 | 29.691 | 39.626 | 88.5 |
| active | R | 8.088 | 7.562 | 17.617 | 29.749 | 39.699 | 88.5 |

## What the test means

**B** is the R7H tree at `530ae797759b47872b5cb9b6b9953b3d67354b69`.
**O** is today's ordinary Make build. **F** is the separately compiled
R9 fixed-work build. The primary B/F pairs both use **R4B** physics.
Switching both the implementation and the sleep behavior would confound
the comparison. Separate no-horizon (stock) controls preserve the old
failure and test the build switch in isolation.

The [frozen order](../../reports/gate1-columns/fixed_runs.py) used
30 fresh processes, no other planned timing, build or replay workload
in parallel. On the 8-worker comparison the order was BF, FB, FB, BF.
Each process ran a fresh 360-step pile, with an independent occupied
SAT observation outside each measurement, followed by a reset and
a separate 360-step state-hash replay. Ratios divide **summed**
inner wall times of corresponding ticks within a pair; the median is
across the four ratios, not a ratio of pooled percentiles. Crowded =
36 through 65 inclusive. Active = bodies awake **after** the step
(139 ticks in R4B; the settling step, 140, is still counted in the
full observation). P95 and P99 use the nearest-rank definition.
A count of misses includes 4.5 ms equality.

The engine clock stops inside `World::step`. Load-horizon runs on O
and F **also** time the return to the caller before hash, SAT, replay,
and output. They must meet both deadlines to qualify. Old B has no
outer clock, so the common inner clock is primary for the matched
comparison. Every reported figure is a wall observation on the
shared cloud CPU. The per-pair timer includes concurrent worker time;
it is not added to the per-tick clock or interpreted as CPU time.
Short measurements, cache effects and scheduling variation limit
generalization. No evidence about a game renderer or target desktop.

## Checks behind the scores

| Physical configuration | Stock | R4B |
|---|---:|---:|
| Sleeping at 300, 360 | 210, 210 | 216, 216 |
| First persistent 216/216 | none | 140 |
| Occupied SAT at 34, mm | 26.870541 | 22.510046 |
| Floor at 35, mm | 6.022347 | 6.022347 |
| Solver maximum at 34, mm | 10.687298 | 10.687298 |
| Warm correspondences / rows | 435,155 / 471,118 | 207,799 / 231,400 |
| Overruns of predicted discovery motion | 791 | 795 |
| Actual max substep displacement in voxels | 0.363891 | 0.363891 |

Same fixture, seed, four substeps and 4/2 velocity/position iterations
as the preceding [R4B comparison](prp02-r4b.md). Stock correctly
**failed** the original strict overlap and sleep requirements. With
R4B, all 216 bodies persisted asleep from 2.333 s to 6 s. Both
physical configurations agree with their archived state hashes, not
each other. The 90% warm prerequisite applies only to the regular
six-cube check; see [prerequisites](prp02-fixed-prereq.md). The
nonzero forecast overruns are real, and not violations of the separate
2-voxel motion cap. Sampled SAT is not continuous collision detection.

The [checker](../../reports/gate1-columns/fixed_matrix.py) reconciles
the strict score from raw counts and timings, the archive, both saved
peak geometries, loaded policy, object and binary checks, clean source,
initial state, every hash, and the after-reset replay. It requires
one geometry discovery per substep, zero extra geometry refreshes,
finite state, dynamic interactions, correction caps, no floor tunnel
and disallows silently dropping, waking or reordering bodies. Trial
mutants exercise swapped/dropped ticks, a corrupted hash, late wakes,
wrong policy and provenance, guard violations and the timing boundary.
Work counters for probes and pruning, dispatch counts, storage, threads
and timings **are expected to differ**. All remaining per-tick fields
must agree within each physical configuration.

## Where the time went

On the same 63,861 pair calls and 231,400 solver rows, actual field
probes fell from 78,655,499 to 56,030,176. The first cost is B;
the second is F, both using R4B. The 8-worker crowded narrowphase
fell from 17.939 to 11.532 ms, solver from 5.089 to 2.807 ms,
broadphase from 0.368 to 0.344 ms (medians of per-run means).
The measured engine capacity peak increased from 59,323,076
to 59,969,172 bytes. F's history and velocity workspace peaks
were 502,880 and 146,432 bytes. These need not coincide. They are
not separately added to the measured peak. Process RSS peaked at
62,595,072 / 62,689,280 bytes in B / F across the four pairs.
Memory counters do not cover every allocator or stack cost.

**Post hoc sensitivity, not a speed forecast.** Keep each caller
time and subtract only its recorded phase or three quarters of it.
Leave all gaps, scheduler effects and surrounding work charged as
measured. Solver time includes velocity, position and finish work.
The same 86 tick indices exceed the budget in every F pass. Even
with the measured narrowphase removed completely, tick 34 still
misses every time: 733 pair calls, 2,804 solver rows, and **solver
clock alone** 5.633 / 6.973 / 5.049 / 5.732 ms. This singles out
a reproducible pressure point rather than just the worst spike.
It does not identify the exact reason for those costs.

| Fixed caller clocks | Misses per pass, 360 | Same ticks missed all four | Crowded misses, 120 |
|---|---:|---:|---:|
| Observed | 89 / 89 / 97 / 88 | 86 | 120 |
| Remove narrowphase | 10 / 9 / 7 / 1 | 1 | 11 |
| Remove solver | 87 / 80 / 88 / 85 | 77 | 120 |
| Remove both | 1 / 1 / 2 / 0 | 0 | 1 |
| Narrowphase 4× | 55 / 51 / 56 / 50 | 45 | 120 |
| Both 4× | 6 / 11 / 11 / 2 | 0 | 16 |

## All 30 processes

Rows follow execution order. `h` selects R4B, `s` stock. The number
after the mode is total workers including the caller, followed by
the zero-based repetition and build. Times are ms on a shared
EPYC 9V74, GCC 14.2, nine logical CPUs in the allowed mask.
One- and two-worker delays are particularly visible. Neither an
all-tick median dominated by sleep nor ordinary-build timing from a
different position in the queue can substitute for a matched pair.

| Row | Mean | Median | P95 | P99 | Max | Active median | Crowded mean | Misses | Caller max |
|---|---:|---:|---:|---:|---:|---:|---:|---:|---:|
| pair-h-8-0-b | 5.401 | 0.784 | 23.478 | 31.886 | 41.940 | 11.480 | 24.956 | 95 | n/a |
| pair-h-8-0-f | 3.463 | 0.496 | 12.998 | 33.492 | 41.807 | 7.485 | 15.334 | 89 | 41.889 |
| pair-h-8-1-f | 3.438 | 0.532 | 14.302 | 24.907 | 32.050 | 7.039 | 15.434 | 89 | 32.126 |
| pair-h-8-1-b | 5.306 | 0.700 | 22.400 | 30.111 | 62.392 | 10.951 | 24.206 | 95 | n/a |
| pair-h-8-2-f | 3.584 | 0.515 | 12.913 | 21.139 | 74.315 | 7.865 | 13.213 | 97 | 77.680 |
| pair-h-8-2-b | 5.030 | 0.714 | 21.965 | 23.337 | 30.434 | 11.199 | 21.532 | 95 | n/a |
| pair-h-8-3-b | 5.415 | 0.753 | 23.447 | 28.206 | 33.371 | 12.345 | 23.556 | 97 | n/a |
| pair-h-8-3-f | 3.346 | 0.547 | 14.254 | 15.469 | 37.444 | 7.594 | 14.944 | 88 | 37.508 |
| pair-h-4-0-f | 4.715 | 0.479 | 21.240 | 23.693 | 29.290 | 10.682 | 20.893 | 93 | 29.372 |
| pair-h-4-0-b | 8.380 | 0.766 | 39.813 | 44.067 | 60.069 | 18.352 | 39.890 | 109 | n/a |
| pair-h-2-0-b | 14.881 | 0.833 | 74.892 | 82.606 | 83.632 | 36.012 | 69.010 | 117 | n/a |
| pair-h-2-0-f | 7.636 | 0.533 | 36.780 | 43.083 | 44.359 | 18.210 | 37.618 | 101 | 44.428 |
| pair-h-1-0-f | 14.048 | 0.535 | 68.753 | 82.676 | 216.201 | 29.414 | 74.517 | 117 | 216.286 |
| pair-h-1-0-b | 24.463 | 0.809 | 121.314 | 137.376 | 147.038 | 61.597 | 121.805 | 117 | n/a |
| ordinary-h-1-0-o | 25.245 | 0.760 | 127.275 | 142.542 | 176.274 | 58.819 | 129.632 | 117 | 176.408 |
| ordinary-h-2-0-o | 13.550 | 0.711 | 65.470 | 86.554 | 120.836 | 32.327 | 65.484 | 117 | 120.949 |
| ordinary-h-4-0-o | 7.962 | 0.710 | 38.329 | 43.389 | 47.014 | 18.253 | 38.143 | 100 | 47.098 |
| ordinary-h-8-0-o | 5.279 | 0.688 | 22.793 | 26.611 | 30.753 | 12.609 | 22.843 | 100 | 30.894 |
| stock-s-8-0-b | 10.582 | 8.477 | 25.080 | 29.203 | 34.847 | 8.477 | 22.244 | 249 | n/a |
| stock-s-8-0-o | 10.814 | 9.482 | 24.126 | 30.420 | 45.508 | 9.482 | 22.839 | 243 | n/a |
| stock-s-8-0-f | 6.533 | 4.735 | 15.279 | 27.651 | 34.683 | 4.735 | 15.670 | 182 | n/a |
| stock-s-4-0-f | 9.526 | 7.602 | 22.625 | 27.063 | 59.552 | 7.602 | 21.625 | 226 | n/a |
| stock-s-4-0-o | 15.608 | 11.864 | 39.310 | 43.455 | 65.794 | 11.864 | 37.697 | 275 | n/a |
| stock-s-4-0-b | 16.532 | 12.273 | 41.608 | 46.345 | 68.910 | 12.273 | 39.248 | 277 | n/a |
| stock-s-2-0-o | 26.942 | 20.759 | 67.391 | 79.639 | 90.357 | 20.759 | 63.964 | 275 | n/a |
| stock-s-2-0-f | 14.938 | 11.405 | 40.126 | 45.289 | 63.621 | 11.405 | 36.443 | 268 | n/a |
| stock-s-2-0-b | 26.954 | 20.081 | 71.165 | 82.595 | 84.829 | 20.081 | 67.831 | 279 | n/a |
| stock-s-1-0-b | 51.537 | 36.831 | 133.167 | 139.462 | 160.655 | 36.831 | 124.153 | 276 | n/a |
| stock-s-1-0-f | 26.070 | 18.185 | 67.779 | 72.948 | 77.709 | 18.185 | 62.747 | 276 | n/a |
| stock-s-1-0-o | 49.772 | 36.872 | 130.236 | 146.601 | 151.088 | 36.872 | 123.500 | 285 | n/a |

## Reproduce

Use two clean worktrees on the same machine, the current research
branch and the pinned pre-native checkout. Start from the repository
root with fresh build directories, GCC 14.2 defaults, CMake/CTest
4.5.1, Python and NumPy. The exact old and current source and binary
digests, per-run metadata fingerprints and process costs are in the
[matrix receipt](../../reports/prp02/r9-matrix.json). Local commit
IDs need not equal the published IDs because the publisher compared
the identical Git trees. Elapsed times will differ.

~~~sh
set -euo pipefail
git worktree add --detach ../voxics-pre8 530ae797759b47872b5cb9b6b9953b3d67354b69
f=reports/gate1-columns
bash "$f/fixed_prereq.sh" ../voxics-pre8
python3 "$f/fixed_runs.py" matrix build/r9-matrix ../voxics-pre8
python3 "$f/fixed_matrix.py" build/r9-matrix --samples build/r9/matched.csv > build/r9/matrix.json
~~~

The queue preserves raw files under the new build directory and
checks freshness. It records exit 1 as a **failed** gate; it does
not treat a completed benchmark as a qualification. Do not direct
this output to a tracked path while the clean-tree checks run.
To recompute the published primary contrast and sensitivity without
a rebuild:

~~~sh
python3 reports/gate1-columns/fixed_samples.py reports/prp02/r9-primary.csv
~~~

The compact CSV keeps all 360 observations in tick order. `B0_ns`
and `F0_ns` are the first pair of inner physics clocks; `R0_ns` is
that F call through return, `N0_ns` and `S0_ns` its narrowphase and
solver intervals. Counts and state hashes are common to all eight
paired traces; the verifier checked them before exporting the CSV.
Do not coerce the 64-bit state column to a floating-point value.
