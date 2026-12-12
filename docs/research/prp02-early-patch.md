# PRP-02 R2B: moving the choice back one discovery changes the answer

**A useful intervention exists in a replay, not yet an engine rule.**
At tick 34, substep 3, [zero out of 816](prp02-last-patch.md)
four-point choices passed the actual occupied-cube overlap test in the
ten-body impact. Make the choice at **substep 2**, 1/240 s earlier,
and let the next discovery and solver work normally: **398 of 455**
end within 25 mm. Of the 36 choices that replace just one stock point,
**18 pass**. None of these changes requires taking a slot from an
already penetrating row.

## What changed

All rows admitted for this pair at 34.2 have a **positive sampled gap**.
This is not the same as positive physical clearance: the independent
occupied-box SAT already reports 0.507 mm of overlap. Stock retains the
closest point and three of the 15 other unique points in the same
near (≤5 mm), −Y class. Three contacts put impulse through this pair
within the cache margin at 34.1, but **no** 34.2 near point could reuse
any of those impulses. Both local anchor checks and normal agreement
are mandatory, even for identical feature IDs. No persistent support
was evicted in the 34.2 comparisons.

| Choice changed at | Fixture | ≤25 mm at 34.3 Q | Full compact scene range, mm |
|---|---|---:|---:|
| 34.2 | ten | 398 / 455 | 7.845609–27.109382 |
| 34.2 | five, no neighboring stack | 364 / 364 | 3.349616–24.107055 |
| 34.1 (exploratory) | ten | 3 / 10 | 7.845609–26.870541 |
| 34.1 (exploratory) | five | 165 / 165 | 3.439435–23.035045 |

The later **automatic** discovery is the important part. In 394 of
455 ten-body trials, a loaded point at 34.3 now reaches the other half
of body 137 (local Z > 0.25 m); all 394 pass. Where it does not, only
4 of 61 pass. All 455 final patches contain no positive-gap row.
The far side has become ordinary penetrating contact, not a distant
speculative reaction. This is association, not yet an online detector.

### A one-point example chosen after the fact

Measure footprint as the smaller of the two support hulls in each
body's local XZ plane. This does **not** substitute for the stock
history matcher's world-space area check.

| At 34.2 | Stock | Widest passing footprint |
|---|---:|---:|
| Different feature | 474 | 9223372036854776292 |
| Footprint, cm² | 95.958100 | 95.243842 |
| Largest **loaded** Z position on 137 at 34.3, mm | 150 | 450 |
| Free one-step prediction from 34.2 Q, mm | 27.192910 | 29.571180 |
| Observed 137/173 at 34.3 Q, mm | 26.870541 | 5.693777 |
| Largest overlap in the ten, mm | 26.870541 | 7.845609 (131/167) |

The larger forecast accompanies the **better** outcome. In fact all
455 unimpulsed forecasts exceed 25 mm. Minimizing extrapolated overlap
would miss the role of the subsequent contact response. Do not select a
point by the future, the trial IDs or this result table. We need a
causal physical discriminator, a test on held-out geometry, and then
a live replay before calling this a fix.

## Validation and limitations

* Same [frozen inputs](prp02-last-patch.md#reproduction) and detached
  solver as R2, including all surrounding rows and both position sweeps.
  At the chosen discovery, retain the nearest and three others without
  letting lower-priority points displace nearer classes. Keep *all*
  near points when fewer than four are near and fill from the far class.
  This is deliberately more permissive than the stock area heuristic.
* Copy the real just-solved cache for every row within the base margin
  into a reset instance of the same compact fixture. Feed the detached
  endpoint forward into the stock solver. It calls World::step once with
  read-only impulse and pose taps. Use the first one (or two) of its
  four substeps only; discard the rest. This is not a resumed tick clock,
  hash, sleep or benchmark trial. Bodies are awake, restitution is zero,
  and all accepted stock continuations must match **every body's** pose
  and velocities, every feature, gap, both anchors, normal and tangent
  impulses, and the final occupied maximum exactly.
* Reject any CCD failure, unplanned refresh, activation change or motion
  outside the hard limit. The diagnostic path/discovery allocation can
  still be exceeded: maximum ratio 1.450 for the ten at 34.2, also
  present with the stock selection. This screen does not prove swept
  coverage, absence of tunneling or the later behavior of the pile.
* Only **after** stepping, use the independent occupied-cube observer for
  the whole compact scene. Recompute 137/173 for every answer with a
  separate NumPy SAT; check extrema and examples by explicit vertex
  projection. No observer output is available to the solve.
* One recorded state per comparison. Changing earlier inputs can alter
  this event or remove it entirely. No 216-body candidate, timing,
  full-building performance or stability claim.

## Reproduction

After [R2](prp02-last-patch.md#reproduction), same toolchain and stock.

```sh
d=build/peak; f=reports/gate1-columns
python3 "$f/patch_forward.py" world > "$d/forward_world.cpp"
python3 "$f/patch_forward.py" driver > "$d/forward_driver.cpp"
c++ -I. -Iinclude -Itests -Isrc -I"$d" -I"$f" -Wall -Wextra -Wpedantic \
  -O3 -DNDEBUG -std=c++20 -ffp-contract=off "$d/forward_world.cpp" \
  "$d/forward_driver.cpp" "$d/libvoxics.a" -pthread -o "$d/forward"
for s in 2 1; do
  OPENBLAS_NUM_THREADS=1 python3 "$f/patch_forward_sets.py" "$d/probe" \
    "$d/forward" "$d/detail.json" --substep "$s" > "$d/forward$s.json"
  sha256sum "$d/forward$s.json"
done
```

* [34.2](../../reports/prp02/forward2.json) SHA-256
  `ac98373b3c07958b4a9d6c8da304879ab046c66572e21b805dff162ba170f6cc`.
* [34.1](../../reports/prp02/forward1.json) SHA-256
  `367075db995f11048c4d2e4a90e0c70ff29a849779ebed71063e3b75d47d65b7`.

Each JSON includes full ordered-receipt digests and maps compact indices
to original body IDs. Source generators reject unreviewed changes.
