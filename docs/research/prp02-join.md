# R5Z: from poses to warm constraints, without stepping the world

[Builder](../../reports/gate1-columns/join_front.py) ·
[Reader](../../reports/gate1-columns/join_matrix.py) ·
[Receipt](../../reports/prp02/r5z-join.json)

## Design

Replay the fixed [R4B](prp02-r4b.md) poses and caches, not just
the [queries](prp02-dispatch.md). Each substep starts anew:
load its original endpoints, travel, impulses, and independently
recorded query/row expectations. Reconstruct original tick links
from the cache's unique key pairs. There are no contact wakes
on this tape; reject a source or replay that has any. A changed
value never controls a subsequent substep.

Use the original sorted broad phase, query closure, actual shapes,
plane/voxel dispatch, four clocks inside discovery plus the return
boundary, and indexed task results. Keep per-pair validation,
counters and sorted merges. Only the inactive optional floor
epoch branch is omitted. The process reuses reconstructed shapes
and creates the standard executor once per worker pass. Reloads,
shape setup, output checks, post-discovery algebra and independent
SAT are outside the clocks. The bookend after the last stage includes
temporary destruction, but not destruction of the returned rows.

* **Map:** R4B kernels and map-based history.
* **Ordered:** [R5L](prp02-exit.md) generic kernels with
  [contiguous ordered history](prp02-history.md).
* **View:** Ordered plus [R5Y2](prp02-spans.md) contiguous pair
  spans, sorted query vector ownership, and pair-local sorting
  followed by the original global duplicate-key check.

Prior to measurement replay all three on 1, 2, 4 and 8 total workers.
For every call require exact transform, margins, history and pair
identity, ordered reduced witnesses and semantic statistics.
Challenge the checker with one-bit coordinate, feature, transform,
margin and nonempty history mutations. Across all runs, including
timing, check every hydrated input state against the post tape;
reconcile 360 ticks of stage counters, actual field and projection
work, task slots, staging and history workspace with the matching
reference. No raw witness collection in this harness: check that
independently when generating the [R5A](prp02-cost.md) and R5L files.

## Reproduce

Start with original R4B Make objects, R5A and [R5P](prp02-post.md)
tapes, R4B worker CSVs and the generic R5L lookup objects and raw
report. Keep the measurement window free of other benchmarks.

```bash
set -eu
f=reports/gate1-columns; d=build/r5z
for m in map ordered view; do python3 "$f/join_front.py" "$d/$m" "$m"; done
python3 "$f/join_matrix.py" check "$d"
python3 "$f/join_matrix.py" measure "$d"
python3 "$f/join_matrix.py" summary "$d" > "$d/results.json"
```

One process per mode, forward then reverse order. Within each
process the eight passes are 1/8/4/2/2/4/8/1. This yields four
passes per worker count, not four independent host measurements.
For a precomputed verified output, `record` performs the same
cross-check and signature registration as `check` without invoking
the three binaries again.

## Recovery note

The first run finished at 08:07:32 UTC. Before publication, the
working storage disappeared. Its local receipt was not recoverable;
the rounded observations in the ledger are historical notes only.
The receipt here comes from the full fresh run, not a reconstruction
of missing timings. Regenerate the exact dependencies from this
checkpoint in a clean checkout using the [recovery script](../../reports/gate1-columns/recover_join.sh)
instead of building every R5 variant. Physical checks may be run
again in a separate checkout without treating that as a new
engine configuration.

## Recovered results

All 12 verification passes checked 63,861 calls and 231,400
hydrated rows apiece; 57,537 calls had history and 61,505 had
a nonempty result. 63,861 × 2 + 57,537 + 61,505 × 2 mutations
were detected per pass. Task slots peaked at 253,328 B in all
parallel modes (zero direct); staging 174,832 B; 8-worker history
bound 134,080 B. These are the original counters, not a measurement
of total process memory or of newly allocated vectors.

Milliseconds per tick. Median across four per-pass statistics.
The crowded window is ticks 36–65; all other columns, including
nearest-rank tails, use all 360. The last column is the **largest**
single measurement across all four, not the median maximum.

| Mode | Workers | All mean | Crowded mean | P95 | P99 | Max | Largest |
|:--|--:|--:|--:|--:|--:|--:|--:|
| Map | 1 | 21.470 | 109.258 | 108.134 | 124.105 | 134.304 | 172.595 |
| Ordered | 1 | 11.100 | 57.493 | 56.434 | 62.302 | 84.292 | 98.250 |
| View | 1 | 11.096 | 57.334 | 57.320 | 63.630 | 68.818 | 72.813 |
| Map | 8 | 3.976 | 18.885 | 18.839 | 23.003 | 33.570 | 42.016 |
| Ordered | 8 | 2.080 | 9.726 | 9.522 | 11.049 | 14.775 | 136.253 |
| View | 8 | 2.032 | 9.068 | 9.256 | 10.510 | 18.697 | 58.941 |

**Keep View conditional on integration checks.** Compared to Map,
View won every 1- and 8-worker pair in both windows. At eight
workers its paired median ratios vs Ordered were .9520 all and
.9229 crowded, with 3/4 and 4/4 wins respectively. This clears
the predeclared cutoff. At one worker there were only 2/4 crowded
wins over Ordered; do not claim a general advantage. The View
median maximum is worse than Ordered and host outliers reach
58.941 ms (View) and 136.253 ms (Ordered). Within 8-worker View,
broad phase, queries through merge and hydration averaged roughly
.355, 8.317 and .385 ms on the crowded window. **Discovery alone**
used at least 4.5 ms on 70–75 ticks per 8-worker View pass.
Full-trace averages include mostly inactive states. This is not a
live tick result or a speed guarantee.
