# Voxics PRP-02 | the pile settles, but the step still runs long

**Gate 1 remains open.** The opt-in solver settled all 216 pieces at
tick 140 (2⅓ seconds) without exceeding the original overlap limit on the required
pile. A separate opt-in implementation then cut the crowded portion's
time by **37.56%** without changing that motion. Still, every one of the
120 crowded measurements exceeded 4.5 ms. Three of eight additional
piles fail a physical check. No change to acceptance limits, no promotion,
no full-building or game-performance claim.

[Study brief](../prp02-voxics-brief.md) · [Decision log](prp02-log.md) ·
[Original gate](../gate1-plan.md) · [Reproduction commands](prp02-r9.md#reproduce)
· [Negative controls](prp02-r9-controls.md)

## What changed for a player?

The test represents loose rubble, not a whole building. The original
solver kept one stack moving, and a different pair overlapped too far.
The research solver fixed both on that pile. When we disabled sleep,
the worst final-second speed dropped from **226.3 to 5.0 mm/s**.
That argues against a timer simply hiding motion. It does not imply
every stack ought to be stationary.

We nearly kept a bad fix. The first version passed the pile but made
the next hit on existing rubble move a lower block just **17.4 mm**,
short of the required 25 mm. The second version let the original
solver handle short chains. The lower block then moved **55.4 mm**,
the upper one **564.4 mm**, and both settled again. Two offset controls
kept old rubble undisturbed. [Why the first version failed](prp02-controls.md)
· [Preserving the next hit](prp02-horizon.md)

## Three frozen candidates, three decisions

| Attempt | Change | Decision |
|---|---|---|
| [1 · R4A](https://github.com/RobVanProd/Voxics/commit/ecc3c7a3f654c5daff97e857784f107aa95d7e6c) | Seed the solver from simultaneous reactions across the moving group. | [Required pile physics passed](prp02-r4a.md). Rejected on repeat hit and timing. |
| [2 · R4B](https://github.com/RobVanProd/Voxics/commit/5c3a6fb8d8e306a7922d21b051a2ca973433118f) | Seed slow support only for loaded chains longer than the four ordered sweeps can traverse both ways. | [Pile and repeat hit passed](prp02-r4b.md). Keep as an experimental setting. Timing and generalization still fail. |
| [3 · R9](https://github.com/RobVanProd/Voxics/commit/6aa202c8777f2fedb564a7b5d3f332d547d679c2) | [Reuse query work, order cached contacts and parallelize independent components](prp02-fixed-work.md). | [Faster on average](prp02-r9.md) at exactly the same physical trajectory. No strict timing pass. Stop at 3/3. |

**Same required test.** Seed 1448040521, 216 irregular bodies, 23,368
occupied cells, infinite-plane-v2, 360 ticks at 60 Hz with four substeps.
One geometry discovery per substep, no extra sweeps for contact geometry,
same correction, speed, contact, friction, sleep and interaction checks.
Hash equality means *within each physical configuration*, including
reset/replay and 1/2/4/8 workers. Stock and R4B intentionally differ.

| Measured | Stock | R4B physics with R9 build |
|---|---:|---:|
| Asleep at tick 300 and 360 | 210, 210 | 216, 216 continuously from 140 |
| Occupied overlap peak, ≤25 mm | 26.871 | 22.510 |
| Floor / solver peaks, ≤25 mm | 6.022 / 10.687 | 6.022 / 10.687 |
| Full-pile warm matches | 92.37% | 89.80% |
| Additional layouts passing both physical checks | 0/8 | 5/8 |

Warm reuse got worse on the full pile. The separate >90% prerequisite
is for the six-cube column, which passed at 90.98%. Motion forecasts
still underestimate some displacements (795 exceedances vs 791 stock);
none broke the two-voxel motion cap. [Between-step checks on R4B](prp02-r4b.md)
cover the first 40 ticks only. There is no general continuous-collision
guarantee.

## Why the average isn't enough

Hold R4B **physics** constant and compare the earlier implementation
B (`530ae797`) with F (R9 fixed work). Four fresh eight-worker pairs alternated
BF, FB, FB, BF. Over 360 ticks, the median paired time saving was
35.54%; on ticks 36–65 it was 37.56%. Both comparisons won four
of four. The median of the four crowded means fell from 23.881 to
15.139 ms. The median of the four **maxima** increased from 37.656 to
39.626 ms. No samples were discarded. [All runs](prp02-r9.md)
· [Per-tick clocks](../../reports/prp02/r9-primary.csv)

The worst individual eight-worker F caller measurement was 77.680 ms. Shared
cloud hardware adds noise, but even choosing the fastest of the four
calls separately at every tick leaves **86** misses and a crowded
mean of **12.068 ms**. At tick 34, even the solver alone took
5.049–6.973 ms. Eliminating all detailed pair detection for free
would not be enough there. [Burst arithmetic](prp02-bursts.md)

## Was PRP-02 useful?

It changed what we tested. These are specific decisions, not evidence
that this protocol outperforms another agent or a matched human team.

* **Earlier warning ≠ earlier impulse.** At tick 34, substep 2, a two-step forecast suggested
  27.413 mm, yet that feature remained 0.716 mm clear one real substep
  later. Solving just the pair spoiled a simpler control. Solving the
  connected group handled both frozen cases without dropping loaded
  rows. [Earlier warning](prp02-swept-lead.md) · [Group test](prp02-impact-block.md)
* **Balance ≠ arrest.** All 84 recorded six-piece inputs could carry
  gravity statically. The one-step test excluded stopping
  their actual motion on 59 inputs; 24 were unresolved. The investigation switched from
  replacing loads directly to finding a bounded starting impulse in
  body-motion variables. [Static test](prp02-static-support.md)
  · [Variable change](prp02-primal.md)
* **Fewer samples ≠ the same answer.** Deleting patch search lost
  the deepest *selected* penetration in 12,803 of 52,337 dynamic
  pair calls.
  The retained build reuses identical samples and guarded field work instead. Probe
  count dropped from 78,655,499 to 56,030,176 for the same 63,861
  pair calls and 231,400 solver rows. [Ablation](prp02-roles.md)
* **Reproduction ≠ portability.** A fresh local checkout on the same
  host rebuilt all three benchmark binaries byte for byte. Each of
  three configurations passed 55 CTests and ten assessment checks.
  The complete four-worker checked replay also matched. A separate
  reviewer recomputed the primary statistics and verification receipts
  from archived code and frozen data, not a second independent timing
  campaign. [Rebuild](prp02-fixed-prereq.md#clean-checkout-replay)
  · [Geometry and checks](prp02-r9-controls.md)

The experiment began 2026-12-12 at 03:35 UTC on `2efb552`. The three
freezes and all planned falsification checks finished by 10:53 UTC.
The 24 hours were a ceiling, **not** elapsed time. No human intervention
was needed during the run. When the original workspace disappeared we
restored a published tree, rebuilt evidence and repeated the interrupted
comparison, rather than combining old and new timings. The ledger records
failed attempts and individual resource observations. The primary matrix
alone used 575.035 wall seconds and 929.608 user CPU seconds including
observation and replay. No complete compute, token or billing total.

## Next decision, not a fourth attempt

1. **Prioritize physical coverage.** Keep the mandatory layout and the
   eight additional ones. Pair [the i=1 excess with i=5's near pass](prp02-transfer-impulse.md):
   forcing the same early response improved 25.218 → 21.230 mm but
   worsened 24.989 → 27.539 mm. Test whether current loaded points
   and upcoming contact coverage can distinguish them before choosing
   an impulse. Do **not** just broaden activation. For i=4/7 track
   [connected side supports](prp02-transfer-groups.md) earlier;
   i=7 contains real late movement. [Even granting every closed sample](prp02-load-expanded.md)
   was usually insufficient. Do not force sleep.
2. **For timing, isolate both clocks.** Replay tick 34 and the crowded
   window with separate costs for the longest collision jobs and the
   response of each connected component. Preserve contact words, caps
   and replay. Require a measured reduction in sustained over-budget
   work as well as the unchanged maximum-step requirement, not just
   a faster mean. Neither extra threads nor quieter hardware alone has
   been shown to meet the target.

These proposals require a new bounded direction under the
[three-attempt rule](../gate1-plan.md#bounded-debugging). There is no
fourth candidate, new structural gate or renderer work in this study.
