# Gate 1: the limiting edge crossing was absent before selection

**The 97/133 contact patch was represented. Its limiting witness was
not.** At 133.0, occupied voxel (0,4,3) of body 97 and (0,0,3) of
body 133 had a unique crossed-edge minimum translation axis at
discovery: the local X direction of 97 crossed with the local Z direction
of 133. Neither source offered the two edge-interior support locations
for contact emission. The limiting voxel pair and axis family were the
same after integration and after both sweeps of each previously measured
projection. The numerical axis rotates with the bodies.

This is **not a reduction loss or a later switch of limiting pair** in
these samples. It is also not proof that this omission alone causes
energy gain. The bottom-five control has the gap without a worsening
overlap, and 97/133 at held-out 115.0 improves despite the gap.

## Evidence at six-slip 133.0

In body-local grid coordinates (mm), the independent support points
were (16.4261, 500, 400) and (0, 0, 387.4160). Both are strictly inside
exposed edges. Of 78 forward and 72 reverse source proposals, the
nearest to these points missed by 16.4261 and 12.5840 mm respectively.
These are Euclidean distances from the exact support points,
not penetration errors.

Of 118 admitted rows, 79 were distinct after exact aliases. Six raw
rows (four distinct) had both anchors in the closed limiting voxel boxes.
The deepest of those, feature 1080 at 1.458262 mm, survived selection.
The deepest row anywhere on the interface, feature 1326 at 1.513943 mm,
also survived. Neither represents the 1.614369 mm crossed-edge depth.
The gap thus predates the four-row support limit.

| Frozen pose | Independent SAT (mm) | All admitted anchors (mm) | Four retained anchors (mm) |
|---|---:|---:|---:|
| Discovery B | 1.614369 | 1.513943 | 1.513943 |
| Integrated I | 1.612505 | 1.513942 | 1.513942 |
| Native sweep 1 P | 1.614447 | 1.517337 | 1.517337 |
| Native sweep 2 Q | 1.616512 | 1.520186 | 1.520186 |
| Prior joint sweep 1 U | 1.648521 | 1.510453 | 1.510453 |
| Prior joint sweep 2 V | 1.674385 | 1.507839 | 1.507839 |

The anchor columns transform **only the discovery rows** and use the
original fixed normals and separation offsets. Omitted anchors were
measured, never applied. Across all ten samples and six poses each,
the deepest transported raw and selected depths matched exactly.
This does not establish that a different selection would give identical
forces. It identifies what the reducer could and could not have selected.

## Scope and controls

The specimens below were fixed before inspection. The last column is
the independent SAT change after the already rejected joint projection
versus the native projection on the same integrated pose.

| Inputs / pair | Discovery SAT (mm) | Discovery raw max (mm) | Joint minus native SAT (mm) |
|---|---:|---:|---:|
| Six slip 133.0 / 97–133 | 1.614369 | 1.513943 | +0.057873 |
| Six slip 137.2 / 97–133 | 1.675181 | 1.525576 | +0.002396 |
| Six slip 140.3 / 97–133 | 1.681744 | 1.515757 | +0.000484 |
| Six stock 133.0 / 97–133 | 1.614369 | 1.513943 | +0.056896 |
| Five stock 133.0 / 97–133 | 0.568256 | 0.525925 | 0 |
| Five slip 137.2 / 97–133 | 0.568255 | 0.525924 | 0 |
| Six stock 115.0 / 97–133 | 1.983229 | 1.768797 | −0.091201 |
| Five stock 115.0 / 97–133 | 0.250460 | 0.249779 | 0 |
| Six stock 115.0 / 169–205 | 0.649146 | 0.637187 | +0.568522 |
| Six slip 133.0 / 25–61 | 1.582144 | 1.582144 | −0.029610 |

The first nine have the same *type* of missing edge crossing, not
necessarily the same voxels. The 25/61 face-axis control locates an
exact emitted and retained witness (1322). Tick 115 is the preceding
experiment's holdout, not a new blind sample. Across 60 poses the
smallest gap to another occupied pair was 10.19 µm and the smallest
gap to another SAT axis was 0.1737 µm.

## Observation boundary

The standalone observer reuses the [unchanged offline calculation](gate1-joint-lift.md)
from `dde8dbc`. Only **after both sweeps on both branches finish**, it
reconstructs the original discovery pose and travel margin from the
frozen records. A single external `collide` call there exposes the raw
admitted list. A build-only source tap records every final proposed
sample at entry to `emit`, before projection or rejection. This does
not trace every internal descent probe or show why a particular search
ended where it did. The reducer's history affects selection only; its
new return value is ignored. The actual selected features, both local
anchors, normal and separation must match admitted rows exactly.

Independently enumerate occupied voxel pairs and the 15 box axes. On a
cross axis, intersect the two supporting lines in the plane perpendicular
to that axis. Check both points lie inside their edge segments, all three
neighboring cells around each edge are empty, and the difference of
the world points equals the oriented SAT depth (worst closure below
6.5e−16 m). Count a discovery witness only when both anchors belong to
the winning voxels and the support depth, orientation, tangential
alignment and signed row depth agree within 1e−12. These checks
classify observations only. No mid-solve query, new response law, new
trajectory, gate change or 216-body run. Strict Gate 1 remains failed.

## Reproduce

Use the [joint diagnostic's original records and build](gate1-joint-lift.md#reproduce).
From the repository root:

```sh
d=build/joint
f=reports/gate1-columns
python3 "$f/witness_copy.py" > "$d/witness.cpp"
python3 "$f/witness_copy.py" --sources > "$d/witness_sources.cpp"
c++ -I. -Iinclude -Itests -Isrc -Wall -Wextra -Wpedantic -O3 -DNDEBUG \
  -std=c++20 -ffp-contract=off "$d/witness.cpp" "$d/witness_sources.cpp" \
  "$d/libvoxics.a" -pthread -o "$d/witness"
OPENBLAS_NUM_THREADS=1 python3 "$f/witness_ledger.py" "$d/records" "$d/witness"
```

Optional `--detail "$d/witness.json"` writes proposals and all row
measurements to a new file. The driver checks the inherited reset and
worker receipts and the selected prior pair measurements. The source
tap reproduced the uninstrumented external candidate/pose records
exactly. Release and ASan/UBSan (leak detection disabled) matched
byte-for-byte. Summary SHA-256:
`11ac8cc20991bad9e864e56447d5e0faef90c773d1bede8150667cfa3ab1949a`.
Detail SHA-256:
`ef9fb24fb26e726531b3a01774919c5d34ab38f845df1ec9ad684543769ccc9a`.
