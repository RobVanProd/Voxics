# R6E: challenge the apparent tile gain on larger targets

The shape layout itself affects cache behavior and code generation.
The earlier [R6C control](prp02-tile.md) used an unmodified layout,
and did not test elapsed time on large shapes. Include both that
**original** control and a **shadow** control with the new tile owned
and built, but with queries unchanged. **Both** uses R6C for full
witness and patch search. **Dual** also keeps those direct paths,
but determines once per search direction whether a tile is available.
If it is not, use the previous R5L generic patch search rather than
falling back at every scalar and gradient.

[New shape corpus](../../reports/gate1-columns/tile_transfer.cpp)
· [Layouts and controls](../../reports/gate1-columns/tile_transfer.py)
· [Measured samples](../../reports/prp02/r6e-transfer.json)

## Held-out corpus

Four notched shapes with internal edits (6×3×7, 8×4×5, 9×3×11,
15×2×5) at 125 mm resolution. Two pairs in each stratum, 96
transform pairs each, both query directions and previous manifolds.
Each stratum had 380 nonempty histories in 384 calls. All ordered
raw and reduced fields, errors and semantic counters agreed in the
new challenge, both in the raw run and in six measured runs with
no raw request. No exceptions here; the previous corpus reproduced
all 139 capacity errors and its original binary signature.

Timing is serial inside the query, separate processes in six
forward/reverse orders, no reconstruction, I/O or comparison time.
Ratios below are medians of matched total times vs **original**.
Each time is the median total over 384 calls, in milliseconds.

| Targets | Original | Shadow | Both | Dual | Both ratio | Dual ratio |
|:--|--:|--:|--:|--:|--:|--:|
| Both fit | 38.35 | 41.86 | 39.08 | 39.37 | 1.031 | 1.027 |
| One fits | 47.53 | 49.16 | 51.67 | 47.39 | 1.101 | .997 |
| Neither fits | 80.48 | 86.25 | 98.04 | 80.11 | 1.232 | .987 |

Reject the R6C form as-is. Its unsupported regression is 23.2%
against original and 10.4% against shadow. Only Dual advances.
Even on eligible shapes the apparent 7.4% paired gain for Dual
over shadow disappears vs original. Require an advantage over
**both** controls in the new dispatch measurement, not just the
one that changed layout.

## Frozen discovery check

Each variant sees the same 63,861 calls, now in the original
per-substep batches. No change to the raw stream, reducer or probe
work. The original and two shadow-layout drivers all use identical
function/data-section and linker collection options. Four passes
per worker count, two chronological processes, then the reversed
ordering. [Dispatch observations](../../reports/prp02/r6e-parallel.json).
Times below are medians across passes in ms per tick except the
largest single 8-worker observation. Tail columns use all 360
ticks at eight workers. Crowded window is 36–65.

| Mode | 1w mean | 1w crowded | 8w mean | 8w crowded | P95 | P99 | Max | Largest |
|:--|--:|--:|--:|--:|--:|--:|--:|--:|
| Shadow | 10.784 | 56.387 | 1.629 | 8.054 | 8.144 | 9.130 | 11.053 | 54.897 |
| Original | 10.646 | 54.632 | 1.726 | 8.324 | 8.252 | 9.077 | 18.299 | 34.727 |
| Dual | 10.281 | 53.281 | 1.702 | 8.363 | 8.267 | 9.084 | 13.487 | 33.380 |

At eight workers, Dual vs Original won three of four pairs
in each interval. Median ratios .9488 all and **.9836 crowded**
(medians of paired ratios, not ratios of medians). Against Shadow
only two wins out of four, 1.0117 all and 1.0017 crowded. This
fails both the size and stability requirements. The dispatch
medians are zero over all ticks because most batches are empty.
Do not extrapolate to a game frame. **Reject both forms** as
an integration choice. Keep the portable R5L path with no
additional shape representation.

## Reproduce

Start after [R6C](prp02-tile.md), including its dispatch build.

```bash
set -eu
f=reports/gate1-columns; d=build/r6e
for op in build check measure; do python3 "$f/tile_transfer.py" $op "$d"; done
python3 "$f/tile_transfer.py" report "$d" >"$d/result.json"
python3 "$f/tile_transfer.py" dispatch "$d" --mode dual
python3 "$f/dispatch_replay.py" measure "$d/dispatch" shadow original dual
python3 "$f/dispatch_replay.py" summary "$d/dispatch" shadow original dual >"$d/parallel.json"
```
