# R5R: reusing the anchor without freezing the pose

At each position sweep the engine recomputes a contact separation
from two anchor radii. Moments later `projectPositionRow` computes
the same two rotated vectors again. Compare an in-translation-unit
copy of the original row kernel with one that receives exactly those
two already-rounded vectors for this single call. The second sweep
must still use the new poses. No separation-based skipping.

The [separate row challenge](../../reports/gate1-columns/position_challenge.cpp)
matches the original private routine on 131,072 rows, including
nonzero local centers, mixed static and moving endpoints, rotating
anisotropic inverse inertia and perturbations around the slop
boundary. 64,633 are active, 6,554 exactly at the boundary, 18,478
reach the per-row surface cap. Reversing one anchor arm is detected
on 112,685. 11,509 initially inactive constraints **close** under
the temporary displacements, and 11,438 initially active rows open.
This is why filtering by the initial gap is invalid.

Both variants pass all six exact R5P groups on 1/2/4/8 workers.
The reference tape includes three actual island scaling events.
The test isolates response work, never reaching the next discovery.

[Builder](../../reports/gate1-columns/position_variants.py)
· [Measurements](../../reports/prp02/r5r-position.json)
· [Confirmation](../../reports/gate1-columns/post_confirmation.py)

## Reproduction

Use the [R5Q](prp02-history.md) baseline and the same R5P tape:

```bash
set -eu
f=reports/gate1-columns; d=build/r5r; t=build/r5p/export
for m in hybrid flat; do
    mkdir -p "$d/$m"
    cp build/r5q/$m/{run,verify*.out} "$d/$m/"
done
for m in inline reuse; do
    python3 "$f/position_variants.py" "$m" "$d/$m"
    for n in 1 8 2 4; do
        "$d/$m/run" "$t/post.bin" "$n" >"$d/$m/verify$n.out"
    done
done
python3 "$f/position_variants.py" challenge "$d/challenge"
"$d/challenge/run"
modes='flat inline reuse hybrid'
python3 "$f/post_matrix.py" measure "$d" "$t" build/prp02-r4b $modes --repeat 6
python3 "$f/post_matrix.py" summary "$d" "$t" build/prp02-r4b $modes --repeat 6 >"$d/results.json"
python3 "$f/post_confirmation.py" build/r5q/results.json "$d/results.json"
```

## Result

The external-call flat baseline is the R5Q comparator. On eight
workers, six fresh pairs:

| Pose calculation | Position phase, ms | Whole response, ms | Ratio vs flat | Wins |
|:--|--:|--:|--:|--:|
| External R5Q routine | .629 | 2.383 | 1 | — |
| Same source, same translation unit | .542 | 2.323 | .910 | 5/6 |
| Explicitly reused arms | .509 | 2.423 | .894 | 5/6 |

Milliseconds are the median of the run means across crowded ticks;
ratios are medians of the per-run paired ratios. Individual pairs
span .484–1.533 for explicit reuse. The stock World already defines
both functions in the **same** translation unit. Against the fairer
same-unit control, explicit reuse gives an 8-worker paired ratio
of **1.005, 3/6 wins** (.989, .979, 1.030 at 1/2/4 workers).
These follow directly from matched values in
`crowded.paired_rollup_ns`. The apparent whole-response improvement
against the detached call does not isolate a gain from the reuse
itself. **Keep existing position code**, rather than claiming an
inlining artifact as an improvement.

### Independent second window for R5Q

The earlier map and vector binaries are unchanged. Using all 12
pairs from both windows, vector/map median ratios and wins:

| Workers | Ratio | Wins | Range |
|--:|--:|--:|--:|
|1|.948|9/12|.786–1.265|
|2|.917|9/12|.765–1.044|
|4|.902|12/12|.753–.994|
|8|.868|8/12|.588–1.549|

This meets the specified combined confirmation threshold. Keep
ordered history for the next stage, but do not claim it helps
every run, or that this replay includes all history consumers.
