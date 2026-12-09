# Cycle 4 solver audit and proposed first candidate

This is a read-only code, saved-trace, and primary-literature audit of measured
engine `9fd6f79`. No engine source was edited and no modified physics was run.
The user has authorized at most three new physical fixes, forbids geometry or
candidate refresh sweeps inside the position solver, and permits a revised
floor fixture. The recommendations below are hypotheses to freeze and measure,
not a claim that Gate 1 now passes.

## What the current solver actually does

`src/world.cpp` performs sequential accumulated-impulse velocity solving,
integrates the bodies, then performs position-only nonlinear Gauss–Seidel (NGS)
corrections. Its position update does not add penetration bias to the stored
linear or angular velocities. It therefore already has a split-position form;
adding a second global velocity damping term is not justified by this audit.

For the current unit normal `n` from B toward A, define lever arms `rA`, `rB`
from the respective centers of mass. The denominator is

`K = invMassA + invMassB + (rA×n)·IA⁻¹(rA×n) + (rB×n)·IB⁻¹(rB×n)`.

For negative signed separation `s` and allowed slop `epsilon`, the code takes
`lambda = max(0, -s-epsilon) / K`, then updates A by
`dxA = invMassA * lambda*n`, `dthetaA = IA⁻¹(rA×lambda*n)` and B with the
opposite signed terms. The signs and full world-space inertia are consistent
with this scalar contact constraint. Quaternion integration applies the
resulting world rotation vector. This is a full-strength, first-order
constraint correction: relaxation is exactly one, with no correction-distance
cap. Each single-row solve attempts to remove its entire linearized excess.

Changing another contact can invalidate the selected point or make the pair
penetrate again. The existing refresh scheme also changes a contact's nearest
boundary normal during the sweep. Neither effect is covered by a local
single-constraint correction guarantee.

## Exact tick-131 floor correction

The saved trace permits direct arithmetic reconstruction of the first floor/24
correction in the final position sweep (events 82 to 83). Source corner
`(0.4,0,0.1)` in Body 24 is 24.814559 mm below the floor. The old 12.5 mm slop
leaves 12.314559 mm to correct. Voxel-integrated mass is 252 kg and the inverse
effective mass is 0.008836233997 per kg. The resulting position multiplier is
1.393643389 kg·m.

| Quantity | Reconstructed | Saved poses |
|---|---:|---:|
| Center-of-mass rise | 5.530330908 mm | 5.530330908 mm |
| Rotation magnitude | 1.851368758 degrees | 1.851368758 degrees |
| Bounding surface-path displacement | 19.735719142 mm | Derived from saved translation and rotation |
| Pair 24/60 SAT overlap | Before: 25.730359 mm | After: 37.891932 mm |

The stored linear and angular velocities do not change across that correction.
The arithmetic matches the mass/inertia code; an inertia sign or scale error is
not needed to explain the motion. The sudden switch to a lateral closest-boundary
normal happens after a 1.85-degree rotation, so a normal switch alone does not
prove catastrophic rotation. It is also a nearest-feature change near a sharp
boundary. The coupled overlap increase is directly measured.

The independent arithmetic results and source-trace hash are in
`reports/cycle4-solver-correction-audit.json`. Reconstructing this record is an
analysis of saved data, not a new World step.

Reducing slop to 1.5 mm alone would increase the correction requested at this
same pose from 12.314559 to 23.314559 mm. Slop reduction must therefore be paired
with relaxation and a stated correction cap. Lower slop can reduce steady-state
sag, but it is not by itself a softer correction.

## Primary research and limits

Erin Catto's [Solver2D](https://box2d.org/posts/2024/02/solver2d/) describes
substeps with contact anchors stored in body-local coordinates, approximate
separation updates by vector algebra, accumulated velocity impulses, and a
separate NGS position solve. Its NGS example uses a partial correction and does
not warm start position impulses. These support a local-anchor implementation;
they do not prove stability for this voxel scene. Catto's separately named
*relaxation* pass is a second velocity solve without bias after integration.
That is distinct from under-relaxing a position update by a factor such as 0.25.

Macklin et al., [Small Steps in Physics Simulation, 2019](https://matthias-research.github.io/pages/publications/smallsteps.pdf),
study smaller substeps and amortized contact discovery. Section 4.2 explicitly
discusses contact reuse and margins, including the possibility of missed
contacts as trajectories change. Section 4.3 limits depenetration speed to avoid
large separating velocities from initial overlap. These motivate smaller steps
and explicit bounds, not a guarantee that four substeps meet a particular timing
or pile-stability target. The reported solver experiments use different scenes,
methods, and hardware from Voxics.

Macklin et al., [XPBD, 2016](https://matthias-research.github.io/pages/publications/XPBD.pdf),
use compliance scaled by the square of the step duration and an accumulated
position multiplier. An XPBD contact would need a consistent unilateral
multiplier clamp, compliance model, and velocity/friction treatment. Merely
changing the current correction factor is not an XPBD implementation. The first
bounded candidate can remain a TGS-style substepped velocity solve with split
NGS stabilization, as permitted by the user's redirect.

## Proposed first candidate

The parent’s proposed values are a reasonable explicit starting hypothesis:

| Setting | Proposed value |
|---|---:|
| Outer fixed step | 1/60 s |
| Substeps | 4, each 1/240 s |
| Velocity sweeps per substep | 4 |
| Position sweeps per substep | 2 |
| Allowed geometric slop | 0.0015 m |
| Position relaxation factor | 0.25 |
| Maximum scalar separation correction per row | 0.005 m |
| Full geometry discoveries | At most one per substep |
| In-solver or final-report SDF/plane/candidate refreshes | Zero |

Two position sweeps are an explicit cost/quality choice, not a known sufficient
count. With four substeps this means eight cheap algebraic position sweeps per
outer tick. All new configuration values must be validated, hashed, captured in
the baseline, and restored by reset.

### A consistent algebraic constraint

At each discovery, freeze the world normal `n0`, both grid-local anchors, and
their initial signed separation `s0` for that substep. Convert anchors to the
COM-relative local frame once. Let their initial world positions be `pA0` and
`pB0`. At any later pose in that substep, transform only those saved anchors:

`pA = xA + RA * localAnchorA`, `pB = xB + RB * localAnchorB`.

Then use

`s = s0 + n0 · ((pA-pA0) - (pB-pB0))`.

Equivalently, store `offset = s0 - n0·(pA0-pB0)` and evaluate
`s = n0·(pA-pB) + offset`. This preserves the discovered separation despite
roundoff or the two anchors having different points on their surfaces. The
fixed normal gives exactly the translation/rotation Jacobian used in the
existing effective-mass denominator. Recompute the transformed lever arms and
world inverse inertia before each algebraic correction.

Do not rotate the saved normal with one body while keeping the old Jacobian
without accounting for the derivative of that normal. A fixed normal for the
short substep is the simpler stated approximation. Genuine discovery at the
next substep replaces the geometry. For an unchanged static plane the stored
normal is constant and this gap is exact for the selected source point; it
still does not discover previously omitted corners.

This approach issues no SDF query, plane-corner scan, optimization, candidate
admission, or manifold reduction inside the position loop. All witnesses remain
the original at-most-eight selected contacts for that substep. It deliberately
does not implement the rejected full-pool reselection proposal.

### Bound the update without changing its mass/inertia ratios

For the first candidate, compute

`correction = min(0.005, 0.25 * max(0, -s - 0.0015))`

and `lambda = correction / K`. Apply the existing signed mass/inertia update.
This scalar cap limits linearized separation correction at this row; it does
not guarantee every point of a body moves by at most 5 mm. The frozen floor row
demonstrates that distinction: 12.315 mm of scalar correction corresponds to a
19.736 mm surface-motion bound.

If the cap is intended to bound changes of the assumed local contact plane,
also form each dynamic body's bound

`B = length(dx) + shapeRadius * length(dtheta)`.

Scale the **same** multiplier for both bodies by
`min(1, surfaceCap/B_A, surfaceCap/B_B)`, ignoring a zero bound. A proposed
surface cap of 0.005 m makes this a clear per-row trust bound. Never clamp each
body's translation or rotation independently: that would alter the contact's
mass/inertia distribution. The cap does not prove convergence or coverage, and
many rows can still accumulate greater movement within a sweep. Keep the actual
cumulative-motion guard and log the maximum per-row correction and per-body
cumulative correction separately. Do not treat a per-row cap as a per-sweep cap.

### Velocity impulses, cached state, and sleeping

Keep the current nonnegative accumulated normal impulse and friction-disk
projection. Apply a valid warm impulse exactly once per substep, then allow
later velocity iterations to reduce it. Reuse only matching body/shape revisions
and contact identities with compatible normals. Do not accumulate or warm start
these split position impulses. A timestep change would require scaling or
clearing prior velocity impulses; a newly constructed four-substep fixture
starts with an empty cache and has a fixed substep duration throughout its run.

At the end of the tick, calculate links, impulse-cache eligibility, and reported
residuals from the current transformed selected anchors. This is an **algebraic
fixed-anchor residual**, not a fresh SDF maximum and not a certified SAT bound.
Rename or explicitly relabel the metric. The external independent SAT and exact
floor checks must remain the acceptance authorities. No geometry call belongs
in the final reporting path under this cycle's rule.

Preserve island support, wake propagation, 0.4 s hysteresis, and the existing
physical velocity thresholds. Since split corrections leave those velocities
unchanged, also track correction translation and rotation per outer tick. A
body whose pseudo-position motion rate exceeds the same 0.05 m/s or 0.05 rad/s
limits should not accumulate quiet time. Retain a small algebraic residual
criterion (for example the existing twice-slop relationship); do not enlarge it
to the full 25 mm SAT budget simply to force sleeping. Independent benchmark
observations must still verify that the entire pile actually stops moving.

## What remains unproven

The audit establishes the full-strength correction, its exact pose change,
and the need to distinguish a scalar row cap from a surface-motion cap. It does
not establish that the chosen slop, relaxation, caps, or iteration counts will
settle the pile. The sharp-feature changes, incomplete selected support set,
warm-cache identity, and coupled constraint order can still matter. These must
remain visible in the small regressions and the full 360-tick result.

Removing refresh sweeps does not itself promise a 4.5 ms step. Four substeps
also double the genuine discoveries compared with the prior two-substep
engine. A measured profile must separate geometry discovery, field projection,
candidate processing, and reduction before asserting the remaining cost.
