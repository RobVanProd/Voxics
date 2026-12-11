# Native floor-slot shadow, Dec 11

**Read-only result, not a solver change.** A general rule finds the difficult
support event without knowing its tick or feature ID. The same rule finds
enough other events that it should not be enabled as a drop-in fix.

The single plane discovery records all base-margin corners when there are
one to three penetrating rows and at least one omitted near row. Pair-local
capture is merged serially. A body with any staged non-plane contact row
is excluded. At the existing stock velocity result, the shadow requires an
omitted corner to cross the plane after native drift/rotation. Each alternative
keeps all penetrating corners and tries one real near row. It reconstructs
stock cache matching and solves on copied bodies with the original warm
normal/friction passes, using the same pre-solve velocities and gravity
increment. Candidates must have finite state, nonnegative loads and no kinetic
energy increase over the gravity-kicked starting state. The score is the lowest
height across the recorded anchors, not the height of the newly inserted
corner. A no-improvement result leaves the stock selection as the recommendation.
No new geometry discovery occurs. This is a bounded-in-phase experiment,
not a per-event timing claim; the number of alternatives is not production-bounded.

The second run evaluates the normal position projection on the same scratch
copies using the same stored-anchor algebra and surface-motion cap. Its
outcomes matched the first version across the seven toy logs and the wide
case: adding this position solve did not disambiguate the candidate. Neither
shadow changes actual impulses, poses, cache, sleeping or wake behavior.

| Case | Distinct violated slots | Strictly improved alternatives chosen |
|---|---:|---:|
| Isolated slab, original location | 6 | 5 |
| Isolated slab, shifted sideways | 13 | 7 |
| Isolated slab and floor shifted | 19 | 7 |
| Two slabs / mixed (each) | 19 | 12 |
| Compact control | 8 | 6 |
| Flat control | 8 | 7 |
| 216-body frozen pile | 45 | 38 |

At the previously identified event, the rule independently picks feature 54
in all three isolated setups. Stock predicted overlap is 0.34434 mm at the
origin and 0.08876 mm in the other two. The winning shadow pose overlaps by
0.05750 mm in all three. This objective is local to a substep and explains why
the rule selects feature 54, not feature 0 (previously best over a pinned full
trajectory). Positions after the event and eventual sleep under this rule were
not tested, because we never applied the choices. Different counts among the
three stock continuations show that choosing correctly once does not fix later
translation drift.

The four-worker projected shadow and both one-/four-worker nonprojected
shadows match all 360 stock physical hashes. All three retain exact reset and
within-run replay, 210/216 sleep at five and six seconds, 26.870541 mm independent
SAT, and 6.022347 mm floor intrusion. These are *read-only controls*. Applying
the 38 recommendations would change the gate trajectory; no improvement or
degradation of that trajectory is claimed. The historical strict gate remains
unqualified. Every toy trace (frame, contact, sleep and substep) is byte-identical
to its archived stock trace at both worker counts.

## What has to change before an opt-in trial

Do not apply this as a late repair after the live solve. First stage all pairs
once, then constrain the activation rule using the actual contact episode and
conservative query connectivity (not just staged rows). Use the same captured
anchors for all options and finalize the manifold before live cache hydration,
velocity impulses, or position projection. The next census should record raw
query-graph isolation, prior support state, and whether an omitted corner is
still approaching after accounting for angular motion; preserve the controls,
including every case that falsifies a discriminator. Do not tune a minimum
improvement to the tall slab's known answer.

If subsequently needed, the canonical support epoch must be a World-owned
state transition, not an environment variable, wall-clock event or probe
global. Key by body and plane identity/revision. Enter on a verified native
intervention, remain while the same valid support representation is active,
and make any exit (lost support, competing contacts, edit, replaced body,
changed plane) explicit before reusing the canonical relative reducer.
Sleeping bodies skipped by discovery are not evidence of lost contact; define
event-driven invalidation and revalidation on wake. Stage sorted epoch
transitions transactionally, store them in baseline/reset and rollback, and
include active epochs in state hashing. Use physically normalized tangent
coordinates with deterministic tie handling; never hardcode a tick or feature.
A future test must capture a baseline before and during an epoch, inject
a failed edit, wake/contact transitions and parallel replay, then requalify both
slabs, all translated poses, controls and the frozen wider scene before promotion.

Reproduce with [run.sh](../reports/plane-native-slot-shadow/run.sh).
[Machine summary](../reports/plane-native-slot-shadow/summary.json).
