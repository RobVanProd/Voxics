# R7C: reuse an address, not the field value

A projected-descent trial rarely repeats exactly. Can it cheaply
reuse the cell that contained the last trial? [Generate and time](../../reports/gate1-columns/address_variants.py)
three alternatives to [R5L](prp02-exit.md) without changing storage.
All use its original restricted eligibility test and fallbacks.

* **Cell:** within an adaptive search only, remember the previous
  valid cell and immutable stencil base. Reuse if each new fraction
  lies in [0,1). Recompute weights. Rounding to exactly 1 just
  causes a fresh owner lookup. Never share a trail across patches.
* **Brick:** cache one owner for the current directional query.
  Still compute every cell. Reuse only for the same physical brick;
  an adjacent halo is not evidence of an available owner.
* **Bias:** instead of converting a truncated integer back to
  binary64, add 1.5 × 2^52 in round-to-nearest. At the eligible
  small coordinates the resulting double remains in the binade
  with spacing 1. Subtract the constant to recover the rounded
  integer and subtract its bit representation to recover the
  signed index. If x is smaller, decrement both. Use the same
  x minus integer-valued double as before, including −0 minus +0.

## Challenge

The [separate reference](../../reports/gate1-columns/address_probe.cpp)
uses floor, explicit owner and halo indexing, synthetic signed
8-bit values, two saturated bricks and missing entries. Compare the
exact field value, base pointer and three fractions across five
spacings, integer neighbors, signed zeros, negative subnormals,
small increments and excursions. All four builds agree on 800,000
queries each: 478,645 addressable, 225,006 fallbacks and 96,349
clamped. All 800,000 one-ULP mutations and 478,645 altered addresses
were caught in each arm. The checks also require the original
6,157,251 dynamic witnesses, reduced outputs, frozen work, separate
sparse and no-raw challenges. This is differential evidence, not
a proof for all compilers and inputs.

## Decision

Serial SDF replay only; forward then reverse arm order. Times in
seconds for the complete tape, ratios to contemporary R5L. Crowded
means ticks 36–65, not a subset selected from resulting timings.

| Arm | Times | Paired ratios | Crowded ratios |
|:--|:--|:--|:--|
| R5L | 3.773, 3.632 | 1, 1 | 1, 1 |
| Bias | 3.650, 3.765 | .967, 1.037 | .946, 1.014 |
| Cell | 3.758, 3.630 | .996, .999 | .988, 1.006 |
| Brick | 3.777, 3.936 | 1.001, 1.084 | 1.022, 1.083 |

**Keep R5L.** None clears 3% on both totals without a crowded
regression. Do not spend the preregistered parallel run on a
post-hoc selection. Small host differences are not general claims.

## Reproduce

Start with [R5L and R5A inputs](../../reports/gate1-columns/recover_join.sh)
in a fresh checkout. Keep the timing window isolated. [Receipt](../../reports/prp02/r7c-address.json).

~~~sh
set -eu
d=build/r7c; f=reports/gate1-columns/address_variants.py
python3 "$f" build "$d"
python3 "$f" check "$d"
python3 "$f" measure "$d"
python3 "$f" report "$d" > "$d/summary.json"
~~~
