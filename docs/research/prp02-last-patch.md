# PRP-02 R2: 0 of 816 last-substep four-point choices passed

The [previous proof](gate1-peak-bound.md) left a practical question open:
even if the velocity targets are impossible, could a different set of
retained anchors still keep the actual occupied cubes within **25 mm**?

**Not for the final 137/173 patch under the stock solver.** At tick 34,
substep 3, the ten-body replay supplied 19 distinct penetrating geometries
in the same normal bucket. Fix the deepest one; choose any three of the
other 18. Even the best of all 816 combinations ends at 26.592426 mm.
Retain both stock points carrying positive normal impulse as well, and
the best of 16 choices is 26.869778 mm. This is a detached exhaustive
test, not a change to the engine.

| Same input through 34.3 discovery | Choices | ≤25 mm | Min–max occupied overlap, mm |
|---|---:|---:|---:|
| Ten, original | 1 | 0 | 26.870541 |
| Ten, any other three including the original choice | 816 | **0** | 26.592426–27.824660 |
| Ten, also keep both loaded points | 16 | 0 | 26.869778–26.888183 |
| Five, original | 1 | 1 | 22.103457 |
| Five, deepest plus any three of nine | 84 | 80 | 21.598238–25.638116 |
| Five, also keep both loaded points | 7 | 7 | 21.879208–22.126841 |

The four failing five-body choices are a useful negative control: the
easier fixture is not immune to a bad reduction. All 900 answers have the
same 137/173 pair as the largest occupied overlap. The impulse-bearing
points used to partition this table are known **after** solving stock;
they are a diagnostic only, not a proposed selector.

## What was actually enumerated

* No new geometry queries in any solver, no step of an alternative World.
  First obtain the [pinned traces and raw admitted contacts](gate1-peak-attribution.md).
  Merge exact geometric aliases using the smallest feature ID. Keep all
  other pairs' original rows and warm starts. Discard the stock final
  patch and rehydrate each hypothetical set against the **actual
  immediately previous cache**. Do not reuse a later reaction.
* Use the unchanged cache matcher, four velocity sweeps including all
  neighboring bodies, full COM and angular-momentum integration, and two
  position sweeps. The table comes from the independent occupied-voxel
  SAT observer at the resulting Q pose. No selection used that score.
  There is deliberately no area or persistence preference here: enumerate
  a superset of four-row choices subject to strict penetrating priority
  and deepest-point retention.
* The first, native selection must reproduce **every** contact tangent
  and normal impulse, every body's post-solve velocity, integrated state
  and both corrected states exactly. The independent [corner projection
  checker](../../reports/gate1-columns/peak_lead.py) separately validates
  stock and both extrema in each class. No trial exceeded the hard
  motion or position cap or required island rescaling. No 137/173 row
  triggered a position correction in any trial. The **diagnostic**
  per-body discovery allocation is not the hard travel cap. At least
  one other body exceeded it in the ten (stock maximum ratio 1.14737,
  same maximum across all trials); the five stayed below 0.941.
* Scope: same discovery, four rows, stable feature ordering, current
  friction/normal algorithm, other contact choices fixed. No impossibility
  claim for earlier changes, other solvers, different geometry, arbitrary
  reordering or fewer rows. This is not a 216-body qualification.

**Decision:** do not spend a measured revision on a better last-patch
tie-break. The useful next test is sensitivity to a physically admissible
change **one discovery earlier**, with the ordinary next discovery free
to change in response. The [earlier alarm](prp02-swept-lead.md) alone
is not enough evidence to apply an off-manifold impulse.

## Reproduction

From the [R0 build and detail receipt](prp02-swept-lead.md#reproduction),
stock `2efb552298e55cdf87c5720f8a5f36754975e5ef`:

```sh
d=build/peak; f=reports/gate1-columns
python3 "$f/patch_math.py" > "$d/patch_math.hpp"
c++ -I. -Iinclude -Itests -Isrc -I"$d" -Wall -Wextra -Wpedantic -O3 \
  -DNDEBUG -std=c++20 -ffp-contract=off "$f/patch_sets.cpp" \
  "$d/libvoxics.a" -pthread -o "$d/patch_sets"
OPENBLAS_NUM_THREADS=1 python3 "$f/patch_sets.py" "$d/probe" \
  "$d/patch_sets" "$d/detail.json" > "$d/sets.json"
sha256sum "$d/sets.json"
```

[Summary and extrema](../../reports/prp02/sets.json) SHA-256
`b11351b5b8fa2ec22bef6a02b6c326d9799d981bbb02b4daef854bb04017bcf4`.
Per-case hashes cover the entire ordered outputs. GCC 14.2 Release and
an ASan/UBSan build of the detached C++ calculator (`-O1 -g`, leak
detection off; same Release stock library) produced identical JSON.
