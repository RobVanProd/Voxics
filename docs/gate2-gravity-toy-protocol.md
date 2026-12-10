# Frozen acceptance: first synthetic Gate 2 gravity-link proof

This is a small, isolated game-mechanics contract, not structural design or
material calibration. A bounded, explicitly marked hanging neck voxel
carries only the abstract weight of its uniquely separated downstream
island. Capacity is a dimensionless authoring parameter. A break is a
native static-to-dynamic split at the current fixed-tick boundary, with
the single marked connector voxel consumed. Ordinary World stepping is
unchanged unless this lab controller is explicitly called.

Before running the new implementation, freeze this independent oracle:

- Shared fixture: 18 anchored cells, one connector, and a suspended
  mass of 33 occupied cells: a 4×2×4 payload and one extra neck cell below
  the connector. Exactly four payload cells have twice the normalized
  unit mass; the other 29 suspended cells have unit mass.
- The independently counted downstream mass is **29 + 4×2 = 37**.
  The connector's sacrificial cell is not charged to downstream load.
  With gravity magnitude 1 in synthetic units, load is **37**; with
  magnitude 0, load is **0**.
- For identical occupied geometry: strength **36** under unit gravity
  fails at the first controller evaluation, strength **37** holds at
  equality, and strength **38** holds. The same strength-36 fixture
  under zero gravity holds. A normalization check at half gravity
  expects **18.5**, so strength 36 holds there too.
- In the failure, the same body ID and exactly the original 18 rooted
  cells remain fixed. Exactly the independently counted 33 packed
  cells enter a distinct native rigid body, with gravity as its only
  launch cause. For the first six native ticks its no-contact
  semi-implicit position is y0 + g*h²*n*(n+1)/2, with substep size h
  and n elapsed substeps. Independently counted starting centroid is
  0.45 + (20×0.25 + 16×0.35 + 1×0.45)/37.
- The new body must settle on the actual test plane without discarding
  cells, retain exact pose and sleep for the last 60 of 220 world ticks,
  and have sampled floor intrusion under 25 mm. Holds keep the rooted
  body unchanged and do not create rubble. Every supported case must
  be finite and repeat exactly after reset and at 1 vs 4 workers.
- Multiple independent eligible links share a deterministic policy:
  highest utilization first, one opening per step; equal utilization
  uses the existing canonical (z,y,x) cell order. For two identical
  37-unit payloads at strengths 36 and 35, open the 35 link first even
  if the input lists it last. With both at 36, open the lower-x cell
  first in this same-z/same-y fixture. Once detached, never fracture the
  already dynamic part through this toy rule.
- Unsupported topology (a shared or redundant path), sideways
  gravity, and invalid strength/anchors are not silently modeled. A
  rejected operation must not advance the world or change its state.
  The plain World API does not consult this model.

No real materials or environments are represented. This is not multi-path
load sharing, bending, compression, impact re-fracture, a performance
result, or full Gate 2 qualification.
