# R5L: certifying a short projection, not guessing a surface

[Prerequisite](prp02-patch.md#interaction-screen) ·
[Predicate](../../reports/gate1-columns/exit_cell.hpp) ·
[Held-out probes](../../reports/gate1-columns/exit_challenge.cpp)

The observation in [R5G](prp02-residual.md) that almost every
projection is eventually axial is **not** permission to force an axial
normal. Most *input* rays are not axial. Instead, check a strict
sufficient condition: both traces can only witness the same certified
tile as the full search. Every unmet premise returns to R5H's existing
trace, closest tile search and verification, including explicit
failure paths. No new contact is generated. Two variants use the
same predicate with different proofs of cache membership.

## Sufficient conditions and reasoning

Normalize distances by the half-grid spacing `s=h/2`. Restrict the
shortcut to bounded dimensions (each ≤32,768), h between 2⁻¹⁶
and 2¹⁶ m, IEEE binary64 round-to-nearest during construction and
query, no contraction. The scaled coordinate is at most 65,536.
One input normal component has magnitude in (.9,1], the other two
each below .47. The projected travel to that component's next plane
satisfies 0 < t/s < .48. Require a strict, nonintegral starting
coordinate at least 10⁻⁸ from an axial plane, and identical plane
index after the actual multiply-by-reciprocal conversion of the
snapped point. Original direct-division and scaled coordinate
classifications cannot disagree here: even 16 unit roundoffs at
65,536 are below 1.2·10⁻¹⁰.

For each tangent j the starting distance to **both** neighboring
grid lines, in units of s, must exceed
`.006 + max(t/s, 1.05*|n[j]|)`.

1. No tangential plane is in the seed ball. The alternate axial
   planes are also excluded since the axial offset is below .48,
   and the radius enlarged by the original tolerance is still below
   .481. The numerical guard in R5H is below 10⁻⁸ in these units.
   The first raw crossing is isolated, no snapped tie is relevant,
   and the unique closest tile is the one at the crossing. No
   unavailable tile or candidate can win first.
2. The next axial crossing is ≤1/.9 spacings farther along the
   ray, so its open-interval midpoint is ≤.48+.5/.9 <1.05
   spacings from the start, even if another axis cuts it shorter.
   Other planes start farther than t/s + .006; no component
   exceeds one. The midpoint is therefore >.002 spacings into
   the outside half-cell and every tangent is >.005 from either
   edge. These deliberately rounded-down bounds have wide slack.
3. Demand the four nodes of the face are exactly zero, and the
   four nodes one layer ahead and behind have the expected weak
   signs, at least one strictly signed on each side, magnitudes
   at most four. Check actual owners on both sides; read at the
   shared face from both owners. The outward midpoint has a
   positive scalar: at least one term ≥ .002·.005²·h/4, the
   rest nonnegative. That is four orders above the 10⁻¹² h
   threshold before rounding. There is no clamp. The raw snapped
   point has zero axial fraction and precisely zero scalar.
4. Compute the final distance and normal with the original
   squared-length, square-root and reciprocal vector division,
   not a unit-vector literal. The verification ray is axial to
   the same plane. With the bounded starting distance, no
   underflow/overflow, the square root and reciprocal each
   introducing at most a few unit roundoffs, its crossing time
   differs from this distance by less than the original tolerance.
   It has the same zero and outward-sign guarantees. Require the
   point actually emitted by that ray to equal the exact snapped
   point in all three words, signed zero included.

**Lookup** additionally requires the exact ordered cache entry and
kind `Boundary` as in R5H. **Direct** is more restrictive at brick
seams: it rejects tangential offsets of seven, so all four source
face nodes have an allocated core owner, not just a neighboring halo.
The original cache's ±.25-spaced center probes have the certified
opposite signs by the same nodal test with tangent weights near
one half. This relies on the immutable field and cache being built
together, as in the engine, not arbitrary stale cache mutations.

## Accuracy and work

The R5J2 four-lane and generic hoisted, inlined controls and both trials
matched every ordered R4B raw dynamic and reduced witness, all semantic
counters and the 44,778,446-byte off-tape challenge
`f1697289cca35fabc109d66d1dda78e95b124d1dc1c1f7fe909f20e08495b6c3`.
A second corpus checked 1,235,884 projection results at six spacings
including nextafter seam cases and 755,884 synthetic ray variations;
41,892 non-valid statuses were retained. All six binary streams:
`9e66193d32c892a71177634c932c6671c30617f1c88b01396b3e2a3c004cba9b`.
Direct certified 29,813, lookup 35,304. The stock projection cache
test additionally checked 1,724 cases, including 777 independent
interior oracles; the cycle6 query and collision tests passed.
The R5A replay's feature and one-ULP mutations are still rejected.

A projection probe counts an interpolated field query, **not**
a byte read. A successful certificate reads four sets of four
quantized bytes from two half-cells, charged as one face test,
instead of four trilinear lookups. Count a failed tile inspection
too. It is not a free cache hit. Projection probes on the original
trace: 13,575,888 → 5,314,040 (direct) and 2,807,996 (lookup),
with 4,015,567 recorded face tests in each run.

## Reproduce

Use the original R5J2 generic objects after [R5K](prp02-dispatch.md). Fresh folder;
first verify controls before timings. The normal engine is unchanged.

```bash
set -eu
d=build/r5l2; f=reports/gate1-columns; src=build/r5j2/combo
mkdir -p "$d/base"
cp "$src"/{run,collision.cpp,manifold.cpp,collision.o,manifold.o,raw.out} "$d/base/"
for m in direct lookup; do
    python3 "$f/exit_variants.py" "$d/base" "$d/$m" "$m"
    "$d/$m/run" build/r5/export raw >"$d/$m/raw.out"
done
modes='base direct lookup'
python3 "$f/pair_transfer.py" "$d" $modes
c++ -O3 -DNDEBUG -ffp-contract=off -std=c++20 -Wall -Wextra -Wpedantic -Iinclude \
    -c "$f/exit_challenge.cpp" -o "$d/challenge.o"
for m in $modes; do
    t=$d/$m
    c++ -pthread "$d/challenge.o" "$t/collision.o" "$t/manifold.o" \
        build/brickmap.o build/narrowphase_executor.o -o "$t/check"
    "$t/check" "$t/outcomes.bin"
    cmp "$t/outcomes.bin" "$d/base/outcomes.bin"
    sha256sum "$t/outcomes.bin"
    for case in projection_cache cycle6_queries collision; do
        c++ -Iinclude -Itests -O3 -DNDEBUG -ffp-contract=off -std=c++20 -pthread \
            "tests/test_$case.cpp" "$t/collision.o" "$t/manifold.o" \
            build/{world,plane,brickmap,narrowphase_executor}.o -o "$t/$case"
        "$t/$case"
    done
done
python3 "$f/pair_matrix.py" measure "$d" build/r5/export $modes --repeat 6
python3 "$f/pair_matrix.py" summary "$d" build/r5/export $modes --repeat 6 >"$d/results.json"
```

For the earlier packet correctness control, use
`d=build/r5l; src=build/r5j2/fourcombo` on an AVX2-capable host
in the above commands, stopping before the two timing commands.
[R5K](prp02-dispatch.md) changed the selected integration ISA before
these measurements; only the generic path is timed here.

## Timing and decision

[Six interleaved one-worker runs per variant](../../reports/prp02/r5l-exit.json).
Fixed recorded SDF call time, excluding shape construction, analytic
floor calls, transfer checks, file I/O and World.

| Variant | Median seconds | Paired median ratio | Wins |
|:--|--:|--:|--:|
| Generic R5J2 | 4.161 | 1 | — |
| Direct, reject tangential seams | 3.944 | .958 | 6/6 |
| Require ordered boundary certificate | 3.820 | .911 | 6/6 |

Keep **lookup** for the next detached comparison. It clears both
work and timing criteria and relies on the authoritative cached tile.
Reducing scalar projection probes by 79.3% corresponds to an 8.9%
paired saving for all SDF calls, not a 79% speedup for collisions.
Neither parallel timings nor live behavior of this change have been
verified.
