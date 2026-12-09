# Cycle 2: final floor-support audit

This is a read-only algebraic audit of the archived tick-40 geometry at engine
commit `95100aeb7142123f23e12d4de225908e1a2c4587`. It performs **zero World steps,
zero engine queries, and no engine edits**. It is not another gate candidate.
The input is [the frozen floor export](cycle2-remaining-failure-floor.json);
[the compact audit JSON](cycle2-floor-support-audit.json) records its hash and
all values below.

## Direct observations from the export

Body 26 intrudes into the finite floor footprint by **37.147117144 mm**.
Enumerating its occupied-voxel corners and applying its recorded rigid transform
gives the lowest point:

| Quantity | Value |
|---|---|
| Body-local corner | `(0.5, 0, 0.4)` m |
| World corner | `(1.1924007073115281, -0.037147117143759414, 3.270494672430142)` m |
| Floor top | `y = 0` m |
| Fresh candidates / retained contacts | `121 / 8` |
| Omitted normal groups | `0` |

The original surface-sample ID formula in `src/collision.cpp` uses doubled
lattice coordinates. This corner has coordinates `(10, 0, 8)` and strides
`11, 11`, giving `10 + 11*(0 + 11*8) = 978`. With the reverse-query bit set
(chunk source, floor target), the expected original feature ID is
**`9223372036854776786`**. That ID is **absent from the reduced manifold**.

The export contains only one retained normal exactly parallel to the floor
normal. Its separation is **positive: +1.871096240 mm**. The other retained
normals are oblique, including nearly horizontal directions.

## Every retained contact

The normal convention is B to A, with A the floor and B body 26. Negative
separation is the directional field-normal exit-ray length; it is not physical
vertical intrusion or Euclidean distance.

| Feature ID | Source body | World normal B to A | Separation (mm) |
|---|---:|---|---:|
| 7679688227403642168 | 0 | (-0.140327774, -0.865257787, 0.481286898) | -38.017774114 |
| 57554 | 0 | (-0.147401018, -0.839248214, 0.523388360) | -30.253019561 |
| 54066 | 0 | (0.147033779, -0.486408326, -0.861271158) | -14.574514983 |
| 8567586484787019963 | 0 | (-0.919877376, -0.392191806, -0.003346792) | -11.149492951 |
| 5812293388854091105 | 0 | (0.995366751, -0.096093345, 0.003331643) | -1.366663329 |
| 8575676846032299477 | 0 | (0.000056566, -0.067861700, 0.997694736) | -0.471127987 |
| 9223372036854776050 | 26 | (0.000000000, -1.000000000, 0.000000000) | 1.871096240 |
| 56680 | 0 | (-0.979492501, 0.048337050, -0.195596446) | -0.030868022 |

All eight target anchors in the input export lie on the exact voxel boundary
within numerical precision. The field-exit anchor repair is therefore not
contradicted by this particular manifold.

## What is established, and what is inferred

**Established:** the physical deepest corner is absent from the final eight
contacts; the only retained exactly vertical normal is separated; and the
omitted-normal-group counter is zero. Zero omitted groups does not certify
preservation of every important planar support point.

**Not directly observed:** this audit did not capture the pre-reduction candidate
list. The expected feature ID comes from the actual sample-ID formula and the
exported geometry. Its absence from the result alone does not prove the precise
stage at which it disappeared. No assertion here labels candidate admission or
reduction as the uniquely proven cause of the trajectory failure.

**Source-based hypothesis:** `reduceContacts` first selects the deepest contact
inside each of fourteen broad normal buckets, then projected support extrema.
It fills the global eight-contact cap across groups in rounds. Different
oblique and vertical directions can share a bucket; several other groups can
consume slots before all planar extrema are selected. Comparing directional
ray lengths across different normals also need not rank contacts by vertical
floor intrusion. This mechanism can explain support loss with no omitted
normal group, but its exact effect on this corner requires candidate provenance.

The next authorized investigation should trace this fixed fixture's candidate
admission, bucket assignments, selected extrema and per-row corrections. It
should determine whether the original corner enters the candidate list, why it
is or is not retained, and which later coupled update reopens floor penetration.
The present export does not establish that changing one reducer rule would
resolve the full pile, and it does not authorize another physical fix.
