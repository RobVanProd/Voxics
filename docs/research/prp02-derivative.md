# R5T: value, dx, dy, dz in a single packet

[Packet helper](../../reports/gate1-columns/derivative4.hpp)
· [Scalar differential test](../../reports/gate1-columns/derivative_check.cpp)
· [Original calls](../../reports/prp02/r5t-derivative.json)

## Method and controls

The [wave model](prp02-wave.md) estimated only 42% useful lanes
for four adjacent descents in lockstep. Instead load one signed
node at a time. Its four lanes multiply the value and three
derivative weights in the original x, y, z order; accumulate nodes
in the original nested z, y, x order. No fused contraction, no
changes to near-boundary or central tests. The derivative-only
caller discards the value lane because the scalar is already known.

The differential checker compiles the reference with automatic
vectorization disabled. 1,048,576 cells and fractions matched
bitwise, including signs of zero, 64,121 large outcomes and 154
subnormal scalar results. A one-bit error rotated through all four
lanes was rejected on every comparison. Each isolated object
preserves raw, reduced, and semantic results for R5A as well as
the original and no-raw sparse challenges. The flag-only version
isolates compiler ISA changes. These experiments require AVX2 on
the measurement host, not on default builds.

## Reproduce

```bash
set -eu
d=build/r5t; f=reports/gate1-columns; src=build/r5l2/lookup
mkdir -p "$d/base"
cp "$src"/{run,collision.cpp,manifold.cpp,collision.o,manifold.o,raw.out} "$d/base/"
for m in flag witness slope both; do
    python3 "$f/derivative_variants.py" "$d/base" "$d/$m" "$m"
    "$d/$m/run" build/r5/export raw >"$d/$m/raw.out"
done
modes='base flag witness slope both'
python3 "$f/pair_transfer.py" "$d" $modes
python3 "$f/alias_variants.py" transfer "$d" $modes
c++ -Iinclude -O3 -mavx2 -ffp-contract=off -DNDEBUG -std=c++20 \
    -Wall -Wextra -Wpedantic "$f/derivative_check.cpp" -o "$d/check"
"$d/check"
python3 "$f/pair_matrix.py" measure "$d" build/r5/export $modes --repeat 2
python3 "$f/pair_matrix.py" summary "$d" build/r5/export $modes --repeat 2 >"$d/results.json"
```

## Decision

Total seconds for recorded SDF calls only; no analytic plane,
fixture setup, tape I/O, dynamics or post-discovery response.

| Mode | Median of two, s | Forward / reverse ratio vs R5L |
|:--|--:|--:|
| Generic R5L | 3.796 | 1 / 1 |
| Compiler flag only | 3.652 | .985 / .940 |
| Witness field only | 3.514 | .924 / .927 |
| Search slopes only | 3.669 | .999 / .936 |
| Both | 3.808 | 1.025 / .982 |

Only the **witness** packet cleared the 3% screen in both directions.
The two changes together failed despite the isolated success, so
do not multiply isolated ratios. Retain the witness build for the
paired parallel check, not for unconditional deployment. Also test
a different use of the otherwise discarded scalar: compute the
whole packet *during* adaptive trials and only use its derivative
if the trial is accepted.
