# R6C: remove table lookups, keep every probe

[Immutable tile](../../reports/gate1-columns/direct_tile.hpp)
· [Build and replay](../../reports/gate1-columns/tile_variants.py)
· [Controls](../../reports/prp02/r6c-guard.json)
· [Serial measurements](../../reports/prp02/r6c-tile.json)

A fragment fitting one 8³ occupancy brick can still need several
field bricks: half-voxel lattice, outer probes, derivative halos.
For that class test one immutable center tile with signed integer
samples from −4 through 15 per axis. Clip the original 27 neighboring
owners' 12³ stencils to this box. Require all owners, valid codes
and exact agreement on every overlapping halo; otherwise retain no
tile. A *cell* in [−3,13]³ has both interpolation corners and
their central differences fully inside. Check the scaled continuous
point before integer conversion. Never clamp a point to fit the
tile. This changes addresses, not interpolation.

The patch variant reads the tile for scalar, gradient and central
availability on the patch path, using the original reference query
when the tile is unavailable. The witness variant changes full
field evaluation, including qualifying ordinary sample and final
witness calls. The combined variant uses both. These tests use a
temporary expanded shape declaration for the detached variants,
not a change to the World that produced the tape.

## Checks and cost

The [independent reader](../../reports/gate1-columns/tile_guard.cpp)
compares each full field query with a copied shape using its native
brick stencils. It covers four scales, all three original construction
modes, repeated rebuilds of one shape, signed zeros, ULP seam offsets
and continuous points. Each comparison must detect a one-ULP
output error. Of 72 builds, 60 cached and 12 fell back; 863,790
guarded and 864,354 sparse reads agreed. All 120 missing-owner
and conflicting-halo injections discarded the previous cache.
The initial memory test compared capacity across copies. It failed
because an unrelated vector's spare capacity need not be copied;
the corrected test measures the same object before and after
releasing only its direct tile.

The extra handle occupies 24 B on this host, active tile capacity
8,000 B. In a diagnostic loop, 960 warm reconstructions on
prebuilt small shapes took 21.31 ms total (22.2 µs each).
Construction is not part of the following replay timings and
would need charging separately on fracture. Larger owners and
missing data retain the original fallback; none of these numbers
establish their cost.

All three branches checked 6,157,251 raw witnesses, all reduced
contacts, semantic counters and R5L per-tick field counts. All
held-out signatures agree, including 960 pair cases, 73,728 fields,
2,195 reductions, 139 capacity errors and 612 invalid results.
No altered reply entered another World step.

## Reproduction

Use the [clean R5L inputs](../../reports/gate1-columns/recover_join.sh)
in a separate checkout. `check` contains a construction timer,
so a fresh run need not have identical elapsed time. `report`
recalculates the receipt from its verification artifacts.

```bash
set -eu
f=reports/gate1-columns; d=build/r6c
python3 "$f/tile_variants.py" build "$d"
python3 "$f/tile_variants.py" check "$d" > "$d/guard.json"
modes='base patch witness both'
python3 "$f/pair_matrix.py" measure "$d" build/r5/export $modes --repeat 2
python3 "$f/pair_matrix.py" summary "$d" build/r5/export $modes --repeat 2 > "$d/results.json"
```

## Serial decision

Forward/reverse seconds over the original 52,337 dynamic calls,
without shape construction, decoding, comparison or floor time.

| Variant | Forward | Reverse | Ratios vs lookup |
|:--|--:|--:|:--|
| Generic lookup | 3.656 | 3.916 | 1 / 1 |
| Search only | 3.859 | 3.564 | 1.056 / .910 |
| Full queries only | 3.876 | 3.803 | 1.060 / .971 |
| Both | 3.460 | 3.590 | .947 / .917 |

Advance only the combination, the sole variant at or under .95
in both orders. The effects are plainly not additive. Timings
include compiler and layout effects as well as the shorter address
calculation; they do not isolate a specific instruction.

## Detached 1/2/4/8-worker comparison

```bash
python3 "$f/tile_variants.py" dispatch "$d"
python3 "$f/dispatch_replay.py" measure "$d/dispatch" lookup both
python3 "$f/dispatch_replay.py" summary "$d/dispatch" lookup both >"$d/parallel.json"
```

Both binaries used the original task order in four passes per
worker count, two processes per variant with dispatch separation.
See [parallel samples](../../reports/prp02/r6c-parallel.json).
Every pass still used 56,030,176 probes, 4,015,567 tile tests and
2,807,996 projection probes. Milliseconds per tick, medians across
passes except "Largest", which is the largest single observation.

| Mode | Workers | Mean | Crowded mean | P95 | P99 | Max | Largest |
|:--|--:|--:|--:|--:|--:|--:|--:|
| R5L | 1 | 11.431 | 58.082 | 57.919 | 67.065 | 82.538 | 99.663 |
| Both | 1 | 10.350 | 55.415 | 54.108 | 61.315 | 77.030 | 94.496 |
| R5L | 8 | 1.887 | 8.949 | 8.609 | 11.654 | 14.736 | 17.569 |
| Both | 8 | 1.640 | 8.107 | 8.006 | 9.014 | 13.871 | 21.138 |

**Retain for independent integration challenge.** At 8 workers
the median of paired mean ratios was .9237 crowded and .8702
over all ticks, three wins of four on each. The 1-worker median
of means did not regress, but the 1-worker crowded P99 did.
Worst single observation at 8 workers worsened too. All crowded
steps at eight workers still exceed the **entire** 4.5 ms budget
on these partial timings. Before adopting, test representation
overhead against an otherwise identical shadow-layout control,
including ineligible bodies. No claim about live speed or new
physics.
