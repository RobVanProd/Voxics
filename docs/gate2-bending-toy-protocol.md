# Frozen oracle: first planar toy bending link

This is an abstract game cell arrangement, not a real beam calculation.
The hinge rule compares **only the signed Z moment of downstream voxel
self-weight about an X-oriented connector**, by magnitude, against a toy
capacity. Coordinates are in cell lengths about the connector center,
each material is a normalized game mass weight, and gravity is in
normalized simulation acceleration units. There is no stress, modulus,
section strength, fatigue, load-sharing or real material calibration.

Before running the implementation, freeze this independent oracle:

- The held model has the same 27 anchored voxels, one consumable link and
  18 sibling-free downstream voxels in both matched cases. Three voxels
  occupy each of the six +X columns numbered 1 through 6 from the pivot.
  All columns are centered about the same Z coordinate as the pivot.
- Start with unit mass per cell: total downstream mass weight is 18 and
  the X first moment is **3×(1+2+3+4+5+6) = 63**. Doubling the mass of
  exactly one of the three-cell columns increases the total to **21**
  in both cases, without changing occupancy, link shape, gravity or capacity.
- In the short effective arm the doubled column is at X=1. Its signed
  Z moment under local downward unit gravity is **−66**; mean lever
  is **66/21** cell lengths. In the long effective arm the doubled
  column is at X=6: the signed moment is **−81**, mean lever **81/21**.
  Both total downward loads are **21**.
- At common abstract moment capacity **74**, the long arm opens at
  boundary 0 while the short arm stays intact. Equality at **81** holds
  for the long arm. Under **zero gravity**, the heavy mass distribution
  and first moment still exist but the force moment is **0**, so it
  holds at capacity 74. A half-gravity control at capacity 74 holds at
  **−40.5**. Mirroring the long arm about the pivot changes the sign
  to **+81** at the same mass/capacity, and therefore still opens.
- A release preserves the 27 original anchored cells and puts all
  18 detached packed cells into one native rigid body. Only the connector
  cell is consumed. Its independent birth X centroid is the pivot
  center (0.85) plus or minus (81/21)×0.1. Its birth Y centroid is
  0.40+0.65=1.05, independent of which column is doubled. For the first
  six world ticks use native semi-implicit free fall:
  y=y0−g×h²×n×(n+1)/2 with n elapsed substeps and substep size h.
- The plate must fall and naturally sleep on the test plane; sampled
  floor intrusion is under 25 mm. The final 60 of 220 native ticks
  maintain the exact same asleep pose. Every matched hold stays intact
  for 220 ticks. All cases must remain finite and repeat exactly after
  snapshot reset and with one and four configured workers.
- Invalid geometry or a nonzero transverse first moment (torsion) is
  refused before a World mutation. The older vertical weight test and
  stock World stepping must still pass unchanged. This is opt-in only.

This oracle discriminates a lever effect from both a total-weight
threshold and a geometry-specific cut. It is not broad Gate 2 qualification
and does not affect the frozen Gate 1 benchmark or default behavior.
