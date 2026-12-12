# R5K: what does parallel discovery actually cost?

A fast serial kernel is not a frame time. This diagnostic keeps the
entire R4B input sequence, including all original history, transforms,
margins, IDs, pair order, gaps and batch sizes within each substep.
It does **not** feed results to any World. Shapes are reconstructed
from the benchmark seed once per process, before starting the clocks.

[Reproducer](../../reports/gate1-columns/dispatch_replay.cpp) ·
[Timing receipt](../../reports/prp02/r5k-dispatch.json)

Within each process, repeat all 360 ticks on 1/8/4/2/2/4/8/1 total
workers using the existing deterministic executor; for one worker
the loop is direct. Use new executor instances for each pass but
retain each through all its batches. Run each mode again in reverse
process order, giving four complete passes per worker count.

* **Inside** the wall clock: allocate and initialize result slots,
  submit indexed pair tasks, including the per-call clocks, and join.
  **Outside**: recovering calls, building the executor, checking
  outputs, counting work and destroying the slots. Also excluded are
  World history construction, serial merge, hydration, all solver
  work and observer/serialization. No extrapolation to a live timing.
* The **process CPU / wall** ratio estimates mean occupied cores, not
  useful arithmetic; **sum of pair wall / batch wall** includes time
  when a task was descheduled. Neither is a measurement of hardware
  cycles. The ratio of one-worker mean to eight estimates wall time
  at perfectly even work distribution and unchanged per-worker rate.
  Clock effects and concurrency invalidate it as a hard bound.
* All reduced outputs and semantic counters are checked against the
  R4B tape. The reader enforces each mode's per-tick field/tile/
  projection counts, slot capacities and batch counts across all
  passes. Raw dynamic witnesses are checked separately in the earlier
  [isolated experiments](prp02-patch.md). This experiment runs with
  no raw output request, the same as normal discovery.
* For each run compute mean over the specified window, median,
  nearest-rank P95/P99 and maximum; report medians across the four
  equivalent worker passes. Retain the largest outlier and worst miss
  count independently across those same runs. Ticks with no calls have
  zero elapsed dispatch and are not evidence of performance under load.

## Reproduce

With the [R5J2](prp02-patch.md#interaction-screen) files in place
and the original R4B Make objects still unmodified. Use the same
compiler, ISA and host constraints as the selected variant.
Keep builds and other benchmarks out of the measurement window.

```bash
set -eu
f=reports/gate1-columns; d=build/r5k
choice=fourcombo
python3 "$f/dispatch_replay.py" build "$d" build build/r5i3/cg build/r5j2/combo "build/r5j2/$choice"
python3 "$f/dispatch_replay.py" measure "$d" stock cg combo "$choice"
python3 "$f/dispatch_replay.py" summary "$d" stock cg combo "$choice" > "$d/results.json"
```

## Results and selection

All 485 nonempty batches per pass reproduced the 63,861 calls and
245,488 rows. Eight-worker times in ms are confined to the dispatch
window above; P95/P99, maximum and largest use the entire trace.
Every whole-trace median tick is zero; the 1-worker column is the mean
over the **crowded** subset only, as is the 8-worker crowded column.

| Variant | 1w crowded | 8w crowded | 8w all mean | P95 | P99 | Max | Largest / tick |
|:--|--:|--:|--:|--:|--:|--:|--:|
| R4B reference | 109.985 | 16.147 | 3.259 | 15.787 | 19.611 | 29.992 | 38.238 / 58 |
| R5I coarse + grouped | 63.988 | 9.324 | 1.898 | 9.347 | 10.426 | 13.445 | 20.324 / 86 |
| R5J2 generic hoist + inline | 57.380 | 9.334 | 1.856 | 9.184 | 9.992 | 19.334 | 31.944 / 50 |
| R5J2 plus four-corner packet | 54.441 | 8.467 | 1.774 | 8.365 | 9.988 | 16.987 | 23.852 / 92 |

**Use the generic path** for further experiments. Despite winning
all four crowded comparisons (.926 median paired ratio), the packet
won just two of four full-trace comparisons (.972), missing the
predeclared 5% and three-of-four bar on both windows. The generic
version beat the original reference on both windows 4/4 (.550
crowded, .563 full). It did not convincingly outperform R5I in
isolation at eight workers. The largest shared-host outlier is
sensitive to ordering; even the fastest mean variant had a larger
single outlier than R5I.

This is more than a tail issue. All four modes missed 4.5 ms on
every crowded tick in every eight-worker pass. The generic version's
crowded 1-worker time divided by eight would be 7.17 ms before any
other phase. Occupancy averaged 7.33 process CPU seconds per wall
second and 7.28 overlapping pair timers for the corresponding
eight-worker window (median across passes). Target arithmetic work,
not just more jobs. A second projection certificate and a test
of whether either family of contacts is redundant are next.
