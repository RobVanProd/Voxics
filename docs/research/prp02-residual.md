# R5G: which costs survived the arithmetic changes?

[Raw receipt](../../reports/prp02/r5g-residual.json) ·
[Generic R5C control](prp02-arithmetic.md)

The independent target of comparison is the ordered R5C per-frame work
record. Rebuild the exact generic collision and manifold copies. Recheck
all raw and reduced witnesses, including identity and one-ULP fault
injection. Compare recorded work totals on every tick on each additional
run. Use one worker and a forward/reverse sequence without concurrent
benchmarks. A separate untimed traversal collects geometry predicates.
No altered result updates a World.

## Residual SDF time

| Instrumentation | Total s | Samples s | Patches s | Reduction s | Inside projection s |
|:--|--:|--:|--:|--:|--:|
| No nested clocks | 5.377 / 5.218 | | | | |
| Sections | 5.137 / 5.138 | 1.783 / 1.775 | 2.354 / 2.351 | 0.968 / 0.979 | |
| Sections + inside | 5.306 / 5.392 | 1.897 / 1.937 | 2.393 / 2.433 | 0.984 / 0.991 | 1.487 / 1.513 |

These are totals for the frozen SDF calls only. Projection is **nested**
in samples and patches, not additive. Its measured share is 28.0–28.1%.
Adding a clock around each of the 3.34 million negative final projections
increased the section total by 0.169–0.255 s. Even charging that whole
difference against the nested estimate leaves a plausible ~1.26 s,
but not a lower bound. Build layout and shared-host variation matter:
section instrumentation alone came out faster than the plain binary.
The plain R5G binary is byte-identical to the R5C generic control.
The projection cost warrants a targeted experiment alongside patch math
and reduction. None of these figures is a live eight-worker speedup.

## Geometry census

Of 3,335,287 penetrating final projections:

* All 3,335,287 reached the verification trace; 3,335,209 selected
  an exactly axial final normal, but only 999,839 matched the original
  ray in all three binary64 words. Do **not** assume axis-aligned inputs.
* 3,335,029 original rays took just two projection probes; every
  verification ray did too. A probe pair is the snapped crossing and
  an interior point of the following open interval. The emitted
  witness is still checked separately. Bypassing either sign check
  on the basis of their measured frequency is not justified.
* 3,101,703 had exactly **one** grid plane intersecting the projection
  ball. Count adjacent planes by axis plus one extra on either side;
  a more distant plane can only enter after the adjacent one. This
  is a census, not a fast-path proof or a claim that one **tile** was
  tested. In fact, none tested a single tile. The original search
  includes tangential neighbors beyond the projected point and rejects
  them by distance.

## Reproduce

Start with [R5C's generic combined replay](prp02-arithmetic.md#reproduction)
and its frozen tape. In an empty output location:

```bash
set -eu
f=reports/gate1-columns; d=build/r5g
python3 "$f/pair_residual.py" build "$d"
for mode in all sections inside census; do
    "$d/$mode/run" build/r5/export raw > "$d/$mode/raw.out"
done
python3 "$f/pair_residual.py" measure "$d"
python3 "$f/pair_residual.py" summary "$d" > "$d/results.json"
```
