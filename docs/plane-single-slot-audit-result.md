# Isolated floor diagnostic: the spare slot and the later drift are separate

These are fixture-bound interventions in scratch copies, never an engine
mode. Geometry and timing are the existing fictional slab fixture. One
boundary is deliberately pinned for attribution (tick 154, substep 0),
not for a proposed runtime trigger. Origin, translated body, and translated
plane cases are all included.

At that boundary the measured contact pool has three true penetrating
corners and five nonpenetrating corners within the existing base margin.
Use the three penetrating points plus each eligible one-slot alternative,
or none. Run native cache matching, native normal and friction iterations,
and the unchanged pose/position update from the same incoming state. The
independent full-box corner observer scores the whole shape after every
substep, not the selected witness. All observer runs pass native reset and
repeat replay.

| Fourth row | Worst intratick overlap at tick 154 | Whole-run maximum tick-boundary overlap | Natural first sleep (origin / translated body / translated plane) |
| --- | ---: | ---: | --- |
| No added row | 0.152 mm | 0.142 mm | none / none / none |
| 0, the near corner at the opposite end | **0.069 mm** | **0.062 mm** | 218 / 229 / 229 |
| 2 | 0.230 mm | 0.228 mm | none / none / none |
| 54 | 0.107 mm | 0.106 mm | 351 / 351 / 351 |
| 108 | 0.123 mm | 0.114 mm | 500 / 500 / 488 |
| 162, the previous geometry-only choice | 0.344 mm | 0.279 mm | 195 / 195 / 195 |

The extremes are across the three translations. The native translated
stock run had 0.133 mm maximum tick-boundary overlap and did not settle.
The better row is not merely another tie in polygon area: all four rows
with feature 0, including the three penetrating rows, take positive normal
load at the pivot. Its first substep is physically aligned across translations
to under 6e-16 in observed native units, but later stock feature selection
still diverges.

In a second *diagnostic*, select in a body-relative floor frame only
after the pinned intervention. With the lower-overlap row, the three
tall cases now all reach sleep at **tick 229**, with **0.062 mm** maximum
overlap and at most **5.81e-15** rebased per-frame pose/velocity residual.
Using the other tested support choice (54) also passes those tall-fixture
penetration and translation criteria, but settles later. Relative scoring alone
was rejected before: the combination is what clears both small-case issues.

This has not cleared the large slab pair or the 216-body pile as a generalized
engine change. The diagnostic selects a feature and a time manually. Neither
may be copied into production. A valid candidate must pick its support from
the actually discovered rows using an independent tentative gap objective,
preserve mandatory penetrating rows, and enable relative floor scoring only
in a well-defined isolation epoch, with deterministic state and no surprise
effects when dynamic contacts return. Reapply the untouched wide acceptance
checks before any integration. The ordinary engine and main remain unchanged.

[One-slot evidence](../reports/plane-single-slot-audit/summary.json) ·
[Two-stage diagnostic evidence](../reports/plane-single-slot-audit/combined.json)

```sh
bash reports/plane-single-slot-audit/run.sh /tmp/voxics-plane-single-slot-audit
```
