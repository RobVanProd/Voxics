# PRP-02 R0: a warning is not an impulse

**Strict Gate 1 fails on stock.** There *is* a warning on 137/173 before
the bad step, but using it to apply an impulse early is not justified.
At 34.2 the unselected feature with the largest two-step linear forecast
would reach **27.413 mm** after two unchanged steps. In the actual first
step it remains **0.716 mm apart**, with terminal normal speed **0.124 m/s
above** its allowed closing target. The next discovery gets another
chance. This distinguishes losing a forecast from needing an immediate
new impulse.

At 34.3, the incoming edge sweeps into the opposite side as the retained
four points on the already penetrating side respond. A second implementation
using explicit cube corners confirms the occupied-voxel overlap. This is
neither just a post-solve position correction nor a tick-end rounding error.
The [previous proof](gate1-peak-bound.md) concerned five speed targets,
**not** the 25 mm criterion. The frozen velocities and extrapolations below
also do not prove a different allowed response could not help.

## What a causal predictor could see

Four-substep stock, zero-based substeps, mm. B is discovery. G is after
uniform gravity, before any impulse. G+h and G+2h integrate the G twist
unchanged. Those forecasts deliberately ignore later impulses and
position corrections. The last column is the observed integration I and
end of the two position sweeps Q, **not** a forecast.

| Case | Step | B | G+h | G+2h | I → Q |
|---|---|---:|---:|---:|---:|
| Ten, 137/173 | 34.1 | −2.640 | 21.072 | 44.786 | 0.485 → 0.507 |
| | 34.2 | 0.507 | 3.315 | **28.761** | −0.184 → 0.130 |
| | 34.3 | 0.130 | **27.193** | 54.799 | 26.954 → **26.871** |
| Five, same IDs without neighbor | 34.1 | −5.847 | 17.054 | 39.956 | 0.634 → 0.657 |
| | 34.2 | 0.657 | 7.466 | 22.280 | −0.200 → 0.322 |
| | 34.3 | 0.322 | **25.576** | 54.231 | 22.291 → 22.103 |
| Ten, neighbor 131/167 | 34.1 | −11.041 | 13.685 | 38.400 | 0.461 → 0.461 |
| | 34.2 | 0.461 | 17.594 | **38.279** | 13.164 → 13.161 |
| | 34.3 | 13.161 | **33.366** | 53.077 | 13.191 → 7.846 |

A negative SAT score certifies separation, not Euclidean distance.
At .1 the two-step alarm fires in every case. At .2 it distinguishes the
five from the ten but incorrectly flags the neighboring pair. At .3 the
one-step forecast flags both controls. In particular, a large forecast
does not establish a failure or validate a response. No claim of an
out-of-sample error bound: just two compact replays, one neighboring
control in the first, and predictions restricted to one and two substeps.

For the original pair, compare the largest candidate linear depth
`−separation − t·relative_normal_speed` to that of selected rows.
This is an existing-anchor calculation, not exact swept geometry:

| Ten, G input | All / kept at h, mm | All / kept at 2h, mm |
|---|---:|---:|
| 34.1 | 20.009 / 20.009 | 43.890 / 43.890 |
| 34.2 | 3.388 / 3.388 | 27.413 / 9.001 |
| 34.3 | 25.386 / 2.773 | 51.564 / 5.544 |

At .2 all 141 admitted candidates have positive gap, yet independent SAT
is already +0.507 mm; the smallest row gap is 1.050 mm. The largest 2h
projection, chosen at G **without consulting the future**, is feature
1326 (26.257 mm gap, −6.440 m/s). The same feature wins that statistic
in the five, but at only 22.332 mm. At .3 the largest h predictor in the
ten is a *different* feature, 9223372036854776544, also unselected. Its
post-solve normal speed misses the target by 5.977 m/s. It reaches
24.613 mm under exact anchor transport to I, still short of the
occupied-cell 26.954 mm. See [original attribution](gate1-peak-attribution.md)
for priority, the incident rows and the pre-solve travel budget excursions
at .1. The .2 and .3 ten-body paths fit their recorded budgets.

## Is that a real crossing?

For each actual post-impulse V, interpolate only the native integration to I:
linear center motion and constant space-angular velocity over h = 1/240 s.
The final pose matches the native COM and quaternion within 1e−12. Treat
position sweeps P and Q separately as numerical commits; there is no
invented physical interval between I and Q.

At a sample, freeze each occupied pair's minimizing SAT direction in
world space. While the two boxes overlap, their shortest translational
escape (the minimum supporting-plane distance of the box Minkowski
difference) cannot exceed escape along this fixed direction. The fixed
projected supports change at most at the rate
`|vA−vB| + radiusA·|ωA| + radiusB·|ωB|`, where radii bound all occupied
corners from their COMs. A negative upper bound certifies separation.
Take the maximum over all occupied pairs, multiply the rate by half the
interval duration, add the midpoint score and a 1e−10 m roundoff allowance.
Subdivide to bound the maximum **positive** overlap within 0.05 mm and
refine intervals possibly containing the first breach. This numerical
enclosure is not directed-rounding interval arithmetic.

* At 34.0–.2 even the upper bound for 137/173 stays below **0.557 mm**
  in the ten, **0.705 mm** in the five. There is no hidden 25 mm
  crossing to repair earlier on these paths.
* At 34.3, 137/173 first exceeds 25 mm between fractions 0.929077 and
  0.929093 of the integration (3.87115–3.87122 ms). Maximum is in
  [26.9540, 26.9936] mm. The five stays below 22.336 mm and the neighbor
  below 13.242 mm throughout its recorded tick-34 integrations.
* A second implementation rotates all eight corners of every occupied
  voxel, builds axes from their world edges, and projects vertex intervals.
  It matches all 48 B/I/P/Q scores within 1e−12 m. Known +26, +24 and
  −2 mm aligned examples pass and the deliberate zero-spin endpoint is
  rejected. No future or raw geometry feeds back into the stepping code.

## Time-step sensitivity, not a proposal to change the gate

An extended version of the existing reduced observer uses ordinary
`WorldConfig`, changing only the subdivision count. The same outer
1/60 s tick means more substeps also mean more discoveries and iterations
**per physical second**. Replays begin at the drop, not an altered pose.
These are one-worker diagnostics with exact reset and replay. They do
not establish convergence or isolate which operation caused the change.

| Substeps | Ten / five peak SAT over 60 ticks, mm | Six / lower five / peer: first persistent sleep tick through 360 |
|---:|---:|---:|
| **4 (reference)** | **26.871 / 22.103** | **none / 141 / 256** |
| 8 | 6.103 / 2.393 | 238 / none / 226 |
| 16 | 4.132 / 2.005 | 350 / 212 / 239 |
| 32 | 1.293 / 0.863 | none / none / 240 |

The overlap decreases; sleep is nonmonotone. Even the five that had
passed at four subdivisions fails at eight and 32. The maximum in the
ten also moves to different pairs at 16 and 32. Do **not** increase
substeps as a substitute for understanding the response. The four-step
reference and all original acceptance limits are unchanged.

## Reproduction

Stock `2efb552298e55cdf87c5720f8a5f36754975e5ef`, GCC 14.2, Python 3.12,
NumPy 2.3.5. Use the [existing build](gate1-peak-attribution.md#reproduce-from-the-repository-root)
to obtain the probe and geometry executables, then:

```sh
d=build/peak; f=reports/gate1-columns
export OPENBLAS_NUM_THREADS=1
python3 "$f/peak_ledger.py" "$d/probe" "$d/geometry" --detail "$d/detail.json" > "$d/summary.json"
python3 "$f/peak_bound.py" "$d/probe" "$d/geometry" > "$d/bound.json"
python3 "$f/peak_lead.py" "$d/probe" "$d/geometry" "$d/detail.json" > "$d/lead.json"
python3 "$f/refine_observe.py" > "$d/refine.cpp"
c++ -I. -Iinclude -Itests -Isrc -Ireports/gate1-columns -O3 -DNDEBUG -std=c++20 -ffp-contract=off \
  "$d/refine.cpp" "$d/libvoxics.a" -pthread -o "$d/refine"
python3 "$f/refine.py" "$d/refine" > "$d/refine.json"
sha256sum "$d"/{summary,detail,bound,lead,refine}.json
```

`detail.json` must be a new path. Earlier summary, detail and bound hashes
match the [published stock](gate1-peak-bound.md). The two new receipts
contain individual predictions, interval bounds and the 20 fine-step
trace digests; no large raw traces are needed.

* [Lead](../../reports/prp02/lead.json) SHA-256 `034378444ddc6670c846a21f8ed32c0d4590ffdb408d6e33e3cf233c82ac1491`
* [Refinement](../../reports/prp02/refine.json) SHA-256 `64fa0051ee0cb65ab9b0bb1c2af9dadd568cffab6ee72380feefc5d9c87b24cb`
