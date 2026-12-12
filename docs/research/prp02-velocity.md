# R5E: interleave independent velocity updates, not connected rows

**Screen passed on frozen inputs, not a live qualification.** At eight
workers the combined variant used 39.8% less time for the two measured
phases over ticks 36–65 (median paired ratio); all eight comparisons
went in the same direction. It is still **1.71 ms just for these two
phases** on a crowded tick in this measurement. The other phases and
the maximum whole tick are not represented.

[Source and counters](prp02-rows.md) ·
[Forward and reversed samples](../../reports/prp02/r5e-velocity.json)

1. **Cached:** apply warm impulses once. Keep the arms for the duration
   of this one velocity solve. Compute each effective mass, target and
   tangent basis at its original first use, retaining the nonpositive
   normal mass and singular-friction guards. Use them again in later
   sweeps. Recompute relative velocities and Coulomb clipping after
   each update exactly as before.
2. **Groups:** join every pair whose endpoints both move. Other rows
   attach to their moving endpoint. Emit the original row indices into
   each group in the original order. Two jobs can read a fixed endpoint
   but never write it, and they share no moving endpoint. A single
   connected set goes through the unpartitioned path. Use the existing
   total worker count, not additional workers.
3. **Both:** give each disjoint job a separate span of coefficient
   storage. On the measured build, 152 bytes per row plus at most 8
   bytes per ordered index and 32 bytes per body for graph and group
   vectors. At 872 rows, 217 bodies (including the floor), this is
   146,464 bytes of array elements in the combined path; excludes
   allocator overhead, spare capacity, thread stacks and executor slots.
   The union array need not survive dispatch. No persistent per-body
   physical state is added.

## Measured costs

Four repetitions of forward then reverse order; every measurement starts
a fresh process on the same frozen inputs. Values below are medians of
each run's mean phase cost per crowded tick in milliseconds. Seed and
velocity medians need not sum to the median combined time. Shared host,
no concurrent build or benchmark. The clock excludes file reads,
correctness checks and graph census, but includes actual storage,
partitioning, guards and worker dispatch for each measured phase.

| Workers | Variant | Seed | Velocity | Both | Paired ratio, both | Wins / 8 |
|---:|---|---:|---:|---:|---:|---:|
| 1 | Reference | 2.977 | 1.875 | 4.852 | 1.000 | — |
| 1 | Cached | 2.894 | 1.473 | 4.425 | 0.903 | 8 |
| 1 | Groups | 2.964 | 2.033 | 5.047 | 1.031 | 3 |
| 1 | Both | 2.851 | 1.519 | 4.373 | 0.936 | 7 |
| 8 | Reference | 0.945 | 1.897 | 2.882 | 1.000 | — |
| 8 | Cached | 1.021 | 1.442 | 2.449 | 0.860 | 7 |
| 8 | Groups | 1.057 | 0.651 | 1.774 | 0.615 | 7 |
| 8 | Both | 1.028 | 0.661 | 1.713 | **0.602** | 8 |

Single-worker Groups uses the serial loop, so the apparent 3.1% loss
cannot be interpreted as partition overhead. At eight, adding the
cache to Groups alone did **not** improve the median isolated velocity
phase; keep that ablation open. Whole-trajectory combined-phase median
paired ratios for Both were 0.929 and 0.650 at one and eight workers.
The solver uses the same 231,400 rows, not a trajectory with a
different sleep time. All variants matched seed, endpoint and impulse
words at 1, 2, 4 and 8 workers and in every timing repeat.

The separate control links three stacks through a shared static,
then adds dynamic bridges and a cycle. The graph must switch from
three to two to one component and never assign a moving endpoint twice.
Both orientations of the fixed endpoint, reversed row order, one/four/
seven sweeps, anisotropic friction and disk updates agree exactly in 48
comparisons. Zero effective mass and singular friction fail identically
in two explicit malformed algebra tests. These checks do not establish
arbitrary parallel exception precedence or general scene safety.

## Reproduce

After [R5D](prp02-rows.md#reproduce), with fresh output and an
uncontended timing window:

```bash
set -eu
f=reports/gate1-columns; d=build/r5e; tape=build/r5d/export/velocity.bin
modes="reference cached groups both"
for m in $modes; do
    python3 "$f/row_variants.py" "$m" "$d/$m"
    for n in 1 2 4 8; do
        "$d/$m/run" "$tape" "$n" > "$d/$m/verify$n.out"
    done
done
c++ -O3 -DNDEBUG -ffp-contract=off -pthread -std=c++20 -Wall -Wextra -Wpedantic \
    -Iinclude -I"$d/reference" "$f/row_controls.cpp" \
    build/{brickmap,narrowphase_executor}.o -o "$d/controls"
"$d/controls" "$tape"
python3 "$f/row_matrix.py" measure "$d" build/r5d build/prp02-r4b $modes
python3 "$f/row_matrix.py" summary "$d" build/r5d build/prp02-r4b $modes > "$d/results.json"
```
