# Cycle 4 fixture audit: an explicit infinite analytical floor

Status: research/design before implementation. The user has authorized this
fixture correction in Cycle 4; it does not retroactively qualify Cycle 3.

## Specification and evidence

Doc 03, Phase 2 (`docs/specs/03-rendering-roadmap.txt`) asks for irregular chunks
to settle on a flat floor. Its draft count is 500; the user's active Gate 1
mandate uses 200+, and the current measured fixture uses 216. The current floor
is a 7.2 by 7.2 metre voxel slab, from x/z -1.6 through 5.6, whose bottom is
y=-0.6. Leaving that finite slab is a valid geometric outcome, but subsequent
unbounded falling is not useful evidence about rubble settling on a flat floor.

The saved Body 185 continuation proves that off-pad freefall is sufficient to
reproduce the numeric travel guard. It does not prove the earlier escape was
caused by stable rolling, nor that all remaining collision errors disappear
with the fixture change. Preserve the independent overlap and floor-intrusion
checks and the motion guard.

An infinite plane is a distinct collision geometry with a pose and a solid
half-space. NVIDIA's primary PhysX geometry documentation uses exactly that
representation and restricts planes to static actors. This is precedent for an
explicit static geometry type, not a reason to replace dynamic voxel geometry:

- https://nvidia-omniverse.github.io/PhysX/physx/5.6.1/docs/Geometry.html#planes
- https://nvidia-omniverse.github.io/PhysX/ovphysx/0.8.0/population/Plane.html

The recommended local convention for Voxics is y=0 with positive local Y above;
PhysX uses a different local axis. Translation and rotation fully define the
Voxics plane. No size or large finite placeholder box is needed.

## Recommended representation

Add an explicit `InfinitePlane` body geometry kind and a static-only creation
API such as `World::addStaticPlane(Transform plane_pose)`. A plane has zero
inverse mass/inertia, finite pose data, zero local center of mass, and no voxel
collision shape. Its default empty BrickMap value is unused, not collision
geometry. Reject voxel edits to that kind with a clear type-specific error.

This keeps ordinary `addBody` and finite voxel slabs unchanged. In particular,
`tryCollideAnalyticTop` must retain its existing occupancy certificate, finite
footprint and lower-domain checks. Cutting a finite floor must still remove its
certificate. Do not silently attach an infinite extension to any solid cuboid.

The plane body can remain in the existing body-ID vector, which lets the current
constraint, contact-key and island-link code reference a real static body. A
separate plane array would require a second ID/solver-body path. A body kind is
the smaller coherent change while World is being revised for Cycle 4.

Every current unconditional shape access needs an explicit branch: radius,
broadphase bounds, minimum voxel edge, memory accounting and any diagnostics.
The plane has no finite radius or AABB. Exclude it from the finite sweep; do not
inject infinity coordinates into ordinary AABBs or body state. Dynamic voxels
retain their real local bounds and quantized SDF geometry.

## Discovery and contact construction

During the single permitted discovery per substep, test each infinite plane
against dynamic finite body bounds. The projected AABB minimum along the plane
normal, expanded by the discovery motion allowance and margin, is a safe cull.
It supplies no response geometry. A bound that lies fully above the margin can
skip the exact corner scan; a body below the plane must still be considered.

The exact narrowphase scans the existing deduplicated exposed lattice corners
of the voxel shape. For a corner p, with plane origin o and unit normal n:

`separation = dot(n, p - o)`.

Admit the corner when separation is inside the specified discovery margin.
The target anchor is the orthogonal projection onto the plane. Source anchors
remain actual voxel corners. Use a new `ContactKind::InfinitePlane`, stable
source feature IDs with the existing reverse-query bit, and the existing
normal-bucket reducer. A single common normal produces up to four selected
support points under the present per-bucket cap, with its deepest point
protected. The body-pair cap remains eight.

No SDF query, occupancy-derived response normal, inferred bounding-box face, or
surface patch optimization is involved in this exact plane path. The general
voxel/SDF path remains mandatory for dynamic voxel pairs.

After discovery, the solver may update separation from the stored local anchors
and frozen plane normal using body transforms. For a static plane this is the
exact distance of the retained source corner even after tangential movement:
the old target anchor's tangential coordinates vanish in the normal dot product.
This is algebra on existing constraints, not a new corner scan or plane-query
sweep. No `refreshAnalyticTopContact`, new `collide`, candidate-pool scan, or SDF
query belongs inside the position loop or final reporting loop in Cycle 4.

## Snapshot, edits, determinism and guards

- Capture and restore geometry kind and the existing plane pose. Include the
  kind in the canonical state hash; its finite pose already belongs in the body
  hash. A new plane after baseline capture must be removed on reset just like a
  newly added voxel body.
- Preserve contact kind and feature identity in cached impulses. Dynamic
  normals and plane normals must not share an ambiguous cache key.
- Skip null plane shapes in owned-memory counting; a plane does not acquire a
  dense brickmap/SDF allocation just to satisfy an old assumption.
- Reject impulses/motion on the static plane under the existing static-body
  contract. Reject `cutVoxel` and queued cuts with an explicit non-voxel-collider
  error, leaving state unchanged. Finite voxel cuts keep their existing behavior.
- Retain predicted and cumulative actual surface-travel guards for every
  dynamic body. The plane removes the cliff; it does not exempt outlying or
  fast bodies from a motion budget. A deliberately excessive incoming speed
  inside the arena must still throw.

## Versioned benchmark and independent observations

Keep a selectable historical finite-pad mode. Name the new fixture explicitly,
for example `gate1-rubble-infinite-floor-v2`, with the old mode
`gate1-rubble-finite-pad-v1`. Preserve the random seed, 216 chunk maps, starting
transforms, material values and 360-tick duration. The new source/configuration
will have a different initial hash; comparisons must state the fixture version.

For the infinite floor, the independent observer must inspect occupied voxel
corners at every x/z, not just those within the old pad. Report maximum negative
signed plane distance as floor intrusion. A full-body crossing can be reported
when all occupied corners lie on the negative side; any large partial crossing
already fails the unchanged 25 mm intrusion gate. Name and document that
tunneling observation explicitly because an infinite half-space has no slab
bottom. Do not repurpose the old y=-0.6 criterion without explanation.

Leaving the old x/z rectangle is informational in the infinite-floor fixture.
Keep an `outside_legacy_pad` count if useful, but do not fail the new fixture for
crossing an artificial reference rectangle. Report that finite-pad containment
is not applicable. This is an authorized change in benchmark geometry, not an
acceptance-threshold relaxation.

Preserve the dynamic voxel-vs-voxel SAT observer. It already excludes static
bodies before looking up their collision shapes, so an explicit static plane
does not belong in its voxel pair scan. Add per-tick floor peak/body fields so
a later interruption cannot lose the attribution of a measured floor maximum.

The new acceptance result should include a query-budget gate: at most one full
geometry discovery per substep; zero candidate refresh sweeps; zero position or
final SDF probes; zero analytical geometry refresh probes. Label final solver
residuals as stored-anchor/frozen-normal residuals instead of fresh geometry.
Keep independent SAT and physical floor intrusion in acceptance.

## Targeted tests before the full fixture

1. Independent occupied-corner reference at x/z far beyond the old pad, both
   body orders and a rotated/translated plane. Check physical deepest support,
   anchor/normal signs, the pair cap and zero SDF calls.
2. A falling irregular body outside the old pad lands on the plane and replays
   exactly. Its measured floor intrusion stays inside the unchanged gate; do
   not assert an exact new settling depth before measuring the solver candidate.
3. An intentionally fast body above the plane still triggers the existing
   predicted-travel guard before the step mutates its state.
4. Plane snapshot/reset and rejected plane edits leave canonical state exact.
   Existing finite-floor edit/certificate tests continue to pass.
5. World-step counters enforce the new discovery/refresh budget. Assertions
   should compare full discovery count to the configured substeps, not preserve
   Cycle 3's historical literal two. These are architectural contract changes,
   not weaker penetration or replay assertions.

This audit does not assert that a flat floor fixes tick 131, nor that the
proposed four-substep solver settles 216 bodies. Those remain measured exit
criteria for the newly authorized implementation attempt.
