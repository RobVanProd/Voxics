# Frozen retained-fragment materialization test

Published base 410e654d21d0ab1c6ee4d54eb3b727b27addd9ed, identical local tree
dc98371778c3980f89aed299dd757be3a018de17. Fictional voxel game tokens,
not real shapes or demolition. Measure the existing native live static
split; keep the real rollback-owned source map and staged World.

## Experiment

Use one fixed 12-cell detachable game prop and one removable connector
with synthetic retained masses of 64, 1,728 and 13,824 occupied cells
(4, 12 and 24 cells on a side). The connector, the detached palette,
crop coordinates and stock integration are unchanged across the scale.
Fix output body IDs and pose/mass observations. Add a signed-precision
variant using non-dyadic voxel size, mixed density and non-identity pose,
and an invalid anchored-crop mass/inertia case. Retained crop starts at
a nonzero source offset; multi-brick cases cross native voxel boundaries.

Before implementation, measure the pinned existing exact halo/tree
field policy with resets and initial shape construction outside timing:
12 alternating/rotating warm replicates per scale. As a separate
scratch-only instrument, separate initial and edited brick connectivity,
retained map/World copy, anchored and loose crop/bounds/write work, their
mass calculations, live source removal/moments, rebuilt
retained/child collision fields and one stock step. Count actual anchored
writes, surface tests, moment updates, occupied bricks and field bricks.
Do not put timers/counters into the production path. Paired timing on
the review patch must use unchanged CPU affinity, work and boundaries;
archive the uninstrumented end-to-end distributions as a separate receipt.

## Bounded conditional optimization

Only if the dead crop is material, optionally avoid building exactly
the anchored temporary map that is never published. Never mutate the
caller's original World/state prior to successful validation, remove
any rollover journal, skip crop validation, alter the dirty set, or
change the detached build/order. In particular, the anchored crop's
old mass/inertia and finite pose checks must still reject the same
cases: the retained map's differently framed history is not a substitute
for the same canonical cropped accumulation. One guarded optional path
only; keep all existing and default entry points behaviorally intact.

Qualify as a useful component optimization only if the largest frozen
retained case spends at least **0.5 ms median** on the discarded crop
and the optional exact mode removes all of its **voxel/mask writes**
while reducing median total non-field preparation by at least **20%**.
Canonical validation moments may still be evaluated; report their cost.
Whole-step changes and noisy/heavy tails must be reported separately even
if unchanged. Require exact raw signed field/certificates, packed payload,
mass/inertia/poses, canonical IDs, detachment with controls and prior
1/4-worker rollback/material-moment tapes. Rejected multiple/no-anchor
and bad moments must leave old state and shapes unaltered. Run the
existing official research and default checks. At most three
substantive fixes; stop with a precise measured negative rather than
relax criteria or attempt broader graph/copy redesign.
