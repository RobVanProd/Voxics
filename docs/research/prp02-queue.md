# R5X: compact by advancing trajectories, not by neighboring rectangles

[Driver](../../reports/gate1-columns/queue_variants.py)
· [Queue](../../reports/gate1-columns/patch_queue.hpp)
· [Timing records](../../reports/prp02/r5x-queue.json)

R5S predicted very poor occupancy for width-four lockstep across
neighboring patches: one can end immediately and the next can
take eight moves plus backtracks. This experiment instead stores
up to 32 independently initialized scalar patch trajectories.
Only lanes with a real trial are eligible. Each round first
checks for a step too short to move, fills any open slots with
later trajectories, and advances each populated lane by exactly
one trial. An accepted trial restarts at the original scale;
a rejection halves only that lane's rate. Each patch retains
its own move and backtrack limits. Completed witnesses are
projected and emitted in original order.

The queue control uses original scalar probes for every lane.
The packet arm uses R5W's four-point lookup when all four
stencils are available. Four simultaneous evaluations include
their derivative in the same load. Accepted lanes alone test
availability and central derivatives. Partial groups and
fallbacks use the same scalar probes as the control.

## Coverage before timing

All ordered R5A raw/reduced outputs, search-limit counts and
physical fields matched. Sparse challenges also matched with
and without raw requests. The scalar queue calls the field
56,030,176 times, identical to R5L. The packet version has
25,296,482 scalar and 22,302,737 full calls (47,599,219 total).

Subtracting per-mode counts gives 10,661,964 packed trial
lanes of 14,443,260 (73.82%), or 2,665,491 full packets.
8,430,957 accepted lanes avoid a second probe; 2,231,007
rejected lanes pay for an unused derivative. This is the
fraction of trials covered by whole packets, not the original
lockstep utilization metric. The residual trials run scalar.

## Reproduce

Use the [R5T flag-only and generic builds](prp02-derivative.md)
and R5A tapes on the same AVX2-capable host.

```bash
set -eu
d=build/r5x; f=reports/gate1-columns
for m in base flag; do
    mkdir -p "$d/$m"
    cp build/r5t/$m/{run,collision.cpp,manifold.cpp,collision.o,manifold.o,raw.out} "$d/$m/"
done
for m in queue wave; do
    python3 "$f/queue_variants.py" "$d/base" "$d/$m" "$m"
    "$d/$m/run" build/r5/export raw >"$d/$m/raw.out"
done
modes='base flag queue wave'
python3 "$f/pair_transfer.py" "$d" $modes
python3 "$f/alias_variants.py" transfer "$d" $modes
python3 "$f/pair_matrix.py" measure "$d" build/r5/export $modes --repeat 4
python3 "$f/pair_matrix.py" summary "$d" build/r5/export $modes --repeat 4 >"$d/results.json"
```

## Decision

Median of four serial recorded SDF totals; ratios from the paired
samples. Times exclude shape setup, tape operations, planes and
solver.

| Mode | Median, s | vs R5L (wins) | vs flag only (wins) |
|:--|--:|--:|--:|
| Base | 3.672 | - | 1.04318 (0/4) |
| AVX2 compiler flag only | 3.459 | .95866 (4/4) | - |
| Scalar queue | 3.696 | 1.02321 (1/4) | 1.06061 (0/4) |
| Wave | 3.486 | .95388 (4/4) | 1.00609 (2/4) |

Both wave and compiler flag clear the serial threshold vs R5L.
**No evidence of an advantage for wave over just the flag**.
The speedup over its own queue ablation does not establish
whether scheduling four trajectories outperforms retaining the
original loop. Test both in the fresh parallel comparison and
prefer the simpler option if they remain tied.
