# R5W: four independent in-box samples

[Gather/packet generator](../../reports/gate1-columns/sample_variants.py)
· [Four-point kernel](../../reports/gate1-columns/sample_packet.hpp)
· [Independent scalar comparison](../../reports/gate1-columns/sample_check.cpp)
· [Receipt](../../reports/prp02/r5w-quad.json)

The [R5S count](prp02-wave.md) suggests 96.5% ideal useful
width-four lanes on fixed samples. That excludes real addressing,
sample gathering, masked fallback, recovering the original result
order, and emitting the geometric certificates. Test those costs
instead of assuming a throughput multiplier.

Each direction keeps up to four pointers and transformed in-box
positions. The dispatch control gathers the same groups then calls
the single-witness R5T code. The packet version maps all four to
brick addresses before probing. Ineligible fields, absent owners,
out-of-range points or partial groups use the scalar control path
for the whole group. Otherwise the lanes are four independent
positions in one field. Each two-byte load packs adjacent x nodes
from one stencil; four little-endian reads are shuffled, sign-
extended, and converted to doubles. The eight contributions remain
in original z, y, x order. Multiply by the original reciprocal and
use integral floor → double for signed-zero behavior. Classify
central degeneracy, project exits, report invalid outcomes, and
emit contacts in original order. Preserve the search over patches.

## Controls

The independent reference uses scalar floor division and an
unconditional central vector, with compiler vectorization disabled.
The synthetic shuffled owner table includes heterogeneous stencils,
halo cells, flat saturated bricks, degenerate boundaries, signed zero,
nextafter perturbations and subnormal inputs at four voxel sizes.
All **1,048,576** output tuples matched, including the normal, raw
gradient, distance, field scalar, status and boundary flag (42,932
boundary normals, 87,687 saturated interiors and 4,741 subnormal
field values). Flipping one bit for every point was always detected.
All 262,144 negative-owner groups returned the scalar fallback;
infinite and below-range coordinates did likewise. These are
differential tests, not exhaustive validation of every possible
field or ISA.

All four implementations return the same 6,157,251 raw R5A
witnesses, reduced records and per-tick physical counts. They
also pass the sparse suite with/without raw requests. The total
number of field probes is 56,030,176 for each variant.

## Reproduce

After the [R5T controls](prp02-derivative.md) on an AVX2 host:

```bash
set -eu
d=build/r5w; f=reports/gate1-columns
for m in base witness; do
    mkdir -p "$d/$m"
    cp build/r5t/$m/{run,collision.cpp,manifold.cpp,collision.o,manifold.o,raw.out} "$d/$m/"
done
for m in gather quad; do
    python3 "$f/sample_variants.py" "$d/base" "$d/$m" "$m"
    "$d/$m/run" build/r5/export raw >"$d/$m/raw.out"
done
modes='base witness gather quad'
python3 "$f/pair_transfer.py" "$d" $modes
python3 "$f/alias_variants.py" transfer "$d" $modes
c++ -Iinclude -O3 -mavx2 -ffp-contract=off -DNDEBUG -std=c++20 \
    -Wall -Wextra -Wpedantic "$f/sample_check.cpp" -o "$d/check"
"$d/check"
python3 "$f/pair_matrix.py" measure "$d" build/r5/export $modes --repeat 4
python3 "$f/pair_matrix.py" summary "$d" build/r5/export $modes --repeat 4 >"$d/results.json"
```

## Serial screen

Total seconds in recorded SDF calls. Paired process ratios,
not the ratio of medians; 4 interleaved passes per mode.

| Mode | Median, s | Ratio vs R5L (wins) | Ratio vs R5T witness (wins) |
|:--|--:|--:|--:|
| Base | 3.714 | - | .97506 (3/4) |
| Witness | 3.781 | 1.02562 (1/4) | - |
| Gather | 3.610 | .96471 (3/4) | .95645 (4/4) |
| Quad | 3.601 | .97291 (4/4) | .94864 (3/4) |

The multipoint packet won all four comparisons against the
generic path but missed the 3% paired threshold. **Gather**,
the control that merely buffers four points and consumes them
in order using the prior witness kernel, cleared all conditions.
Do not attribute that difference to SIMD. Test buffering separately
from the ISA and witness kernel in a fresh replay.
