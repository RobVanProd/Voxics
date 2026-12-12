# W1 — exact staged collision receiver, insufficient savings

[Design frozen before timing](prp04-receiver-freeze.md) · [Images and raw checks](../../reports/prp04/work/receiver-ready.json) · [Every process](../../reports/prp04/work/receiver-runs.json) · [All clocks](../../reports/prp04/work/receiver-time.csv) · [All counters](../../reports/prp04/work/receiver-work.csv) · [Paired scores](../../reports/prp04/work/receiver-score.json)

**Reject all three designs for live testing.** All three went 0/8 on the 25% joint cost screen; six of eight had to clear both the crowded and full windows. The combination D saved a median paired 12.47% on crowded dynamic pairs, 11.12% over the complete tape and 8.81% at 34. It lost a full block by 13.00% and had a worse crowded p99. No live attempt was spent. The [prior A2 live timing failure](prp03-performance-closeout.md), not any detached figure below, is still the timing verdict.

## What was actually measured?

Fresh single-threaded **sums of dynamic collision calls** indexed by the original tick on the recorded A2-equivalent inputs. Not World time, game frames, solve time, wall time for eight parallel workers, or a prediction of any of them. Copying raw contacts, intrusive stage counters, post-call verification and shape initialization are outside the timed calls. All values below in milliseconds. First three columns are medians of eight per-run statistics; tails pool the 240 crowded sums (nearest rank). Zero time where the tape contains no calls is included in the 360-tick mean.

| Nested variant | 34 | 36–65 mean | 1–360 mean | Crowded p95 | p99 | max |
|---|---:|---:|---:|---:|---:|---:|
| A: A2 | 28.603 | 45.522 | 8.668 | 53.512 | 60.499 | 76.991 |
| B: immutable exit mask | 28.117 | 42.247 | 8.078 | 52.168 | 68.479 | 87.352 |
| C: + virtual aliases | 28.247 | 42.805 | 8.225 | 48.981 | 53.774 | 93.478 |
| D: + packed final projection | 26.018 | 38.929 | 7.534 | 52.201 | 69.866 | 108.984 |

Ratios below are the median of matched within-block ratios, **not** the ratio of separate medians. Parentheses show the number of faster blocks out of eight. Ratios cannot be multiplied to recover a different paired comparison.

| Comparison | 34 | 36–65 | 1–360 |
|---|---:|---:|---:|
| B/A | .991 (4) | .902 (5) | .924 (5) |
| C/B | 1.000 (4) | .995 (5) | 1.003 (4) |
| D/C | .939 (7) | .939 (7) | .955 (7) |
| C/A | .970 (6) | .928 (7) | .919 (6) |
| D/A | .912 (6) | .875 (7) | .889 (7) |

Crowded D/A per block: .866, .884, **1.197**, .838, .861, .910, .899, .832. The same unchanged plane control D/A was .974 median in 36–65, .990 full. A's maximum over all ticks was 76.991 at 49, B's 138.106 at 24, C's 93.478 at 56 and D's 112.154 at 87. No outlier removed. The traces record whole-process context switches, not the cause or duration of any individual excursion. Do not attribute them to preemption or an algorithmic event without additional evidence.

## Work and correctness

* The static part of the inside-to-boundary proof ran at rebuild for 216 maps. The six otherwise unused bits per valid stencil record 132,048 certified directed faces. All 2,691,973 runtime invocations of that predicate on this tape found a certificate. Missing or ineligible entries do the original check. In the atlas the eight 6-bit distances occupy 0–47, the masked derivative witness 48–55, validity bit 63. The point, direction, distance, re-emission and floating-mode guards still run.
* C/D avoid materializing **1,903,030** aliases among 3,741,438 optimized patches when no raw stream is requested. They preserve original position, normal mask, numeric ID tie-break and raw accounting. The paper savings were real work but did **not** earn a convincing C/B time improvement. Realizing a row also involves a table check, a destination and a downstream reduction. Reducing the size of that input is not reducing the same fraction of total cost.
* In D, 1,838,408 remaining final dispatches entered the queue, 1,838,369 accepted; 39 used the scalar fallback. A/B/C perform 45,606,916 probes, D 45,606,955. The 39 retries are charged. All intrusive counters were from separate binaries. Raw output mode may flush the queue earlier to preserve order; it is tested separately.
* Every raw proof matched 6,157,251 ordered dynamic witnesses, semantic counters and 245,488 reduced rows across 52,337 field pairs plus 11,524 planes; the plane **raw** rows are not exported. All 32 clock processes match the reduced oracle, per-call semantics and the corresponding full per-tick work tables with raw copies off. The deliberate identity and one-ULP negatives were detected. There are no solver trajectories here. An exact match does not repair a missed physical contact.
* Release A/B/C/D matched byte for byte on the 960 inherited pair cases and the additional 5,760 calls in both raw and suppressed drivers. The latter include 1,114 empty outputs, both directions, 20 shape edits, five changes to an ineligible receiver size, margin boundaries and directed rounding. Both suites include history/allocation challenges. These are adversarial controls, not new blind rubble layouts.

Cloud only, AMD EPYC 9V74 as exposed by the VM, affinity 0–8, GCC 14.2.0, exact flags recorded in the freeze. 2026-12-12 14:54:30–15:00:52 UTC, 340.75 s child CPU and 341.81 s child wall including preparation, checks and I/O, eight exclusive cooperative-lock blocks. No dedicated-hardware or gameplay claim. No changes to engine sources, thresholds or other branches.

## Cross-build caveat

The [separate checked builds](../../reports/prp04/work/receiver-checked.json) used ASan/UBSan, assertions, -O1 and no leak detection. Comparing the first checked **A baseline** directly to -O3 release failed on the new directed-rounding driver. Keeping those diagnostics, I then ran the full checked A and D matrix. They match **each other** on all four files with clean exits and no sanitizer diagnostics. Both differ identically from the release fixtures in the two added drivers. This is not a cross-build parity pass. Do not promote either the altered receiver or the assumption that changing build mode preserves non-default rounding behavior.
