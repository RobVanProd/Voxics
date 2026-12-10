# Voxics current status — 9 December 2026

**Gate 1 FAILED Cycle 4. All three authorized candidates are exhausted.**
Engine changes are stopped pending direction. Gates 2 and 3 remain blocked.
The user has authorized publishing the completed checkpoint and its evidence.

Final measured engine: `b7853470860729a88fc20f7ca617a00122eb5614`, branch
`research/gate1-baseline`. All **18 component executables pass**.

The redirected infinite-floor fixture completes **360/360 ticks** with finite
state and no exception. Exact reset takes **0.067241 ms**, and all **360 runtime
replay hash comparisons match**. The engine uses four substeps, 1.5 mm slop,
0.25 position correction strength, 5 mm correction/surface-motion caps, exactly
one discovery per substep and zero mid-solver/final geometry refreshes.

The full gate still fails:

| Criterion | Final result |
|---|---:|
| Independent maximum voxel-SAT overlap | **33.039355 mm**, tick 357, bodies 10/46; limit 25 mm |
| Maximum infinite-floor intrusion | **14.447890 mm**, tick 337, body 28; below 25 mm limit |
| Maximum fixed-anchor residual | **30.423035 mm**; above 25 mm limit |
| Sleeping at 5 s / 6 s | **4/216 / 5/216** |
| Physics median/P99/maximum | **162.671625 / 228.444351 / 252.143781 ms**; target <4.5 ms |
| Narrowphase share | **95.944361%** |

The exact projection cache preserves Attempt 1's entire 360-tick physical
trajectory while reducing its median from 411.238535 to 160.020804 ms. The final
candidate repairs a proven empty-broadphase false-wake defect. It does not
repair the remaining support/contact-coherence issue. A final-engine six-cube
diagnostic still reaches 41.471532 mm SAT and 0/6 sleeping at 5 s, although its
false wakes disappear and all six sleep by 5.85 s. No threshold was relaxed.

Read the [complete Cycle 4 report](cycle4-status.md),
[raw gate result](../reports/cycle4-attempt3-gate1.json),
[component summary](../reports/cycle4-attempt3-suite.json),
[small dynamic reproduction](../reports/cycle4-final-regular-report.md), and
[attempt ledger](../reports/debug-ledger.md).

Historical reports remain in [Cycle 3](cycle3-status.md),
[Cycle 2](cycle2-status.md) and [Cycle 1](status-cycle1.md). Only frozen failure
reproduction, documentation and checkpoint publication are authorized after this
stop; publication does not authorize another physics cycle.
