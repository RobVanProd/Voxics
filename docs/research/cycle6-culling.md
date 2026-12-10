# Cycle 6: conservative narrowphase culling and redundant field work

## Scope and recommendation

This is a read-only research audit of measured engine
`2b21edcf97fcdddf23c7404e686efdb93a9fd7fd`, delivered in checkpoint `88acb26`.
It changes no production source, runs no physics experiment, and claims no
speedup. The current performance profile is assigned separately; its measured
costs must determine the first candidate.

The user authorizes Cycle 6 performance work with at most three candidates and
an explicit regression floor: maximum SAT <=27 mm, >=97% of 216 bodies asleep
at five seconds, exact reset and all 360 replay hashes matching. Cross-thread
count identity is required for a parallel implementation. The previous stricter
gate remains historical evidence rather than being silently overwritten.

**Prioritize eliminating unused field derivatives and conservatively skipping
irrelevant work. An additional 8³ source-brick test alone cannot deliver the
requested large improvement on this fixture.** Every dynamic chunk fits in one
occupancy brick, and source sample groups already perform that coarse test.

## What the current code actually does

`apps/gate1_bench.cpp::chunk` constructs every irregular body with dimensions
5×5×5 and voxel edge 0.1 m. Shape construction groups source samples by doubled
lattice coordinate divided by 16, so all these samples occupy one 8³ group.
The brick summary is a 64-bit mask of nonempty 2×2×2 voxel blocks, not eight
bits for eight 4³ octants. A summary bit means some voxel in that block is solid.

`collide` already performs these checks:

1. Pair world AABBs, including discovery margin.
2. Each source sample group's bounds against the target expanded bounds
   transformed into source space.
3. Each transformed sample point against the target-local expanded AABB.
4. Each source patch's source-space rectangle bounds against the same region.

A patch that passes then runs five initial field probes, up to eight projected
descent iterations with up to eight Armijo backtracks each, and an independent
final witness query. The final query deliberately uses
`relative.apply(position)`, rather than the reordered affine expression used
inside optimization; changing that expression can change which side of an
exact zero a result lands on.

The frozen full run records 140,968,278 total field probes, including
55,335,502 projection probes, 7,683,336 optimized patches, and 264,026,567
projection-certificate candidate tests. These are work counters from
`reports/cycle5-attempt3-gate1.json`, not a timing breakdown. The full profile
must establish their CPU cost before implementation decisions.

## Ranked exact-output opportunities

### 1. Make scalar-only queries avoid unused derivatives

`evaluateField` currently computes the trilinear value, three analytic gradient
components, three interpolated symmetric-gradient components, gradient lengths,
status and normalization on every query. Several large callers use only a small
subset:

| Caller | Information actually consumed |
|---|---|
| Initial patch center and four corners | `field_value` for strict best-seed comparison |
| Rejected Armijo backtrack | `field_value` for the acceptance inequality |
| Selected seed / accepted descent iterate | Full status and gradient for the next iteration |
| `traceFirstExit` boundary and open-interval probes | Field value and scalar availability |
| Final projected-boundary verification | Field value and scalar availability |
| Emitted source sample | Full query and certified interior projection |

A lazy scalar probe can preserve the original value summation order and defer
all gradients until the chosen seed or accepted iterate actually needs them.
Store the exact probe point/cell data so materializing the rest of the query
need not repeat the value work. The strict `<` seed comparison and `<=` Armijo
comparison, seed order, descent loop, step sizes and final witness expression
must remain unchanged. Every emitted candidate must still use the same full
query and interior certificate.

Availability needs care. Existing scalar-only callers accept
`DegenerateGradient`; they reject `OutsideBand` and `SaturatedInterior`.
An allocated field cell near the ±16h clamp cannot be classified solely from
its value if the old gradient-dependent status differs near that threshold.
A safe implementation can fall back to the original full query for those rare
near-clamp cases and preserve all unavailable-owner behavior. It must retain
nonfinite-input validation. No normal is invented by the scalar path.

The unmodified projection-cache differential tests, malformed-field tests,
archived contact poses and a bitwise value/status comparison should accompany
this refactor. A full 360-hash match to Cycle 5 would demonstrate that it changed
cost without changing this trajectory; the user floor is still checked separately.

### 2. Preserve existing order while adding finer source groups

The source's 8³ group is too coarse for 5³ rubble. Smaller groups can avoid
transforming many samples whose local region cannot overlap the already-used
source-space target AABB. Use conservative unions of actual source sample
positions or patch rectangles. Iterate retained features in the original order;
new spatial group ordering must not become a hidden contact-order change.

A deduplicated corner can be incident to occupied voxels on multiple sides. Its
coordinate may map to an empty adjacent summary block even though it is a real
surface feature. Therefore do not reject a source corner merely because the
block obtained by flooring its coordinate has a clear occupancy bit. Assign
source bounds from the actual samples, or preserve all incident owner blocks.

For patches, grouping by their originating occupied voxel and its 2³ summary
block is well-defined. Keep the current exact patch bounds and feature identity.
This reduces traversal and transform work; it does not replace the SDF response.

A target occupied-brick/summary test needs a stronger proof than an empty bit at
the query point: positive speculative contacts are outside occupancy, and the
current normalized trilinear field is not an exact Euclidean distance field.
See the conservative-bound discussion below.

### 3. Index projection certificates without changing tie/error order

`projectInside` already searches a radius-limited set of cached certificates in
strict `(axis, plane, j, k)` order. It uses a plane index and lower-bound on `j`,
but scans every `k` in each eligible row and rejects out-of-range values.
An immutable per-plane `j` row index plus lower-bound on `k` can omit exactly
those existing integer-range failures while retaining the original order for
all tested tiles. This changes work counters but can preserve the exact nearest
point, tie winner and first unsupported-sign error.

The radius and `best_squared` tests can also prune groups if a downward-rounded
point-to-group distance lower bound exceeds their current limit. Keep the
existing leaf calculations and comparisons. A nearest-first BVH traversal
requires more care: it may encounter an `UnavailableSign` tile in a different
order or change the winner of an equal-distance tie. The existing differential
test explicitly protects ordered query failures. Preserve them or retain the
old traversal as a declared fallback for affected shapes.

Per-field-cell candidate lists are another possible immutable acceleration,
but their setup, memory and conservative candidate proof should be measured
before adopting them. They are not necessary to obtain the simpler `j/k` index.

### 4. Reuse transforms only when the arithmetic contract is explicit

The relative transform is already computed once per direction. A patch has only
six possible axis directions, so rotated patch axes can be computed once and
reused. If their floating-point expressions and inputs are unchanged, this can
preserve the existing values. Replacing quaternion transforms with a matrix or
reassociating corner expressions is a distinct numerical change; even if the
geometric error is tiny, it can change zero/tie decisions and replay relative to
the old engine. SIMD should operate independently across queries while keeping
each query's expression order and `-ffp-contract=off`; do not enable fast-math.

## Conservative target culling: what must be proved

For a source patch or subgroup R transformed into target-local space, an AABB
can conservatively contain R. It is a rejection bound only; leaf response still
comes from the SDF. Round the transformed bound outward. A single arbitrary
small epsilon is not a substitute for accounting for the operation path.
PBRT's floating-point chapter explains why round-off can otherwise turn a valid
intersection into a missed one; its BVH chapter explains the ancestor-bound
invariant needed to skip a whole primitive group.[1][2]

A tempting test is `distance(R, occupied summary blocks) > margin`. That is
conservative for exact Euclidean distance, but the present exterior distance is
`phi / |grad(phi)|`, where phi is a quantized trilinear interpolant. A positive
field value is divided by a gradient magnitude that is not constrained to one.
Thus an occupancy-space distance test must include a proven interpolation and
gradient bound if it is intended to preserve existing admitted rows.

One conservative field-based certificate for a region contained in known valid
field cells is:

    phi_min > margin * G_max

where `phi_min` is a downward-rounded lower bound on trilinear scalar value and
`G_max` is an upward-rounded upper bound on analytic gradient magnitude throughout
the region. Trilinear scalar interpolation is a convex combination of its eight
cell values; each partial derivative is a bilinear blend of four edge differences.
Cell node minima and maximum absolute edge differences therefore give simple
bounds. A region spanning cells must include every cell it touches, including
boundaries with conservative floor/ceil rules. Negative/zero scalar cells,
unavailable cells, uncertain rounding cases and nonrestrictive bounds fall back
to the existing path. This certificate only removes rows that cannot satisfy the
current exterior admission inequality. It must not conceal an unsupported
interior query or generate a response normal.

Summary masks can accelerate selection of potentially relevant occupied regions,
but they do not describe the field's complete active band. OpenVDB likewise
distinguishes active narrow-band values from uniform positive/negative inactive
regions; activity and occupancy are different concepts.[3] Voxics' own immutable
field owner/halo rules remain authoritative.

## Sleeping-pair constraint

Do not unconditionally skip a pair just because both endpoints are currently
sleeping, or skip a sleeping body's floor pair. The current query graph includes
supports of any component touched by an awake broadphase body. A later retained
impact can wake that component, and its support rows must already exist in the
single discovery. This is why the Cycle 4 wake regression tests exist.

Safe early skipping already removes an entire query component with no awake
dynamic member. A tighter replacement must prove wake closure before discarding
supports, or reuse a certified cached support representation under all pose,
revision and contact validity guards. It cannot add a second discovery after
wake-up under the user's current architecture.

## Determinism and validation contract

Pair workers may read immutable shapes and frozen poses, compute into dedicated
pair slots, and publish in the original pair order after a barrier. Shape rebuild
and edits must finish before readers start. Per-worker allocation timing must not
choose identities or contact order. Statistics and exceptions also need a stable
merge, with the earliest pair failure selected deterministically. Box2D's primary
determinism article explains that mutexes and atomics prevent races but do not
make contact insertion order deterministic, and explicitly warns about fast-math
and inconsistent fused operations.[4]

A useful first-candidate validation distinguishes three claims:

- **Geometry equivalence:** static candidate/manifold outputs match the frozen
  reference, including negative and malformed-field cases.
- **Trajectory equivalence:** all 360 hashes match Cycle 5 when a change is meant
  to remove only redundant work; work counters may legitimately decrease.
- **Regression and parallel determinism:** SAT/floor/sleep checks, exact reset and
  all 360 within-run and cross-worker-count hashes pass under the declared floor.

No estimated order-of-magnitude speedup follows from this audit. The profile,
single-thread before/after run, per-pair work and cost, and full correctness
results determine whether the chosen candidate achieves its goal.

## Primary sources

1. Pharr, Jakob and Humphreys, *Physically Based Rendering*, fourth edition,
   [Managing Rounding Error](https://pbr-book.org/4ed/Shapes/Managing_Rounding_Error).
   Used for conservative floating-point bounding principles, not as a proof of
   a specific unimplemented Voxics bound.
2. Pharr, Jakob and Humphreys,
   [Bounding Volume Hierarchies](https://pbr-book.org/4ed/Primitives_and_Intersection_Acceleration/Bounding_Volume_Hierarchies).
   Used for the primitive-enclosure/traversal invariant and its memory tradeoff.
3. Academy Software Foundation,
   [OpenVDB Overview](https://www.openvdb.org/documentation/doxygen/overview.html).
   Used for sparse value/activity semantics; no OpenVDB code or dependency is added.
4. Erin Catto, [Determinism](https://box2d.org/posts/2024/08/determinism/), 27 August 2024.
   Used for contact-order and floating-point determinism risks.

All source-code findings refer to the frozen engine and the named functions;
the cited literature supplies general engineering principles. No production
implementation or timing run was performed by this audit.
