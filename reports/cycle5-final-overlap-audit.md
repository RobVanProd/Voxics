# Cycle 5 final remaining overlap: frozen static reproduction

**Gate 1 still fails.** This report reproduces the final peak geometry; it does
not qualify the gate or propose a fourth physical candidate. All three Cycle 5
candidates are exhausted. Engine source remains
`2b21edcf97fcdddf23c7404e686efdb93a9fd7fd`.

## Exact reproduction

The minimal source is `reports/cycle5-final-overlap-repro.cpp`. It embeds the
recorded occupied voxel quadruples and hexadecimal binary64 body state. It
checks the reconstructed grid transforms bit for bit. It creates isolated Body
values, never constructs or steps a World, and applies no collision response.
The original impulse cache and surrounding bodies are absent.

| Observation | Recorded peak | Static reproduction | Fresh retained depth |
|---|---:|---:|---:|
| Tick 34, bodies 137/173, maximum occupied-cube SAT | 26.870541008 mm | 26.870541008 mm | 23.735771410 mm |
| Tick 35, floor/body 26, occupied-corner intrusion | 6.022347431 mm | 6.022347431 mm | 6.022347431 mm |

Both independent geometry errors are exactly zero in binary64. The SAT case
tests all 110 × 113 = 12,430 occupied cube pairs, with 65 positive overlaps.
Its worst voxel pair is body 137 voxel **(3,4,4)** against body 173 voxel
**(3,0,4)**. The floor case tests all 864 occupied-cube corners of body 26.

The deepest SAT separation axis is index 8 in the 3+3+9-axis oracle: the cross
product of body 137's local X edge and body 173's local Z edge. Its normalised
world direction is approximately
`(0.017653926, -0.999842898, 0.001586619)`. Thus the worst pair's limiting axis
is an edge–edge axis, not either body's face normal.

## Fresh SDF contacts and admission

The static query uses the explicit **5 mm base margin**, no historical cache,
and the unchanged frozen narrowphase. It produces 125 admitted raw candidates
and six retained contacts:

| Normal bucket | Raw candidates | Retained contacts | Deepest raw | Deepest retained |
|---|---:|---:|---:|---:|
| Downward, bucket 3 | 119 | 4 | 23.735771410 mm | 23.735771410 mm |
| Approximately +Z, bucket 4 | 6 | 2 | 18.501155219 mm | 18.501155219 mm |

Both penetrating bucket minima and the global minimum survive exactly. No
normal group is omitted. The deepest row is source body 137 feature 1206,
at local `(0.35, 0.5, 0.45)`, with normal approximately
`(-0.022368393, -0.999749691, -0.000459243)`.

Admission explicitly rejects 18 penetrating and five speculative candidates.
There are zero compatible-exit recoveries, failed recoveries, invalid
gradients, saturated queries, outside-band queries or projection failures.
Every admitted row passes the independently reconstructed incident-face cone:
the minimum squared cone score is **0.996708720**, above the required
`cos(5 degrees)^2 = 0.992403877`.

The two retained lateral rows correspond to actual source incident directions
at the irregular chunks' exposed corners. Their incident masks are 37
(`+X,+Y,-Z`) and 25 (`+X,-Y,+Z`); their cone scores are approximately 1.0 and
0.998522. This static pose does not show the earlier flat-stack wrong-facing
normal-admission bug. Incident-direction cones at nonconvex features remain
an approximation; this check is not a general common-normal contact proof.

The largest absolute retained target-anchor field residual is
`1.79e-17 m`, consistent with the reconstructed zero surface.

## What the 3.134770 mm gap means

The independent SAT peak exceeds the deepest fresh SDF row by
**3.134769598 mm**. The admitted raw pool already has that same deepest value;
manifold reduction did not create this gap by evicting a deeper candidate.

As an additional static check, the audit computes the point's Euclidean
distance to exposed voxel-face rectangles without using any SDF value. This
point-distance calculation reads the frozen shape's exposed face coordinates;
it is independent of SDF interpolation/projection, but not an independent test
of face extraction. The SAT oracle, in contrast, reads occupied cubes directly.

For all 65 penetrating surface samples in both directions, the nearest SDF
distance equals that exposed-face point distance exactly. Across all 125
admitted rows, their difference is at most `2.23e-17 m`. The smallest sample
distances are 23.735771410 mm for body 137 querying 173 and 23.442450088 mm in
the reverse direction. Therefore this capture does **not** show another SDF
boundary-alignment or quantisation offset at the examined witnesses.

The difference is consistent with the distinct geometry being measured:
occupied-cube SAT gives a pairwise translation depth, while this narrowphase
retains sampled/optimised point-to-surface distances. An edge–edge SAT depth
is not bounded by the largest of those finite point distances. For example,
one exposed corner of the worst body-137 voxel lies 23.812570 mm above the
opposing bottom face, but its nearest exit is a side face only 8.293402 mm
away. That side normal fails the source cone, so the narrowphase cannot simply
use it as a vertical support constraint.

This is a **difference between the finite point-constraint representation and
the SAT metric**. By itself it does not prove that a particular necessary
response row is absent, or that increasing the contact cap or preserving
another existing bucket minimum would remove the peak. It is not sufficient to identify the dynamic
cause of the failed tick. The pose still contains a fresh valid SDF penetration
of 23.735771 mm, well above the solver's 1.5 mm slop. The saved pose does not
include the preceding discoveries, impulses, shared-body corrections or
surrounding island. It cannot tell whether the feature appeared after the
last discovery, whether previous rows remained adequate during motion, or how
the coupled island responded. The 3.134770 mm discrepancy must not be presented
as the sole cause of the complete pile's failed overlap or settling criteria.

The analytical floor path reproduces its deepest occupied corner exactly and
retains it among four contacts. The remaining floor intrusion in this capture
is not another missing-deepest-corner admission/reduction failure.

## Reproduction and provenance

Build after building the frozen engine objects:

```bash
g++ -Iinclude -Itests -O3 -DNDEBUG -std=c++20 -ffp-contract=off \
    reports/cycle5-final-overlap-repro.cpp \
    build/brickmap.o build/collision.o build/manifold.o build/plane.o build/world.o \
    -o build/cycle5_final_overlap_repro
./build/cycle5_final_overlap_repro
```

Exit zero means **the archived geometry was reproduced**, not that Gate 1
passed. The log states `gate_qualification=not_evaluated`.

- `cycle5-final-overlap-repro.cpp`, `.log`, `-build.log`, `.manifest.json`:
  standalone exact SAT/floor reproduction and source/object/binary/input hashes.
- `cycle5-final-overlap-audit.cpp`, `.json`, `.log`, `-build.log`, `.manifest.json`:
  all raw and retained rows, bucket minima, normal checks, sample distances and
  worst-voxel corners, with matching provenance.
- Input snapshots: `cycle5-attempt3-gate1-peak-sat.json` and
  `cycle5-attempt3-gate1-peak-floor.json`.

Both diagnostic executables compiled without warnings and exited zero. They
ran zero simulation steps and made no engine changes or alternative physical
responses. No diagnostic timing is used as a physics-performance claim.
