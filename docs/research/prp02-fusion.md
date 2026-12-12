# R5F: one disjoint dispatch for preconditioning and velocity

**Detached screen, not live physics.** The serial cost of copying staged
velocities was not always recovered. Keep the R5E single-worker path;
combining the two stages only for multiple workers was faster on this
tape. Against a freshly built [R5E Both](prp02-velocity.md), the new
hybrid won 11 of 12 crowded comparisons at eight workers. The median
of the paired ratios was 0.804, not a bound on the maximum. This is
**only** the two phases; it cannot close the full tick gap by itself.

## Boundary of the experiment

Start with the same immutable body/pose, inertia, cache and hydrated row
inputs as [R5D](prp02-rows.md). Compute the existing proposal eligibility
once for each group of dynamically connected endpoints. Preserve the
original row order inside the group, including where the lower-ID
endpoint is fixed. A job can read shared immutable inputs but owns all
its rows and each of its moving endpoints. Only admitted proposals are
applied; this is exactly the R4B proposal function, including its
capacity and residual refusals. Run warm impulses and all four velocity
sweeps for that job. Other jobs can still be forming proposals because
their inputs are unaffected. Fold proposal counts in deterministic order.
Publish staged velocities after successful return only. Row scratch may
be partially written after an error and must be discarded, not reused.

The fused path reserves 64 bytes per staged endpoint, 824 per task plus
the ordered indices, grouping arrays, and (memo only) 152 bytes per
row for the coefficient cache, before allocator overhead. The task
includes a proposal buffer even on a job ineligible for a seed. No
persistent body state. No additional threads or sweeps. For one worker
the hybrid skips the staging and uses the previous serial initialization
and cached sweeps. See [code](../../reports/gate1-columns/fused_rows.hpp).

All candidate outputs matched the full tape at 1, 2, 4 and 8 workers:
seed reactions including the disk flag, semantic proposal counts,
post-sweep reactions and velocities for 231,400 constraints over 484
active substeps. An additional control forced each active substep into
one connected set by adding a chain of dynamic bridges. Ascending or
reversed order by substep parity, 288,878 rows including the bridges;
both direct and cached fused solvers matched the original on those
synthetic contexts and the original inputs. A bad effective mass in
one of two independent jobs raised the expected exception for both
variants; no staged velocity reached the output. This does not test
World rollback or simultaneous exception precedence.

## Costs

Each process replays the same stream. Time includes dispatch, staging,
storage, row proposals and sweeps, not reading the tape or checking the
result. For fusion this includes writing a preallocated audit stream of
seed words (separately checked between clocks in Both). No artificial
mid-job timing boundary: the receipts use zero for the separate seed
interval and report both phases under velocity for fused runs. Values
are medians of each run's mean combined milliseconds on ticks 36–65 and
paired ratios for those ticks or all 360. Shared cloud, no concurrent
benchmarks. Ratios are not ratios of medians.

| Window | Workers | Variant | Crowded ms | Crowded ratio | Wins | All ratio |
|---|---:|---|---:|---:|---:|---:|
| [4 forward/reverse pairs](../../reports/prp02/r5f-fusion.json) | 1 | Both | 4.535 | 1 | — | 1 |
| | 1 | Fused direct | 4.878 | 1.075 | 0/8 | 1.104 |
| | 1 | Fused memo | 4.707 | 1.044 | 2/8 | 1.066 |
| | 8 | Both | 1.877 | 1 | — | 1 |
| | 8 | Fused direct | 1.572 | 0.824 | 7/8 | 0.749 |
| | 8 | Fused memo | 1.470 | 0.834 | 6/8 | 0.798 |
| [6 fresh pairs](../../reports/prp02/r5f-hybrid.json) | 1 | Both | 4.406 | 1 | — | 1 |
| | 1 | Hybrid | 4.405 | 0.990 | 7/12 | 1.004 |
| | 8 | Both | 1.784 | 1 | — | 1 |
| | 8 | Hybrid | 1.459 | 0.804 | 11/12 | 0.776 |

Direct failed the one-worker criterion. Memo only narrowly cleared it
on the crowded subset and missed it when all ticks were included. Hybrid
was chosen **after** seeing this, then challenged on the second window
using new timing processes but the same inputs. This is not an unseen
scene. The eight-worker hybrid paired ratio spanned 0.439–1.416.
The original two-stage approach is still the live reference.

## Reproduce

After [R5D](prp02-rows.md#reproduce), use clean directories and a quiet
benchmark window:

```bash
set -eu
f=reports/gate1-columns; tape=build/r5d/export/velocity.bin
window() {
    d=$1; pairs=$2; shift 2
    for m in "$@"; do
        script=row_fusion
        if test "$m" = both; then script=row_variants; fi
        python3 "$f/$script.py" "$m" "$d/$m"
        for n in 1 2 4 8; do
            "$d/$m/run" "$tape" "$n" > "$d/$m/verify$n.out"
        done
    done
    python3 "$f/row_matrix.py" measure "$d" build/r5d build/prp02-r4b "$@" --pairs "$pairs"
    python3 "$f/row_matrix.py" summary "$d" build/r5d build/prp02-r4b "$@" --pairs "$pairs" > "$d/results.json"
}
window build/r5f 4 both memo direct
window build/r5f2 6 both hybrid
d=build/r5f
PYTHONPATH="$f" python3 - <<'PY'
from row_fusion import baseline,fused_source
from pathlib import Path
Path('build/r5f/paired.hpp').write_text(baseline()+fused_source())
PY
c++ -Iinclude -Itests -Isrc -I"$d" -pthread -O3 -DNDEBUG -std=c++20 \
    -ffp-contract=off -Wall -Wextra -Wpedantic "$f/fused_controls.cpp" \
    build/{brickmap,narrowphase_executor}.o -o "$d/controls"
"$d/controls" "$tape"
```
