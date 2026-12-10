# Cycle 5 Attempt 1: exact normal-admission test failure

Frozen engine: `530bad5fd1c7a5635b86a953eef522477921d9f2`.
This read-only diagnostic executes the static normal test cases without a
`World::step` call. It retains the original assertions except that it logs all
source-cone failures before returning failure. The `.cpp`, `.log`, and manifest
preserve the exact observation. No production source was changed.

## Failure

Only the archived tick-131 case fails the source-cone check. One raw optimized
witness appears under both body-pair orders:

- Source is original body 60, public fixture body 1.
- Optimized source patch family is 988, with origin `(0.4, 0, 0.4)`.
- Source witness is `(0.49863251857737056, 0, 0.4)`.
- Patch coordinates are `u = 0.98632518577370532`, `v = 0`.
- Separation is `-0.024170404112713095` m.
- Source outward direction is
  `(0.073123472695281105, -0.99582478257602058, -0.054643939722568882)`.
- The independent exposed-face scan gives mask **24**, directions `-Y, +Z`.
- Its squared cone score is **0.9916669975925787**, below
  `cos(5 degrees)^2 = 0.99240387650610407`.

The patch's face mask is 16 (`+Z`). All four corner masks happen to be 25
(`+X, -Y, +Z`). The current edge rule intersects the two endpoint direction
masks and therefore incorrectly includes `+X` at the open-edge witness. That
extra direction makes the engine's test accept the row.

## Why this is an engine bug

The two endpoint `+X` directions refer to different faces on different planes.
At the first endpoint an exposed face is at `x = 0.4`; at the other, another
face is at `x = 0.5`. Neither face contains the edge's open interior. Intersecting
direction masks preserves the shared direction while discarding this essential
plane identity.

The independent check correctly scans the actual exposed rectangles containing
the witness. Increasing its tolerance or weakening the five-degree threshold
would hide the incidence error. The offending raw row is absent from the final
reduced four-contact manifold, explaining why this test failure need not change
the particular captured tick's reduced supports.

## Proposed bounded correction

During the existing exposed-face build, collect incidence masks at each of the
four edge midpoints. Use a separate map from doubled lattice coordinates to
normal masks, so the surface sampling set does not change. Every exposed face
contributes only to its own edge midpoints. Store four exact edge masks on each
patch alongside its corner masks.

For an optimized point, use the face mask in the open face, the corresponding
exact edge mask in an open edge, and the exact corner mask at a corner. Do not
infer open-edge incidence from endpoint direction intersections. This change
belongs to the next physical candidate and requires root authorization before
implementation or execution.

The diagnostic completed the stack, common rotation, tick-329, tick-131, edge,
corner and reversed-pair cases. It reports exactly two failing appearances of
this one physical row, then exits 1. It is not a passing component result.

## Authorized Attempt 2 correction, before execution

The parent engineer authorized the incidence correction as part of Attempt 2.
The implementation adds a separate temporary edge-midpoint map to shape rebuild
and four stored edge masks to each patch. It does not insert the midpoint keys
into `unique_samples`, so the collision sampling set stays the same. Emission
uses the exact corner mask at corners, the exact edge mask in open edges, and
the original face mask in open faces. The five-degree tolerance, first-exit
fallback and stable patch IDs are unchanged.

The focused new test checks that the two relevant corner masks both contain
`+X`, while the open-edge mask equals independent exposed-face incidence **24**
and excludes `+X`. The existing archived static-pose checks are unchanged.

`CollisionShape::memoryBytes` already includes
`patches_.capacity() * sizeof(SurfacePatch)`, so it accounts for the new stored
fields automatically. A syntax-only compiler assertion verifies a 96-byte
`SurfacePatch` on this build platform. The incidence map is temporary shape-
construction storage and does not persist in the collision shape. Syntax-only
compilation and `git diff --check` passed. No Attempt 2 test or physics execution
occurred before the complete candidate was frozen by the parent engineer.
