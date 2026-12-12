# R7A • How much of the search is too far away to matter?

**Reject spatial pre-rejection as the next main optimization.**
Even knowing the *actual* final normalized distance in advance only
identifies 15.16% of the original crowded search probes. The useful
question is how to accelerate **contributing** witnesses, not just
how to cull distant ones.

[Detached instrument](../../reports/gate1-columns/spatial_census.hpp)
· [Build/checker](../../reports/gate1-columns/spatial_census.py)
· [Counts](../../reports/prp02/r7a-spatial.json)

Start with the [R5L lookup](prp02-exit.md) on 52,337 dynamic queries.
Record each fixed sample and each whole patch (all five seeds,
adaptive work, final tests and projections) including early aliases.
Reconcile 56,030,176 original probes with the unchanged per-tick
counts. All 6,157,251 raw witnesses and all reduced fields still
match. The counts below *grant free rejection before doing any
work on the origin*. They are not speed gains. No response changed.

| Test | All, % probes | Ticks 36–65, % | Emissions lost, all |
|:--|--:|--:|--:|
| Center scalar | 54.48 | 54.50 | 1,573,216 |
| Scalar, five starts | 16.94 | 16.97 | 10,766 |
| Scalar, clipped box | 13.55 | 13.45 | 64 |
| Actual final scalar | 15.35 | 15.33 | 102 |
| Target axis bounds | 5.58 | 6.06 | 0 |
| Plus 20 diagonal directions | 6.21 | 6.60 | 0 |
| Padded axis bounds | 2.78 | 2.82 | 0 |
| Padded plus 20 diagonals | 3.24 | 3.21 | 0 |
| Padded starts | 11.04 | 10.63 | 1,661 |
| Padded clipped box | 8.56 | 8.14 | 0 |
| Actual final normalized distance too far | 15.28 | 15.16 | 0 |
| Any origin not emitted, including rejections | 20.57 | 20.60 | 0 |

Only hindsight about *all* causes of non-emission reaches the
predeclared 20% threshold. A distance guard alone is insufficient.

## Why the tempting shortcuts fail

For a positive exterior scalar f, the original test is on
f/‖gradient‖, **not f**. Even evaluating the final scalar at the
actual point would wrongly skip 51 ordinary and 51 patch witnesses.
The center and starts can also miss descent into range. For the
clip test, bound the mapped rectangle in target space with a
1e−9 target-voxel roundoff pad; require all five initial values and
the interpolated scalar at each combination of axis endpoints
and interior half-grid boundaries to be above threshold. In exact
arithmetic a trilinear cell attains a minimum on such a box at a
corner. For fixed points only the single value is needed.

The axis check uses the target's local box. The extra diagonal
directions bound the projection of its actual surface corners, using
a further 1/8 voxel for nodal quantization. Padded variants scale the
margin by 1.5√3, allowing a half-voxel signed-distance change plus
two quantization half-steps per half-grid edge, across all three
components. These are empirical guards on this corpus, not general
floating-point proofs or bounds on arbitrary clamped data. The
padded clip would require 5,532,502 extra scalar evaluations in
the crowded window alone to model skipping 8.14% of 23,979,446
original probes. The first report intentionally rejected unsafe
unnormalized bounds; retain them as negative controls.

## Reproduce

Start from [R5A/R5L](../../reports/gate1-columns/recover_join.sh).
No altered World call is needed.

```sh
d=build/r7a3; f=reports/gate1-columns/spatial_census.py
python3 "$f" build "$d" && python3 "$f" run "$d"
python3 "$f" report "$d" >"$d/output.json"
cmp "$d/output.json" reports/prp02/r7a-spatial.json
```
