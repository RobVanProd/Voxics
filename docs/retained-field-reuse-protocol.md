# Frozen retained-only incremental field test

Published base 22b181adfbd2b57af2fd851881822f847c6ebf90, identical local tree
044780ed0392f3bc1ec92c8d6a24e2b9a07370e4. Abstract toy voxel props only.
Keep existing static split, real source journal and detached collision builds.

## Conservative criterion

The stock field stores quantized signed values with an exact nearest exposed
rectangle **capped at 16 voxel widths**. The separately documented six-voxel
reliable band is not an invalidation radius. Retained voxels are **only
removed**, and every changed face is on the removed cells' closed voxel
boxes: an old exposed face disappears or the touching survivor gains that
interface. A copied sample must also have unchanged old/new sign.

Consider only prior allocated bricks with the same grid alignment, dimensions,
voxel width and current source revision. Build the normal new allocation,
occupancy/sign and face tree. Aggregate the bounding box of all actual
removed cells on the retained map (including disconnected pieces). A point
of a candidate brick's **entire stored 12^3-node extent** must be farther than
17 voxel widths in at least one *common axis* from that box. Check this with
half-voxel integer intervals and one voxel of slack beyond the full distance
cap: with IEEE binary64 nearest rounding, dimensions at most 2^20 and
positive normal widths in [2^-16,2^16], coordinate arithmetic error is less
than a tiny fraction of one voxel. The sign cell cannot have changed
there. A changed face then could not have reduced the capped minimum in
either field. Tie visitation order does not affect the stored distance; an
unchanged nearest/tie has the same minimum. This test is purposely
conservative; it may rebuild a brick whose samples happened to be identical.

Any incompatible arithmetic, geometry metadata, no old brick, or
inconclusive separation rebuilds normally. Do not reuse prior allocation
decisions or certificate records. The stock new certificate must inspect
the completed current field across brick/tile boundaries. Bounds, samples,
patches and detached fields use the original build. The opt-in is retained
only, no default or nested-worker changes.

## Frozen measurement and exactness

Before edits, rerun the pinned fixed 12-cell loose prop from the previous
checkpoint, unchanged sizes 4/12/24 on a side, recording exact native
outputs and 12 warmed values per size. After edits alternate at least
12 pairs with the same exact halo/tree policy and reset/setup exclusions.
Compare whole-cut medians and observed tails, plus actual old-brick copies,
newly evaluated distance counts and the retained-only field clock. Require
at least **15% median paired whole-cut reduction for the largest** and
**25% fewer retained distance evaluations** there. Small or broad cuts
can rebuild normally; report overhead and noisy tails rather than claiming
frame rate or budget.

Before permitting any copy, check byte-exact fields, geometry and complete
projection certificates across negative coordinates, holes, seams, a newly
visible closest face and a removed nearest face exposing a farther one.
Include a case where a change influences a non-adjacent field brick (not
merely a changed sign), plus forced incompatibility fallback. Verify exact
canonical ID, payload, mass/pose/inertia, existing negative atomicity, 1/4
rollback and pre-edit tapes. Preserve all defaults and historical timing
checks. At most three substantive fixes; if exactness or the component
condition cannot be justified, keep runtime unchanged and save scoped
feasibility evidence.
