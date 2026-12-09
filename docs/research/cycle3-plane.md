# Cycle 3: exact top-plane specialization for a finite slab

Research and design before attempt 1. Frozen engine: `95100ae`; delivery checkout:
`445c5ee`. This note changes no physics. The user's Cycle 3 instruction explicitly
permits analytical flat-floor contacts; dynamic body/body collision remains SDF.

## Recommendation

Keep the original finite voxel floor and its SDF. Certify a static fully occupied
rectangular slab, and use its analytical top face only while a conservative
whole-substep bound keeps the dynamic shape inside the slab footprint and above
its bottom. Otherwise use the existing general SDF path. This changes the
collision calculation, not the fixture geometry, thickness, material, or limits.

The benchmark floor is 48 by 4 by 48 voxels at 0.15 m, with grid origin
(-1.6, -0.6, -1.6): its physical size is 7.2 by 0.6 by 7.2 m, with top at world
y = 0. An unconditional plane replacement would extend both its footprint and
depth indefinitely. PhysX's documented plane primitive explicitly represents a
solid half-space [1]; it is not equivalent to this finite slab.

## Exactness domain

In the static slab's local frame, let its solid geometry be

`S = [0,Lx] x [0,H] x [0,Lz]`.

If the entire dynamic occupied union B stays in

`D = { 0 < x < Lx, 0 < z < Lz, y > 0 }`,

then `S intersect B = { y <= H } intersect B`. Within D, only the slab's top
boundary can contact B. This is a geometric equivalence, not an SDF approximation.
The point-to-top constraint and anchor are

`d(p) = p.y - H`, `a(p) = (p.x,H,p.z)`, `n_local = (0,1,0)`.

The top-plane distance is an exact directional support constraint. Do not label
it the nearest Euclidean distance to the entire finite slab for arbitrary deep
interior points. Its zero and normal are nevertheless the actual relevant face.

The signed plane function is affine over every rotated voxel. Its minimum over
the occupied union occurs at an exposed voxel corner. Therefore the actual
deduplicated exposed corners suffice to obtain the exact deepest plane contact.
No floor-to-chunk reverse search or face optimizer is needed for this domain.

### Whole-substep certificate

Transform the dynamic shape's conservative local bounds into the slab frame at
genuine discovery. Expand those bounds by

`L = max_motion_voxels_per_substep * dynamic_voxel_size`.

Use the existing hard actual-motion cap, **not** the pre-solve velocity estimate.
The engine already charges every integration and position correction with
`|translation| + R * |rotation_vector|` and rejects a proposed motion before the
cumulative total exceeds L. That bound contains the displacement of every shape
point, including an excursion followed by a return. Because the slab is static,
expanding its local bounds by L therefore contains every accepted intermediate
pose in this substep.

Require the expanded bounds to lie strictly inside x/z limits and above local
y = 0. Make the numerical comparison fail closed near the boundary using a
documented floating-point allowance; this selects SDF fallback and does not
shrink physical geometry. Do not add physical padding or increase the motion cap.

The ceiling is deliberately unrestricted: a body high above the slab is harmless
and ordinary finite broadphase still culls distant pairs. The margin determines
which corners generate speculative rows; it does not enlarge the slab.

An algebra-only check of the exported tick-40 Body 26 pose gives conservative
slab-local shape bounds

`min = (2.282906780, 0.558196802, 4.381092738)`

`max = (2.891505473, 1.105356328, 4.996164633)`.

Expanding by the existing 0.2 m cap gives minimum y = 0.358196802 m and x/z
intervals strictly inside [0,7.2]. That recorded pose is eligible if used as a
substep start. This is an eligibility calculation, not a new simulation result.

## Proposed API and ownership

- `CollisionShape::solidCuboid()` reports an immutable geometry certificate.
  Certification requires a checked dimensions product equal to the authoritative
  occupied count. Bounds alone are not a certificate. The dimensions and physical
  top extent come from the map. Store it during shape rebuild.
- Add explicit `SurfaceSample::is_corner`, derived from the integer doubled
  lattice coordinates during rebuild. Preserve the original stable feature IDs.
  Avoid classifying vertices by floating-point remainder tests.
- Add `ContactKind { QuantizedSdf, AnalyticTop }`, defaulting old contacts to SDF.
  `AnalyticTop` means the target's local +Y face. Bit 63 continues to identify
  which body supplies the immutable source corner.
- Append `CollisionBodyView::is_static = false` so existing SDF callers preserve
  their behavior. Analytical eligibility explicitly requires a static target and
  dynamic source.
- `tryCollideAnalyticTop(a,b,margin,motion_bound_a,motion_bound_b,stats)` returns
  `optional<ContactManifold>`: null means ineligible and requests SDF fallback;
  a value, including an empty manifold, means the analytical branch completed.
  It checks the certificate/domain, emits only real exposed source corners with
  d <= margin, builds the target anchor analytically, and uses the B-to-A normal
  convention. The supplied reducer still enforces penetrating priority, deepest
  preservation and the eight-row cap.
- `refreshAnalyticTopContact(contact,a,b,stats)` transforms the same source corner
  to the current slab frame, recomputes d/anchor/normal, and verifies the target
  certificate and current whole-source domain (zero further expansion). It
  returns normally on success and throws on an invalid kind or domain; the
  caller separately checks its contact margin. Do not reuse an infinite plane
  if an assumption breaks. A domain violation after certification is an explicit
  diagnostic failure; next-substep discovery can select ordinary SDF fallback.

Implement plane functions in a separate `src/plane.cpp` so reducer changes remain
isolated. Parent owns World dispatch, cache/hash integration, timing/benchmark
serialization and build integration. The plane implementation owns its header
contract, certificate/corner metadata and dedicated `tests/test_plane.cpp`.

### Refresh, cache and reset

Current `refreshPositionRow` always calls `target.shape->querySdf`. An analytical
discovery branch alone is insufficient: it would revert those rows to SDF during
position correction and final reporting. Dispatch by contact kind on every visit.

Include kind/target-face identity in the warm-cache key and its canonical hash.
Changing between analytical and SDF mode must not silently alias different
constraint definitions. Keep the existing source-corner ID, shape revisions,
normal compatibility, friction projection and one warm application per substep.
Do not warm-start position corrections.

`cutVoxel` already rebuilds the immutable collision shape, changes its revision,
invalidates affected cached impulses and wakes connected bodies. A cut must remove
the fully-solid certificate; there is no permanent special floor body ID.
Snapshots already retain immutable shape pointers, so reset naturally restores
the certificate together with original occupancy. New persistent cache fields
must be included in baseline copying and hashing.

Current friction and restitution are world-wide configuration values, and the
same solver rows must use them unchanged. Material densities still determine
mass/inertia through the map. Per-voxel contact-friction laws are not currently
implemented; this specialization must not imply that they exist.

## Metrics and limits

Counters: `analytic_pairs` counts eligible discovery calls; `analytic_queries`
counts all direct plane-distance evaluations; `analytic_refresh_queries` is its
retained-refresh subset; `analytic_contacts` counts reduced analytical rows
produced by discovery. Existing candidate/reduced counters also include this
branch. A domain violation is an explicit error. Keep all eligibility checks,
corner scans, reduction and refresh time
inside the full physics timer and narrowphase time. Do not return the default
`SdfQuery::field_probes = 1` for a plane calculation.

The SDF remains allocated for finite-edge/underside fallback. This proposal does
not reduce setup or memory by omitting it. No speedup is claimed before a timed run.

Exact plane geometry does **not** prove complete retained-contact coverage under
rotation. A previously unretained corner may become deepest, and a later neighbor
correction may reopen floor penetration. Catto documents retained-anchor updates
as approximate [2]. Any additional cheap analytical corner rescans or manifold
refreshes must be explicitly counted; they cannot be hidden under a claim of two
unchanged discovery operations. The separate persistence trace remains required.

All analytical candidates have one exact normal, so deepest preservation is
straightforward. In the general reducer, more than eight independently required
normal buckets cannot fit into eight rows; surface that capacity conflict rather
than silently claiming both guarantees. This note does not choose that policy.

## Bounded test contract before the pile

1. **Body 26:** reconstruct the archived single chunk and finite slab. Confirm the
   deepest physical corner (0.5,0,0.4), depth 37.147117144 mm, enters the analytical
   candidates and survives reduction. Every retained negative plane anchor lies
   on the actual top rectangle; all normals have the correct B-to-A sign. Compare
   deepest distance to an independent transformed occupied-corner minimum.
2. **Broad support:** a level irregular footprint on a plane retains its deepest
   contact and real noncollinear support extrema when such extrema exist. A real
   corner or edge contact need not fabricate three points.
3. **Finite edges/bottom:** cases near each x/z edge, crossing an edge, below the
   slab, and near its underside fail analytical eligibility and use SDF. A body
   outside the footprint is not supported by an extended plane.
4. **Motion certificate:** a start pose inside the domain but within L of an edge
   or bottom selects fallback. Translation and rotation bounds use the actual
   permitted cap. A violated refresh assumption produces an explicit failure.
5. **Edits and reset:** a top-voxel cut invalidates certification and warm data;
   exact reset restores shape, eligibility and populated cache, with deterministic
   replay. Dynamic cuboids never gain the static-floor shortcut.
6. **Current-pose refresh:** translate/rotate the source between discovery and
   refresh; verify analytical distance, fixed source-corner identity, target anchor
   and normal, and confirm no SDF probe count rises for the plane operation.

These geometry tests precede the isolated response and 2–4 body cluster checks
owned by the parent. They cannot qualify the unchanged 216-body gate by themselves.

## Primary sources read

[1] NVIDIA, *PxPlaneGeometry*, PhysX SDK 5.8.0:
https://nvidia-omniverse.github.io/PhysX/physx/5.8.0/_api_build/classPxPlaneGeometry.html .
Plane geometry is a transformed solid half-space. This motivates preserving the
finite slab domain; the domain derivation above is our own reasoning.

[2] Erin Catto, *Solver2D* (2024):
https://box2d.org/posts/2024/02/solver2d/ . Local-anchor updates across substeps are
approximate; position corrections are separate from physical velocity impulses.

[3] Box2D, *Collision*, contact manifolds:
https://box2d.org/documentation/md_collision.html . Contact points sharing a normal
form a manifold used for stable stacking. This supports the planar design but
does not establish a three-dimensional eight-contact coverage guarantee.
