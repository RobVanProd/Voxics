# R5P: do the solver gains survive the rest of each substep?

R5F timed seed and velocity work in isolation. R5A showed substantial
work outside discovery, but some nominal “integration” time included
the move that releases old map nodes. Here, the cache phase includes
its ownership transfer. We replay a wider and more useful interval:
after discovery/wake/hydration and before the next discovery, not
including final tick telemetry, sleep, snapshot or SAT checks.

[Passive export](../../reports/gate1-columns/post_capture.py)
· [Data contract](../../reports/gate1-columns/post_tape.hpp)
· [Checked reader](../../reports/gate1-columns/post_replay.cpp)
· [Step-fragment builder](../../reports/gate1-columns/post_variants.py)
· [Paired results](../../reports/prp02/r5p-post.json)

## Prerequisites and scope

The unchanged R4B one-worker run produced **1,440 isolated substeps**.
Its independent trace matched 360 frozen hashes, SAT, contacts and
block counters and reproduced the existing 124 MB R5D velocity
tape exactly. A second, wider capture recorded all 217 bodies,
queried pairs, full constraint and previous cache records, the
cumulative dynamic impulse set, anchor and correction accounting
and motion guards at both boundaries (530,097,784 bytes SHA-256
`5c226f1d644c839bc1514e69a9f98ade960872aa0c66795461656e385c43661d`).
Shape revisions, radii, masses, raw/inverse inertias and scales
are asserted constant; no geometry is needed. Use only the stated
R4B fixture. The reader is not an untrusted-file interchange format.

Each trial starts from the corresponding original substep, never
its own preceding result. The reader round-trips its input before
timing and then compares all words of output in six groups.
Single-bit challenge mutations target each group and must raise
exactly that group's bit in the comparison mask. Every run checks
all six, all 231,400 hydrated rows and the final quiet interval.
The clock excludes input and expected output reads, body and map
hydration, comparisons and result formatting. It includes all
following phases:

1. Start-of-solve inverse inertia and gravity.
2. Contact proposals, warm application and four ordered sweeps.
3. Dormant survivor checks, new impulse cache, dynamic links, old cache release.
4. Integration, angular momentum transfer and actual path guards.
5. Position connectivity and workspace accounting.
6. Both position sweeps, fixed-anchor queries (no geometry), virtual
   displacements, island scales, pose updates and finite-state checks.

The private position routine is called through the existing test
friend. Physical metrics omit execution-only storage, scheduler and
clock fields. The local step reuses vector capacity, but the map
is decoded just before timing, not populated by a prior substep.
These differences and detached memory locality preclude adding the
numbers directly to R5K as a forecast.

## Reproduce

In the R4B worktree with standard Release objects and
`build/prp02-r4b` from the [R4B matrix](prp02-r4b.md):

```bash
set -eu
d=build/r5p; f=reports/gate1-columns
python3 "$f/post_capture.py" "$d/export" build/prp02-r4b
for m in base hybrid; do
    python3 "$f/post_variants.py" "$m" "$d/$m"
    for n in 1 8 2 4; do
        "$d/$m/run" "$d/export/post.bin" "$n" >"$d/$m/verify$n.out"
    done
done
python3 "$f/post_matrix.py" measure "$d" "$d/export" build/prp02-r4b base hybrid --repeat 6
python3 "$f/post_matrix.py" summary "$d" "$d/export" build/prp02-r4b base hybrid --repeat 6 >"$d/results.json"
```

## Result

All preflights and 48 measured processes passed, including
1,013,664 incoming / 1,014,445 outgoing cache entries and 63,861
queried pairs per process. Compare each run's mean ms per nominal
tick across the 30-tick crowded window (36–65), then take the
median of six runs or six ratios. Whole-trajectory ratios also
include quiet ticks; smaller is better.

| Workers | R4B | Hybrid | Paired ratio | Wins | Whole ratio |
|--:|--:|--:|--:|--:|--:|
| 1 | 5.948 | 5.769 | .963 | 4/6 | .965 |
| 2 | 5.207 | 3.892 | .740 | 6/6 | .797 |
| 4 | 4.494 | 2.902 | .640 | 6/6 | .761 |
| 8 | 4.262 | 2.695 | .629 | 6/6 | .762 |

The eight-worker *solving* phase alone improved from 2.991 to
1.277 ms. The map operation (~.441 ms) and position stage (~.738 ms)
remain. Quiet-only ratios ranged from .995 to 1.044 across worker
counts: do not claim a universal gain. **Retain** the hybrid; it
satisfies the 20%/5% criterion. Discovery alone still overshoots
the complete budget on the other isolated test; this wider response
check does not establish a live pass.
