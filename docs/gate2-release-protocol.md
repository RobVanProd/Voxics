# Gate 2 release wiring: structural failure into World bodies (S-series)

Frozen before any implementation, at the commit that adds this file. The
criteria below may not change once code exists. The results go in
`docs/gate2-release-result.md`.

## Scope and status

This wires `voxics::structure` (the RBSM solver) into the core destruction
loop:
1. A static voxel body is cut with the native `World::cutVoxel`.
2. Between steps, an opt-in lab call analyses that body.
3. Each component the analysis detaches moves into a new dynamic World
   body.
4. The retained voxels stay in the static source.

**What it is not.**
* It is **not** a Gate 2 qualification. Gate 2 remains failed on its frozen
  case set ([decision](gate2-structure-result.md#decision-2026-12-14)).
* This series checks only that the solver's verdict reaches the World
  exactly, deterministically and atomically.

**What does not change.** `World::step`, the default build, the Gate 1
fixture, `voxics::structure` and every existing lab call keep their
behaviour.

**API (to be added).**
* `voxics::lab::releaseStructure(World&, BodyId source, const structure::Config&)`:
  * runs `structure::analyze` on the source map;
  * then applies one atomic split, staged on a copy of the World;
  * returns the report, the new body IDs (in report order) and timings.
* `StaticSplitExperiment::detach(World&, BodyId, pieces, anchors)`:
  * the voxel-set split underneath;
  * each piece must be one face-connected island that excludes every
    anchor;
  * nothing is removed or crushed: voxels change owner only.

## Fixtures

All fixtures use 0.1 m voxels, density 2,400 kg/m³ and concrete as in the
Gate 2 protocol. The source is a static body at the identity grid pose.
There is no floor.

**C (B1 cantilever).**
* An 8-voxel anchored root plus an L-metre beam, 5 voxels high (0.5 m) and
  4 deep (0.4 m).
* Block edge 8.
* Anchors: the whole root block.

**F (F1 two-storey frame), as in the Gate 2 protocol.**
* Block edge 4.
* Anchors: the three footings.
* The undercut is applied *in the World*, by `World::cutVoxel` on each voxel
  of x 0–4, y 4–20, z 0–4 (256 cuts), in ascending z, y, x order, between
  steps 10 and 11.

## Expected results, fixed now

The expected sets come from the frozen Gate 2 cases and their recorded
candidate-1 outcomes (`reports/gate2/structure-candidate1.txt`). They do not
come from the new code.

* **C at L = 4.6 m holds (ratio 0.996).** No child is created.
* **C at L = 4.7 m fails at the root.** Exactly one child, holding the whole
  beam: x 8–55, y 0–5, z 0–4. That is 940 voxels, 2,256 kg.
* **F intact.** No child.
* **F after the undercut.** Exactly one child, holding the left bay:
  * {x 0–4, y 20–36} ∪ {x 0–40, y 36–40} ∪ {x 0–4, y 40–72} ∪
    {x 0–40, y 72–76}, all z 0–4;
  * 2,048 voxels, 4,915.2 kg, centroid x = 1.325 m.

## Criteria

**S1 (holds is a no-op).** Applies to C at L = 4.6 and F intact.
* No body is added.
* The source map's solid voxel set and the World's `stateHash()` are
  identical before and after the call.

**S2 (exact sets).** Applies to C at L = 4.7 and F after the undercut.
* Exactly one child.
* Its voxels, mapped back to source coordinates, equal the expected set
  exactly.
* The retained source voxels equal the pre-call source minus that set
  exactly.
* Every child voxel keeps its packed value.

**S3 (exact mass and pose).** For each child:
* Its mass, centre of mass and inertia equal those of a BrickMap built
  independently in the test from the expected set, to 1e-12 relative.
* Its initial linear and angular velocity are exactly zero.
* Every voxel centre's world position equals its position in the source
  before the call, to 1e-12 m.
* The retained source's mass and centre of mass equal an independent
  BrickMap of the retained set, to 1e-12 relative.

**S4 (the released piece falls).** For F after the undercut, 30 steps
(120 substeps of h = 1/240 s) after the call:
* The child's centre of mass descends by between 0.95 and 1 + 1e-9 times
  the discrete free fall, 9.81 h² N(N+1)/2 with N = 120 (1.236459 m).
* Its horizontal centre-of-mass motion is at most 1 mm per axis.
* Its rotation is at most 1°.
* At every step, no voxel of the child overlaps a voxel of the static
  source by more than 1 mm, per the oriented-box SAT of
  `tests/overlap_oracle.hpp`.
* `World::step` raises no guard.

**S5 (replay and threads).** The full F scenario is:
1. 10 steps;
2. the undercut;
3. the release;
4. 30 steps.

It must give identical `stateHash()` at every step:
* when run twice in one process;
* with `narrowphase_threads` 1 and 4.

**S6 (atomic rejection).** Each call below throws, and leaves the World's
`stateHash()` and body count unchanged:
* a dynamic source;
* an unoccupied anchor;
* queued events on the source;
* a `block_edge` of 3.

**S7 (existing suites).** These still pass:
* `make test`;
* `build/test_live_split`;
* `build/test_structural_debris`.

**Reported, not criteria.**
* `structure::analyze` time and split time per release.
* Rounds, breaks and the maximum residual.

## Attempts

The three-attempt rule applies.
* Attempt 1 is the first complete implementation, committed before its
  first measured run.
* A failed criterion is diagnosed before any change, and each change is a
  new attempt.
* Criteria and expected sets do not change.
