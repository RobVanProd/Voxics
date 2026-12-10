# Optional retained-field reuse in one multi-source native batch

This [frozen integration](batch-retained-reuse-protocol.md) makes the
existing [exact retained-field predicate](retained-field-reuse-result.md)
available for the native multi-source support batch. Select it explicitly
in C++:

    stepToySupportBatch(world, models, CollisionFieldBuild::ReuseHalosAndTreeBounds,
                        ToySupportFieldSchedule::ParallelFieldsWithRetainedReuse);

It is a parallel-across-fields schedule, not a composition with the
independent-node worker schedule. Each retained job pins its own
immutable old field by **native source ID**, including for fallback.
The common helper verifies and uses that field only when the previous
conservative proof permits it. Detached jobs never receive an old owner.
No old field is deep-copied and no nested dispatch or extra World
transaction is added. At most eight additional old-owner references
are held for the existing synchronous staged batch.

Shared graph decisions, duplicate/disjoint-source checks and source IDs
stay on the submitter. It plans all cuts from the pre-step World, drains
the independent jobs, applies cuts and child IDs in native order, and
advances the stock World **once**, then publishes. The existing single-
source and batch schedules, production defaults and historical timing
workflow are unchanged. The current CLI drives **single-source** replay,
so there is deliberately no new CLI switch or input grammar. Its direct
and cached support profiles and authored wall output remain exact.

## Measured work

Two disjoint toy slabs each retain 3,455 cells and release one 12-cell
piece in the same tick; a third, stronger source stays unchanged.
The two old fields have the same size and revision but different far
notches (a distant signed node is positive in one and negative in the
other). Swapping their old fields is therefore observable by the exact
comparison. In the mixed test one old source was built under directed
rounding, forcing full reconstruction for that field only.

Both variants used four total native workers on the same four CPUs,
the exact same halo/tree-bound builder, and 12 warm alternating pairs.
Setup/reset was outside the clock. Times are uninstrumented native
batch times; per-shape work was counted in a separate scratch build.

| Fixture | Whole batch median, prior to reuse | Sample P95, prior to reuse | Retained fields |
| --- | ---: | ---: | --- |
| Both compatible | 81.27 to 47.23 ms | 93.71 to 85.17 ms | 255 old bricks copied per source; 310,464 to 158,400 exact distance evaluations per source |
| One compatible, one fallback | 66.50 to 65.15 ms | 97.54 to 75.06 ms | Source 1 copies 255; source 2 copies 0 and retains its full 310,464 evaluations |

Both compatible passes gave a **34.2% per-pair median reduction**.
The mixed case showed little change in the whole-batch median even
though its compatible source did less work. The other full field can
remain on the critical path. Both detached builds still took exactly
69,696 distance evaluations each and copied nothing. The 12-sample P95
is simply the largest observed value, not a frame cost, tail bound,
or strict Gate 1 pass.

## Exactness and failure

Signed bytes, geometry and projection certificates, packed masks,
mass/inertia, poses, graph/load receipts and IDs matched the old
schedule at the shared boundary. Child IDs were 4 and 5, with one
stock advancement. Reverse presentation, repeated restoration and
1/4-worker replays matched exactly. Scheduling an invalid impulse on
an unrelated static body causes the stock step to fail **after the
prepared native cuts**. The caller's tick, hash and shape owners did
not change, and the same executor completed an exact retry after
restoration. The existing duplicate, overlap and invalid-source
rejections plus its 240-tick tape also hold.

## Reproduce

    bash scripts/run_research_correctness.sh
    bash reports/batch-retained-reuse/run.sh /tmp/voxics-batch-retained 2,3,4,5 12

Use four allowed CPUs. The [stored summary](../reports/batch-retained-reuse/summary.csv)
and scratch probe distinguish actual reused owners from a coincidentally
similar old shape. The timing evidence is only for the bounded toy case.
