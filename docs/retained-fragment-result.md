# Retained-crop cost and optional exact validation

This [frozen experiment](retained-fragment-protocol.md) keeps the same
12-cell loose game prop and one connector, and varies the retained solid
from 64 to 13,824 cells. The published retained body keeps its original
grid, ID, moment updates and rollback journal. The discarded cropped
copy of that same anchored island never becomes a native body.

The explicit static-split lab method **cutWithoutRetainedFragmentMap**
skips only that temporary voxel map. It still walks the canonical cells
in **cropped coordinates**, uses the same density, moment-accumulation
and mass/inertia checks, and validates the same transformed center
and velocity. The real retained map is not a substitute for that check:
its frame and edit history differ. Native copies, detached maps, cut
order, changed geometry, field creation and rollback are unchanged.
Existing entry points (including the support-batch schedules) still
materialize the anchored crop as before. Allocation failure for the
removed temporary is no longer a possible failure on the new path.

## Measured split

One pinned CPU, exact halo/tree-bound field build, and 12 warmed
alternating pairs per size. Initial World construction and resets were
outside the timer. Phase clocks are scratch-only and the whole-cut results
are from a separate uninstrumented run. Values are in milliseconds.

| Retained cells | Dead crop to exact guard | Non-field preparation, before to after | Whole-cut median, before to after | Whole-cut sample P95, before to after |
| ---: | ---: | ---: | ---: | ---: |
| 64 | 0.009 to 0.001 | 0.075 to 0.060 | 17.20 to 16.60 | 18.10 to 19.07 |
| 1,728 | 0.216 to 0.015 | 0.583 to 0.370 | 43.42 to 42.74 | 49.42 to 67.66 |
| 13,824 | 1.955 to 0.119 | 4.423 to 2.472 | 134.25 to 133.34 | 166.91 to 185.70 |

The pre-code largest crop already cost 1.802 ms. Its paired run removed
**13,824 temporary voxel writes** and **91,998 surface-mask tests**,
while still adding every cropped moment in the validation scan. The
largest case met the preregistered component bar: **42.5% median paired
non-field preparation reduction**, versus the required 20%. The entire
unprofiled cut was only about 1% faster in that comparison and its
sampled tail was worse. With 12 samples P95 is the maximum observed,
not a reliable tail estimate. **There is no whole-frame speed claim.**

On the largest old path, the cold retained and detached field builds
were about **126.16 + 7.53 ms**; the two connectivity scans were
**1.05 + 1.00 ms**; the real retained map and staged World copies were
**0.010 + 0.168 ms**. The last native retained mass validation was under
0.001 ms; the raw moment update is already local to changed cells.
Thus reducing repeated connectivity work merits comparison if focusing
on non-field preparation, but this evidence does not support risking
rollback to eliminate the original retained map/World copies. The cold
retained field remains the largest observed cost at this scale.

The mixed-density, non-dyadic, rotated fixtures matched exact packed
maps, raw moments, inertia, poses, signed-field bytes and projection
metadata at 1 and 4 workers. The existing 180-tick release and no-release
controls, baseline restoration and later native tapes retained the
same hashes. Both modes rejected an extremely light anchored crop with
invalid determinant, and missing/multiple anchors, without publishing
a change; subsequent valid cuts produced the same child ID and state.

## Reproduce

    bash scripts/run_research_correctness.sh
    bash reports/retained-fragment/run.sh /tmp/voxics-retained-fragment 2 12

Use an allowed CPU ID if needed. See the [measured summary](../reports/retained-fragment/summary.csv).
No default, stock physics rule, workflow or historical timing gate is
qualified or changed by this opt-in lab path.
