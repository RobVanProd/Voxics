# Cycle 2 solver reuse audit

Read-only research and source review before a new solver candidate. No physics
candidate ran as part of this audit. The current implementation is the seven-pass
Cycle 1 source; the collision representation is being repaired separately.

## Finding

One full discovery per substep is a reasonable next measured candidate after the
isolated geometry checks pass. Deleting five discovery calls alone is unsafe:
the existing final pass supplies residuals, links, cache entries and sleeping
eligibility as well as contact geometry.

The current code already preserves important invariants: gravity and warm
impulses apply once per substep; position impulses never enter the velocity
cache; cuts invalidate affected cache entries; whole dynamic islands sleep and
wake together; a static support does not connect otherwise separate islands.
Keep those invariants and the existing warm-snapshot replay tests.

## Proposed minimal two-discovery schedule

1. At each substep start, rebuild broadphase and full manifolds at current poses.
2. Preserve those rows, apply gravity and warm impulses once, and run the same
   velocity sweeps. Record only actual solved velocity impulses for warm reuse.
3. Integrate poses, then run the same two position sweeps over retained rows.
   Re-query each physical source witness against the current opposing field on
   every visit. Recompute moment arms and rotated inertia as the code does now.
4. After the final substep, freshly query the retained witnesses again. Remove
   separated/invalidated features rather than keeping their old separation.
5. Build final residuals, links, cache entries and sleep checks from that result,
   subject to the validity conditions below.

Step 4 measures a **fresh retained-feature residual**, not automatically the
maximum from a fresh full manifold. Preserve the existing missing-feature
regression's independent fresh-contact comparison. Any changed interpretation
must stay explicit; do not weaken the test to mirror the new implementation.

## Actual rigid-motion envelope

Let `dt_s` be the substep duration, `v_i` the velocity at discovery, `w_i` its
angular velocity, `R_i` the maximum local distance from COM to a shape-bound
corner, and `h_i` its voxel size. The current predicted travel is

```
T_i = (|v_i| + R_i |w_i| + |gravity| dt_s) dt_s
s_ab = contact_margin_voxels * min(h_a, h_b)
M_ab = T_a + T_b + s_ab
```

Broadphase expands each body's bounds by `T_i + contact_margin_voxels * h_i`.
Narrowphase receives `M_ab`. Sleeping and static bodies currently have zero
predicted travel. Contact impulses and positional corrections can move a body
farther than this pre-solve prediction.

For two poses with no COM/geometry edit between them, the displacement of any
physical point is bounded by

```
D_i <= |x_i - x_i_at_discovery| + 2 R_i sin(theta_i / 2)
```

where `theta_i` is the relative orientation angle in [0, pi]. This bounds the
endpoint, not the full intervening path. Checking only the final pose could
miss an excursion or a complete rotation.

A simple conservative implementation accumulates the path budget after EVERY
integration and positional correction since discovery:

```
P_i += |delta_translation| + R_i |applied_rotation_vector|
```

Use the rotation vector passed to `integrateRotation`, not a wrapped angle
recovered from final quaternions. This bound includes the actual integrated
post-impulse velocity and every NGS correction, including motion out and back.
It may overestimate travel, but does not hide a path excursion.

For each possible pair, require `P_a + P_b <= M_ab` for the physical-motion
envelope. A conservative O(number_of_bodies) sufficient check is

```
h_min = minimum voxel size in this world
b_i = T_i + 0.5 * contact_margin_voxels * h_min
require P_i <= b_i
```

The two half-margins sum to no more than `s_ab`; each body also remains inside
its own expanded broadphase envelope. Keep only a documented floating-point
comparison allowance, not a new physical margin. This guard may reject a
deep initial-overlap correction even when the old seven-pass scheme could
rediscover contacts. Such a rejection is useful evidence, not a reason to
silently raise the budget.

Reset the motion origin/budget only at a genuine discovery. Check after each
pose mutation and report the body, substep, actual budget use and available
budget. An exceeded bound must trigger an explicitly counted rediscovery or
an explicit failure such as `CONTACT_MOTION_ENVELOPE_EXCEEDED`.

**Scope:** this proves only a rigid-motion envelope. A margin measured in
interpolated/normalized field values is not automatically the same physical
distance. Field approximation, local surface search, manifold reduction and
source-normal filtering require separate coverage/error analysis. Passing this
guard does not establish general CCD or prove that eight retained contacts
cover every new feature. The frozen independent voxel oracle remains necessary.

## Cache and sleeping conditions

- New face/edge minima can move while retaining a primitive ID. Warm matching
  needs geometry revisions, compatible feature/region identity, normal agreement
  and a bounded witness displacement. An ID match alone must not transfer an
  old impulse to a substantially different lever arm.
- After final normal refresh, rehydrate warm data from actual `solved_impulses`
  using the compatibility rule. Project tangent impulse into the new tangent
  plane and preserve the Coulomb bound. Do not relabel an old impulse with a new
  normal without checking it.
- Preserve conservative waking before inactive-pair filtering. A newly awakened
  island must retain floor and body support contacts on its first active tick.
- Low speed is insufficient for sleep if contact coverage is invalid. Preserve
  complete-island quiet time, static-support connectivity and fresh residual
  checks. Do not replace the final geometry audit with stale support links.
- New replay-relevant persistent state must participate in snapshot/reset and
  canonical hashing. Keep the existing snapshot test with populated warm caches.

## Isolated-test review

The frozen pair test correctly distinguishes static SAT, tick-1 response, and
recovery by tick 60. Discovery alone cannot reduce fixed-pose SAT. It disables
sleep and gravity, checks finite state, reports first recovery and later relapse,
restores the exact initial hash and compares every replay hash. Recovery by tick
60 must not be reported as a tick-1 pass. Report any substantial pre-recovery
increase; the recorded maximum is not itself a no-worsening assertion.

A flat support test must establish a useful footprint, not merely three nearly
coincident noncollinear contacts. Conversely, a real corner/edge intersection
can have a point manifold: do not invent three or four contacts for every pose.
Report raw candidate/query counts as well as retained counts. If rows use
`phi / |gradient(phi)|`, label that a linearized constraint residual and report
raw signed-field values separately; neither is the independent SAT depth.

## Archived timing evidence

Analysis of existing `reports/fix3.csv`, with no new simulation: arithmetic mean
tick 28.769977 ms, narrowphase 26.233058 ms, broadphase 0.617761 ms, solver/finish
1.815967 ms. Narrowphase accounts for 91.18% of recorded total tick time. These
stage means are not a prediction for the new geometry or two-pass schedule.

## Primary sources

- Erin Catto, *Solver2D* (2024):
  https://box2d.org/posts/2024/02/solver2d/ . Local-anchor separation refresh is
  approximate; positional correction impulses are not velocity warm impulses.
- Macklin et al., *Small Steps in Physics Simulation* (2019), section 4.2:
  https://matthias-research.github.io/pages/publications/smallsteps.pdf . Reusing
  contacts can miss collisions after trajectory changes; margins mitigate that
  risk, and the paper discusses manifold refinement as a further remedy.
- Erin Catto, *Simulation Islands* (2023):
  https://box2d.org/posts/2023/10/simulation-islands/ . Whole-island sleeping and
  immediate wake propagation; static bodies can be shared across islands.
- Erin Catto, *Contact Recycling* (2026):
  https://box2d.org/posts/2026/10/contact-recycling/ . Relative-motion and rotation
  tolerances govern reuse; excessive reuse can make contacts overly stable.
  This informs the audit, not a claim that Voxics implements that algorithm.
