# PRP-02 R2C: the successful swap does not survive an order challenge

Changing **no points at all** and permuting the four current contacts
at 34.2 keeps the ten-body peak within 25 mm in **19/24** orders.
The most promising one-point swap passes in **18/24**. An easier
five-body case that passes with the standard order fails under three
permutations of its own unchanged geometry. This is not evidence to
adopt a lucky feature ordering. It invalidates the inference that the
new point by itself fixes the response.

## Fixed geometry choices, no future values

Use the [same two recorded 34.2 states](prp02-early-patch.md). Demand
a full four-point near speculative patch, no reusable positive-normal
support, the mandatory closest point, full priority and the stock
projected area-loss bound. For the single −Y bucket use A's projected
world XZ hull and compare the area loss to `perimeter × 5 mm + π(5 mm)²`.
The ten starts at 95.942825 cm² and permits up to 30.321939 cm² loss.
Of 455 combinations, 13 remain, including stock and seven possible
single replacements. The five permits 33 of 364, 18 including stock
when limited to one change. This is the **area** predicate, not an
assertion that the stock cache-history policy would select these sets.

At discovery, for normal closing speed c, gap d, step h and inverse
effective mass K, rank by the following, stable tie-breaks by maximum
two-body coverage then minimum feature IDs:

* least sum of gaps;
* earliest arrivals, sum of min(1, d/(hc)) with 1 for c ≤ 0;
* greatest sum of speculative speed violation `r=max(0,c−d/h)`;
* greatest sum of **isolated** normal effort proxies `r²/(2K)`;
* widest smaller projected hull of A and B.

These are diagnostic comparisons, not solution or work bounds. In
particular the impulse estimates ignore all cross-coupling. For both
dynamic bodies the common gravity increment cancels. No future gap,
observed impulse, body ID or next-step answer determines the selection.
The two records are known, not held-out tests.

| Ten, allowed replacements | Stable order 34.3 Q max, mm | Over all 24 orders, mm | ≤25 mm |
|---|---:|---:|---:|
| Stock; also widest two-body | 26.870541 | 7.845609–26.870541 | 19 |
| Gap / arrival / violation, one | 7.845609 | 7.845609–27.898046 | 18 |
| Gap / arrival / violation, any | 7.845609 | 7.845609–27.892572 | 19 |
| Effort, one or any | 26.819635 | 7.845609–26.819635 | 20 |

All three distinct five-body sets pass **21/24**; ranges and individual
choices are [recorded here](../../reports/prp02/selectors.json).
Each test uses a single permutation for all four detached velocity
and both positional sweeps, not a different order per sweep. Other
pairs and current feature identities stay fixed. The next discovery
and its cache use the unmodified stock order. Every unpermuted answer
must exactly reproduce the separate [R2B](prp02-early-patch.md)
calculator, including anchors, poses and depth checks. Ordered receipts
include a different chain of native solver responses, not precomputed
future interventions. Supports are matched as before. There is no
production setting, changed gate, timing or unmodified-pile result.

**Decision:** reject footprint tie-breaking as the primary explanation
and do not spend an engine attempt on this swap. A change that improves
an actual contact residual independently of future outcomes, rather than
the identity of the last point seen by the solver, has a better rationale.
Test that separate idea first. The implicated rotational closure and the
different six-body residual problem may or may not share a correction.

## Reproduction

After [R2B](prp02-early-patch.md#reproduction), same toolchain. Do not
overwrite the stable calculator's math header.

```sh
d=build/peak; f=reports/gate1-columns; mkdir -p "$d/order"
python3 "$f/patch_order.py" < "$d/patch_math.hpp" > "$d/order/patch_math.hpp"
cp "$d/forward_driver.cpp" "$d/order/"
c++ -I. -Iinclude -Itests -Isrc -I"$d/order" -I"$f" -Wall -Wextra -Wpedantic \
  -O3 -DNDEBUG -std=c++20 -ffp-contract=off "$d/forward_world.cpp" \
  "$d/order/forward_driver.cpp" "$d/libvoxics.a" -pthread -o "$d/order/forward"
OPENBLAS_NUM_THREADS=1 python3 "$f/early_selector.py" "$d/probe" "$d/forward" \
  "$d/order/forward" "$d/detail.json" > "$d/selectors.json"
sha256sum "$d/selectors.json"
```

SHA-256 `6b6b23ecdadb4805dceac9b2cc8f2ba2ba6a1b27d06d94f0ebffa5841382a36b`.
