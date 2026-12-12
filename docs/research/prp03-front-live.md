# PRP-03 Performance A1: smaller solver burst, no sustained win

**Live Gate 1: FAIL.** On the required 216-piece layout the new graph frontier avoided some of the expensive impact solve at tick 34. The rest of the physics tick still took too long. This is attempt **1 of at most 3**. No changes to the ordinary build, Physics branch, previous gate, acceptance criteria or gameplay. No hardware or frame-rate extrapolation.

[Source freeze](prp03-front-candidate.md) · [Predeclared score](prp03-front-preflight.md#freeze-before-live-a1) · [Fresh unrounded clocks](../../reports/prp03/performance/a1-time.csv) · [Common 360-row counter / hash table](../../reports/prp03/performance/a1-R-work.csv) · [Run receipts](../../reports/prp03/performance/a1-receipt.json) · [All statistics, ratios and wins](../../reports/prp03/performance/a1-summary.json)

### Tick 34: real engine, milliseconds

R = R9 fixed work + R4B. F = same rules with A1 impact frontier. Each pair is consecutive fresh processes. The reported whole tick is caller time around World::step; the independent SAT oracle, CSV output and second run for reset validation are not in that clock. The inner physics clock is also reported. Times in each cell are **R / F**, even on F-first pairs.

| Pair | Order | Broad | Narrow | Solver | Inner | Whole caller |
|---:|:---:|---:|---:|---:|---:|---:|
| 0 | RF | 0.448 / 0.292 | 6.830 / 8.689 | 5.467 / 3.245 | 12.829 / 12.308 | 12.912 / 12.356 |
| 1 | FR | 0.328 / 0.292 | 8.505 / 10.066 | 5.588 / 3.861 | 14.519 / 14.294 | 14.562 / 14.318 |
| 2 | FR | 0.330 / 0.291 | 9.673 / 9.389 | 5.616 / 3.782 | 15.713 / 13.552 | 15.755 / 13.589 |
| 3 | RF | 0.295 / 0.344 | 7.107 / 13.121 | 5.187 / 8.427 | 12.832 / 22.024 | 12.859 / 22.127 |
| 4 | FR | 0.290 / 0.297 | 8.028 / 8.608 | 5.158 / 3.778 | 13.561 / 12.768 | 13.589 / 12.844 |
| 5 | RF | 0.293 / 0.292 | 8.341 / 8.734 | 5.445 / 4.113 | 14.189 / 13.225 | 14.301 / 13.269 |
| 6 | RF | 0.742 / 0.328 | 11.996 / 6.855 | 6.759 / 3.592 | 19.619 / 10.855 | 19.725 / 10.910 |
| 7 | FR | 0.387 / 0.288 | 8.330 / 8.895 | 5.596 / 3.583 | 14.411 / 12.843 | 14.485 / 12.881 |
| | Median | 0.329 / 0.292 | 8.336 / 8.815 | 5.527 / 3.780 | 14.300 / 13.034 | 14.393 / 13.075 |
| | Median F/R | 0.886 | 1.070 | 0.682 | 0.937 | 0.936 |
| | F wins | 6/8 | 2/8 | 7/8 | 7/8 | 7/8 |

The solver cleared its predeclared screen (median paired ratio 0.682, 7/8 wins); so did caller time (0.936, 7/8 wins). Those ratios are **medians of within-pair ratios**, not ratios of separate medians. The frontier avoids zero matrix regions in the two longest impact jobs; it does not drop a row, bypass a solve, change the order of arithmetic on contributing terms, or accelerate collision detection. The 8.427 ms F solver sample in pair 3 stays in the data. F beat R on narrow phase in only 2 pairs; timing differences there are not evidence that A1 sped collision up.

### Sustained cost: no benefit established

Over 36–65, median **per-process mean** caller was 13.718 / 13.693 ms, median paired ratio 1.015, only 4/8 wins. Summed excess above 4.5 ms per process was 276.535 / 275.796 ms at the median, ratio 1.023, 4/8 wins. Both miss the prespecified 0.95 and 6-win requirements. No impact initializer runs in this window. All 240 caller observations in each arm missed, and P99 worsened. Maxima are noisy; do not interpret an isolated change in a maximum as a gain.

Clocks below pool all ticks in each window (240 measurements per arm for the crowded window, 2,880 for the full one). P95/P99 use nearest rank; no censored samples. The full-run median includes sleeping ticks and badly understates sustained cost during the pile-up.

| Window | Clock | R median | F median | R p95 | F p95 | R p99 | F p99 | R max | F max |
|---|---|---:|---:|---:|---:|---:|---:|---:|---:|
| crowded | broadphase | 0.330 | 0.327 | 0.433 | 0.395 | 0.588 | 0.544 | 0.875 | 3.206 |
| crowded | narrowphase | 9.858 | 9.765 | 15.068 | 13.038 | 23.398 | 22.454 | 83.158 | 41.139 |
| crowded | solver | 2.722 | 2.709 | 4.217 | 3.797 | 7.882 | 7.767 | 19.430 | 16.052 |
| crowded | physics | 13.219 | 13.132 | 20.508 | 17.887 | 29.029 | 32.455 | 92.670 | 44.666 |
| crowded | step_return | 13.311 | 13.216 | 20.641 | 17.948 | 29.165 | 32.505 | 92.871 | 44.738 |
| full | broadphase | 0.211 | 0.210 | 0.369 | 0.357 | 0.556 | 0.506 | 2.645 | 3.752 |
| full | narrowphase | 0.003 | 0.003 | 10.139 | 10.163 | 13.357 | 12.681 | 83.158 | 57.006 |
| full | solver | 0.223 | 0.221 | 2.850 | 2.858 | 4.547 | 4.178 | 27.253 | 16.052 |
| full | physics | 0.512 | 0.510 | 13.571 | 13.597 | 17.982 | 16.422 | 92.670 | 59.778 |
| full | step_return | 0.515 | 0.514 | 13.637 | 13.644 | 18.112 | 16.705 | 92.871 | 59.836 |

| 360 ticks × 8 | Misses ≥4.5 ms | Misses per run, range | Ticks late in all 8 | Longest streak, range | Excess ms per run, median |
|---|---:|---:|---:|---:|---:|
| R step_return | 720 | 86–92 | 86 | 86–91 | 561.638 |
| F step_return | 720 | 87–95 | 87 | 86–91 | 559.136 |
| R physics | 720 | 86–92 | 86 | 86–91 | 556.772 |
| F physics | 720 | 87–95 | 87 | 86–91 | 554.243 |

Median peak unserved work under an ideal divisible 4.5 ms service budget was 560.977 / 558.923 ms. This is not frame latency. Even choosing the fastest caller at each tick from all eight F runs would miss 87 ticks; the per-run residual counts above are real observations, unlike that lower envelope.

### Identity, accuracy and cost

On Dot Cloud, 2026-12-12T13:06:54Z through 2026-12-12T13:14:26Z. AMD EPYC 9V74 as reported by the VM, affinity mask 0–8, eight workers including caller. GCC 14.2 Release, -O3 -DNDEBUG -ffp-contract=off, unchanged seed 1448040521 and four substeps. Cooperative exclusive flock around each pair; the Physics track and other heavy diagnostics ran only between those windows, hence the pause between pairs 2 and 3. No assumption of isolated hardware or confidence beyond this experiment. Total process wall 179.93 s, child user/system 312.97/6.25 s including the observer and reset. Engine peak 59,969,172 bytes on all 16 runs; maximum process RSS 62,853,120 / 62,894,080 bytes. The named engine counter excludes stack and general allocator overhead.

All 16 processes returned gate exit 1 (timing), completed and matched all 360 state hashes against archived R9, reset exactly and replayed all 360. All 216 asleep from tick 140, peak independent voxel SAT 22.510046 mm at tick 34. Every non-clock CSV field is identical between all primary processes, including 733 narrow-phase calls, 612,764 field evaluations, 2,804 rows, 40 seeded rows and 144 impact linearizations at tick 34. The file names in the clock archive use R because both arms share one exact non-clock table. Ordered contact, other worker counts and held-out checks are separate; this report alone does not establish their results.

Clean detached worktrees record local transport commit IDs. R: 89353ff0707e8b381f3da760a55ac343e47b3c9a, tree a2ec60998a00a6e177e6056c147eb70107961ffb = [af47613](https://github.com/RobVanProd/Voxics/commit/af4761390c554d762aaf88cfa59a3102229af4cf). F: f7580884d3d181e58c8615bce690d77e3440a942, tree d38864206e1a728013e72bac5913cc26e2ef4aae = [a6ba0bf](https://github.com/RobVanProd/Voxics/commit/a6ba0bf6eed57ad32e46038e0aa1635d6f7c4346). The [receipt](../../reports/prp03/performance/a1-receipt.json) records binary, object and source SHA-256, commands, CPU, exact timestamps, costs, complete exits, and SHA-256 for every native CSV and peak file. Reconstruction verifies the 16 original CSV hashes, not rounded display values.

Reproduce fresh clocks following the [frozen driver](prp03-front-candidate.md), or check the archived measurements and recompute every statistic without rerunning the engine:

~~~sh
d=reports/prp03/performance
python3 "$d/paired_clocks.py" "$d" | cmp - "$d/a1-summary.json"
~~~

Keep A1 opt-in for investigation. The crowded bottleneck remains repeated field search; test conservative proofs in isolation, not a guessed change to the trajectory.
