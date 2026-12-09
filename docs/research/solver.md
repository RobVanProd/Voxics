# Gate 1 solver research and implementation contract

Research completed before implementation, 2026-12-09. These are design choices and
known limits, not claims that the 216-body acceptance gate has passed.

## Primary research

- Erin Catto, [Solver2D](https://box2d.org/posts/2024/02/solver2d/), 2024.
  Accumulated impulse clamping permits a solver to withdraw excess support.
  TGS uses local contact anchors to update separation during substeps. A separate
  nonlinear position solve avoids adding overlap-recovery impulses to physical
  velocities. Its position impulses are neither accumulated nor warm-started.
- Macklin et al., [Small Steps in Physics Simulation](https://matthias-research.github.io/pages/publications/smallsteps.pdf), SCA 2019,
  DOI 10.1145/3309486.3340247. Smaller steps can improve constraint convergence
  compared with spending similar work on iterations of a larger step. This paper
  does not establish the timing or stability of this voxel implementation.
- Erin Catto, [Simulation Islands](https://box2d.org/posts/2023/10/simulation-islands/), 2023.
  Dynamic contact components sleep and wake together. Static bodies must not join
  otherwise independent piles into one component. A new interaction wakes the
  complete connected dynamic component immediately.
- Erin Catto, [Determinism](https://box2d.org/posts/2024/08/determinism/), 2024.
  Contact order, allocator history, floating-point contraction and internal solver
  state matter to replay. Testing only final transforms is weaker than checking a
  canonical state hash every fixed tick.
- NVIDIA, [PhysX rigid body dynamics](https://nvidia-omniverse.github.io/PhysX/physx/5.8.0/docs/RigidBodyDynamics.html).
  Full mass and inertia are required. Two tangent friction components should obey
  a combined magnitude limit; independent axis clamps permit a larger diagonal
  force. TGS is a substep strategy, not a guarantee of convergence.
- NVIDIA, [continuous collision guidance](https://docs.omniverse.nvidia.com/kit/docs/omni_physics/107.3/dev_guide/rigid_bodies_articulations/rigid_bodies.html).
  Sweeps and speculative contacts have different limitations. Speculative
  contacts can respond to angular motion but can cause ghost contacts; they do
  not prove arbitrary-speed non-tunneling.

## Implemented baseline

`World` advances 60 Hz integer ticks, normally with two equal substeps. Each
substep applies gravity, warm starts contact impulses, performs six velocity
sweeps, integrates poses, and performs two nonlinear position sweeps. The initial
version reused local anchors across the outer tick. The third bounded fix now
rediscovers geometry at each substep and before each position sweep, as described
below. Full world-space inverse inertia contributes to every contact and friction
effective mass.

The normal points from B toward A. With lever arms rA and rB, the normal inverse
effective mass is

    K = invMassA + invMassB
      + dot(cross(rA,n), invInertiaA * cross(rA,n))
      + dot(cross(rB,n), invInertiaB * cross(rB,n)).

The accumulated normal impulse is clamped nonnegative; its change is applied.
Tangential impulses solve a two-by-two effective-mass system and project onto
the Coulomb disk of radius `friction * normal_impulse`. No global damping or
artificial settling force is present. Restitution defaults to zero as an explicit
inelastic material assumption. Its optional rebound target uses a gravity-step
velocity threshold to avoid repeated micro-bounces.

World angular momentum is preserved across torque-free orientation integration
by updating angular velocity using the newly rotated inertia. The orientation
integrator remains first order; exact rotational-energy conservation is not
claimed. Position corrections change pose without altering true velocity and
can change potential energy, as with other overlap-removal schemes.

Broadphase is a stable, sorted sweep over swept AABBs, not the planned dynamic
BVH. It is a transparent baseline substitution in candidate finding, never a
collision response or Tier-1 shape approximation. All response contacts come
from the quantized voxel SDF narrowphase.

## Collision envelope and tolerances

The default narrowphase contact margin is h/4 and penetration slop h/8, where h
is the smaller voxel size of the pair. The latter matches maximum rounding error
of a scalar h/4 quantized SDF sample; it is not an error proof for interpolation,
normals or the complete collision surface. These named settings are reported
and remain unchanged across scenes.

Swept broadphase and speculative contacts include linear motion, angular
surface-speed bounds and gravity over the next substep. Surface travel above two
voxels per substep raises `CCD_BUDGET_EXCEEDED`; it never silently clamps body
speed. Relevant invalid SDF gradients raise a narrowphase failure. This is a
bounded speculative path, **not a general continuous-collision guarantee**.
Thin obstacles, fast rotation and previously unseen contact topology still need
independent tests before expanding the supported motion envelope.

## Sleep and reset

Dynamic contact islands sleep only after every body remains below 0.05 m/s and
0.05 rad/s for at least 0.4 seconds, has bounded penetration, and belongs to a
supported island under gravity. Touching static geometry supplies support but
does not connect unrelated dynamic islands. Sleep sets physical velocities to
zero only after those conditions hold; it does not gradually damp them down.
New moving contacts, impulses and edits to supporting geometry wake complete
connected islands. The acceptance harness must also inspect motion before sleep
and validate the settled state with sleeping disabled.

Snapshots retain body state, geometry shape versions, ordered contact caches,
contact links, sleep timers, event sequence numbers and the integer tick. Each
live brickmap uses its first-write dirty journal to restore voxel data. Reset
removes bodies spawned after the snapshot. Impulses and single-voxel cuts can be
scheduled at integer ticks; equal-tick order follows the monotonic enqueue ID.
Cuts rebase world COM and COM velocity so remaining grid geometry and retained
point velocities do not jump. Fracture connectivity and blasts belong to later
gates; deleting the final voxel currently raises an explicit unsupported-action
exception. No scripted collapse exists.

The final freshly queried SDF contacts, rather than corrected old contact planes,
now determine penetration residuals, contact links and sleep eligibility.

State hashing serializes fields rather than object padding and excludes timings.
Same-build bit replay is tested, including real contacts and sleeping. Cross-CPU
or cross-compiler bit identity is not yet certified.

## Measurement contract

Time the complete outer tick, including events, broadphase, narrowphase, both
substeps, cache maintenance and island processing. Report median/P95/P99/max,
active-phase timing, raw and reduced contacts, dynamic pairs, warm-start hits,
sleep percentage, penetration, speed and motion-envelope usage. Capacity-based
owned bytes exclude allocator overhead and transient workspaces, so peak RSS is
reported separately by the benchmark. Five seconds to sleep and 4.5 ms per tick
remain acceptance requirements, not estimates inferred from this design.

The first implementation uses one deterministic solver thread. Parallelization,
extra iterations, altered contact reduction, or shock-propagation approximations
must follow measured failures and the root-owned three-fix limit.

## Third bounded fix: rediscover contacts after pose changes

The second full candidate still missed newly active contact features. At tick31
in `reports/fix2-repro-tick-31.json`, pair106/142 had only one old selected feature.
Its fresh distance at the final pose remained positive, +33.093mm. A newly found
feature penetrated by 55.973mm; the independent voxel SAT oracle measured
98.475mm. At tick25, all four old selected features remained separated while a
new feature penetrated by 50.690mm. Re-querying only the old rows cannot recover
these contacts.

The third attempt changes geometric freshness, while keeping two substeps,
six velocity sweeps, two position sweeps, friction, inertia, motion bounds and
acceptance tolerances unchanged:

1. Rebuild swept broadphase and full narrowphase at each substep start.
2. Warm start once, solve velocity constraints, and integrate poses.
3. Before each of the existing two position sweeps, rebuild broadphase at the
   current poses and regenerate complete manifolds, including new features.
4. Immediately before each positional row is applied, re-query its immutable
   source sample in the target's current SDF. Earlier rows can change either
   body's pose. Use the newly returned distance, normal and projected target
   anchor; the source sample remains fixed in its own body coordinates.
5. After the final position sweep, regenerate geometry once more. This final
   residual drives reported penetration, contact links and sleep eligibility.

This makes seven full geometry passes per tick, plus per-row position queries.
Actual velocity impulses are remembered only after velocity solves and applied
only once per substep. Geometry-only refreshes never apply a warm-start impulse,
and position impulses remain unaccumulated. Sleeping islands retain their cached
support links and impulses while neither partner moves.

`contacts` measures peak simultaneous manifold rows. `raw_contacts` and
`sdf_queries` sum work across the tick. `geometry_refreshes`,
`total_contact_rows` and `position_sdf_queries` expose the additional work.
Broadphase and narrowphase times accumulate across passes; position-query time
is subtracted from the position solver interval to keep stage timings separate.
The complete measured tick still includes all work.

The standalone `reports/repro_missing_contact.cpp` restores the recorded pair
before tick31 and runs one tick. With this candidate, the fresh SDF penetration
is 5.348mm and exactly matches the reported residual; independent SAT overlap is
9.913mm. The upper body changes vertical velocity from -4.905 to -3.0234m/s,
showing a real collision response. Reset and replay match exactly. This case is
also part of `test_world`. These measurements validate the targeted correction,
not the full 216-body gate or its timing budget.

Full rediscovery costs more. It does not eliminate the rounded-corner error of
the interpolated SDF, prove arbitrary-motion CCD, or make the speculative normal
filter conservative. The independent oracle and final full benchmark must keep
those remaining failures visible. No fourth engine fix is authorized by the
current three-attempt mandate.
