# R5U: one field load per line trial?

A [line-search trial](prp02-wave.md) samples one point and
rejects or accepts the step. The reference computes derivatives
only on acceptance. [Four-lane arithmetic](prp02-derivative.md)
returns a value and all three gradient components together. Is
the extra arithmetic on rejected steps cheaper than another
sample on accepted ones?

[Generator](../../reports/gate1-columns/eager_variants.py)
· [Detached timing and counters](../../reports/prp02/r5u-eager.json)

Keep the original 5 starts, selection, clamp, iteration order,
8-step limit, backtracking, threshold, status, boundary test and
final witness transform. An eager trial performs the original
scalar cell lookup and computes all four quantities rather than
only the scalar. Only on acceptance is the gradient scaled and
checked against the original central gradient test. Unsupported
and saturated inputs still take the original fallback. No change
to which trial or witness is used. The combined version uses
this and R5T's separate final witness path. The discard version
takes the eager call site but deliberately goes through the
separate slope routine on acceptance; the compiler can eliminate
unconsumed components, so it is a dispatch control, not a claim
about retired SIMD instructions.

## Counters

Executed SDF calls per R5A tape. As in the engine, a full
evaluation is one probe, not a scalar probe plus a full one.

| Variant | Scalar | Full | Combined |
|:--|--:|--:|--:|
| R5L base / R5T witness | 35,958,446 | 20,071,730 | 56,030,176 |
| Discard | 21,515,186 | 34,514,990 | 56,030,176 |
| Line / combined | 21,515,186 | 24,049,983 | 45,565,169 |

All 14,443,260 trials moved from scalar to full. Reuse saves
10,465,007 accepted derivative calls at the cost of 3,978,253
additional full probes on rejected steps. Raw, reduced and
semantic comparisons, 960 sparse pairs, 73,728 fields and 2,195
reducer challenges matched in both requested and no-raw modes.

## Reproduce

Follow the [R5T recipe](prp02-derivative.md#reproduce) first.
These measurements use AVX2 on the same cloud host. No live
physics step with any altered object.

```bash
set -eu
d=build/r5u; f=reports/gate1-columns
for m in base witness; do
    mkdir -p "$d/$m"
    cp build/r5t/$m/{run,collision.cpp,manifold.cpp,collision.o,manifold.o,raw.out} "$d/$m/"
done
for m in discard line combined; do
    python3 "$f/eager_variants.py" "$d/base" "$d/$m" "$m"
    "$d/$m/run" build/r5/export raw >"$d/$m/raw.out"
done
modes='base witness discard line combined'
python3 "$f/pair_transfer.py" "$d" $modes
python3 "$f/alias_variants.py" transfer "$d" $modes
python3 "$f/pair_matrix.py" measure "$d" build/r5/export $modes --repeat 4
python3 "$f/pair_matrix.py" summary "$d" build/r5/export $modes --repeat 4 >"$d/results.json"
```

## Serial screen

Total seconds in recorded dynamic SDF calls. The median ratio
uses paired process observations, not the ratio of medians.

| Mode | Median, s | Ratio vs R5L (wins) | Ratio vs R5T witness (wins) |
|:--|--:|--:|--:|
| Base | 3.775 | - | .99730 (3/4) |
| Witness | 3.801 | 1.00271 (1/4) | - |
| Discard | 3.837 | 1.02247 (2/4) | 1.01502 (2/4) |
| Line | 3.690 | .97647 (2/4) | .97015 (2/4) |
| Combined | 3.647 | .96686 (2/4) | .95946 (3/4) |

**Reject both eager variants.** Combined clears the 3% paired
screen vs the generic path, but wins only two of four. Line
misses both conditions. The standalone R5T witness packet did
not repeat its initial win here. This makes a large repeatable
gain less likely, but the parallel discriminator remains separate.
