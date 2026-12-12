# R6B: a planar cell does not imply a planar search

The earlier [wave model](prp02-wave.md) observed many axial
interpolation cells. A stronger shortcut would identify *one*
affine function shared by the center and all four corners of
a patch. Predict the winning corner from the signs of the
two directional derivatives. This would skip more work than
[testing just the winning slope](prp02-slope.md).

[Probe instrument](../../reports/gate1-columns/chart_census.hpp)
· [Counts](../../reports/prp02/r6b-chart.json)

## Conditions

Inspect each true transformed point on the original R4B trajectory
using the quantized R5L interpolant. Require a valid stencil and
exact reconstruction from a constant and three first differences
at every one of the eight nodes. Require precisely one nonzero
difference. Convert the constant to the same lattice origin and
require agreement of axis, slope and constant across the initial
five stencils. This does not assert affinity between those points.

If both absolute changes along the two transformed patch edges
exceed or equal 1e−8 in nodal codes, the predicted corner must be the
actual winning seed and the unchanged endpoint with **zero** trial
queries. Negating the first sign must pick a different corner.
Check all raw and reduced witnesses and original probe counts.
This is a census after evaluation, not a proof valid for new shapes
or a way to identify the winners for free.

| Ticks | Patches | Common chart | Decisive signs | Probes in decisive patches | Sparse scalar probes |
|:--|--:|--:|--:|--:|--:|
| 1–35 | 296,630 | 68,627 | 23.14% | 11.40% | 61.93% |
| 36–65 | 1,612,331 | 280,249 | 17.38% | 8.32% | 68.37% |
| 66–360 | 1,832,477 | 246,790 | 13.47% | 6.29% | 69.57% |

Decisive patches account for six search probes apiece out of
the original seeds, backtracked trials, initial slopes and slopes
computed on accepted steps. No mismatches on 595,663 decisive
patches. All sign flips were detected. No five seeds ever belonged
to one shared owner cell. The crowded-window coverage falls below
both thresholds (25% patches and 15% probes), before charging the
guard or counting other collision work.

The separate sparsity hypothesis requires at least four zero nodes
on 80% of the seed plus trial scalar probes. It also misses. Sparse
stencils in the sample have only one nonzero amplitude when a
nonzero node is present. Among crowded calls, 3,961,038 of 4,662,546
axial seeds follow the local y axis; 4,155,455 of 6,108,062 trial
queries stay in the current slope cell, but only 30,440 backtrack
points repeat their predecessor **bitwise**. Reusing a local stencil
is not the same as reusing a previous scalar. A promising alternative
is to make *all* stencils easy to address regardless of their values.

## Reproduction

Use the [R5Z prerequisites](../../reports/gate1-columns/recover_join.sh)
through generation of the generic R5L lookup, verified collisions
and R5A tapes. This instrument runs only detached queries, no World.

```bash
python3 reports/gate1-columns/chart_census.py build/r6b >build/r6b.json
cmp build/r6b.json reports/prp02/r6b-chart.json
# Repeat the checks against the original per-tick work without replay:
python3 reports/gate1-columns/chart_census.py build/r6b --report-only
```
