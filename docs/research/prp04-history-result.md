# W2 — a stable contact name is not a stable witness

[Screen](prp04-history-screen.md) · [Every tick](../../reports/prp04/work/history.csv) · [Four independent runs and scores](../../reports/prp04/work/history.json) · [Second implementation](../../reports/prp04/work/receiver_history_check.py) · [Verification](../../reports/prp04/work/history-crosscheck.json)

**Reject stale geometry and a frozen contact template as the main work reduction.** Between 36 and 65, 22,128 of 22,173 dynamic pairs had a prior call. Of the 85,959 retained rows, 74,825 still had a name on the last retained list. But **zero** matched a prior retained row in all twelve words. For 2,629,554 raw rows there were likewise zero exact repeats in the previous raw output for that pair. This is not about losing bodies from broad phase. A sliding patch can keep the same feature ID while the material point itself changes. An ordinary non-sliding source point can still need a new target point, normal and depth.

## How much time could an impossible oracle credit?

Measurements use the **original A2 object**, in four separate single-thread processes on the same Dot Cloud host. Each entry is the median percentage of serial field-pair call time in the window. Credit the whole call if its answer meets that row's condition. An oracle gets the true winner list for free after the clocks finish. No call was actually removed. Percentages overlap; never add them. A hit is necessary, not sufficient, for a cache that depends on that fact. Rechecking and producing current witnesses, finding new rows and maintaining any cache would all cost time.

| Eligibility | 34 | 36–65 | All 360 |
|---|---:|---:|---:|
| Exact previous raw, reduced and semantic fields | 0.08% | 0.16% | 5.28% |
| Same ordered retained feature names | 10.94% | 65.71% | 75.67% |
| Same ordered retained names **and source points** | 3.54% | 24.42% | 31.02% |
| Same ordered raw names | 50.55% | 88.60% | 91.23% |
| Same ordered raw names **and source points** | 0.08% | 0.21% | 5.36% |
| Same raw and retained keys, both ordered | 8.68% | 61.49% | 73.42% |
| Both lists plus unchanged recorded semantic fields | 1.52% | 27.23% | 39.64% |
| Both lists plus unchanged raw bucket/class assignments | 5.55% | 54.28% | 68.82% |
| Both lists, both sets of points, semantics and classes | 0.08% | 0.17% | 5.28% |
| New retained names contained in last retained list | 15.35% | 68.37% | 77.70% |
| Contained in last four retained lists | 20.78% | 74.78% | 81.84% |
| Contained in previous **raw** names | 87.00% | 98.88% | 98.68% |

In 36–65 the ordered retained list repeated in 14,561 pairs. Of these, 1,078 did **not** repeat the raw list. Only 5,700 kept the same ordered source points too. A complete frozen template qualified on just 636/22,173 calls, at most 0.178% of any run's crowded pair time. At 34 even freely retaining and reordering all names from the previous four retained lists covered only 128/589 calls (at most 21.29% of the measured time). Neither path approaches 55% on both windows. Across the later, quieter part of this same tape some exact repeats **do** exist: 359,923 raw and 11,624 retained across the full run. An average dominated by inactive or unchanged inputs would obscure the result.

The last raw bank is different. Even ignoring order, deletions and multiplicity, 255 crowded calls and 87 at 34 still needed at least one absent winner name. The rest could in principle source their *names* from that much larger set. At peak the last raw bank carried 22,686 rows across up to 205 historical pairs versus 2,908 names across four reduced lists (maxima need not coincide). Raw name payload alone is 181,488 bytes or 2,177,856 bytes for the twelve-word rows, versus 23,264 bytes for four-list names. This ignores all indices and allocation slack. A bank that retains nearly everything does not avoid the cost of recomputing moving witnesses. The discriminating follow-up is to supply exact current source positions and virtual alias membership for free, then measure what projection and reduction still cost. That is an offline limit test, not a deployable predictor.

## Reproducibility

2026-12-12, 15:08:26–15:09:21 UTC, four exclusive blocks (one fresh process each), 55.15 s total CPU including reconstruction, I/O, and offline classification. Cumulative child RSS high-water mark 192,208 KiB for the clock runner, not engine storage. Dynamic pair sums at 34: 30.385, 29.473, 35.490, 29.759 ms; at 36–65: 1299.235, 1295.139, 1411.467, 1309.770 ms across 30 ticks per run. These are not solver or live tick clocks. Four A2 runs and a separate raw oracle matched every charged work row, reduced output and semantic tuple; the raw proof checked all 6,157,251 dynamic witnesses. The initial unclocked-for-score count pilot preceded the additional point/class checks and all original counts matched the extended proof. A separate Python decoder reproduced all 40,320 classification and storage cells on 1,440 rows and checked the priority clamp. All five console outputs reconstruct byte for byte, including the [plane clocks](../../reports/prp04/work/history-planes.csv) and [raw proof timings](../../reports/prp04/work/history-proof.csv). No live gate.

~~~sh
p=reports/prp04/work
python3 "$p/receiver_history.py" verify "$p"
python3 "$p/receiver_history_logs.py"
# Fresh detached proof and new timing data require A2 objects and the same read-only pair tape as W1.
python3 "$p/receiver_history_check.py" "$TAPE"
python3 "$p/receiver_history.py" build build/new-history --tape "$TAPE"
python3 "$p/receiver_history.py" run build/new-history --tape "$TAPE"
python3 "$p/receiver_history.py" verify build/new-history
~~~
