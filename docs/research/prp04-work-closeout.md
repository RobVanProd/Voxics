# PRP-04 collision work: what is left after removing search?

**Do not spend a live attempt on the prior-list design.** In a recorded collision replay, giving the code the correct source points in advance eliminated 83.70% of field probes and all 3,741,438 patch searches. But the known-answer receiver still took **48.41%** of baseline time in the crowded interval. It needed to take **45% or less** on both the paired median and the high end to justify pursuing a live discovery method. The high end passed; the median missed even before charging for finding, validating and updating the list. This is a rejection of that architecture on this tape, not a lower bound for other algorithms.

[Work contract](prp04-work.md) · [Decision fixed before timing](https://github.com/RobVanProd/Voxics/blob/6accf2c1b3c9034fbf30f0cff9ab8f33fd9d8eb5/docs/research/prp04-oracle-screen.md) · [Exactly what was paid, controls and reproduction](prp04-oracle-method.md) · [Scores](../../reports/prp04/work/program-score.json) · [All 5,760 clock rows](../../reports/prp04/work/program-time.csv)

## Keep the real benchmark separate

There is **no new live speedup**. The isolated performance reference remains [A2](prp03-performance-closeout.md). On its twelve eight-worker native runs, tick 34 was **4.007 ms solver, 7.177 ms broad plus narrow collision, 11.202 ms complete caller** (separate medians). Ticks 36–65 averaged 12.205 ms by median run; pooled p95, p99 and max were 15.815, 24.116 and 33.634 ms. All 360/360 crowded observations missed the strict 4.5 ms limit. Across 4,320 observations, 1,059 missed; full p95, p99 and max were 11.639, 14.794 and **91.995 ms**. The cause of that maximum at 83 remains unknown.

A2 retained the known physical failures on transfer layouts 1, 4 and 7. This work did not apply the other branch's coverage changes, requalify any live engine, spend a PRP-04 live proposal or use the reserved PRP-03 attempt. No engine source, default, acceptance threshold, maintained build or user device changed. These are Dot Cloud results only.

## Four ways to avoid collision work

| Test | Observation | Decision |
|---|---|---|
| [W0: prove entire groups empty](prp04-whole-groups.md) | Only 667/22,173 crowded pairs emitted no raw witness. Crediting every empty pair, direction and packet even with nested double counting covered 0.65% of median crowded time. | Reject these group boundaries as the main lever. Zero output does not certify separation. |
| [W1: stage the receiver](prp04-receiver-result.md) | The best combined variant saved 12.47% paired median crowded time. Pooled p99 rose from 60.499 to 69.866 ms. No variant passed its joint 25% screen in any of eight blocks. | No live trial. |
| [W2: reuse prior work](prp04-history-result.md) | On 36–65, 14,561 pairs repeated the ordered retained names, but none of 2,629,554 raw rows or 85,959 retained rows exactly matched a corresponding row from the prior call. The last raw names could cover the current winners on 98.88% of measured pair time. | Do not reuse stale points. Test the cost even if the current inputs are already known. |
| [W3: free search answer](prp04-oracle-method.md) | The replay knows the correct current source points, cutoff membership and duplicate instructions in advance. Projection, normal and recovery checks, fresh witness construction and the actual ordered reducer still run. | Reject prior-list discovery as a sufficient change. The saved probes were real, the schedule was noncausal. |

## W3 measured pair costs

A = original A2 replay. X = oracle receiver. Each sample sums the elapsed time of **serial dynamic collision calls** indexed by the recorded tick. These are neither live tick times nor solver clocks. Do not divide by eight or convert to FPS. Per-run figures are the median of eight run means, including ticks with no calls. Tails are pooled nearest ranks. Paired ratios use the median of the eight within-block sums X/A, not the ratio of two independent medians. Times in ms.

| Window | Arm | Per-run | p95 | p99 | Max | Paired X/A |
|---|---|---:|---:|---:|---:|---:|
| 34 | A | 32.324 | 41.212 | 41.212 | 41.212 | |
| 34 | X | 13.567 | 18.792 | 18.792 | 18.792 | .45087 |
| 36–65 | A | 45.124 | 51.561 | 68.098 | 124.090 | |
| 36–65 | X | 21.541 | 25.345 | 28.092 | 29.034 | **.48414** |
| 1–360 | A | 8.483 | 43.651 | 49.414 | 124.090 | |
| 1–360 | X | 4.108 | 21.280 | 24.101 | 32.401 | .48412 |

X won 8/8 blocks in all three windows. Crowded X/A: .462, .463, .525, .505, .489, .504, .480, .444. Just **one of eight** was at or below .45. Pooled crowded p99 X/A was **.41252**, a 58.75% saving. The maximum A call sum was block 6 tick 40. X peaked in block 6 tick 38 on 36–65 and block 5 tick 101 overall. No clocks were removed or assigned an unobserved cause. The [earlier live callback accounting](prp03-atlas-path.md) motivated the screen but measured a different quantity. It is not valid to substitute this detached ratio into that model and call it a prediction.

**How sensitive is that decision?** In a [separate reconstruction](../../reports/prp04/work/program-crosscheck.json), leaving out any single block gave crowded median ratios .47969–.48860 and p99 ratios .39738–.41554. The decision never changed. A-first blocks gave .49187, X-first .47578. Unchanged plane work also timed faster in X on all eight crowded blocks (1.110 → 1.038 ms per-run figure, paired ratio .93583). Plane p95/p99/max: 1.364/2.251/3.412 → 1.199/1.351/1.680 ms. Dividing each crowded dynamic ratio by its corresponding plane ratio gives a median .51481. This is a sensitivity check, **not** a correction: different memory traffic and scheduling can affect the two paths differently. Eight blocks do not establish a general tail guarantee.

## Where the remaining time went

Two more fresh processes instrumented X **separately** on 15:31:16–15:31:55 UTC. [Observer](../../reports/prp04/work/program_profile.py) · [720 observations](../../reports/prp04/work/program-profile.csv) · [Hashes and totals](../../reports/prp04/work/program-profile.json). Each stage entry is a percentage of total dynamic elapsed time in that window; slash separates processes, not percentiles.

| Window | Two directional passes | Reduction with history | Other |
|---|---:|---:|---:|
| 34 | 59.23 / 54.88 | 39.65 / 43.93 | 1.12 / 1.19 |
| 36–65 | 49.60 / 49.08 | 49.38 / 49.89 | 1.02 / 1.02 |
| 1–360 | 49.29 / 48.72 | 49.67 / 50.17 | 1.04 / 1.12 |

Of 22,173 crowded dynamic calls, 21,936 reached the measured projection and reduction blocks. The first span includes the actual schedule reads during both passes, field evaluation, exit and normal checks, emission and alias accounting. The second spans the real reducer. The rest includes entry checks, early returns, storage setup and observer overhead. No raw copy is made on timed calls. All 370,253 normal rejections on the full tape still run. X continues to process 1,978,852 direct requests, **59.40% of original crowded sources**, even after knowing every cutoff and virtual alias for free.

This changes the next architectural question. Can a single exact traversal avoid *both* repeated witness construction and materializing the entire reduction input, while preserving duplicate handling, fallback, history order and the ability to reconstruct raw output on request? Such a design needs independent proof against the current coverage failures. A previous empty manifold, repeated feature ID or similar normal is not that proof. No part of a predicted saving is credited here.

## Cost and integrity

* Timed 2026-12-12 15:25:00–15:27:41 UTC. Eight exclusive cooperative blocks, fresh processes, AX XA XA AX XA AX AX XA. Reported AMD EPYC 9V74, Linux x86-64, allowed CPUs 0–8, GCC 14.2.0, C++20, -O3, -ffp-contract=off. [Input versions and binaries](../../reports/prp04/work/program-ready.json) and [process receipts](../../reports/prp04/work/program-runs.json). Total process CPU including input/loading and checking: 84.816 s A, 75.864 s X. Maximum RSS 188,944 vs 404,844 KiB. The oracle schedule is 216,683,544 disk bytes for the entire tape. Creation and loading are **not** in pair clocks. There is no live memory estimate.
* [All X work counters](../../reports/prp04/work/program-work.csv) and [A counters](../../reports/prp04/work/receiver-work.csv) reconcile against full raw and ordered proofs. A and X require the same ordered 6,157,251 raw dynamic witnesses and 199,787 reduced dynamic rows on this tape. The 960 seeded and 5,760 additional challenge cases agree at the frozen build settings with two deliberately different work counters masked equally. The [W1 directed-rounding caveat](prp04-receiver-result.md) remains.
* [Primary scorer](../../reports/prp04/work/program_score.py) and [independent decoder](../../reports/prp04/work/program_crosscheck.py) reconstructed all sixteen native clock streams and rechecked the verdict. Both rejected a [disposable +1 ns change](../../reports/prp04/work/program_controls.py) to 0A/34 even after updating the CSV hash. This tests detection of accidental archival drift, not tamper resistance.
* A [separate checked build](../../reports/prp04/work/program-sanity.json) replayed all 360 raw tick rows in the default nearest rounding mode at 15:32:08–15:33:54 UTC. ASan, UBSan and libstdc++ assertions found no issue in that pass. Leak detection was off. Counters and ordered output matched the reference. Neither this run nor the intrusive diagnostic samples contribute to the score.
