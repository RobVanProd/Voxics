# Gate 1 Cycle 3: contact priority, exact floor support, and persistence

The user authorized a new maximum of **three physical fixes**, and explicitly
selected **keep local/private; do not push until Gate 1 passes**. The Cycle 2
delivery is `445c5ee`; its measured physics is `95100ae`. Historical measurements
and failure exports remain immutable. Gates 2 and 3 remain blocked.

## Research and diagnosis before implementation

Three agents separately investigate:

1. Body 26 / tick 40: actual candidate admission, normal-bucket assignment,
   deepest selection, area selection and global cap. Reconstruct the archived
   one-body/floor pose and verify all final manifold values against Cycle 2.
2. Pair 156/192 / tick 37 and body 28 / tick 41: discovery, retained feature
   identity, changes during coupled correction, and accumulated motion. Diagnostic
   instrumentation must reproduce all 40 archived state hashes and the exact
   exception before its trace is trusted. Seek a verified 2–4 body cluster;
   do not relabel a static pose export as a dynamic causal reproduction.
3. Analytical floor contacts: exact finite-face eligibility, exposed surface
   corners, normal and anchor conventions, refresh, material and edit semantics,
   warm identities, deterministic reset and separate query counters.

Diagnostic copies and traces may compile or replay unchanged physics. They are
not new repair candidates. Production changes begin only after the relevant
research and frozen small-case acceptance contract are recorded.

## Confirmed Body 26 defect

The frozen trace reproduces the original eight contacts bit-for-bit. Of 121 raw
candidates, 118 penetrate and three are separated. There are six active normal
buckets. The deepest physical floor corner, feature `9223372036854776786`, is
admitted as candidate 80 with separation -37.147117 mm. It is the second deepest
candidate in bucket 3. That bucket's deepest row is an oblique -38.017774 mm ray.

The area selector chooses separated candidate 33, +1.871096 mm, as its second
extremum. It never selects candidate 80 among its four extrema. The global cap
then retains six bucket minima and two extra extrema, including candidate 33.
This proves a penetrating-priority violation. The existing per-bucket and global
deepest rules already hold for this case, so those rules alone do not restore
the deepest vertical support. See `reports/cycle3-floor-trace.*`.

The frozen persistence trace also reproduces all 40 hashes and the tick-41
exception. At tick 37/substep 1, pair 156/192 admits 189 separated candidates,
110 within the existing 25 mm base margin. The reducer keeps four rows with
gaps 0.818354, 106.493497, 109.448410 and 101.375536 mm. Six original features
later penetrating 26–42 mm were admitted at 3.002–8.763 mm, but all six were
dropped. The deepest final optimized minimum moves along a patch whose earlier
5.220035 mm witness was also dropped. The feature appears after integration,
before positional correction on either body. A cold two-body replay from tick
36 goes from zero SAT overlap to 38.228603 mm in one tick, with fresh constraint
45.909657 mm and retained residual zero. This is an all-positive speculative
selection defect; penetration-over-speculation alone cannot repair it.

## Attempt 1 hypothesis (recorded before production changes)

Use three strict priority classes: penetrating (`d < 0`), nonpenetrating within
the existing base contact margin, and farther speculative candidates admitted
only by the motion-expanded discovery margin. World passes its unchanged base
margin explicitly; this introduces no new physical distance threshold. Protect
penetrating bucket minima, select support extrema from the highest available
class, and admit a lower class only after every raw candidate in higher classes
has survived. Retain the four-per-bucket support limit and global cap eight.
One penetration plus three speculative supports remains possible when that sole
penetration is already retained. Leave unused capacity instead of inserting
lower-priority rows while higher-priority candidates remain unselected.

The baseline trace already encounters nine penetrating buckets at tick 34,
substep 1, pair 7/43. The new candidate will report an explicit capacity failure
if its changed trajectory reaches such a state; it will not silently violate
the new invariant or increase the cap.

Add the analytically certified finite top-face path described in
`research/cycle3-plane.md`. Keep ordinary SDF contacts for all ineligible geometry.
Retained analytical contacts keep their explicit kind, analytical refresh and
separate counters; cache keys and hashes include the kind. Keep two full world
discoveries, six velocity sweeps and two position sweeps. Do not add hidden
geometry passes or repair any measured failure inside this attempt.

Implementation layout adds `src/manifold.cpp` for reduction and `src/plane.cpp`
for the exact static-face path. Component regressions cover priority, the floor,
finite-domain fallback, the captured cold two-body trajectory, and exact replay.

## Required invariants and geometry domain

- Negative separation denotes penetration. Penetrating candidates strictly
  outrank zero/positive candidates in admission, support selection and eviction.
  A separated row must not displace an available penetrating support.
- Preserve the deepest penetrating row from each active normal bucket, and the
  global deepest penetrating row. Keep deterministic tie breaking and at most
  eight rows per pair. If more than eight distinct penetrating buckets require
  a row, preserving them all is mathematically impossible under that cap: report
  an explicit capacity failure. Do not silently change the bucket meaning or
  discard a required deepest point.
- An analytical floor path must represent the unchanged finite voxel slab's
  actual top face. It must certify full occupancy and an interior contact/motion
  domain. The boundary, sides, bottom, edited geometry and ineligible poses keep
  the SDF path or report an explicit domain failure. No infinite-floor substitution
  and no dynamic-body box response.
- Analytical rows need analytical current-pose refresh and stable feature IDs;
  they must not silently revert to SDF during position correction. Every added
  discovery, refresh and query stays inside the physics timer and is counted.
- Independent SAT and physical floor intrusion remain validation only. They do
  not supply collision response. No damping, forced sleep, threshold relaxation,
  changed fixture, or hidden velocity clamp.

## Validation order

Freeze meaningful tests before each physical candidate. First verify the static
Body 26 manifold and one-body/floor correction, exact plane distances/normals,
support preservation, finite-edge/underside/edit eligibility and reset/replay.
Test the priority and deepest invariants directly with competing penetrating and
speculative candidates, and test explicit over-capacity failure.

Next verify the smallest demonstrated tick-37/tick-41 cluster, including fresh
versus retained contacts, independent geometry, motion attribution and replay.
State whether its warm cache and external loads are reproduced. Preserve all
existing physical component regressions.

Only after prerequisites pass, run the unchanged 216-body fixture for 360 ticks.
Report completed ticks, independent SAT overlap, covered-floor intrusion,
sleeping at tick 300, persistence through tick 360, median/P99/max full physics
time, narrowphase share, contact/query counts, memory and exact replay. An early
abort must remain an incomplete result, with unobserved metrics marked unknown.

The original fixed timestep, two substeps, six velocity sweeps, two position
sweeps, material settings, penetration tolerance and sleep criteria stay frozen.
No general narrowphase micro-optimization or parallelism work is authorized in
this cycle. The analytical floor path is the user's explicit exception.

## Attempt accounting

Record each physical hypothesis before implementation in `reports/debug-ledger.md`.
Any changed method in response to a measured physical failure consumes the next
attempt. Routine compilation repairs and changes limited to diagnostic logging
do not create new physics, but must not conceal a changed physical method.
After the third failed physical candidate, freeze the implementation and preserve
the exact failure, minimal verified reproduction, and root-cause options before
asking for direction.

## Primary references reviewed

- Bullet `btPersistentManifold`: deepest-contact preservation and support-area
  selection are separate decisions:
  https://github.com/bulletphysics/bullet3/blob/master/src/BulletCollision/NarrowPhaseCollision/btPersistentManifold.cpp
- NVIDIA PhysX persistent-contact implementation: deepest selection precedes
  extremal selection:
  https://github.com/NVIDIA-Omniverse/PhysX/blob/main/physx/source/geomutils/src/pcm/GuPersistentContactManifold.cpp
- NVIDIA PhysX collision documentation: contact reuse includes relative-motion
  validity and renewed manifold generation; fewer persistent contacts can reduce
  stack stability with insufficient solve iterations:
  https://nvidia-omniverse.github.io/PhysX/physx/5.3.0/docs/AdvancedCollisionDetection.html#persistent-contact-manifold-pcm

These references inform the design. Voxics continues to implement its own
voxel/SDF response; no external rigid-body engine is embedded.
