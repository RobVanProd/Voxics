# R5J: four-corner search and a signed-zero trap

**The important control was not the 216-piece replay.** The initial
packet implementation matched every raw and reduced contact there
and all of the earlier transfer tests. A separate primitive test still
found a binary64 mismatch. For a scaled coordinate of −0, the scalar
path converts its integer floor back to +0; subtracting it leaves −0.
Packed floating-point floor gave −0, so subtracting it gave +0. It
was a difference in an intermediate interpolation coordinate, not a
demonstrated change in a collision. That version was rejected before
timing. In round-to-nearest the packed version now adds +0 to the
floor to match the scalar integer conversion. Other rounding modes
already disable the patch fast path.

A [separate checker](../../reports/gate1-columns/patch_packet_check.cpp)
runs six spacings, signed-zero and near-seam values, quantized random
bricks, inherited winners and all-zero tie cases. Compare the winning
point, scalar, corner labels, fractional coordinates and owner address
to the scalar path plus actual lookup accounting. It passed 159,806
complete four-lane comparisons. The other 80,194 packets fell back
with no speculative probe charged. Replacing the corrected `whole`
line with `const auto whole=_mm256_floor_pd(q);` reproduces the old
failure on this platform.

## What changes

* Hoist only invariant reciprocals and scale factors with the same
  expression order; do not replace the engine's multiply-by-reciprocal
  with direct division.
* Force the compiler to inline the hot scalar or slope function
  individually, or both. No extra geometry, differential or sign rule.
* Compare an AVX2-only compiler flag on this one detached translation
  unit with a [four-lane packet](../../reports/gate1-columns/patch_packet.hpp).
  Evaluate the four independent corners of a patch in parallel. Still
  sum each lane's eight terms in z/y/x order; no fused contractions.
  Choose among those four values and the scalar center in original
  order using strict less-than. A missing owner or ineligible lane
  sends all four through the unchanged loop. The original adaptive
  descent and final anchor checks are unchanged. No AVX2 requirement
  is introduced in the normal build.

Use the same raw and semantic checker as [R5I](prp02-reducer.md).
All tested binaries, including the corrected packet, reproduced
the 44,778,446-byte challenge as well as the full ordered tape.

## Results of the first screen

[Forward and reverse measurements](../../reports/prp02/r5j-patch.json)
are total one-worker SDF call seconds at fixed work. This excludes tape
processing, shape construction, analytic floor and other physics phases.

| Variant | Forward / reverse s | Paired ratios |
|:--|--:|--:|
| R5I | 4.284 / 4.329 | 1 / 1 |
| Hoist | 4.400 / 4.650 | 1.027 / 1.074 |
| Inline scalar | 4.512 / 4.275 | 1.053 / 0.988 |
| Inline slope | 4.493 / 4.519 | 1.049 / 1.044 |
| Inline both | 4.038 / 4.337 | 0.942 / 1.002 |
| Hoist + inline both | 4.044 / 4.004 | **0.944 / 0.925** |
| AVX2 compiler flag | 4.432 / 4.269 | 1.035 / 0.986 |
| Explicit packet | 3.973 / 3.990 | **0.927 / 0.922** |

The portable-in-arithmetic combination and explicit AVX2 packet both
cleared the initial 3% screen, while changing only the compiler ISA
flag did not. Test their interaction before paying an ISA cost.

## Reproduction

After [R5I](prp02-reducer.md#full-call-confirmation), with a host CPU
and compiler supporting AVX2 for the explicit vector cases only:

```bash
set -eu
d=build/r5j; f=reports/gate1-columns; source=build/r5i3/cg; tape=build/r5/export
mkdir -p "$d/base"
cp "$source"/{run,collision.cpp,manifold.cpp,raw.out,collision.o,manifold.o} "$d/base/"
c++ -Iinclude -ffp-contract=off -mavx2 -O3 -DNDEBUG -std=c++20 "$f/patch_packet_check.cpp" -o "$d/check"
"$d/check"
prepare() {
    m=$1; shift
    python3 "$f/patch_variants.py" "$source" "$d/$m" "$@"
    "$d/$m/run" "$tape" raw > "$d/$m/raw.out"
}
for m in hoist scalar slope avx; do prepare "$m" "$m"; done
prepare inline scalar slope
prepare combo hoist scalar slope
prepare packetfixed packet
modes='base hoist scalar slope inline combo avx packetfixed'
python3 "$f/pair_transfer.py" "$d" $modes
python3 "$f/pair_matrix.py" measure "$d" "$tape" $modes
python3 "$f/pair_matrix.py" summary "$d" "$tape" $modes > "$d/results.json"
```
