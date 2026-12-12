# R5O: certify a clamped start, not an approximate normal

[Guard](../../reports/gate1-columns/slope_guard.hpp)
· [Adversarial slopes](../../reports/gate1-columns/slope_challenge.cpp)
· [Six fresh pairs](../../reports/prp02/r5o-slope.json)

## What can be skipped?

Compute *all* five initial scalar samples as usual. When a corner
wins, rotate its two patch edges to point into the patch. A
strictly positive derivative along each means the first feasible
projected descent point clamps back to that very corner. The
existing search stops immediately in this case, or already stops on
a degenerate gradient. Either outcome leaves the same start point.
Do **not** emit this slope: the final witness still follows its
normal projection, compatibility, feature and cache paths.

For a trilinear field and a fixed input cell, twice each derivative
is a bilinear convex combination of four integer nodal differences
along its axis. The **box** guard takes the min and max of each set
separately and pairs each incoming edge component with its worst
extremum. The **axial** guard only accepts cells whose values depend
on a single coordinate. Both decline if there is no eligible cell,
the winner is the center, the edge scale is outside the reviewed
interval, or a derivative is close to zero. No extra scalar samples.

In this implementation field spacing is half the target voxel
size. Nodal integers are bounded by 64 in magnitude, the signed
partial sum has absolute-term sum ≤ 512, and fractions are in [0,1].
With binary64 round-to-nearest, even an allowance of 64 roundings
per term along its arithmetic path gives <4e−12 error for each
unscaled component. With |edge components| ≤ 2h, the three-term
unscaled dot products, including the interval-endpoint evaluation,
stay well within 1e−10 h (underflows are negligible on the reviewed
2⁻¹⁶–2¹⁶ scale range). Require the computed lower bound > 1e−8 h
before omitting a slope. This also separates the gradient from
the 1e−12 boundary-normal threshold. Assumes the same bounded
arithmetic/compiler settings as R5L, not a fast-math proof.

## Checks and coverage

The independent derivative evaluator uses the original eight-term
order and clamps the first actual trial. The challenge includes all
256 two-extreme sign patterns, affine, axial and unstructured
fields, signed-zero, halfway and near-one fractions, nearly
orthogonal directions, and scales outside the supported interval.

Of 1,048,576 cases, 40,483 certify under axial and 90,137 under
box. Every certificate was stationary; reversing one sign in the
projection moved the corner in all 90,137 box cases. 209,920
near-zero direction cases and 262,037 unsupported-scale cases are
included (not disjoint). Axial never accepted a case box rejected.
No mismatching raw or reduced contacts on the R5A tape. Both
[sparse control streams](prp02-alias.md) matched.

In 3,741,438 recorded optimized patches, the one allowed omission
reduced full-probe calls by 1,489,183 (axial) and 1,612,639 (box).
All 35,958,446 scalar probes and 1,367,726 search-limit hits
remained. A full probe avoided here is a *winning-sample slope*
with an address already known rather than a full new world query.

## Reproduce

Starting with the [R5N](prp02-alias.md) base (unchanged R5L lookup):

```bash
set -eu
d=build/r5o; f=reports/gate1-columns; src=build/r5n/base
mkdir -p "$d/base"
cp "$src"/{run,collision.cpp,manifold.cpp,collision.o,manifold.o,raw.out} "$d/base/"
c++ -O3 -ffp-contract=off -DNDEBUG -std=c++20 -Wall -Wextra -Wpedantic -Iinclude \
    "$f/slope_challenge.cpp" -o "$d/guard"
"$d/guard"
for m in axial box; do
    python3 "$f/slope_variants.py" "$d/base" "$d/$m" "$m"
    "$d/$m/run" build/r5/export raw >"$d/$m/raw.out"
done
modes='base axial box'
python3 "$f/pair_transfer.py" "$d" $modes
python3 "$f/alias_variants.py" transfer "$d" $modes
python3 "$f/pair_matrix.py" measure "$d" build/r5/export $modes --repeat 6
python3 "$f/pair_matrix.py" summary "$d" build/r5/export $modes --repeat 6 >"$d/results.json"
```

## Paired comparisons and decision

Serial fixed SDF queries only. Each fresh process compares exact
outputs against the original calls; no subsequent poses change.

| Variant | Median seconds | Median paired ratio | Wins |
|:--|--:|--:|--:|
| R5L | 3.902 | 1 | — |
| Axial | 3.793 | .9921 | 3/6 |
| Box | 3.829 | 1.0536 | 2/6 |

**Reject both.** The improvement criterion was ≥3% with at least
5/6 wins. The box test cost more on four comparisons, despite a
smaller unpaired median. The unusually slow first control made
both guards look good in one comparison; the ratios above include
it. Retain R5L without the slope guards and pivot to the rest of
the pipeline. The probe count alone overstates the opportunity.
