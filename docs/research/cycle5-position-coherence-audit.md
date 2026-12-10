# Cycle 5: position-correction coherence audit

## Status and scope

This is a pre-execution review for Cycle 5 Attempt 2. It does not qualify the
candidate. The failed Attempt 1 engine remains
`530bad5fd1c7a5635b86a953eef522477921d9f2`. No additional candidate or 216-body run
was used to choose this proposal.

The proposal changes how the two existing position sweeps integrate corrections
from connected contacts. It keeps four substeps, four velocity sweeps, two
position sweeps, 1.5 mm slop, 0.25 relaxation, both 5 mm correction limits, the
unchanged sleep test, and one geometry discovery per substep. It adds no
mid-solver geometry query, candidate search, position warm start, velocity
damping, or altered failure threshold.

The implementation review below records the completed static code inspection
before the root engineer freezes the candidate. No blocking implementation
defect was found. This approves freezing the proposal for measurement; it is
not a claim that the candidate has passed its tests or settling gate.

## Why this addresses the observed failure

Attempt 1 completed 360 ticks with 8.424213 mm maximum independent SAT overlap,
3.871384 mm floor intrusion, and 95.553111% internal warm matches across all
31,820 generated solver rows. None of the six bodies slept by tick 360. These
are measurements from [the frozen column result](../../reports/cycle5-attempt1-column.json).

Two independent, observation-only exports of that frozen engine matched all 360
state hashes and body poses. The [sleep predicate trace](../../reports/cycle5-attempt1-sleep-report.md)
identifies correction angular path rate as the persistent blocker. The
[correction vector trace](../../reports/cycle5-attempt1-position-trace-analysis.json)
identifies where the path cancels. At tick 360:

| Body | Sum of actual row rotation lengths / dt | Sum of pair-net rotation lengths / dt | Sum of sweep-net rotation lengths / dt |
|---|---:|---:|---:|
| 1 | 0.081848332 rad/s | 0.067475173 rad/s | 0.002425080 rad/s |
| 2 | 0.066699738 rad/s | 0.061679043 rad/s | 0.002832332 rad/s |
| 3 | 0.055343287 rad/s | 0.050600906 rad/s | 0.005716388 rad/s |

The unchanged quiet limit is 0.05 rad/s. Combining only rows of one body pair
would still leave all three above it. The large cancellation occurs between
the floor/lower-body pair and that body's upper neighbor, not mainly between
the corners of one manifold. The trace therefore rejects a patch-only direct
solver as the primary explanation for this failure.

These vector sums are diagnostic, not a substitute sleep measurement. In
Attempt 1 the row rotations really happened, and its path-based sleep guard
correctly counted them. Attempt 2 must change the integration so those separate
rotations no longer happen. Merely resumming the old telemetry would hide real
motion and would not satisfy this contract.

## Primary-source context

Erin Catto's [Solver2D article](https://box2d.org/posts/2024/02/solver2d/)
describes separate position constraints, fixed local contact anchors, the
nonlinearity of rotation updates, and why position impulses should start at
zero. It also explains that updating stored anchors avoids rebuilding contact
geometry, with an approximation that still needs validation. This supplies
context for retaining the existing local-anchor position solve; it does not
prove the new integration will settle this fixture.

Bullet's official
[sequential impulse implementation](https://github.com/bulletphysics/bullet3/blob/master/src/BulletDynamics/ConstraintSolver/btSequentialImpulseConstraintSolver.cpp),
specifically `gResolveSplitPenetrationImpulse_scalar_reference`, reads separate
push/turn accumulators and updates them with contact impulses. That is primary
implementation evidence for separating correction state from physical
velocity. Bullet's accumulated multiplier rules are different from this
proposal; Voxics is not claiming numerical equivalence to Bullet.

Both sources were inspected for this review. The equations and restrictions
below are the Voxics proposal derived from its actual contact convention and
measured failure, rather than a copied solver recipe.

## One sweep, stated precisely

At the start of each existing position sweep, freeze every body's current pose
and world inverse inertia. Set temporary displacements `delta_x` and
`delta_theta` to zero. Each `delta_theta` is a world-space rotation vector.
Nothing changes a real transform until all existing contact rows have been
processed in their current deterministic order.

For row i, evaluate its stored local anchors at that sweep's starting poses.
Write their center-of-mass lever arms as r_a and r_b. Voxics' normal n
points in the direction of the positive impulse on body a. Its existing
separation convention is

    s_start = separation_offset + dot(n, p_a - p_b + r_a - r_b).

The gap seen by this row includes the temporary displacement already proposed
by earlier rows, including rows belonging to different body pairs:

    s_virtual = s_start
              + dot(n, delta_x_a - delta_x_b)
              + dot(cross(r_a, n), delta_theta_a)
              - dot(cross(r_b, n), delta_theta_b).

The two angular signs follow directly from the first-order displacement of an
anchor, `delta_theta cross r`. Both lever arms and inverse inertias remain
fixed throughout this sweep. Reading the latest temporary displacement makes
this a sequential Gauss-Seidel proposal, not a Jacobi solve that lets all rows
read zero motion.

A row skips correction when `s_virtual >= -slop`. Do not skip it just because
its starting gap is separated: earlier temporary corrections may close it.
For a violating row, the existing positive correction rule is

    k = inv_mass_a + inv_mass_b
        + dot(cross(r_a,n), inverse_inertia_a * cross(r_a,n))
        + dot(cross(r_b,n), inverse_inertia_b * cross(r_b,n));
    scalar = min(0.005, 0.25 * (-s_virtual - 0.0015));
    lambda = scalar / k.

The existing paired surface cap scales this one multiplier, if needed, until
both proposed body increments obey `|dx| + radius * |dtheta| <= 0.005 m`.
Translation and rotation must never be clipped independently. Add the capped
increments to the temporary body displacements. Position multipliers are fresh
for this sweep and never enter the velocity warm cache.

After all rows, compute one additional scale per connected dynamic constraint
island:

    gamma = min(1, min_over_bodies(0.005 / (|delta_x| + radius*|delta_theta|))).

Zero motion contributes no restriction. Every dynamic body joined by an actual
retained constraint receives the same island scale. Static objects have zero
motion and must not merge otherwise unrelated dynamic islands merely because
they share a floor. Broadphase proximity alone must not join islands.

Apply `gamma * delta_x` and `gamma * delta_theta` once per moving body with the
existing quaternion integration. The common island factor preserves the
paired mass response: internal position impulses still cancel in the
mass-weighted center of a free dynamic island. It also keeps both bodies of a
constraint on the same fraction of the proposed motion. The next existing
sweep starts from the newly applied poses and rebuilds its algebraic lever arms
and inertias. No SDF, plane support search, or manifold refresh occurs.

## What the bounds prove, and what they do not

The single-row case reduces to the original relaxed, capped position impulse.
With more rows, the frozen Jacobian changes the algorithm: sequential finite
rotations and a single exponential of summed rotation vectors are generally
different. This difference is intentional and is why replay against Attempt 1
is not expected after the physical change.

The 5 mm body bound applies to the real integrated move, as well as to each
paired proposal. It does not prove that all gaps improve, and it does not make
the result an exact complementarity solution. Later unilateral rows may reopen
an earlier contact. No extra iteration, geometry refresh, or hidden alternate
solver is allowed to cover this limitation.

For a frozen affine gap including slop, island scaling gives

    g(gamma) = (1 - gamma) * g(0) + gamma * g(1).

Thus an initially slack row remains slack under scaling only if its unscaled
final proposal is also slack. Scaling cannot be claimed to preserve every
constraint merely because its starting gap was positive. For initially
penetrating rows it may leave more residual error. This is an explicit
convergence limit, not grounds to change the SAT threshold.

Rotation adds a second-order error to the affine gap. A 5 mm surface move
limits that error but does not certify actual occupied-voxel separation or
new-feature coverage. The every-tick independent SAT and exact floor-corner
observer remain the acceptance authority. The archived tick-329 and tick-131
static coverage checks still protect admissible edge and corner contacts.

The position stage writes no physical linear or angular velocity. Its direct
changes of orientation can still alter world inertia and potential energy;
separate position correction is not a general energy-conservation proof.
Existing checks must continue to verify that overlap correction does not
manufacture a velocity impulse.

## Telemetry and state requirements

| Quantity | Required meaning |
|---|---|
| Existing position translation/rotation rates | Sum of lengths of real body updates, divided by the outer timestep |
| Existing surface/rotation maxima | Largest real applied body update |
| Existing scalar correction maximum | Largest capped scalar contribution from a temporary row |
| New virtual translation/rotation rates | Sum of lengths of proposed temporary row increments, divided by the outer timestep |
| New body-update count | Real combined transform updates, distinct from row proposal count |
| New island scale count/minimum | How often the extra island trust bound reduced a proposed move, and by how much |
| Motion guard and discovery envelope | Every actual integration and position update, with no omitted real excursion |
| Sleep predicate | Same limits and 0.4 s island hysteresis, using actual applied path |

Temporary arrays are rebuilt for every sweep; they must not become hidden
persistent state. Report their peak workspace bytes. All existing cache,
baseline, configuration hash and reset semantics remain intact. The new
metrics must be observational: no branch may change physics based on a timing
or diagnostic counter.

## Code-review and verification checklist

The implementation must protect the following without weakening the existing
suite:

1. Exact sign and full-inertia response for an isolated contact, including its
   original relaxation and common surface-cap scaling.
2. A later row reads earlier temporary displacement; a now-satisfied row does
   not pull bodies together. Temporary state resets for the next sweep.
3. Two dynamic bodies preserve their mass-weighted center under common row and
   island scaling. Sharing a static floor does not merge independent islands.
4. Every real body move obeys the surface cap; proposed and applied path
   counters cannot be confused. The existing single-corner independent pose
   measurement remains valid.
5. No physical velocity mutation, no geometry/candidate refresh, finite unit
   rotations, active motion guards, exact baseline/reset and deterministic
   replay.

The existing qualification order remains six-cube prerequisite, all original
18 component executables plus the focused Cycle 5 checks, then the unchanged
216-body gate only when every prerequisite passes. The six-cube criteria stay
SAT below 15 mm, all six sleeping before 2.5 s and through 6 s, internal warm
matches divided by all generated rows above 90%, and all 360 replay hashes
equal. No candidate is executed by this review agent before the root freeze.

### Actual implementation review

Completed before candidate execution, against these source bytes:

| File | SHA256 |
|---|---|
| `src/world.cpp` | `6fbc0ec4f6b3b6270657320264f2db155124bb1fccf3d311caef1dc4b9e513ce` |
| `include/voxics/world.hpp` | `d375acaeda5aca001f0dc7ec990366959b2b993269b43fae202b10c1063fe44c` |
| `tests/test_cycle5_position.cpp` | `420eb55190ce14b4c4de9e03c1a32873fa82a99f078a2ee791fcc1b268df6ab7` |
| `tests/test_world.cpp` | `c1e5ee512d07ad1966ae6c8ec3ba4e79c35978385c4f9eb219a499f35d93b50f` |

`projectPositionRow` uses both angular Jacobian terms with the signs derived
above, checks the virtual gap before unilateral admission, rejects nonfinite
gaps/effective mass/corrections, and applies one common multiplier to both
endpoints. Poses remain const while rows are processed. The main sweep resets
temporary displacements, freezes world inverse inertia, and uses the same
constraint order. It ignores the starting-gap admission boolean deliberately,
so an initially separated row can respond after another row closes its virtual
gap.

The union-find joins only dynamic endpoints of existing solver rows. All body
surface bounds are gathered before any real body update, and every member
uses its root's common scale. The second body does not see the first body's
already committed pose while calculating its proposal. Real update counting,
motion guarding, quaternion integration and path accumulation occur in the
single body-commit loop. The virtual path has separate counters. The quiet
predicate, thresholds and hysteresis are unchanged.

The world diff contains no geometry search, warm-cache change, velocity-stage
change, new persistent data, or canonical hash/reset exception. All new arrays
are local to `step`; the temporary deltas reset every sweep. The declared
workspace count includes the actual/virtual path arrays, displacement arrays,
island scales/parents and reused inertia buffer once in the named total.

The focused position test covers an independent center-of-mass relaxed
correction; inverse-mass sharing; a later row reading earlier virtual motion;
an initially separated row closing; unilateral release; nonfinite input;
off-diagonal full inertia and common row scaling; and a real two-plane fixture
that exercises combined capping. Its distant-body control checks that a shared
static floor cannot impose another island's cap. Real-world checks retain zero
physical velocities, finite transforms, discovery/correction limits, distinct
virtual/applied telemetry and exact reset/replay. The existing single-corner
pose check and dynamic paired-center test in `test_cycle4_solver` remain intact.
These test claims describe assertions reviewed in source; the root engineer
must still execute them after freezing.

One existing test received an explicit contract repair before freeze:
`tests/test_world.cpp`'s correction-motion guard uses 0.9 mm initial overlap,
a 1 mm motion budget, zero slop and full relaxation. Its comment relies on an
individual corner correction's rotation exceeding that budget. A combined
real move may differ from that old path. The root engineer replaced the flat
four-corner fixture with the single tilted corner derived below, preserving
the budget, guard assertion and zero-velocity check. The ledger records the
reason. The review did not run the old fixture to label it a measured failure.

The replacement has an independent closed-form check. It uses the same solid
`4 x 4 x 4` cube at 0.1 m voxels, tilted by
`axisAngle({1,0,1}, .6)` against the infinite y=0 plane. Its unique lowest local
corner is `(0,0,.4)` with rotated height `-.1597050087534297 m`; grid-origin
height `.15880500875342968 m` places that corner 0.9 mm below the plane. The
nearest other exposed lattice corner is 39.926252 mm higher, safely beyond the
5 mm discovery margin, so the fixture isolates one real correction.

For side length L=0.4 m, `I/m=L*L/6`, body radius R=`sqrt(3)*L/2`, and horizontal
lever length rho=0.12051166934395396 m. Zero slop and full relaxation give

    translation = .0009 / (1 + rho*rho/(I/m));
    rotation = translation * rho/(I/m);
    surface_path = translation + R*rotation.

The respective values are 0.0005826695274724552 m,
0.0026331929036834405 rad, and **0.0014948343065343632 m**. Both 5 mm caps are
inactive, but the intended real update exceeds the unchanged 1 mm custom test
budget by 0.494834 mm. The guard must reject it before committing the transform.
There is no second row whose rotation could cancel it. These are geometric and
inertia calculations only; they are not a candidate physics run.

**Review result: hold-ready for the root engineer's freeze.** No engine edits,
candidate executions, fixture changes or test threshold changes were made by
this review agent. The independent reviewer authored this research note and
the read-only single-corner arithmetic. Candidate correctness and early
persistent sleeping remain unproven until the frozen automated run.
