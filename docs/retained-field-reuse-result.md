# Optional exact retained collision-field reuse after a localized edit

This [frozen test](retained-field-reuse-protocol.md) measured the native
static split from the prior research checkpoint. The new explicit
**cutWithRetainedFieldReuse** route leaves the stock split, source and
child IDs, detached rebuild, source journal and stock physics unchanged.
Defaults and the existing support-batch schedules do not use it.

## What can safely be copied

The native distance is the nearest **exposed face rectangle**, clamped
at 16 voxel widths before sign and quarter-voxel quantization. The
six-voxel reliably sampled band is **not** an edit influence cutoff.
Only removals happen in this retained path. Every deleted exterior face
or newly exposed interface lies in a cell actually removed: either its
own old exposed rectangle or its face shared with a survivor. The
same box also contains every possible sign change. The edit bounds
include **both** the cut cell and all voxels removed into detached pieces.

Copy only a previously allocated brick at the same grid coordinate if
its entire 12-by-12-by-12 stored node extent, including all halos,
is more than 17 voxel widths from the edit box in a common axis.
The separation test uses bounded integer half-voxel coordinates, with
an extra voxel beyond the 16-voxel clamp to enclose coordinate roundoff.
With binary64 nearest rounding, grid extents at most 2^20 and voxel
width in [2^-16,2^16], scaling these bounded integers and adding one
voxel cannot incur rounding of even a small fraction of a voxel.
Thus no changed rectangle or changed occupancy can contribute to any
copied byte. Other faces have the same coordinate/distance arithmetic;
tree visitation or equal-minimum ties do not change the stored distance.

Unavailable old owners, invalid revision/dimensions/alignment, about-to-
change regions, unsupported rounding or numeric domain, and uncertain
separation all use the same full local computation. No old occupancy,
surface patch, new-allocation decision, projection tile, or certificate
is reused. The **normal fresh projection-certificate pass runs after**
all current nodes are ready, including across brick edges. There is no
approximate distance, altered cap, new worker pool, or mutation of the old
immutable shape.

## Paired results

Same fixed 12-cell detached prop and native retained geometry as the
previous benchmark. One pinned CPU, 12 paired runs after warmup, same
exact halo/tree-bound builder, and initial setup/reset outside the clock.
The whole-cut times are uninstrumented. Retained clocks and actual work
counts below are from a separate scratch instrument. Units are milliseconds.

| Retained cells | Whole-cut median, rebuild to reuse | Whole-cut sample P95, rebuild to reuse | Retained field median, rebuild to reuse |
| ---: | ---: | ---: | ---: |
| 64 | 15.67 to 15.05 | 16.84 to 17.00 | 8.98 to 9.08 |
| 1,728 | 41.52 to 41.35 | 44.72 to 45.39 | 34.75 to 35.57 |
| 13,824 | 125.53 to 79.01 | 142.52 to 150.99 | 116.77 to 70.29 |

The largest case exceeded both pre-code hurdles: **37.0% median paired
whole-cut reduction** and **58.7% fewer actual retained distance
evaluations** (592,960 to 245,056). Of 999 new retained field bricks,
608 copies came from the old field (1,050,624 signed stored bytes,
including halo duplicates) while 391 were rebuilt. The two smaller
controls copied zero bricks; neither has a qualified speedup. The
detached builder performed exactly 69,696 distance evaluations in every
matched case. The largest sampled tail was worse even though its
median improved. With 12 samples, nearest-rank P95 is the maximum observed,
not a tail guarantee. This is not a whole-frame measurement or strict
Gate 1 qualification.

## Exactness evidence

An interior hole changed an unchanged-sign node **6.5 voxel widths away**
and two field-brick indices away, from -32 to -26 in the raw field. Rebuilding only an adjacent field brick
is not exact. Removing the old exposed tip changed a signed negative-
coordinate outside node from +2 to +6 when the nearest face receded.
Those tests, a second edited seam using a previously reused source,
normal face/edge/corner queries, mixed materials/rotated native fixtures,
and incompatible metadata/rounding fallbacks all matched a full rebuilt
field, raw signed bytes and fresh projection certificates. Existing
release and no-release traces, settled poses, malformed-anchor and
bad-moment rejection, and 1/4-worker rollback outcomes also matched.
No instrumentation is present in the engine path.

The largest case still spends about 70 ms in the retained field rebuild.
Measure its remaining phase costs before tightening the invalidation
or attempting to reuse projection certificates. This proof does not
establish either change would preserve exactness or win.

## Reproduce

    bash scripts/run_research_correctness.sh
    bash reports/retained-field-reuse/run.sh /tmp/voxics-retained-field 2 12

Use an allowed CPU ID. [Stored summary](../reports/retained-field-reuse/summary.csv).
The measurements are a local sandbox correctness/work experiment, not
a production or timing-gate result.
