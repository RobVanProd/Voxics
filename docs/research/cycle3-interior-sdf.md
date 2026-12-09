# Cycle 3: interior SDF projection onto certified zero tiles

Status: design and read-only implementation review for the proposed second
physical attempt. This note records the geometry argument and limits; it does
not report a simulation result or a passed gate. No executable was run for this
review. The parent attempt ledger and test manifests own execution provenance.

## Problem and query contract

The earlier interior query traced the original interpolated field gradient to
the first verified outward exit. That produced a boundary anchor, but retained
the gradient from the interior sample. The ray direction could differ from the
surface normal at the anchor. A consistent anchor alone did not establish a
consistent contact normal.

The proposed query keeps the existing quantized field and exterior path. For a
valid negative interior sample it:

1. Finds the existing verified first exit, giving a boundary-distance upper
   bound T no greater than the existing six-voxel band.
2. Searches finite zero-valued face tiles of the stored field within that
   radius, using the field itself to certify their boundaries and signs.
3. Chooses the closest point q on those closed rectangles and returns
   distance = -|q-p| and normal = (q-p)/|q-p|.
4. Confirms the first outward exit along that final direction and checks the
   actual reconstructed anchor returned to the caller.

An accepted interior distance is a point-to-boundary distance, conditional on
the bake and search certificates below. It is not a minimum translation bound
for two whole bodies, nor a general continuous-collision certificate. The
surface samples and subsequent contact reduction still limit body-pair coverage.

`SdfQuery::field_value` and `field_gradient` remain the raw interpolated field
value and derivative at the original p. The returned interior `normal_local`
is derived from distance to the certified zero surface. It need not equal the
normalized raw derivative at p, or the symmetric derivative at a sharp boundary
point. `boundary_normal` continues to describe the existing exact-zero symmetric
field-derivative case; this interior path does not reinterpret that flag.

## Why zero tiles recover this field's boundary

This argument depends on the actual bake in `src/collision.cpp`, not an arbitrary
quantized distance texture:

- Occupied geometry is a union of closed, axis-aligned voxels of side h.
- The bake computes distance to exposed voxel-face rectangles. Internal faces
  between occupied voxels do not enter that distance calculation.
- Field nodes have spacing s = h/2 and align with voxel boundaries.
- Distances are rounded to signed 8-bit multiples of h/4. Saturation occurs
  away from the zero surface.
- Interpolation is trilinear with nonnegative weights inside each field cell.

### 1. Quantization preserves the nodal zero set

At a half-grid node, every nonzero coordinate difference to the closest point
of a voxel-face rectangle is an integer multiple of h/2. A nonzero distance is
therefore at least h/2. Rounding in increments of h/4 cannot turn such a value
into zero. Conversely, a point on an exposed face has exact distance zero and
stores zero. Floating-point coordinate construction must continue to preserve
this separation; it is not permissible to replace the bake with a generic
field whose nonzero nodal distances may be less than h/8.

### 2. A half-grid cell cannot contain an interior zero surface

Each half-grid cell lies in the closure of one physical voxel. Its nonzero
nodes all have that voxel's sign; nodes shared with the physical boundary may
be zero. One of its eight corners is the physical voxel center, whose distance
to any boundary is at least h/2 and whose stored sign is strict.

In the open field cell all trilinear weights are positive. Interpolating
same-sign values with at least one strict value cannot produce zero. Thus the
zero set lies on field-cell faces, edges and vertices. For this whole-voxel
geometry, boundary edges and vertices are closures of exposed face tiles;
they do not require a separate invented surface inside a cell.

### 3. Four zeros plus opposite signs certify an exposed tile

An exposed physical voxel face is partitioned into four square field tiles of
side s. Its four tile corners store zero, so the whole tile interpolates to
zero.

Four zeros alone are not treated as a sufficient runtime certificate. The
implementation also probes the tile center on either side of its axis plane,
at offsets +s/4 and -s/4. Opposite strict signs establish which side is interior
and which is exterior. Same-sign sides or a zero plateau do not produce an
accepted tile. These checks read field values; no occupancy bits or stored
voxel-face normal select the response direction.

For a real exposed tile, the sign probes lie strictly inside its two adjacent
half-grid cells. The nonzero voxel-center node has a positive interpolation
weight there, so both signs are strict. The adjacent-cell construction also
explains why a normal-degenerate query status does not invalidate an otherwise
available scalar sign: only the scalar is required for this certificate.

Together these facts make the union of the certified, closed zero tiles equal
to the physical boundary represented by this bake. They do not apply unchanged
to shifted node locations, other quantization rules, smoothed zero surfaces,
or arbitrary scalar fields.

## Finite closest-point search

Let x0 be the boundary point obtained from the existing first-exit ray. Since
x0 is on the boundary, the global minimum distance from p to that boundary is
at most |x0-p| = T. Searching every closed boundary tile intersecting the closed
ball of radius T therefore includes at least one closest point. A numerical
rounding allowance expands the search envelope; it does not change contact
slop, the permitted motion, or the order of candidate distances.

For a tile with fixed axis coordinate and two finite in-plane intervals, the
closest point is obtained by setting the fixed coordinate and clamping the
other two coordinates of p to those intervals. This is exact for that closed
rectangle. Minimizing its squared distance over the certified tile union also
includes true face-edge and corner projections.

The reviewed implementation uses, on every axis:

    first = floor((p - radius) / s) - 1
    last  = ceil ((p + radius) / s) + 1

It enumerates through `last` inclusively, then rejects rectangles whose
clamped point lies outside the radius. These index bounds are conservative
for closed faces, including a closest point on an edge shared with a tile
whose center lies outside the ball. Searching only tile centers in the ball
would be incorrect.

The winner uses strict squared-distance improvement. Exact ties keep the
first tile in the deterministic axis/plane/index order. A broad distance tie
tolerance must not choose a slightly farther tile-edge point: at very small
penetration, that can introduce a false tangential normal on an otherwise flat
surface. Numerical allowance belongs in envelope inclusion, not in a physical
tie policy.

Coplanar tile seams do not create new physical normals. If p's orthogonal
projection lies in a flat exposed patch, at least one closed tile contains
that projection and attains the minimum distance. Its displacement is the
actual plane normal; a more distant clamped point on an artificial tile edge
cannot win.

## Edge and corner normals

On a smooth face, the closest displacement is its normal. At a sharp edge or
corner, the exit direction can lie in the cone generated by the incident
outward face directions. Distance minimization over the closed tiles selects
that direction from p and q rather than forcing a single symmetric gradient
at the corner.

For example, consider the two-dimensional cross-section
S = {x <= 0 or y <= 0}, extruded in z. For interior p = (-a,-b), with a,b > 0,
the closest reentrant corner is q = (0,0). Its exit direction is proportional
to (a,b). A fixed symmetric derivative at q can point along (1,1); it is not
parallel to the correct closest displacement when a differs from b. The tile
method handles that distinction without consulting occupancy normals.

This is why the earlier proposed tangent-plane iteration was not adopted as a
general corner solution. The update

    next = p - n * (dot(p-x,n) + phi(x)/|grad(phi(x))|)

is the correct projection of p onto the linearized zero plane at x. It is a
local iterative method, however, and a fixed iteration count does not prove
convergence or resolve a nonsmooth normal cone. Saye's paper describes the
equivalent normal-plus-tangential correction and bounded safeguards; it also
records nonconvergence near distance shocks and nonsmooth surfaces [1]. Work
on contact projection explicitly treats projections onto edges and corners
when smooth-surface conditions fail [2]. These references motivate the review;
the zero-tile proof above is specific to this repository's field bake.

## Data availability and emitted-anchor checks

The field bake allocates a halo around every surface voxel, including all
true boundary nodes and both adjacent sign probes. The direct node reader uses
the same brick indexing and core-plus-two-sample halo offsets as the ordinary
field query. It also checks table bounds and allocation IDs.

An unavailable node rejects that candidate tile. This skip is sound only
because every true boundary tile is guaranteed to be allocated by the current
bake. It is not a general rule that missing sparse data means no surface.
Any later change that weakens surface allocation must either supply a new
coverage proof or report unavailable search data explicitly.

After selecting q, the implementation traces from p again along the new normal.
It requires the first verified outward exit distance to match |q-p|. Finally
it evaluates the actual emitted anchor p + normal*|q-p|, rather than trusting
only the pre-reconstruction q. This catches numerical anchor reconstruction
errors. Failed certification returns `ProjectionUnresolved`; the old interior
gradient is never silently restored as a valid response normal.

## Explicit limits

- Invalid original field queries retain their explicit status. This search
  does not repair a stationary medial-axis gradient, missing initial data, or
  a saturated interior sample.
- The initial first-exit ray must succeed within the existing 6h band and its
  existing bounded plane-crossing loop. The method does not search the whole
  body when that certificate fails.
- A closest zero point does not always give a strictly positive open interval
  immediately after it along the chosen direction. In the L-shaped example,
  p = (-a,0) projects to q = (0,0) with direction +X, after which the ray lies
  on boundary y = 0. This is a valid closest-boundary projection, but the
  current strict outward-exit contract rejects the zero plateau. Such grazing
  cases remain explicitly unsupported; the method must not claim to accept
  every closest-boundary point.
- If several tiles have exactly equal minimum distance, the first deterministic
  winner is verified. The current implementation does not try another equal
  winner after an exit-verification failure. It can therefore reject a query
  for which a different equally close direction would pass. It does not return
  a knowingly inconsistent normal.
- Point-to-boundary distances do not remove finite surface-sampling gaps,
  manifold-capacity limits, contact persistence errors, or solver errors.
  Independent SAT and floor measurements remain required.
- The exterior linearized query and the exact-zero symmetric-derivative branch
  retain their previous definitions. Interior success does not establish new
  guarantees for those branches.

## Work bound and measurement contract

The query allocates no dynamic search structure. It searches three orientations
of finite grid tiles. With radius R and spacing s, each loop axis has at most
ceil(2R/s)+4 indices under the stated conservative bounds. Before distance
pruning, the tile enumeration is bounded by

    3 * (ceil(2R/s) + 4)^3.

At R approximately 6h and s = h/2, this is on the order of seventy thousand
rectangle-distance checks per interior query, before pruning. This is a
derived worst-case operation count, not a timing result. A finite six-voxel
search is not automatically cheap.

`projection_face_tests` counts tiles that reach the zero-quartet check after
distance pruning. The four-node check short-circuits on its first missing or
nonzero node, so not every face test reads all four nodes. `field_probes` and
`projection_probes` count direct stored-node reads as well as interpolated
scalar evaluations in this path. That mixed operation count is not a claim
that a node fetch costs as much as an interpolated query. The initial ray,
tile reads, sign checks, final ray and reconstructed-anchor query all remain
inside the measured narrowphase and physics work. World and benchmark
aggregation must include the added face-test counter.

No runtime, overlap, sleeping, or replay result follows from this review.
The candidate must still pass the recorded small geometry audit, meaningful
regressions and independent overlap checks before a full pile result is trusted.

## Primary references

[1] Robert I. Saye, *High-order methods for computing distances to implicitly
defined surfaces*, Communications in Applied Mathematics and Computational
Science 9(1), 107-141 (2014), Section 3.3 and Algorithm 1.
https://math.lbl.gov/saye/camcos-v9-n1-p03-s.pdf

[2] Alexander Konyukhov and Karl Schweizerhof, *On the solvability of closest
point projection procedures in contact analysis: Analysis and solution strategy
for surfaces of arbitrary geometry*, Computer Methods in Applied Mechanics
and Engineering 197, 3045-3056 (2008).
https://publikationen.bibliothek.kit.edu/1000009437/693008
