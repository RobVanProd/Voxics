# R6D: what could scheduling alone buy?

This is an **optimistic redistribution model** for measured costs,
not a fundamental bound on future collision algorithms. There is
no Island-mode physics engine behind these numbers. The question
is whether to pursue that implementation instead of reducing work.

[Three-pass instrument and assignment checker](../../reports/gate1-columns/critical_path.py)
· [Model output](../../reports/prp02/r6d-critical.json)

## Model

Use the portable R5L lookup, not the conditional tile. Check the
full 6,157,251 raw-contact stream separately. Then record wall
times of 63,861 ordered **serial** discovery calls three times,
inside one process, excluding output writing and comparison.
Preserve exact reduced answers and semantic counters; reconcile
per-call clocks to tick totals and every work counter to the
pinned tape. For each call take its median whole cost and the
separate medians for ordinary, patch and reducer phases. Exit
work is nested in its parent. Summing component medians need not
give the whole median, and none of this includes the rest of a tick.

Given task costs, form three eight-worker models for each recorded
substep and sum the four substeps:

* **Fluid** divides summed time by eight, even if just one pair
  had work. For a stage ablation, set a complete measured phase
  to zero for free, leaving the other costs and contact results
  unchanged. The simulation did **not** discard any candidates.
* **Bound** also requires at least the longest unsplittable task.
* **LPT** schedules the longest remaining task on the least loaded
  worker with deterministic ties. Check the assignment with a
  separate integer accounting pass and remove a task to verify
  rejection on each nonempty batch.

The pair task unit is one original call. The coarse task is all
calls in a connected component of the queried dynamic pairs.
Floor calls join their moving body; unrelated bodies never connect
through the static plane. Compare two independent partitions,
disjoint sets and adjacency traversal. Actual workers may have
different speed, cache behavior, clock interruptions and
synchronization overhead; even the fastest modeled schedule
cannot be substituted for a measured result.

## Thirty crowded ticks, 36–65

In each row only the stated scheduling or phase assumption changes.
Times in ms/tick; counts strictly below each budget. Smaller
allowances reserve 1 or 2 ms for the rest of physics, still less
than the measured detached [hybrid response](prp02-post.md)
even before broadphase. These are not additions of unrelated
clock readings.

| Model | Mean | Max | <4.5 | <3.5 | <2.5 |
|:--|--:|--:|--:|--:|--:|
| Perfect division | 6.797 | 7.720 | 0 | 0 | 0 |
| Pair LPT | 6.802 | 7.726 | 0 | 0 | 0 |
| Dynamic component LPT | 7.444 | 8.457 | 0 | 0 | 0 |
| Free ordinary / fluid | 4.825 | 5.346 | 1 | 0 | 0 |
| Free patches / fluid | 3.610 | 4.196 | 30 | 8 | 0 |
| Free reducer / fluid | 5.456 | 6.208 | 0 | 0 | 0 |

The crowded mean measured serial budget is 54.373 ms/tick:
15.772 ordinary, 25.495 patch, 10.722 reduction, and the rest
includes floors and other work. Removing patches alone **would**
fit the stand-alone 4.5 ms test in this deliberately generous
model, unlike the other single-stage deletions. With even 1 ms
reserved no single removal fits the mean. Removing a family in
reality would also [break the geometry](prp02-roles.md).

Whole trace LPT P99/max is 7.061/7.726 ms for pairs and
7.759/8.457 ms for islands. Mean transfer penalty for islands
is 9.44% crowded but **25.12% overall**, including poorer packing
at lower occupancy. The crowded value **does not** trip the
predeclared >10% rejection. It does not demonstrate a saving
either; the coarser architecture would still have to recover that
work and the long-tail cost in faster handoffs and less
synchronization. Retain fine-grained pairs for now. A viable next
approach must address the search, ordinary witnesses and aggregation
together, or deliver measured gains in the rest of the frame too.

## Reproduction

Use the [R5L prerequisites](../../reports/gate1-columns/recover_join.sh)
through its raw lookup check. No other measurements running.

```bash
f=reports/gate1-columns/critical_path.py
python3 "$f" build build/r6d
python3 "$f" measure build/r6d
python3 "$f" report build/r6d >build/r6d/results.json
```
