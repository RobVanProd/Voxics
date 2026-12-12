# Voxics PRP-02: strict Gate 1

**Research branch only.** [Brief](../prp02-voxics-brief.md), [unchanged contract](../gate1-plan.md),
[historical floor, not a strict pass](../cycle6-plan.md). The prior three-attempt Cycle 6
is complete. This separate PI-authorized 24-hour run starts 2026-12-12 03:35 UTC
and must end by 2026-12-13 03:35 UTC. No Gate 2/3 or production changes.
Freeze each physical candidate before measurement; archive failed results.
Preserve the original fixture, discovery budget, contact caps, sleep/finite-state
guards, and separate strict physics and <4.5 ms maximum timing judgments.
No request for a manual decision at routine checkpoints.

## R0: earlier warning or last-instant change? 03:35 UTC

Base 2efb552298e55cdf87c5720f8a5f36754975e5ef, branch head verified.
Use the stock [peak observer](gate1-peak-attribution.md#reproduce-from-the-repository-root)
and the two compact replays before any solver edit. Reproduce both final occupied
overlap scores (tolerance 1e-12 m), stock velocity/selection, and archived hashes.
Contradict the checker with a deliberately wrong crossing/transform.

- H1: unmodified 34.1 or .2 discovery already predicts a near excess on
  a closing patch and an admissible response could protect that patch.
  H2: the actionable speed/rotation is created **inside** the simultaneous
  response after those discovery inputs were fixed. H3: a sampled axis,
  feature alias or time interpolation artifact creates the apparent excess.
- Compare ten, five (without neighbor) and independent intact non-peak pair.
  Evaluate frozen pre/post velocities against actual integration. Compare
  continuous interpolation to analytic endpoint SAT with a stated bound,
  not a claim about an unobserved future path. Track precursor false positives.
  Reject a predictor that needs future body IDs, future contact data or post-hoc
  feature selection. If timing alone cannot explain the result, change question
  to representation, coupled velocity constraints or conservative detection.
- Cost forecast: minutes of CPU build/compact replay; no 216-body timing until
  prerequisites and diagnostics support a candidate.
- Independently test the six-vs-five sleep reproduction after R0. Separate
  positional lift from velocity work; a failure to sleep is not license to
  loosen the thresholds. No additional human intervention; no active jobs at
  entry. Next command: build the stock probe as in the linked reproduction.

### R0 outcome, ~03:44 UTC

[Reproduction, bounds and decisions](prp02-swept-lead.md). All old receipts
match. New observer: ~4 wall s; 20 compact refinement records including
resets ~56 wall s / ~56 user CPU s. Root independently ran 53 research
tests and 10 assessment contracts at pristine 2efb552 (73.42 s CTest,
log SHA-256 `10355cd854ea2b6114fdf90d489b34433afd5e47e7e587cbaecaa0bdfbf12c78`).
No engine attempts, no qualification, no human intervention. First plan
publication by parent at `5568169fd383bf29b88b5777e0918229b846d0aa` after
CLI push lacked authentication; the verified tree matched exactly.

H3 rejected on these cores: the crossing is real under the native trajectory.
H1 only partially supported: the .2 two-horizon warning is visible but also
flags the neighboring pair. The worst predicted .2 row ends *clear* after
one actual step. H2 is not a complete explanation: the warning precedes
the .2 solve. Smaller steps dramatically reduce overlap in these subfixtures
but can make the control stop sleeping. Do not change the reference step.
Next: R1 below, then revisit actual torque coverage, not a blind early impulse.

## R1: is a stationary equilibrium admissible? 03:44 UTC

Keep the original six target bodies, bottom five and a peer as a challenge.
Reproduce the published work and inspect late stock *forces*, distinct from
motion. A supported stationary column needs a compressive Coulomb reaction
that balances both gravity and torque on each body using only active
nonpositive-gap rows. Competing ideas: the retained patch necessarily rocks
under weight, or a valid equilibrium exists but the solver fails to keep it.
Test frozen configurations against gravity **without** trying to stop moving
bodies. Look for independent per-interface center-of-pressure inequalities
or a reproducible feasible wrench certificate (verify residuals relative
to weight and moment, disk and nonnegative loads). A failed numerical search
alone is inconclusive. Include known feasible and impossible controls and
check how the effect differs between six and five; inspect whether energy
injection can be avoided when support is feasible. Minutes of CPU expected.
No new live physics, no forced rest, no change to sleep eligibility.

### R1 preliminary, 03:49 UTC

Constructive vertical loads balance all 84/84 recorded six-body configurations
while the nominally easier five-body control has five infeasible top patches.
A post-hoc one-step check that also includes momentum is much stricter:
a top-only torque inequality rules out exact arrest on 59/84 six-body inputs.
Gravity balance is a plausible starting *guess*, not permission to set speeds.
R0 was published at 9c5e0febc1462844723b9cabd9fbb09a0d4ca07c; parent repeated
the lead calculation byte-for-byte using the same probe, geometry and detail
artifacts. No new engine branch or change in pass criteria.

### R1B pre-check, 03:49 UTC

Question: is a bad warm start necessary for the sustained velocity residual?
Use the exact static-load certificate as an alternative warm *seed*, on
frozen states only. Preserve all 4 sweeps, the normal/friction law and
contact set. Keep stock on uncertified states. Do not apply the static seed
and cached impulses together. Controls: zero initial momentum at the same
poses should balance if fully supported; a cold zero-impulse seed and
unaltered warm solver provide baselines. Report work, absolute loaded
residual, velocity, cone, tip speed, and fallback frequencies.
Discriminator for a live warm-start attempt: in the six, five and peer at
132–133 and 116–136 require no increase in positive velocity work or summed
absolute normal residual vs stock, at least 50% less residual on the six
at 132–133, and no new terminal tip-speed failures. A detached comparison
cannot quantify the later position correction or imply a trajectory.
No measured physical revision. Expected cost seconds.

### R1 and R1B outcome, ~03:52 UTC

[Support, exclusions and warm-start falsification](prp02-static-support.md).
The six has support but cannot be instantly stopped in many states. A
certified equilibrium warm start alone fails the prespecified wider
controls. Retain static wrench and impossible-overhang tests for any later
joint solver. Work-ledger receipt `210918ed3628d2e2f0652053a615c35a8a913c66f2c0aa1270f908b522d6d4c8`,
5.49 wall s. Prior slip, new support and seed comparisons took 8.12,
1.38, 2.57 wall s (8.01, 1.18, 2.34 user CPU s). No engine attempt.

## R2: can admissible four-point choices fix the occupied overlap? 03:52 UTC

The prior upper bound tested velocity coverage of five omitted points,
not the actual geometry objective. Change the question: in the *last*
frozen substep alone, does **any** set of four penetrating geometries in
the affected bucket, including its deepest, produce an acceptable occupied
depth? Exhaust the detached algebra (expected <1000 choices) with the
real prior cache matching, all other rows fixed, but other bodies free to
respond. Include a separate tally retaining currently loaded stock points.
Same five-body control, same strict 25 mm criterion, all four velocity and
two position sweeps; reproduce the base poses/impulses before trusting any
counterfactual. This generous set does not impose the full stock area policy.
A pass would still need a causal selector and trajectory test. If none,
reject final-substep subset choice alone and look *earlier* or at coupled
response. No engine change. Cost forecast minutes.

### R2 result, ~03:55 UTC

[Full comparison](prp02-last-patch.md): 0/816 choices in the ten and
80/84 in the five meet the actual overlap objective. Last-patch selection
alone fails even without area/persistence preferences. 2.13 wall s,
2.04 user CPU s (excluding compilation); sanitized calculator matched.
No engine change. R1 published at aa52e1c1b6a50560f41e7b6a8ee392cbd5c7f8a0;
parent reproduced both JSONs using the same frozen input artifacts.

## R2B: sensitivity one discovery earlier, 03:55 UTC

Prespecify the same diagnostic matrix at 34.2, where every retained row
is still speculative. Require the closest point and three of the other
canonical near points (no far displacement). One ordinary, fresh,
unmodified 1/240 s successor after each detached endpoint; carry the
correctly updated cache. Reproduce stock after both steps, all poses and
actual velocities exactly before using the score. Report how often
unchanged successor geometry stays within 25 mm in both ten and five.
If nonempty passing subsets exist, assess causal discriminators such as
the .2 endpoint's unimpulsed one-step forecast, warm-support retention
and patch width before trying any implementation. Do not use future
geometry, stock loads, row IDs or case labels in a candidate. Matrix only,
no live selection rule or engine revision. Minutes of CPU forecast.

### R2B outcome, ~04:03 UTC

[Early patch](prp02-early-patch.md): 398/455 in ten including 18/36
single-point replacements; 364/364 in five. Unimpulsed prediction is
not an adequate selector. Exploratory 34.1 adds 3/10 and 165/165. Full
final receipts cost 7.78 + 3.00 wall s (7.70 + 2.95 user CPU s) excluding
build and exploratory passes. R2 published as ec8b85618e4d7988075adf3a63f6092c05be9fa5;
parent independently reproduced the matrix from frozen executables/input.
No physical candidate or human intervention.

## R2C: causal footprint vs early load, 04:03 UTC

The near patch has no reusable positive load; do **not** generalize to
replacing penetrating points or moving persistent contacts. With no
future input, compare (a) depth or time-first, (b) normal closing work
using effective mass, (c) geometric coverage using both bodies rather
than just one. Keep the nearest and all available reusable supports.
Apply the ordinary −Y world-space projected footprint loss budget
(perimeter × match distance + π × distance²); report the one-swap subset
separately. Require the two known 25 mm checks; an unexplained or
fragile winner is not enough to select a live revision. Examine whether
time/order rather than impulse geometry explains the result and seek
an unrelated held-out challenge first. Expected cost seconds to minutes.

### R2C outcome, ~04:07 UTC

[Response order](prp02-order.md) defeats the wider interpretation of the
single-point change: stock passes 19/24 permutations against the swap's
18/24. No rule chosen. 4.05 wall seconds (3.82 user) for final comparison
excluding build. No measured engine revision. Parent published R2B as
d611d613d14911df0f00bacea53cf88ece48a6a7, independently reproduced the
34.2 JSON from the same inputs and executables. No human interventions.

## R2D: change the response question, ~04:07 UTC

At 34.2 of both compact cases, hold *all* stock anchors fixed. Compare a
simultaneous normal and sliding/sticking block on just this pair within
the four nominal velocity rounds against complete frozen-island coupling
as an offline accuracy reference. Feed only verified impulses, not hand
picked velocities or contacts, to the ordinary positional algebra and
next unmodified discovery. Can better actual normal/friction residuals
deliver ≤25 mm in both? Require measured impulse-cone/terminal work,
independent dynamic reconstruction, stock control and stable response to
row permutation on the solved block (1e−8 m/s). Record failure of any
convergence or conditioning check. If this fails, shift away from a
last-instant tie-break to the change of active constraint set itself.
Run a held-out test before spending an engine revision. Minutes forecast.

### R2D outcome, ~04:12 UTC

[Only the component solve passes both](prp02-impact-block.md), 24/24
order challenges apiece. Solving the pair alone breaks the control.
The additional cache-seed check exposed another defect: radial clipping
after a non-scalar inverse can move a valid sliding solution. A scalar
tangent step preserved the solved point. Diagnostic only, 6.41 wall s
(6.31 user) excluding build and exploratory runs. R2C published as
3a0a1aab2c8e639dff45533a00878d199e720f9e and parent reran script with
matching receipt. No measured engine revisions or human interventions.

## R2E: exposure, perturbations and a withheld impact, ~04:12 UTC

Instrument pristine 216-body stock to count changes that a possible
*discovery-only* trigger could make. Start with all-positive, base-margin,
four-point dynamic patches with no positive warm impulse and at least
one free closing speed exceeding the real target. Separate complete
support turnover (old in-margin impulse that cannot be reused), all-four
imminent vs any, new cold patches, and other geometry. Record bounded
component sizes and frequencies and hashes; do not decide by body IDs
or a specific tick. Check 34.2 target presence. Before engineering a
candidate, use the earliest independent qualifying event(s), excluding
either known stack if available; otherwise predeclare independent
perturbations. Reject a predicted fix that newly crosses 25 mm, needs
silent invalid reactions, or changes already accepted physics controls.
Distinguish tiny isolated-event residual from later position work,
settling, cost and qualification. Minutes of CPU forecast. No engine edits.

### R2E census, ~04:16 UTC

[Exposure on stock](prp02-turnover.md): 73 apparent cold impacts, 18
with lost prior load, four also closing across the whole patch. Initial
and all 360 states and observations match. Capture 14.07 wall/26.77 user
s; six-case verifier 8.90/11.38 s; census 0.38/0.25 s. Parent published
R2D as dcdff4dc926ed65514fd8ab4db4dee34e27eb34b, reproduced blocks.json.
No physical revision or human intervention.

### R2E transfer protocol, ~04:16 UTC

Test **all 73** where possible, distinguish the 4 full and 14 partial
turnovers from all others. Use stock 216-state snapshots; include every
body connected to the target through the next recorded tick end, or
next tick if the event is at .3. Require exact unmodified pose, feature,
gap and impulse replay through the successor, not just a matching depth.
Solve the impacted component jointly from frozen input, preserve disjoint
responses. Use the scalar-disk seed control with four sweeps. Require
terminal residual checks from R2D. Report any failed solve or independent
new >25 mm overlap before considering a live attempt. These are not
tests of new collisions outside a frozen projection. No timing claim.

### R2E transfer result, ~04:19 UTC

[Held-out test](prp02-transfer.md). 73/73 recorded-start projections pass
25 mm, all three full-turnover holdouts improve at the end, but 28/73
in the broad set worsen. Additional stock replay 14.56 wall/27.48 user s.
Matrix 12.70/11.62 s and repeated identical table 12.53/11.42 s.
Census published as 58ce2469332522c148a89e3dbb69b0252e13f83b with parent
independent analysis of pinned artifacts. No engine revision yet.

## R2F: native reaction viability, ~04:19 UTC

Before writing any opt-in World path, reimplement a bounded dense
complementarity seed for small components in a standalone C++ harness.
A prospective active budget is ≤24 retained contacts, at most 48
proximal stages and 16 linearizations per stage, with explicit rejection
on overflow, nonfinite values, failed physical residual or cone checks.
Never pass unverified output to the engine. Check solved velocities on
the 73 transfer inputs against the independent Python reference, with
1e−8 tolerance, normal and tangent residuals <1e−8 m/s, cone <1e−9 N·s,
positive friction work per contact <1e−8 J, no positive terminal work.
Test analytical/corrupt controls, record rejected systems and time cost.
Any unexplained full-turnover mismatch blocks a live revision. Estimate
minutes of CPU time. Separately assess sleep before combining fixes.

### R2F result, ~04:26 UTC

[Native viability](prp02-native.md). 70/73 accepted, three explicit
oversized skips. All four full-turnover cases solve and reproduce the
projected depths to reporting precision. Verification 14.87 wall /
13.76 user s; earlier direct-only comparison 5.84 / 4.81 s. The dense
solve alone occasionally exceeds a frame budget; this is an accuracy
reference, not a timing result for World. Parent verified R2E transfer at
ebe14eb84c2b2de1b1bd97efd9c46e4ca0e2f9e1 and its script output. Zero
physical attempts or human interventions.

## R3A: cost and energy of rest support, ~04:26 UTC

A: the same native reaction preconditioner can be applied early enough
to avoid repeated velocity work and additional floor lift. B: a load
distribution is feasible but the *selected* rows cannot stop this motion,
or floor penetration is already over slop before a near-rest patch even
exists. C: static sticking via a cheap exact wrench balance can replace
most dense solves. First replay the 252 frozen states in R1; reject
unverified reactions and any count suggesting use on every support.
Use the same numerical/physical criteria as R2F; compare each velocity
and pose projection to stock independently. Profile the earlier stock
prefix for availability of quiet, already supported, zero-target contacts
before over-slop floor intrusion. Check full mechanical energy including
position work, not D alone, and separate transient correction of existing
penetration from sustained injection. Reserve independent columns in the
216-body recording for a no-ID exposure check. Prefer a fully causal
selective predictor. Estimate minutes of CPU time, no live edits yet.

### R3A outcome, ~04:31 UTC

[Reject broad dense support](prp02-rest.md). The 252 earlier inputs,
including 80 budget failures, isolate a position-work problem and a
cost problem. Added earlier stock prefix: no quiet six-body support with
its floor inside slop through 115. Capture 16.08 wall/17.03 user s,
pose build 5.48/4.45 s, direct analysis 18.31/17.79 s and checked/warm
54.52/53.93 s. Parent reproduced R2F at published 7e7137b0b59a3b2995384c246add5d397cd02bcf.
Zero engine attempts or human interventions.

## R3B: can the recorded contacts arrest motion with no position work?

Audit all 360 substeps × 4 in the stock 216-body pile, independent of
the isolated columns. For each rooted contact tree with active closed
zero-target rows only, test direct Newton-Euler balance of the **actual**
incoming velocity, propagated down from leaves. Use a constructive wrench
distribution checked per contact against Coulomb disks and per body for
linear and angular balance. No snapping or imposed zero velocity. Distinguish
no witness from impossibility. Count valid events, before and after imposing
a no-position-work condition (every selected anchor inside slop), first
opportunity and breadth. If this cannot reach the six before its original
deadline, explore the low-dimensional warm-start subspace suggested by
the tree rather than unrestricted new dense solves. Recheck exact stock
trajectory and controls. Minutes of CPU expected, no live revision.

### R3B outcome, ~04:36 UTC

[Stock tree survey](prp02-balance.md). Four all-stick witnesses on the six,
none in slop; its six in-slop opportunities all independently excluded by top
torque. 28.56 wall / 39.86 user s capture+build, 8.05 / 7.12 s constructive
and 7.17 / 6.35 s post-hoc top bound. Parent reproduced R3A and published
d34cedcf8931aeea36a16de031547c2bee91d737. No World edit or human intervention.

## R3C: is velocity bias better addressed by order or by load redistribution?

At the 252 R3A inputs, compare four stock sweeps with (i) reversing the
last two or alternating upward/downward row order, (ii) minimizing
post-warm kinetic energy along a nonnegative whole-component or per-patch
scale of existing reaction vectors, (iii) a patch coarse space carrying
translations with load-weighted contact distribution and Coulomb bounds.
No post-solve intervention. Test whether the coarse response addresses
the low-frequency normal residual left by aged warm loads. Keep exact stock
terminal impulses and pose projection as controls. Require ≥25% reduction
in six-body absolute normal work A on 132–133 and 134 independently,
no higher sum of positive D, no new tip speed breaches on the six or five
and no positive total D on the problem window. Report broader performance,
mechanical energy and any control regression. These are filters for the
next diagnostic, not new physical acceptance thresholds. Minutes of CPU
expected. If none passes, use the work decomposition to choose a distinct
reduced response rather than tuning a threshold. No engine edits.

### R3C outcome, ~04:38 UTC

[Coarse comparisons](../../reports/prp02/coarse.json) all fail.
Reversal does not remove energy gain. A translation-only patch seed
removes the six's positive D but misses the normal-work requirement:
2.237 vs target 2.158 J in 132–133, 1.318 vs 0.991 J on 134.
It introduces new tip-speed breaches at 126.3 on the six and 117.0
on the five. Matrix 6.27 wall / 5.80 user s. Parent reproduced R3B,
published 71fb3d73f725af94bc9507f39aa4b46cfd76fc8a. No World revision.

## R3D: can a finite spatial response near the old loads do better?

R3C changed patch resultants without giving each patch a free moment
response. The 24-row dense exact Coulomb root in R3A was too expensive
and sometimes unresolved. New premise: use only a **fixed small number
of coupled linearizations as a warm seed**. Test an equality-only
truncated force+moment response with local projection against a
linearization of the actual unilateral and slip projection. Use a
dimensionless proximal anchor inverse-square in the number of dynamic
layers (slow mode of a chain); compare one vs four linearizations of
the same shifted problem. Include the first unshifted equations as
residuals, not claims of convergence. Do not add compliance to physical
contacts; the subsequent four ordinary sweeps remain unregularized.
Same R3C thresholds and all 252 independent pose checks. If promising,
challenge on contacts outside the fitting window and report cost,
including any extra algebra. Seconds to minutes CPU; no World edits.

### R3D outcome and new premise, ~04:40 UTC

[Moment matrix](../../reports/prp02/moment.json): the four-linearization
case reduces full-window A 25.24 → 16.75 J with no new tip breach but
leaves +0.708 J D on 132–133, and barely changes 134. Reject this
regularizer. 4.84 wall / 4.34 user s; restored R3C reference repeated in
6.02 / 5.77 s. Post-hoc spectral audit at 133.0 found the two lowest
positive normalized contact modes near 0.00057 and 0.00084, far smaller
than 1/36. The velocity residual on 134.2 projected strongly onto one.
This suggests bending rather than a translation chain (fourth-order
rather than second-order softness). No engine edits or human intervention.

## R3E: predict and resolve the weak bending modes

Compute an *a priori* two-vector trial space: tilt each layer relative
to its parent about each horizontal axis in turn, matching point speed
at the interface centroid. Incremental tilt follows the squared number
of layers above the support (cantilever under distributed load). Compare
the trace Rayleigh quotient to the measured smallest positive normalized
eigenvalues of each closed tree. A useful discriminator is whether the
two-vector space accounts for >75% of post-R3D kinetic energy on the
six in the problem window, and predicts the low scale within 3×. Test
an adaptive proximal anchor using this Rayleigh scale vs inverse fourth
power, no velocity clamping, four linearizations and four ordinary sweeps,
the same residual/control checks as R3C. Include an active-set continuation
from the coarser shift to the predicted soft scale if full stiffness
diverges. Failure is not a reason to tune by tick. Seconds to minutes
CPU, frozen diagnostics only.

### R3E outcome, ~04:42 UTC

[Bending audit and earlier matrices](prp02-bending.md). 252/252
spectral estimates within 3×, 97.84% of R3D residual kinetic energy
in the two trial directions over 132–133. But four unrestricted
linearizations can make +0.155 J become +10.225 J. No variant clears
all controls. 5.94 wall / 5.44 user s. No physical revision.

## R3F: bound the search, not the bodies

Use a residual-decreasing line search on the same shifted equations
as R3E, checking the full shifted norm after every update (maximum
16 linearizations, 12 backtracks per update). Require the shifted
problem to converge within 1e−9 N·s; otherwise revert to the unmodified
warm seed. Record failure counts, unshifted velocities, D, A, exposure,
timing implications and all previous R3C filters. Compare 1/n⁴, the
bending scale and a second solve anchored to the first result. Do not
change physical constraints. Challenge successful responses with new
windows outside 116–136. Seconds to minutes CPU, no live revision.

### R3F result, ~04:43 UTC

[Guarded dual Newton](../../reports/prp02/trusted.json). All three
guards avoided the R3E spike by falling back to stock on **every**
132–134 six-piece input; none is useful there. Bending: 22/84 solves
in that column; 24 stalls and 38 work limits. 8.77 wall / 8.29 user s.

## R3G: change the variable and distinguish associated from physical slip

The old-load dual system has large redundant directions; a better
line search did not help. Test **body velocities as algebraic unknowns**
(36 rather than 72), applying no direct velocity edits. Solve a strongly
convex, regularized maximum-dissipation problem over full reaction cones
by primal Newton descent. Project onto the *joint* Euclidean cone:
this associated law can separate while carrying load, so it is **not**
the physical slip law. Use only as a candidate seed for the four stock
sweeps. Compare shift 1/n⁴ vs predicted bending and, separately, restore
unilateral/nonassociated projection by a shifted primal root search from
the associated solution. Use 16 steps/12 backtracks per solve; require
body-wise stationarity within 1e−9 N·s or N·m·s or switch to stock.
Analytical, derivative, cone and projection-work controls required. Same
filters as R3C. Reject a useful-looking average hiding speed regressions.
Challenge a passing method on withheld earlier windows. Seconds to
minutes of CPU, no World changes.

### R3G result, ~04:45 UTC

[Primal comparison](../../reports/prp02/primal.json). All three pass
the R3C filters. Both associated variants converge on all 252, with no
new tip-speed crossing. 1/n⁴ cuts six 132–133 A from 2.877 to 0.635 J
and whole work from +1.750 to −0.554 J. One new individual whole-step
gain still occurs elsewhere (position correction). The extra nonassociated
correction stalls on peer 136.1. 6.84 wall / 6.39 user s. No engine edits.
The initial preferred method is the simpler 1/n⁴ trial because its A is
lower, it needs only layer count, and it converges throughout.

## R3H: wider challenge before a live version

Audit all eligible **earlier** substeps in 34–115, for the three R3A
columns. Keep every closed, zero-target, four-point-per-link input, not
the successful ones. Repeat all three variants, hold out from variant
choice and compare against exact stock. Report A, D (and positive D),
whole energy and position gain, SAT, every new tip-speed crossing and
every failure. Require ≥25% A reduction in each column, no higher sum
of positive D and no new tip-speed crossing on six or five; require
stock fallback on non-convergence and no travel or 25 mm breach. A fourth
control will test new untouched inputs on the full stack before promoting
a candidate. The protocol never calls an individual substep off-speed a
sleep failure. Keep original 216-body gate as the ultimate check.

### R3H result, ~04:48 UTC

[Bounded scope](prp02-primal.md). R3H rejects broad activation: four
stock motion envelope warnings in the three columns, one remains on
each alternative at peer 37.2. All three introduce two tip-speed
crossings on the peer. No hard CCD or 25 mm breach. Initial early stop
7.37 wall / 7.02 user s; switched to *record all* violations, keeping
failed bounds in verdict; 19.05 / 18.33 s. No live revision.

## R3I: native slow-load test and independent full-pile holdout

A slow support is not defined by sleep or body identity. Test a complete
rooted chain with 4 closed/zero-target points per link, prior positive
normal load somewhere in each patch, and **each** dynamic body's
incoming kinetic energy no greater than the potential change in dropping
through one penetration slop. Use all linear and angular energy before
gravity. Bound the workspace at 24 contacts. Validate the simpler 1/k⁴
associated seed in C++, preserving exact stock on every failure; no
body writes, no target, timer or friction edits. Verify against Python
on all original eligible cases and earlier windows, record previous
failures and new numerical limits. Build an untouched stock holdout from
all available full-pile columns rather than just isolated stacks. Report
count, convergence, transfer by component, changed motion, D and whole
energy, all travel/SAT failures and speed changes including the peer.
Preserve all original criteria, require no new geometric breach and
positive D sum no higher with ≥25% lower A on aggregated eligible
support states. Estimate minutes of CPU. Next action: build native
bounded Newton preconditioner and independent trace comparison.

### R3I observer preflight (04:53 UTC)

Remote R3C–E c572759cdae4e02ce96dd02b416b0c0fedbf9e7b and R3F–H
f366148e53ecde7019882e27b29a317e84a97f8a verified by parent including
one detached rerun per checkpoint. The frozen tree mask admits 12,564
stock components (12,563 size-six, one size-three) across all 36 roots.
Use every one, grouping the two roots studied in isolation separately
from 34 held-out roots. Peak exposure 30 per substep is potentially
expensive. Restore exact 360-tick trace, validate inputs and compare
against independent Python primal equations and pose projection before
a live candidate. LeakSanitizer cannot run under ptrace: for this test
use ASan/UBSan with leak scanning explicitly disabled. Native analytic,
fault and admission controls passed on Release and sanitized executables.

Isolated stock: 875/1,123 admitted, 869 seeds accepted. All eligible
aggregates pass A and positive D and all geometric guards. Two peer
linear-speed crossings remain, plus 3/9 tip angular-speed crossings
in six/five. Recheck **every** eligible support including 34 held-out
roots; report independent per-root misses as well as the aggregate.
Original projection checks: 1e-9 generalized residual, <1e-6 impulse
difference on mutual successes, <1e-5 on reconstruction after converting
to world-space impulses and back via full mass/velocity response.
Stock trace and mask digests recorded in slow_holdout.py. This projection
will not observe interactions outside the current component. Expected
~2 CPU minutes, then evaluate a cheaper sparse schedule if warranted.

**R3I outcome, 04:58 UTC.** [Load transfer](prp02-load.md) admitted
12,564/19,550 components; C++ accepted 12,498. Held-out A 4,476.70 →
932.57 J, positive D 486.65 → 26.52 J. All 37 shape groups individually
met the projection criteria. 27 new tip excursions, six at final substeps,
and peak isolated SAT 4.512 → 5.046 mm. No new guard crossing. 80 cases
differ between Python/native convergence decisions; mutual success max
error 1.14e-9 N·s. Isolated 11.69 wall / 11.20 user s. Capture build
12.11 / 11.04 s; capture 20.63 / 34.59 s; full projections 146.96 /
143.36 s. Detached kernel tails and exposure warrant attention.
No live attempt consumed, no additional human intervention.

## R4: first live candidate, to be frozen before execution

Test a single explicit opt-in configuration combining **disjoint**
classes: the R2F simultaneous response on turnover and R3I load seed on
closed slow supports. Never replace or evict rows. Maintain one warm
application, four velocity and two position sweeps, current discovery
and response targets/limits. No state beyond what the stock engine
already snapshots. Report triggers, fallbacks, exact replay, worker
agreement, overhead and failures separately. Hypothesis: catching the
arrival will reduce 34.3 penetration and preconditioning slow components
will make the six settle without exciting other stacks. Alternative:
nonlinear feedback may reorder contacts or cause new limit cycles and
may make real-time worse. Discriminator: unchanged six-cube check,
existing components, isolated stack/control/peak traces then unchanged
216-body run only if prerequisites hold; full strict limits, not the
relaxed Cycle 6 floor. Retain no-sleep, wake and trajectory controls.
Budget estimate: minutes for build and checks, several CPU minutes for
one complete worker matrix. Next: integrate bounded helpers on research
mode only, verify the frozen source by hash and coordinate fresh timing.

### R4A candidate 1/3, freeze before first measurement (05:03 UTC)

R3I published at 6ede322e123f3867fc82dabb59b529deaff74f99 and fetched
by parent; independent tip audit matched. No physical execution before
this commit. Research defaults off. Set WorldConfig::research_contact_blocks
or --research-contact-blocks on the column, observer or gate driver.
Includes a distinct opt-in hash domain; off hashes must match stock.
Use the unmodified R3I checkpoint for hash-pinned source observers.

Bodies connected by retained dynamic pairs form a component; never
merge through a fixed plane. Group before the single warm application
and use existing workers only for immutable per-component input and
private result slots. Atomic merge in canonical root and row order.
Use the R2F world-space response plus isotropic tangent step **only**
on accepted turnover groups; the other path is the R3I auxiliary seed
followed by unmodified stock sweeps. Closed loads cannot contain a
turnover gap. No extra discovery, eviction, target, cap, pose correction
or sleep change. The preconditioner is extra work. Original warm-hit
telemetry still means correspondences, not new impulses; report how
many rows and correspondences entered accepted blocks. Dispatch heap
capacities are measured separately from bounded per-worker stack scratch.

Local GCC 14.2.0 Release build sha256:
- World source fc58c8a3841114f3f57ef2ec0d4b728115a74836d91fb303b4ffe47d9219bb1e
- Dispatcher 8fd830606ba8898a35641ff67370063d110d155eeac52eb5018bff1b39569c9f
- Gate 48b5e8db9ea76fb49d83c4ecea3b12c42d2e1d88fb20a684c1d7627c900b0231
- Column cd1557afaea27e13d00e908b20d4295cceb02add4a29de121fd3ddba8ac5df85
- Read-only driver e79d4cee147668b4e2bf0844a33160e8bdbb7ca65b861e9fe7973716c47748f7

First action: run build/test_contact_blocks and both column configurations;
follow with component, trajectory, negative and independent checks if
they pass. Full gate runs must follow the unchanged prerequisites.
No routine human approval or new agent.

**R4A prerequisites (05:07 UTC).** [Reduced results](prp02-live.md).
Freeze published ecc3c7a3f654c5daff97e857784f107aa95d7e6c by parent
with exact tree. Live problem six settle at 112, peer at 90, lower five
at 148 (7 ticks worse); paired peak 26.871 → 21.613 mm. Regular cubes
7.340 mm SAT, 90.98% warm, persistent 98. No new guard failure.
Make build/test 18.47/12.20 wall seconds respectively. CMake correctness
54/54 in 74.17 s plus 10 assessment tests; whole script 140.96 wall /
253.10 user s, SHA256 a2bab09b4dd844c3b6a2f8e9874270ef53b75c1d608b789dd05a2c0568d16f26.
These include the stock slab, connected-building and rubble tests; a
separate opt-in application of those controls remains appropriate.

Next: `python3 reports/gate1-columns/live_matrix.py prp02-r4a` with
no competing experiments. Run the same Release binary fresh at 8,4,2,1
workers, alternating which mode goes first. Archive raw per-tick
evidence under build/prp02-r4a, compare stock against frozen reference,
same-configuration candidate hashes and start/finish markers, full
independent SAT, motion and sleep record, percentiles and remaining
failures. Gate exit 1 is expected if 4.5 ms fails, not a reason to drop
a sample. No extra physical edits since freeze. Estimate minutes.

**R4A matrix (05:07–05:11 UTC).** [Full report](prp02-r4a.md).
First frozen physical candidate meets both primary physical targets at
all four worker counts and all original public guards. 216/216 persistent
from 140, SAT 22.510046 mm. Raw 360-tick sequence and non-timing physical
counts match within mode. Independent parent confirmed from all raw
datasets. End-to-end Gate 1 remains **failed** on timing at all workers.
Full warm 89.78%, discovery-envelope diagnostic 797 vs 791. First-100
8-worker solver cost grew 102.44 ms despite earlier sleep. Matrix
179.77 s wall, 290.66 user; secondary observer 11.46 wall, 17.14 user.
Receipt SHA256 b6750596524bc9f68e99e657775119c059d7e37c546939fd8e477495f33eac59.
Local raw archive kept separately. No further physical experiment spent,
no human intervention. Both editor and parent checked frozen data.

Next: exercise the opt-in explicitly on existing slab (with and without
the independent floor flag), connected building, wake, no-sleep and
rubble controls; examine the extra discovery-envelope exceedances.
Then profile the fixed R4A workload by active tick and phase using
instrumentation and immutable traces, without polluting official timings.
If new physical defects are found, prioritize those before performance.
No changes to limits or defaults. Budget: two live candidates remain.

**R4A unit audit and falsification plan (05:14 UTC).** Source
`World::step` divides predicted and actual travel by the voxel edge;
the result is in voxels, **not** divided by the cap. The earlier table
mislabeled this and an extra postprocessing check conservatively used
1 instead of 2. Corrected to the unchanged 2-voxel gate, with equality
accepted and excess rejected; neither raw C++ result changed (maximum
actual 0.363891 voxels). Updated receipt SHA256
a89ba85148321ba73b421eedcd39f9a23b221fa57c7b89aebe59aa8afd00fa70.
Next negative control: run the same stock and opt-in binary using
`scripts/run_gate.py --no-sleep --threads 4` for the full 360 ticks.
Neither may sleep even once, and both must reset/replay identically.
For a stronger, non-gate diagnostic, apply the original simple-stack
velocity thresholds (linear and angular both <0.05) to the maximum
over all bodies during ticks 301–360. Report failures and compare
discovery/floor/SAT and peak body IDs without adjusting any threshold.
A timer that passes while the active bodies accelerate is a failure of
the proposed explanation regardless of the official pass count. Do not
compare performance during this control. Cost estimate under 2 minutes.

**R4A control update (05:18 UTC).** No-sleep final-second maxima
linear 0.22633 → 0.00497 m/s and angular 0.24751 → 0.01166 rad/s,
full 216 awake for 360 ticks. This contradicts a timer-only explanation.
An isolated opt-in copy of the 54 CTests exposed a regression: 53 pass
but the repeated-rubble second hit rearranges only one of two old pieces
by more than 25 mm. The final old-block displacements are 17.4 and
54.5 mm. Cross-fixture compatibility **failed**. Keep the assertions.

Pre-register R4D diagnosis before another candidate: (a) reproduce with
the ordinary Release library and only the configuration bit set directly
in a copy of the original test. Compare first divergent poses with the
initial formation and two impacts. (b) On detached copies of solver inputs
from both unchanged trajectories, count turnover and support responses
by contact-chain length. Hypothesis: the side effect starts *before* the
second hit because R4A also changes short loaded stacks that four sweeps
can already traverse in both directions. Competing causes: a turnover
during the impact; a larger support network; a test-adapter artifact.
Each adjacent link ordering adds one delay going out or coming back,
so a far-end disturbance applied at a link's first visit can return to it
through L ordered links no sooner than sweep L. This is an information
horizon, not a convergence proof. Test for a naturally distinct scope:
loaded chains longer than the available sweep count, with the impact
criterion unchanged. Reject a prediction of exact preservation if any
turnover or over-horizon load job would be accepted in unmodified stock
rubble. Do not use fixture IDs, the observed displacements or a time gate.
This is an observational step only. The phase-by-phase incoming-envelope
audit remains next before choosing a second live attempt.

R4E preregistration: Check the first 40 ticks, covering **all** 791/797
forecast exceedances and both independent peaks in the gate CSVs. In a
separate pose-only observer record positions/orientations before velocity,
after integration, and after each position sweep. Record queried pair IDs,
retained-row IDs and displacement budgets; do *not* call geometry inside
the solver. A second process reconstructs the actual occupied maps from
the seed and uses the same 15 SAT axes but a different candidate filter.
It must agree with each original end-tick SAT/floor sample and all 40
state hashes. Count exceedances by body/substep, not just their net delta.
Check whether they coincide with previously disjoint pairs overlapping
without a retained row, a completely unqueried overlap, or any sampled
overlap >25 mm. Keep separate post-integration, post-correction and
official tick-end maxima. This remains a sampled test, not swept CCD.
Design failure = state/count disagreement. New unqueried collision or
a larger substep hazard must be investigated before a live revision.
Expected seconds to a minute; no response changes.

**R4D result, 05:22 UTC.** [Transfer rejection and cause](prp02-controls.md).
The ordinary-library run confirms 17.398 mm second-hit lower displacement.
Divergence at 67, not 655; all jobs on this path are short loads.
The all-pile trigger census shows only six of 5,609 live load jobs fit
within four sweeps. Do not mask the failed control. No-sleep, corpus
and direct-census receipt SHA256s respectively:
`4867ce0e931e928d63e1709179d00e86384cd910cae1f2e578e0438da73cbe04`,
`bd13c774235d3ed28d02f11cd4f5ce68a452a2ce43d203761c9ad0a7d920faaf`,
`ca8ba44c302e304ebb0c314177241c2fd90208c39a19e7fe0cc2c249b8cc3290`.
No-sleep pair took 71.09 wall s in total, 199.57 user s, concurrent
with a private correctness build (143.76 wall / 261.13 user s).
Two setup-only adapter compilation failures (local name conflict,
omitted fixture include) fixed before that instrumented build.
The direct probe took 23.27 wall + 11.07 for the pile, 38.40 total
user s excluding the separate pile wrapper compilation. No live
candidate consumed. Next read the independent R4E data.

**R4E, 05:30 UTC.** [Pose and inter-phase checks](prp02-motion.md)
reproduce the expected stock violation, no comparable R4A violation.
Same sub-millimeter queried but rowless event in both, no missed pair
found. First 40 ticks, not a general swept response. Capture and
external evaluation ~37.9 wall / 36.6 user s. Receipt SHA256
`e7eb07fbd1a571ebca8a798e9be6ad0afd37cd28d5c1cbcc0cb0c82b537c2db8`.
No candidate or maintained default changed.

**R4B preregistration (candidate 2/3, not yet run).** The earlier
[transfer census](prp02-controls.md) motivates restricting the slow
support preconditioner to chains with more contact patches than fixed
velocity sweeps. Keep turnover and all other criteria unchanged. Rival:
even the six removed short-chain jobs may have been essential to the
full pass, or the long-chain response may fail a different transfer
case. Predict unchanged stock poses for repeat rubble, retention of the
six-high stabilization, no 25 mm failure. First verify short-chain
inactivity, longer activation and rollback/guard checks, ordinary and
opt-in correctness corpus, regular and irregular columns, then repeat
the frozen full 1/2/4/8 pair matrix and controls only if warranted.
Several minutes, no latency improvement assumed. A transfer failure,
new safety risk or missed physical threshold vetoes promotion regardless
of timing. Preserve R4A opt-in and all original thresholds.

**R4B freeze, 05:32 UTC.** Public flags default off, explicit
`--research-load-horizon` selects both the original block experiment
and restricted support eligibility; original block CLI stays available.
Separate hash domain. World SHA256
`f578c352ff8abb42559fe89daa058f9651046581f615a6191e24f344093a8188`;
dispatcher `cd54bf55263785414f9cab449599057b35426d4aefc521fdcd3f892c3fd60552`.
No R4B trial or benchmark before freeze. Observer adapters use
`--horizon` with the same archival checks. The stock shadow in the
rubble probe still records the discarded unrestricted proposal; direct
stock never applies it.

**R4B prerequisites, 05:36 UTC.** [Both suites, repeat hits, irregular
and regular columns clear](prp02-horizon.md). First direct repeat
comparison shows no pose change at all from stock. Checksum of combined
prerequisite receipt
`d5778fb1357161cf490ae7351604cf0617a701552829a298b5cbae47a368b06f`.
Build and dispatch test 13.31 wall s; remaining Make build/test
22.21+12.84 s. Concurrent ordinary and opt-in CTests plus build and
assessment 143.33 and 143.45 wall s, 256.63 and 256.88 user s.
Reduced observer compile+replays 15.68 wall s; direct/tapped rubble
31.27 wall / 28.88 user s. Parser correction only: CTest 4.5.1 emits
"100% tests passed out of 54" without the older comma clause. The
original zero exits and transcripts were retained; accepting both
exact success strings changes no experimental inputs or outcomes.
No human intervention or live change. Next: serial freshly paired
1/2/4/8 full matrix in reverse worker order, same acceptance,
then no-sleep and sweep challenge if promising.

**R4B live, 05:42 UTC.** [Results and reproduction](prp02-r4b.md).
All eight runs physically match within mode, all strict timing runs
fail. Rejected the hypothesis that any short chain preconditioner is
necessary for the original pile. Root independently read the unmodified
R4B CSV hashes, onset, SAT and timing. Matrix 05:37:11–05:40:12,
180.82 wall / 291.18 user s; second observer 11.93 / 17.82; job census
17.48 / 24.24 (external timer absent on first invocation; repeated
with shell timer). Pose audit 42.08 / 41.78; no-sleep pair 73.97 /
206.14. Diagnostic runs overlapped one another, never the timed matrix.
Receipts SHA256:
matrix `a97277cd4a64f1a86f728fb271c5ccc6a28de0e42dd97b6fda99a16b2a1b9b3a`,
motion `f315bc082a086b63624f560afd3ce7f686372e6a38a6dd00f77fcaf841c30ca3`,
no-sleep `02a322c57fa4e400e994511634fa56127e45f89a2314d3bc4de9c9888f208b51`,
census `821c1dcfbcf90b742420850d9216ef64c5f2711d66487f76906191b1d1beeb12`.

**R5A preregistration.** One unspent candidate. First record the
unmodified R4B discovery calls and split solver work on the same
360-tick state sequence. Detached replay only: prove coverage and
exact canonical contacts, field probe and per-tick work accounting;
inject a corrupt witness that must fail. Discriminate (a) redundant
inside projections, (b) scalar/gradient patch work, (c) reduction,
(d) serial cache/solver or unavoidable connected coupling. Count
repeated exact-coordinate final queries before considering reuse;
avoid proposals dependent on body ID, tick or future states. Identify
whether both phases have levers from observed work. A solver-only or
narrowphase-only change cannot plausibly hit the measured maximum.
Expected minutes. Hold all R4B physics and controls fixed. No revised
output may drive a World before the third complete candidate is frozen.

**R5A, 05:53 UTC.** [Frozen-pair check and clock split](prp02-cost.md).
Every dynamic witness and every reduced contact matched on the same
63,861 queries. Only 7.21M of 23.53M projection probes are repeats,
and ~18% of detached SDF time goes to reduction. No single-phase fix
is credible for 4.5 ms; prioritize exact composition. Receipt SHA256
`10627a6694635c5162a082928ed9c02fad3a4d4116675608172c8adcfacd0134`.
Export 32.45 wall / 29.29 user s; split timer 27.91 / 35.30;
serial six-run diagnostic 05:48:21–05:49:53 UTC 91.67 / 89.90.
R4B receipt checks independently repeated by root on the held artifacts.
No live change, human intervention or proof of a speedup.

**R5B preregistration.** Isolated directional kernels on this tape:
test (i) exactly equal sample-to-patch reuse with checked source mask
or re-evaluation of admission, (ii) less redundant interpolation, and
(iii) order-preserving exact duplicate reduction. Challenge each with
unaltered raw sequence, manifolds, semantic counters, mismatches of
mask/position and irregular or sparse inputs before integration. Record
actual work, never charge skipped probes. Expect (i) to remove at least
10% of projection probes, not necessarily 10% wall time. Compare
single changes and combinations vs ascending and reversed fresh controls.
Choose only repeatable wins (target ≥3% net detached SDF improvement
per substantial component; uncertain results need more than one pair).
Separately capture and replay velocity rows with exact pre/post data,
probe invariant reuse vs independent components, and preserve all seed,
ordering, guard and conservation behavior. Budget tens of minutes to
hours. No alternative output enters a live step before a single final
freeze; do not count detached timing as qualification.

**R5B partial, 06:02 UTC.** [Isolated aliases, hash table and stable
selection](prp02-detached.md) cleared both individual paired speed
screens and the combined path saved 14.3–22.2%. Alias removed 29.1%
of projection probes. All tape outputs and held-out test streams matched
exactly; no alternative output entered a live World. Serial AB...BA
05:57:46–06:00:40 173.98 wall / 170.43 user s, transfer 8.80 / 7.47;
two concurrent preparation batches ~28 wall s each. Receipt
`3207091790e847d65585574f5aecf673872dbd7020edf5414e8456eadcfa3087`.
Root independently matched the R5A reanalysis at 020314dc. No human
intervention. Continue isolated arithmetic and velocity checks. Next:
test bounded integer addressing, delayed central derivative work, shared
accepted-step interpolation and packetized gradient calculations against
the same raw and off-trajectory inputs. Hold exact identities, semantic
counters and original tolerances. Same ≥3% screen for added complexity.

**R5C, 06:08 UTC.** [Isolated field arithmetic](prp02-arithmetic.md)
saved 18.6–20.3% over R5B on the unchanged full tape. AVX2 in
combination missed, rejecting the assumption that the compiler flag
automatically helps the chosen path. No different output drove
a World. Serial order/reverse 06:04–06:07:25 204.78 wall / 200.80
user s. Parallel preparation batches 32.46 / 102.89, 26.61 / 24.36,
26.49 / 70.58, second held-out transfer 7.07 / 6.07. Receipt
`6ae971c761611469d8054fbe34efec4d21c72cf54b9789960813413264795198`.
Root independently repeated R5B reanalysis on held files. No human
intervention. Next: capture R4B constraints at the pre-seed, post-seed
and post-velocity boundaries; require exact reactions, actual linear
and angular components, disk flags and all semantic seed counters.
Estimate coupling from output-independent graph links. Test slower
serial setup against amortized reuse and disjoint job ownership, then
revisit the residual collision costs. No support, sleep or physical
policy changes. Budget minutes to hours; one live slot.

**R5D, 06:09 UTC.** [Row boundary and graph audit](prp02-rows.md)
found 36 typical dynamic components on crowded ticks despite the
shared floor. A single connected component does not explain this
trajectory's serial cost. Replaying the literal solver body agreed with
every recorded word on 231,400 rows at 1 and 8 workers; removing or
changing a response is not needed to exploit these sets. Capture +
verification with concurrent reference compilation 31.98 wall /
33.73 user s. Receipt
`b4a870843c2a899e8cff10e45ea74858630d1e7c3fe161655a2aacf52451978b`.
No different output in a live step; no human intervention.

**R5E preregistration.** Compare (i) single warm/first-sweep preparation
of pose-only coefficients, (ii) disjoint-component dispatch retaining
canonical order within each group, (iii) both, and if barriers matter
(iv) combine seed and velocity dispatch. Preserve safety exceptions;
no impulse or tangency approximation. Predict that at least one exact
option saves ≥15% of combined seed+velocity time on crowded ticks at
eight workers without weakening the 1-worker path. Require exact
seed and output words at 1, 2, 4, 8, repeat reversed fresh inputs,
and a connected shared-dynamic-support negative control. Clocks exclude
reading tapes and comparison but include all grouping, data preparation
and actual dispatch, with storage costs reported separately. Minutes
to hours. Keep one final slot untouched.

**R5E, 06:15 UTC.** [Disjoint dispatch and coefficients](prp02-velocity.md)
preserved the recorded outputs and passed 48 connected/adversarial
comparisons and two exception checks. Median paired seed-plus-velocity
ratio over crowded ticks 0.602 on eight workers and 0.936 on one.
This passes the detached screen; the extra coefficient cache is not
clearly beneficial at eight. Preparation 10.82 wall / 21.22 user s.
Serial forward/reverse 06:13:42–06:14:06 23.42 wall / 27.69 user s.
Receipt `9165ceb1d2fae3feff47a0e3ba3d5bfbf387ce44b2b4f40e7fdb46d3d7ba4267`.
Root independently matched the R5D receipt. No new live candidate
or human intervention.

**R5F preregistration.** The seed still costs more than the sweeps.
Test whether two graph builds, dispatch barriers and temporary storage
are worth combining. Simulate one job per dynamic component: stage
proposals against immutable input, apply the same warm/cold logic to
that set alone and run its ordered sweeps. No cross-component writes,
ordered metrics; compare the full reaction and seed stream on the R5D
tape and all supported test thread counts. Require ≥10% lower median
combined eight-worker crowded cost vs R5E Both, forward/reverse
controls without a sustained (>5% median) one-worker regression.
Reject a fused variant that damages recoverability or materially
complicates safe failure handling for marginal benefit. No live output
before final freeze. Budget minutes.

**R5F, 06:22 UTC.** [One dispatch](prp02-fusion.md) cleared the
detached screen **only reliably with a serial fallback**. Direct fusion
was 7.5% slower on one worker; memo's all-ticks regression was 6.6%.
The post-hoc hybrid won 11/12 fresh crowded comparisons at eight and
preserved one-worker performance (ratios 0.804, 0.990). All 484
connected stress controls and both staged failure controls held.
Initial prep 9.11 wall / 16.69 user s, controls 6.91 / 6.39;
first measurement 06:17:52–06:18:11 18.00 / 21.83. Hybrid prep
7.52 / 10.96, measurement 06:19:36–06:19:54 17.95 / 21.42.
Receipts 44bcbcb12cc152e3451eb80e5f2a093a4f267c6d3edda42408c94968e7bef84f
and 61098269a224d696e1314710f4c56377fcedfc25588023364145d8f4ddcb4243.
Root independently reproduced R5E's receipt. No live change or human intervention.

**R5G preregistration.** Do not assume the earlier profile survived
R5C. Measure sample, descent, reduction and nested projection costs in
that exact detached variant with and without clocks. Test whether
projection is still at least 20% of SDF time, and whether a common
cheap exact case exists without relaxing first-exit, tie, availability
or witness checks. An alternative is faster bounded patch arithmetic
or reducer work, selected by measured residuals. Require identical
physical outputs and counters, repeat reversed order, weigh timestamp
overhead against uninstrumented controls. No World feedback. Minutes.

**R5G, 06:27 UTC.** [Residual phases](prp02-residual.md): measured
28% inside projection (nested in samples and patches); 3.10M/3.34M
negative projection balls met just one half-grid plane. Only ~30%
had exactly the initial normal. One diagnostic name collision in the
added census fixed before execution. Build 32.24 wall / 29.34 user s
plus 8.96 / 8.42 correcting the census; parallel raw checks 14.87 /
56.17, independent serial timing 06:25:22–06:26:41 79.24 / 77.43.
Receipt b0e821f7ce30f15c9e75683dacf98387efe853cb8e78df3b5c69ef0b2245c096.
Root reproduced R5F hybrid receipt; no human intervention.

**R5H preregistration.** Compare exact isolated projection changes on
R5C: a unique-plane certificate with the original tile checks, an
axis-only simplification of the verification ray, a compact scalar
path, and their combination. No near-axis assumption, new radius,
occupancy normal or omitted verification. Preserve uncertain cases
and ordered failures. Require raw and final witness equality in the
entire held corpus plus randomized and boundary controls. Reject an
individual approach that does not reduce detached SDF cost by at least
3% in both directions, or any combination that does not beat its
simpler tested alternatives on new comparisons. No new live attempt.
Minutes. Next fallback if these fail: patch and reducer costs remain.

**R5H initial, 06:32 UTC.** [Projection](prp02-projection.md) arithmetic
saved work without changing any held output. All individual approaches
missed the 3% two-direction threshold; the full combination saved 12.1%
forward, 3.7% reverse. Two of the three leave-one-out controls were
not in this screen: before selection compare all three pairs directly
to the full combination and the reference in two new forward/reverse
pairs. Require a lower median SDF time than every simpler paired
alternative and a majority of individual wins against the control.
Otherwise do not claim all three are needed. Preparation 45.08 wall /
141.97 user s plus fresh suites 6.09 / 15.98. Timed 06:29:12–06:31:40
148.77 / 145.81. e11c757afc410c60bcd828579ddf9644bdeb9992fb52bf7e80396ed9714fbc97.
No live change or human intervention. Root reproduced R5G's receipt.

**R5I preregistration.** Isolate the residual ~1 s of reduction. Reuse
R5A's entire raw SDF witness tape without running even the field code.
Test (i) reusing bucket assignments within history, (ii) locality-friendly
group storage, (iii) fast but exact angular classification or a smaller
coarse hash with unchanged geometry equality, (iv) avoiding repeated
support-point transforms. Measure generator overhead separately; require
all identities, words, history work counters and explicit failures on
fresh transfer controls. Keep only combinations with ≥10% median paired
reducer saving over R5C and no persistent whole-query loss on confirmation.
Report any reversal. No response fed to World. Minutes.

**R5H confirmation, 06:37 UTC.** All three won 4/4 vs control
(5.003 → 4.481 s median), with a lower median than the three paired
ablations (4.757 / 4.620 / 4.636 s). Retain combination for detached
work. New variants also matched transfer and explicit-error controls.
Preparation 28.84 wall / 49.00 user s; timed 06:32:44–06:36:50
245.66 / 240.84. Receipt
04ce5ca910b66289badd9859fb07601bba763be5825c20dffccf1f6cfe55f9f5.
R5I in progress; no live change or human intervention.

**R5I follow-up screen planned, 06:38 UTC.** First runs expose
a potential interaction: groups, coarse key and points together look
stronger than their single runs; the independent bucket optimization
may cost more than the dots. Recheck these against fresh paired
ablations, including groups+points, coarse+groups and coarse+labels.
Prefer the smaller variant within 2% of best only if it clears the
10% overall detached bound. Require the existing transfer outputs
on the selected R5H kernel and no increase in median whole SDF time
in four new interleaved process runs before carrying to integration.
If none passes, inspect dominant reducer work rather than claiming a win.

**R5I first reducer screen.** The exhaustive 14-direction loop beat
the shorter exact sign search 8/8. Coarse hash + grouped tags + tangent
cache beat the prior reducer 8/8 (paired ratio 0.797). All first-stage
checks held including 1,216,000 adversarial angular comparisons.
Setup 29.93 wall / 60.63 user s plus initial reference compile/check
3.11 / 2.36. 06:37:22–06:38:46 uncontended 83.69 / 72.75. Receipt
9f72cd37963a589d9afe9568c27e3fb36d15ebaf75da5638fc96d92aa09daa47.

Root independently reproduced the R5H confirmation receipt before
the second reducer timing. The second screen reuses the same recorded
witnesses and the identical R5H collision source
bfee5bbc8c4075246a4beea57aa2f07e401cd73a68818e691d493f0227a82aee
for transfer. No new live engine or additional intervention.

**R5I second screen, 06:40 UTC.** The smaller coarse key + ordered
groups won 8/8 (0.819 median ratio vs 0.814 with points). Select it:
no 4 KiB tangent array, no arithmetic sign search. Prepare 14.01 wall /
19.55 user s, timed 06:39:24–06:40:20 55.82 / 48.77. Receipt
6fb01e018a503dd65a00dd045da558cb19b0edff484037e7e69fa718a2a64ac9.
Full SDF call confirmation next.

**R5I confirmation, 06:42 UTC.** [Cheaper reduction](prp02-reducer.md):
winning single-worker reduction translated to 2.2–5.8% less time on
full fixed SDF calls, 4/4 wins (median 4.591 → 4.405 s).
Prepare 18.50 wall / 33.75 user s, timed 06:40:42–06:42:19
97.47 / 95.21. Receipt
3f46500e1c1ba4fe31e7aaf7d91cab9e014a42cb626f8a9357d94bbaa195a7c9.
No new live path or intervention.

**R5J preregistration.** The R5G section profile still has ~2.35 s
in patches including projections. Inspect the fixed z,y,x evaluation:
can we remove repeated reciprocals and coordinate work without changing
the exact corner tie or slope arithmetic? Compare hoisting, bounded
early eligibility, and explicitly shared evaluation of the four corner
coordinates including a separate SIMD version only on supported CPUs.
No fast-math or contraction, no new platform requirement. Require
full raw and reduced output, counters and held-out queries, tolerate
only differences in actual work explicitly counted. Initial bar:
≥3% total SDF reduction in both directions or, where inconclusive,
win ≥5 of 6 new paired comparisons with ≥3% median. No live use
yet. First isolate shared wins before combining.

**R5J primitive control.** A new synthetic signed-zero case rejected
a vector intermediate despite exact full tape and prior transfer outputs.
The scalar integer floor uses +0 at -0. The SIMD floor initially
returned -0 there. Match that conversion; on six spacing scales the
corrected arithmetic matched 159,806 complete packets; the other 80,194
fell back without partial counters. Reverified the corrected raw tape and
transfer. Only this revision enters the detached timing screen. Root
independently reproduced R5I's full-query receipt. No World changes.

**R5J interaction screen planned.** The first detached pass suggests
both inline scalar+slope and packed corners merit a stronger challenge.
Recheck base, generic inline, generic hoist+inline, four-lane alone,
four-lane+inline and four-lane+hoist+inline in fresh forward/reverse
pairs. Require a lower median than generic control and the 5-of-6/3%
test for any inconclusive variant. Prefer unmodified arithmetic when
medians are within 2%. Requiring AVX2 in a separate research binary is
only attractive if it beats the best generic option by at least 5%
on median paired time and in five of six comparisons; never require
that ISA for the normal engine.

**R5J initial, 06:48 UTC.** [Patch and signed zero](prp02-patch.md)
showed an interaction: scale hoisting alone **lost** 2.7–7.4%,
hoisting and inlining won 5.6–7.5%; vector corners won 7.3–7.8%.
Initial setup 33.86 wall / 158.57 user s; corrected primitive build
+ check, rebuild, raw and transfer 26.00 / 23.33. Timed
06:44:18–06:47:23 185.09 / 181.13. Receipt
7bedc58751c6572823d09ccdbb564b8d3f0274e01f584f30598a58def1d0e3de.
No live change; interaction check next.

**R5K preregistration.** Stop extrapolating serial fractions into a
frame-rate claim. Replay the original 485 nonempty discovery batches
using the actual pair executor on 1/2/4/8 workers. Compare stock,
R5I and the winning R5J path with fresh, reversed processes and
identical input order. Require every reduced witness and semantic
counter at each worker count, no work drift within mode, and 8-worker
crowded and full median savings vs stock before selecting the bundle.
Measure wall, process CPU, summed pair clocks, p95/p99/max and
offending ticks. Divide measured single-worker work by eight as a
heuristic, not a bound. Distinguish work cost from load imbalance,
scheduling and set-up. If the saturated discovery stage alone exceeds
4.5 ms, further micro-optimization of velocity is not a solution;
examine alternative algorithms and their exactness obligations.
No World feedback. Budget minutes.

**R5K statistic clarification, before execution.** The criterion
above compares the median **over runs of the mean tick time** for
each window, with paired ratios and wins shown. The median tick
itself is zero for every variant over all 360 ticks because 220+
ticks have no active calls. P95/P99 use nearest rank; the standalone
maximum and miss count are always retained. The dispatch timer
includes output vector initialization and executor start/join but
excludes classifying/verifying/logging and destroying the vector.
The per-pair timers are included in that time; they do not establish
CPU cycles and overlap on multiple workers.

**R5L preregistration.** R5G found >3.1 million negative queries
with one reachable plane, but R5H still uses two ray traces and
multiple trilinear probes per negative result. Test a more aggressive
sufficient condition: a shallow, nearly axial hit, safely interior
along the other axes, and the actual quantized tile nodes certify zero
and outward sign along both traces including the actual emitted
anchor. Reject ambiguous cells, non-owning halos, seams and missing
signs; leave all older paths as fallback. First require a bitwise
differential against the R5J winner, including off-tape and new
pathological cases, explicit failures, all raw witnesses and
admissibility counters, with an injected false certificate or output
mutation detected. Require ≥30% measured fewer negative projection
probes, and ≥3% median paired whole-query improvement in ≥5/6 runs
before carrying the extra proof burden; a failed early screen can
reject the idea. No live feedback. Minutes of detached work.

**R5J confirmation, 06:57 UTC.** Explicit packet plus hoist +
inlining cleared the fixed SDF screen: paired ratio .940 vs best
generic / .873 vs R5I, 5/6 each, but **worst** single outlier.
Prepare 24.98 wall/42.25 user s; measured 06:49:55–06:56:37 UTC,
402.55 wall/392.47 user s. Receipt
1589824ad043a53e918bc311a833f5662d7e52deeed8ee7d76514565488d0f41.
Therefore add the generic hoist+inline to R5K alongside stock, R5I,
and the packet winner; prefer generic if AVX2 does not improve the
8-worker paired median of crowded and full mean by at least 5%
with ≥3/4 wins on both. Do not deploy unsupported instructions.
R5L tests use the measured packet winner as a detached control.
Neither experiment has fed back to a World.

**R5M preregistration.** Test a conflicting premise: perhaps the
extra exposed-patch minima are mostly aliases of samples and can be
dropped entirely. Use the exact R4B witness tape, stored transforms,
priority and history to run the original reducer without the patch
class and separately without ordinary samples. Verify every baseline
output first; count first change, exact selection delta, deepest
penetration losses, lost penetrating buckets and priority changes.
No runtime skip, threshold or geometry change. A single displaced
deepest row or changed response suffices to reject the shortcut as
exact. Quantify contribution by corner/edge/interior, time of impact
and high-work regime before choosing sparse vs batched evaluation.
If many aliases admit one-sided reuse, require exact original feature,
history and ordering. If not, prioritize simultaneous work per packet
or independently test the cost of stages outside discovery. Seconds
to minutes, no trajectory feedback.

**R5K/L prerequisites, 06:57 UTC.** R5K diagnostic compile
5.13 wall / 4.53 user s, final build + untimed 8-worker stock smoke
16.29 / 22.27 (all 485 batches). R5L concurrent build + comparison
51.54 / 88.79. Both exit paths match all existing controls and
1,235,884 additional outcomes, retaining 41,892 explicit nonvalid
responses. Interpolated projection queries fell more than 60% in
both modes without assuming the raw ray was exactly axial. Prefer
the authoritative lookup if timing is close: the direct proof has
an extra owner condition at brick seams. Root separately confirmed
the R5J and R5J2 receipts. Only the R5K timing batch runs now.

**R5L timing comparator updated before measuring.** R5K rejected
the explicit AVX2 binary for the integration path: 4/4 crowded wins
but 2/4 whole-trace wins over generic, whole-trace paired ratio
.972. Retain R5L packet correctness checks above, rebuild both
trials and all R5L controls against the generic hoist+inline R5J2
winner, then run the preregistered timings only on the selected ISA.

**R5K result, 07:02 UTC.** [Batch replay](prp02-dispatch.md):
eight-worker crowded discovery 16.147 → 9.334 ms generic, 8.467 ms
packet. Generic's one-worker crowded mean divided by eight would still
be 7.17 ms; don't assume scheduling solves this. 06:57:48–07:01:23
215.16 wall / 393.84 user s; receipt
8a935bdb03c5c0ffa1f71376974879f8cd928690810afa6431677f0edd1290dc.
Recorded dispatch only, not World. No live candidate consumed.

**R5M result, 07:03 UTC (completed before R5L timing).**
[Counterfactual](prp02-roles.md) rejected both entire-family
shortcuts. Without optimized patches 267 calls would lose all
penetration, yet none of the 1.90M at-corner patch labels was
selected. Only exact, dominated alias elimination is supported
as a follow-up, not corner-only collision or a tolerance filter.
9.68 wall/8.18 user s including compile. Receipt
cda518bd719c49765bd29121e334882552b072469f44464f06f3687eb635c7fa.
No engine change, no new intervention.

**R5N preregistration.** For the full and sparse cases compare exact
suppression of confirmed admitted sample aliases (without raw output
only) with the prior materializing variant, including a stricter
cache-miss, key, ordering, duplicate and status check. Keep a fastest
semantic path only if whole-query time improves ≥2%, ≥5/6 paired
wins. Always check no-output and raw-output modes on opt-in and
original calls. A raw request still emits the original sequence.
Do not use a tolerance, change selection policy or lose logical
candidate, duplicate or cold/warm counts. Reject explicit error
changes. Separately test body of input, not just time in the reducer.

**R5N interaction control.** Average physical vector occupancy is near
the 64-element reserve. Compare materialization with 64 or 128
reserved contacts, suppression alone, and their combination to
separate allocation savings from alias work. The extra reserve costs
64*sizeof(Contact) per active call; prefer the smaller path if
within 2%. If a cheaper reserve alone wins it is not evidence for
an algorithmic alias speedup. Use fresh forward/reverse processes as
in R5J; compare paired medians, wins and individual outliers.

**R5L result, 07:06 UTC.** [Certified exits](prp02-exit.md):
on the selected generic path the cached proof won 6/6 with a
median .911 ratio for the full recorded SDF time. Rejected the
standalone direct owner test in favor of lookup. Generic setup and
two independent differential controls 53.08 wall / 67.85 user s,
timing 07:02:53–07:06:23 UTC 210.06 / 205.36. Receipt
0288e053be4c2b74736da341ed5782e5448336ad532f71c9dfd73f3d288ff355.
Root separately confirmed R5K. Keep the search/verification fallback.
R5N setup started against lookup. No live change.

**R5O preregistration.** Test a guarded structural shortcut, not a
new descent rule. When an exact initial corner wins and the signed
projected derivative has a strict outward bound, a valid slope would
clamp back to the same vertex and a degenerate slope would stop too.
A narrow interval certificate on the actual eight quantized nodes
might skip that slope and its central derivative altogether. Compare
an axial-affine check with full per-axis difference intervals; record
predicate coverage, fallback cases, exact full and sparse outputs,
near-boundary and injected sign mistakes. Do not count a change in
field-probe dispatch as a timer win. Require ≥3% paired improvement
and 5/6 wins or reject. If this is not material, pivot to vectorized
whole batches or the cost outside discovery rather than more small
changes. No World feedback.

**R5N prerequisites, 07:07 UTC.** Existing and no-raw challenges
matched with all four variants. Negative microtests caught direction,
zero, mask, validation order and canonical identifier risks. Detached
single-worker materialization counter: 4,254,221 stored vs 6,157,251
logical candidates, 1,903,030 avoided across 49,995 calls, up to 54
per pair. Compile + corpus 58.99 wall / 97.93 user seconds. Timing
started 07:07:38 UTC, output build/r5n. Separately, root matched R5M
on rebuilt tester and R5L summaries before timings.

**R5N decision, 07:14 UTC.** [Alias experiment](prp02-alias.md)
finished 07:12:14 UTC after 275.257 wall / 269.062 user seconds.
Reserve (.9913, 4/6), suppress (.9922, 3/6) and both (1.0399,
2/6) all fail the predeclared timing test. Keep lookup intact.
Receipt 7f017aedced9024a92cadbd19adaa611a39cfde4e96be53763b8863f0fc4d7b9.
R5O build started 07:14:07 UTC versus unmodified lookup.

**R5O prerequisites, 07:14 UTC.** Full and sparse raw/no-raw
outputs matched. 1,048,576 synthetic checks, 90,137 full-interval
accepts and all reversed signs caught. 34.844 wall/52.698 user s.
Fresh paired measurements starting against base R5L at 07:14 UTC.

**R5P/verification plan.** The R5K result rules out meeting 4.5 ms
with dispatch changes alone, but R5A also put everything *outside*
discovery above 8 ms in the crowded window. Build a fixed post-
discovery algebra replay to test whether the R5F velocity gains
survive contact-cache replacement, integration, position correction,
motion guards and dormant pieces. Distinguish real gains from sparse
solver-only controls. Export the unchanged R4B 1-worker input and
output at every substep; verify all 360 physical hashes and existing
velocity capture. No altered result will advance the next substep.
Compare exact endpoints, contact anchors/reactions, cache keys/values,
dynamic impulse pairs, physical metrics, cumulative displacement,
travel and envelope state to their recorded words; require an injected
single-word error detected for each of those groups. Keep stale
cache and unsupported cases explicit. Do not count body hydration,
discovery, final observer/telemetry, tape or comparison time as
algebra speed. Run 1/2/4/8, interleaved. Retain the hybrid solver
only if it wins ≥20% paired crowded post-discovery mean at eight
workers with no >5% median one-worker regression. Independently
test sorted contiguous cache, ordered fast-path history and pose
reuse where justified; prefer the simplest exact implementation.
No experimental code in the real World until the third freeze.
This is an offline diagnostic, not a live candidate or pass.

**R5O decision, 07:18 UTC.** [Slope guards](prp02-slope.md)
saved up to 1,612,639 slope probes but neither met the paired
whole-query criterion (.9921, 3/6 axial; 1.0536, 2/6 box).
Reject both. Timing 07:14:51–07:18:21 UTC, 210.463 wall /
205.488 user seconds. Receipt
1e5bacc48073116ffb85701876600c5f4f64065a5c2305fe435c9ea3395ac2a5.
Root independently matched R5N. R5P build and passive export
begun 07:18 UTC. No change to the two remaining research
questions (end-to-end fixed work, strict live timing), the one
remaining live slot or the 24-hour cutoff.

**R5P export, 07:19 UTC.** Checksummed the fixed 217-body post-
discovery corpus (1,440 independent snapshots with both boundaries;
530,097,784 bytes), SHA-256
5c226f1d644c839bc1514e69a9f98ade960872aa0c66795461656e385c43661d.
Combined compile and export 35.113 wall / 41.122 user s. All 360
reference hashes, SAT, contact and block counters matched; the
separate R5D velocity export also reproduced byte-for-byte. Plan
6 forward/reversed interleaved pairs at each of 1/2/4/8 after
independent untimed correctness passes. One stock and one R5F
hybrid; no debug seed writes inside the measured solve.

**R5P result, 07:20 UTC.** [Complete post-discovery replay](prp02-post.md)
retains hybrid solver. Exact on all 1,440 substeps, six negative
groups; crowded 8-worker .629 ratio (6/6) from 4.262 to 2.695 ms
per nominal tick, 1-worker .963. This is not a full tick clock.
Preflight 5.319 wall / 5.591 user s, timed 07:19:33–07:20:05 UTC
31.770 / 33.651 s. Receipt
7d47d3eddf04a9d1e4cf8eef307e3fe8ec4272cbcb3b5ee3b48e1a4720651c6e.
Root independently matched R5O. Cache phase .441 ms on 8-worker
crowded window; measure a simpler sorted alternative.

**R5Q preregistration.** Replace only the intra-step impulse
cache on detached inputs. Compare (i) hinted std::map insertion,
(ii) linear merge of two sorted streams (dormant old survivors,
new active reactions) with binary-search readers. Preserve key,
revision and previous-contact order, duplicate failures and
physical counters. Perturb queried, motion/sleep, old revision,
margin equality and key order in stand-alone controls, including
read-only lower_bound comparisons. Include old cache destruction
in the timed ownership transition. Require ≥5% paired median
crowded improvement vs retained solve at 8 workers and no >5%
single-worker median regression, or reject for the live slot.
If equivalent within 2%, prefer the simpler map. No World feedback.

**R5Q prerequisites, 07:22 UTC.** Original 1/2/4/8 R5P control
reused; hinted and flat variants passed all boundary comparisons.
The standalone reference checked 4,096 generated histories, 2,463
duplicate errors and 2,101,698 range reads; reverse order was also
rejected. Build+verify 17.512 wall/16.037 user s, challenge 2.494 /
1.957 s. Measuring six pairs per worker count at build/r5q.
Root matched R5P summary; no World changes.

**R5R preregistration.** Test reusing the *same* two rotated
anchor radii for both fixed-anchor separation and the position
Jacobian in the same sweep. No row skips, transforms shared
between sweeps, observer changes, thresholds or altered operation
order. Control for inlining by building a second detached copy
which still recomputes the two radii. Include nonzero local COM,
rotating mixed mass, temporary separation crossing the slop
threshold, active island cap and sign-reversed radii controls.
Require ≥3% paired median *full detached response* improvement
vs the selected R5Q result on 8 workers, ≥5/6 wins, ≤5% median
one-worker regression; prefer simpler if within 2%. Stop pursuing
serial post-response changes if these are not material. No live
change or carry to the next frame.

**R5Q decision, 07:23 UTC.** [Ordered history](prp02-history.md)
changed the isolated 8-worker crowded cache phase .426→.141 ms;
complete detached paired ratio .904 at 8w, .989 at 1w. Reject
hinted map .975; keep flat provisionally. Timed 07:22:21–07:23:03
UTC 42.003 wall / 46.215 user s. Receipt
ef55a705c7c680a284cb90a0f06e08aa2c201a49e4d9ade2c6d253e8aabf6e19.
The 8-worker 4/6 wins and .588–1.066 range are noisy. Include the
previous control in the R5R comparison and require confirmation
of the 5%/5% criterion over the combined 12 pairs along with
≥8/12 wins. Compare R5R alternatives directly to flat only,
irrespective of R5Q confirmation; do not carry an altered control
into the live build without independent support.

**R5R prerequisites, 07:24 UTC.** Inline and reuse matched
1/2/4/8 R5P boundaries (including the three actual island
scale events). Synthetic correction challenge passed 131,072
rows, 11,509 nominally inactive rows became active, 11,438
opened, 112,685 detected sign reversals. Build/verify 15.211 wall
/14.529 user s, challenge 1.392 / 1.146. R5R measurements use
flat as first control and also retain hybrid for the R5Q check.
Root independently rebuilt R5Q challenge and matched summary.

**R5R decision, 07:26 UTC.** [Anchor-arm test](prp02-position.md)
appears to meet the external-control criterion (.894,5/6), but the
inline-only control does too (.910,5/6). Explicit reuse vs inline
was 1.005,3/6 and the real World already defines both functions in
one translation unit. Do not modify position solve. R5Q confirmed
.868 paired 8w median, 8/12 wins, .948 1w. Timing 07:24:30–07:25:22
UTC 52.169 wall / 57.368 user s. Receipt
8eb98827081221ecae0129a41ff5a726a79e9646ab64155879d5229efc239277.
Pivot back to the larger residual, discovery. Do not simply sum
independent phase timings to claim live savings.

**R5S preregistration.** Determine whether explicit wider
execution has enough independent work to matter, before building
another ISA-specific kernel. Remeasure R5L samples, patch search,
reduction and nested exit costs with no changed outputs. Count
each stage and actual Armijo depth. For successive independent
patches in the same direction, compute exact packed utilization
at width 4 and 8 with ordinary masked lockstep, and optimistic
regrouping by stage; account for partial packets. Separately
measure fixed-sample outcomes and whether exact positive-distance
rejection deserves attention. Require scalar/probe consistency
across the whole original raw stream and same-order contacts;
puncture a packet statistic in the checker as a negative test.
Favor an explicit packet experiment if a stage with ≥20% measured
exposure keeps ≥60% utilization at width 4, or if a measured
regrouping raises utilization enough to justify the overhead.
If not, pursue a different algorithmic reduction. One-worker
offline only, no World feedback.

**R5S preflight, 07:29 UTC.** In 103,032 directions, ordinary
fixed samples offer 96.5% ideal contiguous occupancy at width four
but divergent descent only 41.9%. Ordered per-stage regrouping
could raise that to 75.9% before overhead. Raw scalar rejection
would incorrectly discard 12,885 fixed and 12,075 final patch
queries by the measured distance predicate; no claim that every
one would become a retained row. The punctured count failed as
expected; every recorded probe accounted for. Build plus three
raw replays 41.157 wall/63.016 user s. Root matched R5R ratios.

**R5T preregistration.** Test a fundamentally different lane
layout: keep each dependent trajectory scalar but compute field
value and the three directional derivatives side-by-side in
one packet. Avoids inter-patch divergence, scatter and cyclic
refill. Preserve exact z/y/x accumulation, no reassociation,
no contractions, all central checks and masks; test arbitrary
binary64 fractions including signed zero, quantized extremes,
seams, held-out sparse and malformed outcomes. Compare AVX2-only
build, explicit full witness packet, packet in iterative slope
stage, both, versus generic R5L. Outside compiler/ISA support
leave original code. Require ≥3% in both forward/reverse serial
screen passes for follow-up, then ≥5% median over fresh 8-worker
replay, ≥3/4 wins on both crowded and whole to carry an explicit
ISA dependency. No changed World. If unsuccessful, test guarded
multi-point batching on the stage occupancy evidence instead.

**R5S decision, 07:30 UTC.** [Wave census](prp02-wave.md) and
interleaved serial timing 07:29:15–07:30:25 UTC 70.449 wall /
68.544 user s. Sectioned serial SDF 4.000/3.984 s, ~49% patch,
30% ordinary and 20% reduction. Try within-probe lanes first; no
unreviewed loss of normal or temporal coherence. Receipt
8b9eef1d623b4308618e2fc977fb58dace38296369892067690a915528374c93.
R5T setup started 07:30:49 UTC. No live change.

**R5T preflight, 07:31 UTC.** Flag-only, full witness, slope and
combined builds matched the R5L probe counts and exact raw and
sparse normal/no-raw signatures. Independently disabled automatic
vectorization in the single-node reference. 1,048,576 test
fraction/cell combinations including 154 subnormal scalar results
all matched in four lanes; one-bit injected errors detected.
Build/verify 34.501 wall/90.158 user s, primitive 1.837 / 1.312.
Timing two interleaved processes per mode at build/r5t.

**R5U preregistration.** R5S counted a 72.46% acceptance rate
among the 14,443,260 line evaluations. R5T creates a scalar in the
same lane packet as the derivative, so trial scalar + derivative
can in principle execute together instead of reading all weights
again on success. Compare eager line-only, plus separate witness
packet on/off, and a reuse-negative control (same function shape,
discard computed derivative). Do not replace center or corner
probes. Keep central classification lazy until the actual accepted
step. Count genuinely executed gradients, not just accepted ones.
An extra arithmetic lane must not appear as another SDF call; the
same eight signed nodes, one cell address, one evaluation. Screen
exact raw/reduced and sparse controls. Require ≥3% median gain
against generic with at least 3/4 wins before parallel testing.
Continue with actual multipoint batching if ineffective.

**R5T decision, 07:33 UTC.** [Within-probe packet](prp02-derivative.md).
Only the witness version meets both 3% screens (.924/.927).
Flag, slope and combined fail. Carry witness to parallel
comparison; no deployment yet. 07:31:41–07:33:22 UTC, 101.326
wall / 98.821 user s. Receipt
9e7360ea16a8fcfe2b3a753620003540cb516a29582320ebbc5949fe594aaeb0.
Root matched R5S. R5U build started 07:33:48 UTC.

**R5U preflight, 07:36 UTC.** All five builds matched the exact
raw/reduced and sparse controls including no-raw. Fusing trial
value and derivative removes 10,465,007 calls but adds 3,978,253
full evaluations; discard keeps all calls and shifts 14,443,260
from scalar to derivative. Build + raw validation 33.715 wall /
70.422 user s, additional sparse tests ended 07:34:22 UTC.
Root matched R5T. Launch 4 process pairs each at build/r5u.

**R5V preregistration.** Compare generic R5L to the R5T witness
and R5U eager qualifiers using the R5K order and repeated
1/2/4/8-worker runs. Keep the ≥5% median gain, ≥3/4 wins
requirement independently on 8-worker total and crowded
discovery before choosing any explicit ISA. No timing
qualification or live attempt; budget minutes.

**R5W preregistration.** R5S has 96.5% useful width-four
ordinary sample lanes in principle. Batch actual in-box
positions in groups of four per direction. Compare a dispatch
control with the same scalar R5T witnesses and a true AVX2
multi-point kernel. Require exact field, signed-zero, raw,
reducer and counter outcomes, then ≥3% median and at least
3/4 serial wins vs R5L and R5T to pursue for ordinary samples.
Independently evaluate applicability to patch descent, where
the kernel may be amortized over many accepted moves. Include
saturation, missing bricks and subnormal cases. Budget minutes
for telemetry, no new World response.

**R5U decision, 07:40 UTC.** [Trial derivatives](prp02-eager.md).
Over 07:36:49–07:40:16 UTC, 206.894 wall / 201.370 user s,
the large count reduction bought just 2/4 serial wins for
both variants; do not use either. Earlier witness-only timing
win failed to repeat; perform the prespecified parallel check
before deciding. Receipt
18eccefa063ccd81b13e8320cd753953b555c23f2a0dabac613a7d8d3a66ed91.
Building R5V and R5W isolated controls. No human intervention.

**R5W preflight, 07:41 UTC.** Build, raw/sparse validation,
direct differential 33.236 wall / 49.460 user s. All probe
and physical counts unchanged. Synthetic direct reference:
1,048,576 points including 42,932 boundary normals, 87,687
saturated interiors, 4,741 subnormal field values, plus
262,144 missing-owner fallbacks. All bitwise words matched,
every one-bit mutation rejected. R5V then R5W timing next.

**R5X preregistration.** Challenge the other half of the wave
model. Avoid lockstep across patches that never move: put
only actual trial points into a fixed four-lane queue within
a bounded direction block. Refill immediately on completion.
Controls: same schedule with scalar fallbacks, vector trials,
and original R5L. Correctness on every raw/reduced word,
field probe accounting, search-limit outcomes and both sparse
controls. Require ≥3% median improvement and three of four
serial wins vs R5L before considering the more complicated
schedule. Distinguish queue overhead from arithmetic. No new
World response; minutes expected. If this fails, examine
phase work outside the collision kernel, particularly history
and hydration, before considering additional ISA changes.

**R5V decision, 07:42 UTC.** [Witness dispatch](prp02-parallel.md).
Detached 07:41:14–07:42:39 UTC, 85.374 wall / 149.760 user s.
1/4 witness wins in each eight-worker window, both median
ratios above one. Retain R5L. Root matched R5U. R5W serial
timing started 07:42:46 UTC. No live change. Receipt
f74b83d7df33aac3e6c7c1077e64c6bf326c355aa5a9c89c57dba0f692550dbe.

**R5Y preregistration.** R4B eight-worker ticks 36–65:
24.941 ms physics, 18.795 narrow phase and 5.520 solver on
average; comparing clocks from independent runs understates
rate uncertainty. The dispatch replay excludes pair-history
setup, merge, waking, warm matching and the final global sort.
The post tape starts after discovery. Is that gap meaningful?
Replay discovery **without geometry**, injecting selected
manifolds only in an isolated harness, never a World. R4B's
independent CSV records zero dynamic contact wakes over all
360 ticks, making post-discovery poses and sleep state usable
as pre-discovery inputs here. Confirm measured pair sequence,
transforms, margins, history and full ordered hydrated rows
against both independent frozen tapes, including impulses,
signs of zero and counters. Reject tampered words and compare
all 1,440 substeps before timing. Do not extend the no-wake
inference to other scenes. Compare exact sorted-cohort keys
and cache storage, lower-allocation hydration and pair-local
ordering, not new response. Budget minutes to hours. Continue
after R5X whether or not a packet path succeeds.

**R5W decision, 07:45 UTC.** [Ordinary samples](prp02-sample-quad.md).
07:42:45–07:45:30 UTC (the earlier 07:42:46 entry rounded
to the return of the launch call), 164.977 wall / 160.312 user s.
Quad .97291 vs R5L, wins 4/4 but misses 3% floor. Gather .96471
(3/4) and .95645 (4/4) vs witness; only that control qualifies.
Root matched R5V. R5X preflight launched. Receipt
4aa81598af5ebe557ffde6a1b6495bc50c5eb7b7b78d6756019a4654f3972953.

**R5W2 preregistration.** Rerun the qualifying gather control
alone and with the original compiler and witness (no intrinsics)
against R5L at 1/2/4/8 threads, include any qualifying R5X arm.
Require 3% median gain (5% for explicit ISA), 3/4 wins on both
crowded and whole 8-worker replay windows, no semantic changes,
no whole or crowded 1-worker median regression. Minutes, no live
change, and revert to simplest path if timing cannot be repeated.

**R5X and W2 preflights, 07:46 UTC.** Both queues matched the
held-out sparse and all ordered full-tape controls including
search-limit outcomes. 10,661,964 packed line trial probes,
8,430,957 avoided second lookups. Build/check 32.819 wall /
49.873 user s. Plain gather matched as well, 28.597 wall /
26.251 user s with partial overlap. Root matched R5W.
R5X interleaved serial timing then R5W2 dispatch next.

**R5X decision, 07:49 UTC.** [Adaptive queue](prp02-queue.md).
07:46:51–07:49:32 UTC (earlier launch entry rounded up),
160.334 wall / 156.726 user s. Flag and wave pass vs R5L,
but wave vs flag is 1.00609 with two wins. No attribution to
scheduling or arithmetic alone. Include both in R5W2, together
with the two buffering variants and R5L. Root matched R5W.
Receipt e28ba8620588e79f86a888b5065a6a4b14d3eb810d6e0531a3eb03bb5a22eb78.

**R5Y first discriminator, 07:50 UTC.** Stock-map front replay
joined all 63,861 calls and 231,400 hydrated rows across all
1,440 substeps. 19 per-tick identity/counter/aggregate fields
agree bitwise with the prior independent run. Build + check
5.830 wall / 5.140 user s. Next negative inputs and variants
after R5W2 uncontended dispatch window.

**R5Y selection rule.** Control map vs R5Q ordered. All
optimizations compare to ordered, same fixed geometry tape.
Test (i) scratch-vector reuse + sorting only the newly hydrated
pair rows (pairs already unique and in increasing key order),
(ii) add one sorted pair range merge, (iii) replace the queried
tree set by the already sorted vector, (iv) bounded 8×8 cache
match scratch on top of (iii). Inspect each phase independently.
Require full guard agreement then ≥8% median gain with ≥5/6
wins on both 36–65 and all-tick serial total in a six-pass
order-reversed matrix vs ordered. Prefer the simpler code if
within 3% of the fastest qualifying mode. Include altered
transform, prior hint, threshold and row rejection. Distinct
pair duplicates must still raise the old error, not silently
change tie order. Compare parallel feasibility separately;
no extrapolation to live performance.

**R5Y held-out rule.** A correspondence scratch optimization
must also handle 65,536 independently generated cohorts with
near-radius equality, kind/revision mismatch, ties and oversized,
non-finite and malformed inputs. Differential check against the
compiled R4B static matcher via its private test friend. Include
2,048 fully dense 8×8 cases; require original errors by exception
category and text and every successful index, miss code and
anchor-distance word. Mutation each successful case.

**R5W2 decision, 07:54 UTC.** [Parallel controls](prp02-gather.md).
07:50:13–07:53:53 UTC, 220.223 wall / 383.638 user s.
Wave wins 4/4 crowded but .966883 misses 5% bar, 1/4 whole.
Plain passes 3% crowded but fails whole and one worker.
No other qualifier. Stop packet tuning and keep generic R5L.
Root matched R5X. R5Y negative + cohort controls now building.
Receipt fc59a4497f6cb9c44c77787211f01155360f6d4103a74e8f200ec764b10a0af5.

**R5Y preflight, 07:54 UTC.** All six 360-tick/1,440-discovery
replays matched hydrated state and physical counters. 24/24
deliberate negative cases caught. Original matcher differential:
51,897 valid cases matched with all injected errors detected;
13,639 deliberate invalid cases matched exceptions; 2,048
dense 64-edge challenges. 17.427 wall / 34.811 user s. Begin
six alternating serial passes in build/r5y2.

**R5Y decision, 07:55 UTC.** [Outside the geometry kernel](prp02-front.md).
07:54:35–07:54:48 UTC, 13.410 wall / 10.593 user s.
Sorted prior ranges won all six in each window but missed the
8% floor overall, .940440 vs .861356 crowded. Vector set also
passes crowded only; reject the inline-edge replacement.
Root matched R5W2. Reallocation check on post tape: no retained
solver list exceeded 4 × number of pairs, including the crowded
window. A larger initial allocation would not help this case.
Receipt 5f6496f68e1d8188d2242736a17ee5d9173ea4b49805364a2e3a075fadbc403f.

**R5Y2 preregistration.** Compare prior R5Q ordered control and
its R5Y ranges implementation to the combination of ranges and
vector, then read matched prior columns through const references
instead of copying. Include a separate simultaneous-cell check
on a varied, non-fixture collection of sorted pairs, old revision
keys, failed matches, invalid histories, duplicate feature errors
and exact membership queries. Validate against compiled native
matching before any recommendation. Same 8% floor, 5/6 wins
in both windows and simplicity rule. Budget minutes. No altered
physics or benchmark source. Next address remaining discovery
architecture, not more scratch tuning, unless this exposes a
material unanticipated cost.

**R5Y2 preflight, 07:57 UTC.** Initial build 14.464 wall / 27.736
user s; fresh build with explicit duplicate injection support
14.030 wall / 27.014 user s. All 25 mutations rejected as
expected. Prior-span differential 3.977 wall / 3.268 user s:
315,133 valid, 53,274 matching errors, all 491,520 membership
comparisons correct. Root matched R5Y including matcher rerun.
Interleaved measurement next under build/r5y4.

**R5Y2 decision, 07:58 UTC.** [Reference-view result](prp02-spans.md).
07:57:53–07:58:06 UTC, 12.625 wall / 9.855 user s. View vs
ordered won 6/6 in both windows with median paired ratios
.799256 whole/.707393 crowded. No simpler qualifying path
within 3% on both. Conditional selection for the joined
discovery replay only. Receipt
aa6f0f6ba63521addfdd546df46d9f67b6ef7970960fd0e65388c0d65f2b0f31.

**R5Z preregistration.** Assess the complete discovery supply
chain on frozen inputs: real parallel queries, statistics,
sorted merge, awakening and full warm-row preparation, before
response. Separate (i) original geometry and map, (ii) R5L
generic geometry and ordered cache, (iii) same plus Y2 View.
Replicate actual per-task result slots and compare the complete
contact words, histories and rows against R5A and R5P before
timing. Reject deliberately altered inputs and references.
Compare 1/2/4/8 workers, whole and crowded means with matched
reversed order. Require ≥20% improvement on both eight-worker
windows vs original and no one-worker regression for discovery.
Only retain the additional Y2 complexity if it wins at least
three of four comparisons on each eight-worker window and
both median paired ratios ≤.97 vs the simpler path; otherwise
keep the simple path. Budget minutes. No new World step.

**R5Z first pass and interruption (08:03–08:09 UTC).**
Joined preflight 60.414 wall /93.769 user s; original
measurement 08:04:26–08:07:32 UTC, 185.710 wall /318.802 user s.
Whole/crowded 8-worker means, ms: Map 3.813/18.233, Ordered
2.065/9.501, View 1.962/9.037. View won 3/4 in each window
vs Ordered, ratios .9252/.9204. 70–74 misses in discovery
alone. These are notes from terminal output, **not retained
raw evidence**. Between 08:08:02 and 08:08:44 UTC, a newly
empty cloud filesystem replaced the working tree before R5Z
could be published. The first receipt's previously printed
digest was d90b0f6d09c2767c76dd46624633e3acf70758a6f178f34add251bd3007aaf3f.
No surviving artifact could be matched to it; rerun everything.

**Recovery, 08:09 UTC.** Resume from verified R5Y2 remote
078c0fa790f8531b9d01b08d2a6c8ad07cfe1ac6,
tree f022bb20609311f4b69dee04f34921e3db80c408. Host class
unchanged (9 logical CPUs, EPYC 9V74, GCC 14.2.0). Fresh
`make -j2` 35.810 wall /58.009 user s, `make test` 13.282 /
13.208, column .851/.823, unchanged controls. Six object
hashes and both generated R5L object hashes matched the
pre-interruption printout. Rebuilt R5A passive export and
verified raw replay 53.344/50.868 and R5L lookup 45.569/41.901,
concurrently, not performance measurements. Reconstruct joined
harness from study notes, not claimed source-identical.
Original R5Z criteria remain fixed; use a **fresh** repeat for
the decision and never average across the two hosts. One live
slot remains. No additional human intervention or reset of
the study clock. The prior remote checkpoints and compact
receipts survived; old uncommitted scratch and bulky local
raw files did not. [Recovery commands](../../reports/gate1-columns/recover_join.sh).

**Post-recovery controls.** 08:11:15–08:12:26 UTC. Replayed the
frozen horizon mode via official `scripts/run_gate.py` on 1/2/4/8,
70.709 wall /106.003 user s total. Every one returned 1 (timing
criterion not met), but exact initial reset and 360/360 runtime replay
checks held with all 216 asleep in the final state, independent
SAT peak 22.5100462827 mm. Retained no timing comparison from
recovery. Post and velocity tapes also restored byte-for-byte
to their original pinned hashes, and the untouched R5P exporter
verified its new observer trace against the 1-worker rerun.

**R5Z repeated controls.** Joined builds 6.791 wall /18.628
user s, R5L raw verification 12.857/12.223 and R5P capture
34.109/31.153, concurrently before timings. All 12 discovery
checks 08:13:17–08:14:16 UTC (58.670 wall /93.598 user s)
matched again. Fresh isolated measurements started 08:14:24.

## R6A: can prior support constrain the search? 08:15 UTC

With R5Z isolated inputs, discovery alone remained materially larger
than the whole live target in the first sample. Reset the question:
do the 8 warm witnesses contain enough spatial information to avoid
searching an entire contact band? Or is the important work the fresh
discovery of remote active extrema? Use the original 52,337 R4B voxel
pairs and their actual 6,157,251 raw witness records. Do not advance a
World or use a pose shortcut as physical evidence.

Test freshly evaluated results at the exact prior feature IDs, then in
neighborhoods of the previous anchors (both bodies, including a source
switch), measured from the feature's fixed local center, not the
new optimized point. Use a Chebyshev radius of 0.5, 1, 1.5, 2, 3 or 5
voxels. Cold pair: full discovery. As an adverse control drop one
penetrating minimum where possible. As a noncausal control retain
the **current** selected IDs: does finding the 4–8 final rows alone
reproduce native selection after history and area tests? Check against
the complete raw pool, original reducer and deterministic IDs.
Require no ordered manifold mismatch and no loss of global or per-bucket
penetrating depth before proposing a causal variant. For a useful
search reduction require at least 70% fewer admitted raw rows in
the crowded window, a proxy only (no claim about missed probes or speed).
Otherwise measure how often an ideal prior-locality filter with
an omniscient fallback could clear that work proxy. Use the result
to decide between certified temporal reuse and fresh spatial indexing.
Budget seconds to minutes, no changed live candidate, no deletion
of raw features from the actual engine.

**R5Z repeated result, 08:17 UTC.** [Fresh receipt](prp02-join.md)
08:14:24–08:17:30 UTC, 185.819 wall /323.674 user s. View clears
both predeclared 8-worker comparisons. Crowded mean Map/Ordered/
View = 18.885/9.726/9.068 ms. The detached speedup is repeatable;
the maximum tick is not controlled. 70–75 discovery-only misses at
8 workers, View. Proceed with the earlier R6A plan. Receipt
f6523444e6b07f2931e0f28faf8cfca030088fb98489cf7835fb453295db44a5.

**R6A first screen (08:17:34–08:17:49 UTC, 15.501 wall /14.292 user s).**
Previous IDs lost 91 penetrating buckets and cut peak solver depth
by up to 18.541 mm. Even a three-voxel radius lost a bucket. Reject
as a safe selector. Unexpectedly, the noncausal current-ID control
changed **18,574** ordered manifolds without changing selected
geometries. Split the comparison into bit-exact permutations and
other edits. Also test the relaxed *opportunity bound only* with
omniscient fallback on any unordered difference; preserve the
original ordered acceptance criterion. No change in any trial
rule. First diagnostic digest:
72b35a712e6b6816d20e0f3b26a88d77c30e02cd607d99330720458e3c83e91e.

**R6A decision, 08:18 UTC.** [Support locality](prp02-support-hint.md).
14.682 wall /13.898 user s. All 18,574 current-ID oracle differences
were permutations, but previous IDs lost actual geometry on 11,188
calls. Even ignoring permutations with perfect reversion the
best causal mask retained 34.45% of crowded work by the proxy,
more than the allowed 30%. Reject this class of shortcuts. Root
matched and published R5Z at 5aa03f26. New receipt
afc39669d990829cbf18b9e3577cdd7561ac877bfbf29df8bd74d45f7b0ffe95.
Next: distinguish sparse active support from required search
by comparing dynamic projection charts with an independent current
geometry oracle; no new live revision.

## R6B: continuous charts versus isolated cheap cells, 08:20 UTC

R6A eliminates stale support masks, not current geometry proofs.
[Wave census](prp02-wave.md) found many individual trilinear
cells to be univariate affine. Does that survive across all five
patch probes? Test for a common coordinate, slope and constant on
the cells of all five actual projected-descent seeds. Independently
predict the corner via signs on the two transformed patch edges;
exclude near-tangent/uncertain ties. Check the chosen seed and
the final optimized position and reject even one disagreement.
If these cover ≥25% of all patches and ≥15% of combined scalar
plus winner/accepted slope probes in the crowded interval, seek
a certificate before the five seed samples. This test is not
that certificate. Flipping an edge sign must be detected.

Alternative: does the quantized lattice instead permit sparse
evaluation of isolated scalar terms? Census the actual R5L integer
stencils across seed, trial and accepted-slope queries; require
≥80% of the crowded scalar probes in a simple class with ≥50%
zero coefficient slots to investigate term-skipping alone.
Also quantify reuse across backtracks and any axis bias. Read
only model-scale evidence, confirm every raw witness and original
R5L work counters. No live stepping; budget minutes. No intervention;
parent matched R6A and published be8e3ca7.

R6B result 08:24 UTC: [three windows](prp02-chart.md), SHA
`00aff1ce89d2866cf7e7654161c6ec65347e34f4e120ce9cba89bf4b46a6f864`.
24.4 s wall, 23.0 s user plus 1.4 s system. All 595,663 predicted
corners, endpoints, zero-trial and sign controls match. Only
17.38% patches and 8.32% of their combined probes in the crowded
window; scalar sparsity coverage 68.37%. Reject both shortcuts
on coverage. R6C: test an immutable compact direct-index
representation for *all* stencils, not a scalar substitution,
in detached current-pose calls. No physical revision.

## R6C: remove pointer chasing, not individual probes, 08:27 UTC

Prior packets incurred packing costs and the current chart census
rejects omitting most probes. Test a different representation:
for fragments fitting one occupancy brick and with all 27
neighboring field owners, copy a clipped central 20³ int8 stencil
table, verify the halo overlaps on construction and read directly
at current poses. No snapping, quantization, coefficient or
arithmetic order change. Missing owners, inconsistent overlap,
large shapes and distant points must fall back. Charge construction
and capacity separately, maximum new direct storage ≤16 KiB per
eligible shape plus fixed vector handle; full replay count unchanged.
Test the patch path alone, complete field witnesses alone and both.
Challenge signed and seam coordinates, failed and stale overlays,
unchanged shape replacement and sparse out-of-domain queries.
Require exactly the same raw and reduced outputs as R5L plus
per-tick workload and the prior held-out query stream.
Advance to 1/8-worker checks only if the total serial SDF ratio
is ≤.95 in **both** forward and reverse orders or another ≥10%
mechanism is directly observed and can be isolated. Keep 8-worker
changes only at ≥5% paired gain over both windows (36–65 and
all), ≥3/4 wins each, no slower median serial means. Report
tails, outliers and prepaid setup independently; no live engine.
Budget ~10 minutes; R6B verified remotely by parent at 3a8963d2.

R6C [conditional success](prp02-tile.md) 08:33 UTC. One correction
to a test assumption about capacity across copied vectors; no
measured kernel changed. 1,728,144 full field comparisons, 120
stale-view rejections, 6,157,251 raw witnesses and per-tick counts
pass. 24 B handle + 8,000 B tile, 22.2 µs warm reconstruction.
Serial ratios .947/.917 for combination; single-path arms fail.
Mixed dispatch 8w paired medians .924 crowded/.870 all 3/4 wins
each, one-worker means favorable; largest 8w tick worsens, still
8.107 ms mean in crowded window excluding response. 40 s checks,
91 s serial, 91 s mixed wall; ~288 s user on three blocks excluding
builds. Guard/serial/parallel SHA-256:
`34e510ab1a462bf644ccb64e5e32603e65754889dad8c37167dc354420c680ae`,
`9622fb12bd81d23028732d3f8e18e4f9337d0a8d921bb318f73bae0f719f39d7`,
`08a38ddc7d7e11a7c878fdd1cb6ca14a6187f221bb3625d2f1f43961bbc0c2ba`.
Retain conditionally; challenge the new layout and fallback
before integration. Assess complete phase budget first. No
physical revisions, user interventions or approval loops.

## R6D: can dispatch granularity or one hot stage close the gap?

Detached diagnostic. Instead of tuning another local instruction,
measure complete R5L discovery at a finer grain and test which *orders
of work* fit the budget. Three chronological serial passes on the
original 63,861 calls; median of the three observations per whole
call and inner loop separately, never the minimum. Preserve all real
outputs and reconcile work and time from per-call and per-tick clocks.
Estimate an optimistic eight-lane budget by dividing summed measured
cost by eight and by also enforcing the maximum unsplittable task
at each of four barriers. This is a schedule model on recorded costs,
**not an architecture-independent lower bound**. Keep the first full
verification separate from the three no-raw passes. Use an independent
integer load checker and an injected broken task assignment.

Alternatives: (1) does the ideal model fit 4.5 ms after deleting
just patches, just ordinary samples or just reduction? If none fits
even the crowded mean with no response cost, single-stage changes
are insufficient on this model. Also show generous 1 and 2 ms
allowances for other work. (2) Do disjoint discovery islands (join
dynamic bodies, never through the static floor) permit a cheaper
single-dispatch pipeline across discovery and response? Compare
their unsplittable cost with individual pair work, report maximal
task shares, descending longest-first assignments, p99 and worst
cases. Reject *coarse* grouping if >10% on the crowded assignment
estimate before adding any extra compute cost; do not infer
worker overhead or live qualification. No physical revision.
Budget several minutes; no intervention.

08:34 UTC. Select generic R5L pending independent direct-tile
integration challenge. These timings cannot be transferred to tile.

[R6D result](prp02-critical.md) 08:35 UTC, SHA-256
`aba722c95c742c87fbc57d5134ab80cc8560b38ecd2e3970f4460d75438e2213`.
Build 10.2 s; one validation plus three timing passes 32.5 s
wall/31.8 s user; analysis .72 s. Estimated ideal 8-worker
time on a crowded tick 6.797 ms mean. Free patch processing alone
**would** fit 4.5 (3.610 mean, 4.196 max) but not even a 1 ms
reserve for all other physics. Coarse component task assignment
adds 9.44%, short of the 10% rejection, but 25.12% on the
whole stream. No blanket impossibility claim. Keep pair-level
dispatch; test the tile's transfer and unsupported behavior first.

## R6E: independent tile transfer, 08:36 UTC

R6C's code falls through to full ordinary field queries on every
unsupported direct search probe. This was exact on challenge
points but could regress badly for elongated fragments. The
new ABI, linker layout and cache ownership also confound the
first timing. Test a layout-only shadow (same memory and build,
R5L query), combined R6C, and a dual specialization selecting the
original R5L search once per direction for every ineligible target.
Include an unmodified R5L control. Compare raw and reduced fields,
contact error behavior and semantic counters over a *new* separate
corpus of both-eligible, mixed and ineligible shape pairs. Repeat
timings in six forward/reverse process orders without raw requests
and require the same outputs as the unmodified control. Report
1-worker means, paired ratios, wins and worst pass on each class.
Reject any variant with >5% paired median regression vs either
control on either fallback class. Also require no regression
on eligible held-out pairs vs shadow; this is not a repeat
of the frozen pile. If both survive, prefer the simpler combined
version unless dual specialization wins by >3% on both fallback
classes. Finalists must still show a reproducible overall and
crowded gain against shadow R5L ≥3%, and ≥3/4 wins at eight
workers, no slower median 1-worker mean, full R5A raw/reduced
and exact workload. No new World configuration. Budget ≤12 min.
Parent verified publication of R6C a7d893c7. No interventions.

Transfer screen 08:38 UTC: simple R6C regresses ~23% vs original
on outside-only, dual survives. Shadow itself was 12% slower on
eligible inputs. Before fresh parallel measurement add a third
matched-driver original R5L control. Require the same ≥3% and
3/4 wins against **both** controls; never accept a result just
because a new layout slowed the baseline. Original, shadow, dual
comparisons remain detached. No change to physics.

[R6E decision](prp02-transfer-tile.md) 08:41 UTC: reject both
direct-tile variants. Matched layout / original / dual at 8w:
Dual vs shadow all/crowded 1.012/1.002, two of four wins each,
vs original .949/.984, three of four. Does not clear 3%.
Thresholds unchanged. No engine change. Elapsed holdout 6.2 s,
dispatch compile + raw check 34.4 s, measurement 135.1 s wall
236.0 s user. SHA-256 holdout / dispatch
`ea9ea1883d0008b84a0529608243ee17edcaf49218a0cc3b30e3cd54ed9dff74` /
`10fac18317e442c6627a9a376827ceb00a04cf47ae2bccd36aa7c05eb9b2beb7`.
R6D summary reproduced by parent; published 00c52460.
Before spending the third live slot, test the underlying physical
transfer to seeds not used to develop the current responses.

## R6F: transfer beyond the qualifying seed

The primary R4B result is on one mandatory frozen pile. Independently
challenge *unchanged, already frozen* stock and R4B opt-in binaries
via the documented `scripts/run_gate.py --seed`, not a new engine.
This never replaces the original target or generates selection
criteria. Eight deterministic unseen 32-bit seeds = first four
SHA-256 bytes, big-endian, ASCII `Voxics/PRP-02/R6F/i` for i=0…7:
3878260103, 2715700530, 2926710795, 4175334140, 3099365970,
2069160437, 3023252430, 3198647345. No seed replacement. Same
infinite-plane-v2 generator, 216 bodies, four substeps and 360
ticks, eight workers, alternate configuration order by index.
Record aborted/invalid initializers separately; an abort never
counts as a pass. Verify reset, replay and physical guards from
CSV + independent SAT, separate persistent sleep from peak
overlap, report exact pass counts and paired outcomes. Test for
any capacity/tunnel/motion failure. No elapsed-time comparison.

Hypotheses: R4B consistently helps both failure modes; only
the persistent load response transfers; or either regresses.
Require all eight R4B physical passes to call this holdout clean.
A strict benefit on just one measure is not a combined pass.
For follow-up, select the *largest R4B SAT overrun*, with first
index as tie-break; if no SAT miss, select most awake at 300,
then index. Repeat that pair on a different worker count and
compare all hashes, with a one-bit rejection control. Preserve
the declaration and inputs before measurement. Estimate 5–9
minutes, no intervention. This study does not authorize changing
the acceptance fixture, any new response, or moving beyond Gate 1.

Preregistered 08:42 UTC, R4B Make gate binary SHA-256
`89028d83601ba5ae3f74a46446e1046abfcc7bca56a27152cc53cbceb088d4c4`.
Commands from checkout root:
`python3 reports/gate1-columns/transfer_seeds.py run build/r6f`,
then replace run with repeat and check. Interrupted work resumes
only from intact manifests and never overwrites partial outputs.

### R6F outcome, 08:47 UTC

[R4B helps sleep, but not every pile](prp02-transfer-seeds.md).
Preregistration time above rounded to the nearest minute: local
227844a at 08:41:44 before first start at 08:41:49. Across eight
new seeds R4B cleared 5/8 physical checks jointly vs 0/8 stock,
6 vs 0 persistent sleep, **7 vs 7** penetration. All 18 runs
including cross-worker repeats checked, 722 rejected bit errors.
Separate selection by worst R4B SAT chooses 1. All 18 gate runners
exit 1; no timing, transfer or official qualification. 259.4+36.4
wall s, 756.3+78.9 user CPU s; 0 interventions, no new live
revision. Preregistration published b21a5e3d5, R6E 3e4c307eb.

## R6G question, 08:47 UTC

Can R4B **see** the missed impact in time? Contrast holdout i=1
(25.218 mm) with the closest below-limit control, i=5 (24.989),
and the original stock failure on which R4B helped. Reproduce
full first 34 ticks, matching all available hashes, physical
counts, peak pairs and overlap. With the same generation order
isolate each involved column and check exact pose equality
before labeling the effect local. Compare 34.0–3 discovery
geometry, warm/loaded/gap and closing criteria, candidate
versus retained forecasts, accepted block dispatch and independent
post-integration overlap. Reject a detector claim if any change
to the replay precedes the evidence. Competing explanations:
unchanged eligibility but failed solve; no eligible patch; or
a new failure after an earlier accepted block. Earliest
discriminating signal must use only current or historical inputs.
At most a few CPU minutes. Read-only observer, no live revision.
Then separate i=4,7 sleep causes, including late wake at 343.

### R6G outcome, 08:51 UTC

[Observed trigger failure, not a failed numerical solve](prp02-transfer-coverage.md).
i=1 and i=5 are both isolated-column reproductions. At 34.2 on i=1,
one loaded reaction remained and three witnesses did not meet the
closing test. i=5 actually exceeds 25 mm at 34.3 integration, but
passes at tick end. Six full hashes x 35 + six reduced resets; all
matched. The exploratory checker assumed *every* observed pair would
still touch at the end; false for the successfully corrected original
pair. Replaced that assumption by signed SAT, retained all actual
checks. ~62 wall + 61 user s capture, 1.4 s analysis. No new live
revision or intervention. R6F published b810048a4, same primary
receipt independently recomputed.

## R6H, 08:51 UTC • explain the sleep misses before broadening response

Run passive observers only on both additional sleep misses, i=4 and
i=7, plus i=1 (full rest despite peak excess). Cross-check all 360
hashes, SAT and solver counts per configuration. Record direct
per-body quiet-condition failures, connected load topology and exact
solver outcomes over the tail, not merely a group's awake count.
Check which contacts wake the six at 343. Competing explanations:
hard kinetic or contact failure under an accepted solve; topology
no longer eligible; genuine sliding/tipping; or a new collision
interrupting quiet. Compare with stock and avoid inferring error
solely from motion. Estimate 1–3 minutes CPU wall. Then return to
the R6G .2 detached witness question, not a live widening.

### R6H outcome, 08:55 UTC

[Topological exclusion, not forced sleep](prp02-transfer-groups.md).
Both misses at tick 300 are groups of 18. Lateral contacts join
columns; many transmit real impulse. i=4 wakes a further six at
343.0, first direct normal impulse at 348.0. i=7 reaches 0.797 m/s
in the last second vs 0.141 stock despite the improved sleep count.
This is a regression in that measured quantity, not yet evidence
of nonphysical cause. Independent counter and quiet reconstruction,
all 6 × 361 hashes checked; early attempt to read the last trace
during capture correctly failed, reran after closure. ~100 wall s /
169 user s capture, 4.2 wall s final check. R6G exact tree published
cf7db7ac, parent reanalysis matched. No new live variation.

## R6I pre-check, 08:56 UTC

Before widening the R4B impact trigger: on unchanged isolated i=1
and i=5, try the same coupled contact and disk response **offline**
once at 34.2, once separately at 34.3, without dropping any loaded
point or changing its friction. Compare stock reconstructions
including rediscovery to native pose, feature, impulse and SAT
observations. Include the original two-column event as a positive
or archived independent check. A one-off changed reaction that
only shrinks a velocity residual but still crosses 25 mm at tick
end cannot explain away the miss. Report both reduced and
exacerbated outcomes. This informs trigger vs coverage, not
eligibility for full implementation by itself. Estimated a few
CPU minutes, no modified response in a World. Separately test
gravity balance in the new sideways contact groups before
considering any new load calculation.

### R6I outcome, 09:00 UTC

[Reject broad activation](prp02-transfer-impulse.md). .2 forced
response helps i=1 (25.218 → 21.230 mm), hurts i=5 (24.989 →
27.539); .3 similarly, and late-only intervention still fails the
original. All eight velocity solves verified separately. Body motion
in the following stock projection, not the immediate velocity residual,
decides the overlap. ~20.5 wall / 18.8 user s build and trial, 0.8 s
check, no new live test. R6H published 7ffd2e41, receipt repeated.

## R6J • are sideways contacts supportable? 09:01 UTC

Do not assume the 18-body groups deserve sleep. On the unchanged
R4B inputs analyze the actual active component at discovery: can
closed retained point contacts carry gravity under Coulomb friction?
Compare the stricter one-step arrest demand separately; that is a
bound, **not** a proposal to stop moving bodies. Use i=4,7 current
side groups and i=1 six-piece positives during approach to rest.
Probe all substeps at ticks 120, 140, 160, 180, 195, 210, 240, 248,
260, 280, 300, 320, 343 and 360. Keep every currently connected
piece, excluding paths through the plane. Reconcile all phase-0
hashes available and the actual tick-end records. Require a checked
constructive primal certificate or a checked separating dual witness;
an optimizer's inability to solve by itself is inconclusive. Include
known support, impossible torque, friction and deliberately wrong
controls. If support feasible in some but not others, identify when
loss is first observed, and do not equate the snapshot with a future
trajectory. Expected minutes of CPU, no engine change or intervention.

Select the whole current dynamic component containing 208 (i=4,
most resets), 187 (i=7, greatest measured change), 212 (i=1, tip
of the last chain to settle). If inactive report that, no substitute.

### R6J outcome, 09:06 UTC

[Closed contact certificates](prp02-load-cones.md). G possible
55/56 (4), 39/56 (7) and 8/20 active phases (1). Removing side
rows leaves 4 unchanged but eliminates **all** 39 supports for 7;
its 343/360 samples fail even with them. One-step arrest impossible
in both 4 and 7 at every probe, possible in 1 at 180/195. All claims
have direct checked primal or separating certificates, not failed
searches. 51.24 wall / 75.49 user seconds read-only capture; 9.48 /
8.55 s certificate suite. Root independently reproduced and published
R6I e058d6221716577b47ef9a9509c880c12a56a13d. No intervention, same
two live revisions. Next: challenge the limits of the reduced set.

## R6K: reduction, geometry or true lack of support? 09:07 UTC

Repeat the R6J observations from serial R4B. Match every physical
tick, every retained closed point, and collect **all** actual closed
raw points from the same plane/voxel discovery (no second discovery,
no surrogate contacts). For each excluded reaction test, can an
added discarded point restore feasibility versus a strict separator
surviving the whole set? Keep the same components and the no-side
control. I expect 7 to need side loads late, but some earlier gaps
in support may only reflect lost manifold coverage. Include a
deliberately missing witness and synthetic reducing examples.
This is an offline bound, never feeding the enlarged set to the
response. Budget a few CPU minutes. If the feasible set materially
expands, test whether original per-pair and patch budgets could in
principle retain the relevant rows. No live revision or threshold edit.

### R6K outcome, 09:10 UTC

[Expansion](prp02-load-expanded.md) recovers 4 at 160.0 and 7 at
248.2 only; all 124 prior arrest exclusions and all 69 no-side
exclusions survive against the full 178,367 captured closed points
across tracked components. Thus selection sometimes matters but
does not explain the whole phenomenon. 80.75 wall / 77.45 CPU user
s serial capture; 77.28 / 75.60 s reanalysis (part overlapped, no
timing claims). Direct spot check of 7 at 140, 343, 360 agreed.
Root checked/published R6J 4a95a1bc18f8b4a5ecd3448e82cba7f17f4a0dad.
No new live attempt, no intervention. Check the two exceptions
with strict per-bucket capacity before moving on.

## R6L: single exchange test, 09:11 UTC

Two R6K gravity solutions might depend on a large contact budget.
Try replacing just one penetrating witness, same pair and bucket,
keeping the deepest row and all cardinalities. Require projected
support area not to fall relative to the recorded set (1e−12 m²
roundoff only). Treat geometric feasibility with incomplete groups
separately from complete four-point eligibility. A strict reduced-set
dual surviving a new point excludes that exchange even before a row
is withdrawn. Check any remaining candidate directly. Include
known single-point rescue, lost mandatory deepest and area mutations.
Expected minutes, no feeds into World. This is post-hoc potential,
not an online selector or an extra physical attempt.

### R6L interim and control

Strictly nondecreasing area found one valid swap on 7 and none
on 4; dual screening left just 45 and 24 exchanges, 44 and 21
excluded by the area/class check. Discriminator: remove *only*
this extra area condition on the remaining recorded groups,
not class or depth, and report any feasible replacements and
how much projected area they sacrifice. This does not evaluate
or alter the engine's history allowance relative to a fresh set.

### R6L outcome, 09:13 UTC

[Single-exchange bounds](prp02-load-swap.md). A rare exception in
7 can be addressed within original point counts and greater support
area, but 4 needs a tradeoff in this one-swap space. All 69 direct
swap checks classified with verified force or separating witnesses;
one geometric identity check against 896 independently projected
convex hulls. 6.47 + 8.00 + 8.88 s wall (5.33 + 6.88 + 7.43 s user)
for strict, area ablation and full audit. Root reproduced and
published R6K 0738c0f626c919b2274f7c40df0a3b4be3ec5d64. No retroactive
seed-based selector, intervention or new live revision. Return
to fixed-work speed; preserve the demonstrated transfer limits.

## R7A: how much exact search can spatial rejection remove? 09:15 UTC

Prior R5M and R6A rejected removing witness families or old-contact
selection; R5O/R6B found little room at stationary corners. Different
question: before the patch descent, could a local spatial bound
certify *the entire rectangle* out of range? On the pinned R5A pair
tape and R5L code, count full actual probe work from ordinary and
patch origins. For ordinary samples test optimistic exact scalar and
coarse convex distance. For patches compare target-space axis boxes,
26-direction occupancy support, a deliberately expensive lower bound
on the interpolated scalar over the enclosing target-coordinate box,
and perfect hindsight on final scalar/acceptance. Count actual original
calls charged to these origins rather than just rectangle counts.
Require identical raw output and per-tick semantics. A false admission
rejection disqualifies a bound; check a deliberately broken one.
Budget a few CPU minutes. Only pursue a cheap implementation of
spatial rejection if a checked mechanism has a path to save >=20%
of combined probes on crowded ticks (36–65); also report all ticks.
This is an empirical headroom test, not a general floating-point proof.

### R7A first falsification

The first detached pass reproduced native raw output but the report
properly refused a scalar bound: 51 ordinary and 51 final sliding
patch emissions had scalar > margin. R5S already warned of the
normalization; actual admission compares f/|grad f|. Keep all
negative controls. Add a padded variant using a conservative
1.5·sqrt(3) derivative bound (per-axis half-grid difference plus
two quantization half-steps) to each spatial test, and count the
*actual* optimistic final distance control separately. Do not move
the 20% threshold. Even absent emissions and false center tests are
important to quantify. A prior compile error on an ambiguous Vec3
constructor was fixed before any output.

### R7A outcome, 09:19 UTC

[Spatial bounds](prp02-spatial.md) reject distance-based pruning
as the main next step. Even actual final normalized distance grants
15.16% of probes at best on the crowded window; only a perfect
foreknowledge of every non-emission, including incompatible directions, exceeds
20% (20.60%). Padded clipped model below 9% including no modeled cost
for >5.5 million extra crowded probes. 28.40 / 26.26 and 29.85 / 27.97
wall / user seconds for initial and padded sensors. Root reproduced
and published R6L aeda03c1dd80d5e70c85a14bfc95e120b18ffbe2. No human
action or new live attempt. Next: separate branch/instruction-layout
effects from explicit new arithmetic on the *contributing* workload.

## R7B: train layout on other calls, 09:20 UTC

Do compiler decisions hide opportunities that individual vector
helpers missed? Change no arithmetic or source under test. Use a
separate detached training program: different occupancy seed,
perturbed contacts, mixed axes, short histories; do not train on
the timed R4B tape. Pair portable GCC release and host Zen 4 ISA,
each untrained and profile-guided. Require exact training digest,
every raw witness, reduced result, work counter, sparse and malformed
tests (with and without raw), no fast math, no contraction.
No altered World. Serial AB...BA screen: require >=5% improvement
on both matched full passes and no crowded-window regression vs
generic R5L. Only promote to parallel testing on that basis.
For a separate ISA or training dependency, require >=8% reduction
in both crowded and whole eight-worker windows with >=3/4 wins,
no median whole 1-worker regression. If several qualify prefer
portable unless host ISA has >=5% independent incremental benefit.
Use as an explicitly separate build only; host ISA is not required
on generic systems. Include training/build overhead. Minutes,
single shared EPYC allocation, no new hardware or purchases.

### R7B outcome, 09:25 UTC

[Compiler experiment](prp02-training.md). Portable profile regressed
in one direction, host profile won by 4.35% and 10.90% and host flag
alone by 5.98% and 3.00%. None met the paired 5% floor in both arms;
do not require training or a host ISA. All challenge and digest
checks matched. Initial 31.4 s preflight failed a directory check
for nested profile outputs before scoring; fixed by recursively
checking the two generated files and rebuilding. 126.70 wall /
119.38 user s new build and validation, 82.66 / 80.86 s serial
matrix. Root reproduced and published R7A
8875fb866b886174ed6a33afd8a6715cda3840aa. No live revision,
threshold change or user intervention. Next: remove repeated
cell-address work without changing the scalar or its gradient.

## R7C: address the same stencil instead of the whole table

R6B saw many consecutive trial probes in the same owner cell,
despite almost no bitwise-identical repeated backtrack points.
Test two new forms of address reuse without changing storage.
(1) Retain one exact cell base per patch during the trial loop;
reuse only when all scaled coordinates remain inside that cell.
(2) Retain the physical 8³ brick base across directional lookups;
still recompute individual integer coordinates, never read a
neighbor's halo to stand in for an unallocated owner. Separately
test replacing three conversions to integer and back by the low
significand of a shifted nearest-even integer and comparison to
correct floor. Restrict to preexisting eligible finite binary64
range. Compare exact fractions including signed zeros, endpoint
neighbors, near-duplicates and tiny negatives; test forced
corruption, original/supporting sparse tapes and raw/semantic/
work identity. Two opposed detached runs, >=3% reduction both
directions on total and no crowded regression vs generic; then
require both crowded and all eight-worker ratios <=.95 with
3/4 wins each and no 1-worker median regression on all. If none,
keep original. Minutes; still no World feedback.

### R7C decision 09:33 UTC

[Rejected all three alternatives](prp02-address.md). Signed-zero and
stencil checks passed for all 800,000 per arm, as did the held-out
controls and the original R4B query tape. Bias won one order and
lost the reverse (.967/1.037); cell was near parity; brick lost.
Build/check 85.36 wall / 79.22 user s, timing 92.00 / 89.90 s.
Root reproduced R7B and published it at
bb23d178a90c17dbe84d9f81a6ed88f978331e06. No live revision or
human intervention. Keep R5L; next join the detached discovery and
response paths, checking the actual handoff instead of adding clocks.

## R7D: can discovery and response share their actual buffers?

R5Z checked discovery and R5P/Q checked response, but a naïve
sum misses ownership, memory locality and handoff errors. On the
unaltered R4B inputs run through pair discovery, Newton seed,
velocity, new history, integration and both position corrections
as one fragment. Use one executor, travel and actual queried
pairs for the solver (vector membership with a sorted search in
View); admit no pre-filled rows, solver branch shortcuts or
intervening manifold reconstruction. Drop all results before the
next input. Map = R4B detached; Work = R5L + R5Z View + R5F
hybrid + R5Q flat. Check 1/2/4/8, exactly 1,440 handoffs, every
R4B post word in six physical groups, mutated single-bit failures
and the R5Z query/work checks. Do not confuse inactive floor-
support-off replay with testing general wake behavior.

After preflight compare four opposed passes for each worker
count. Require 8-worker median paired ratios <=.75 on the complete
and crowded (36–65) mean and >=3/4 wins on each before retaining
Work. No 1-worker regression on whole median paired ratio. If the
8-worker crowded result still exceeds 4.5 ms, attribute the
remaining stages and challenge the most favorable interpretation
before live freeze. This is a screen only. Forecast minutes for
the rehearsal; no changed result passed to a later substep.

### R7D decision 09:39 UTC

[Retain combined work](prp02-handoff.md): matched full handoff and
post words across eight preflight and 32 timed passes. At eight
workers crowded mean 24.017 → 12.481 ms, 4/4 wins. Query/merge
alone overruns on 64–70 ticks; nonquery stages on 2–5. This
improves detached latency, not enough to qualify even without
live tick end and sleep costs. Initial generator assumed one
rather than two motion metadata reads and stopped before compile;
corrected both. Build 16.71 wall/15.05 user s, check 45.60/72.45,
timing 148.18/257.35. R7C reproduced/published by root at
a6d1febd390e92319b67e054cb0126a5021ca5cb. No live revision or human
intervention. Next verify general public query accounting, wide
input controls and worker ownership outside the no-wake tape.

## R7E: distinguish pair work from the public query contract

The R5L early interior certificate can do zero projection probes.
That is an honest count in collision work but can change the
observable public SDF API, where existing tests explicitly check
for nonzero work on selected points. Compare standalone R4B
queries and R5L on new multi-brick and concave shapes; report
bitwise geometry, accounting, all four standard query rounding
modes, guard edges and independently perturbed comparisons. Check
the existing collision, SDF boundary and Cycle 6 query components
without advancing any World. If accounting differs, expose the
certificate only on the internal collision path. Require public
fields **and all counters** identical, and repeat full dynamic
raw/semantic and held-out challenge checks on the retained path.
No test weakening. Budget minutes for component checks.

### R7E decision 09:44 UTC

[Keep the pair-only guard](prp02-public-query.md). Unrestricted
R5L passed all three tests and gave identical physical answers on
393,216 calls but changed public work counters on 27,081. The
private specialization restores every public word and retains
R5L pair work. Initial components 6.01 wall/5.04 user s, first
image comparison 6.68/5.86 s; recompile + all cases 67.20/62.22 s.
R7D reproduced/published by root a498a85ee0c76367ae568fbbb87642856b319a5a.
No live revision or human intervention. Check seed/solver worker
ownership on mixed independent subgraphs next.

## R7F: challenge fused dispatch beyond the pile

Frozen input stresses one particular graph. Generate 512 detached
plans containing multiple interleaved islands sharing static
anchors, short and tall chains, multi-point ordinary patches,
loaded arriving pairs, old misses, rejected and accepted proposals
and sleeping bystanders. Vary friction, iterations and inertia as
component tests only. Compare the native isolated initialize +
serial velocity loop with hybrid execution at 1/2/4/8 total workers:
all velocity, reaction, proposal and physical counter words must
agree twice under host scheduling, including a shared-executor
challenge. Probe invalid normal and singular friction systems,
then reuse the executor. Check deliberate corruptions and run
ASan/UBSan independently. Cost forecast minutes. These are not
new candidate parameters, a live time step or a gate replacement.

### R7F decision 09:48 UTC

[Retain the hybrid](prp02-ownership.md). 512 shuffled plans,
4,096 comparisons, 256 further shared-pool comparisons, all
physical words agree. Guards and executor recovery pass, no
diagnostics from ASan/UBSan or the extra TSan build. 20.39 wall /
20.15 user s for Release+ASan/UBSan, 9.56/10.45 for TSan. Root
reproduced and published R7E 523eb8c69dd7849573bd1f93ab31b9899be1be87.
No live revision or human intervention. Next challenge: deterministic
failure selection when malformed contacts occur in separate jobs.

## R7G: two bad rows in different components

The parallel task order uses minimum dynamic body ID; serial order
uses the whole sorted contact key, which may start with a static ID.
Synthetic malformed effective masses can produce different guards.
Predict a two-component failure reversal. Use interleaved jobs with
several valid rows before each deliberate failure. Require the
message associated with the earliest global bad row on every
worker count, plus unchanged valid ownership checks. If an order
difference is confirmed, carry the local ordinal only on the cold
guard path and merge errors by global row before publishing staged
velocities. No repeated geometry or velocity work. These malformed
components are an error contract probe, not a discovered gate bug.

**R7G result, 09:54 UTC.** [Counterexample and correction](prp02-error-order.md).
The detached parallel solver disagreed with the serial guard on
261/1,024 malformed inputs at 2/4/8 workers. Selecting the earliest
global row at join eliminated the discrepancies. All 512 valid controls
passed again, including ASan/UBSan (no leak checker) and TSan. Combined
build/check stages 32.32+14.30 wall / 29.39+14.29 user s; TSan 15.43
wall / 15.87 user s overlapped the first. Carry the ordered guard into
the integration preflight. No live revision or human intervention.
Parent reproduced R7F and published 6c78a27068e3a8854729f442b2bb491665635389.
Next inspect the R7D handoff's actual phase headroom before choosing
between more one-stage speedups and clean integration.

## R7H: how much headroom is actually necessary?

Use all four matched R7D Work passes, whole tick and phase clocks on
each individual tick. Test (a) faster queries alone, (b) queries and
seed+solve together, (c) accelerating *all* stages. Keep everything
outside the accelerated group at its measured cost. First check this
linear model against actual 1→2, 2→4 and 4→8 transitions. Predict that
even a fourfold query-only reduction will miss a strict 4.5 ms
threshold on the **mean** of every crowded pass; neither that nor
quadrupling both parallel phases will make **all** ticks fit. Report
exact integer factor needed for the mean and the strict maximum,
count unfixable ticks under this model, and compare phase weights
against R7D's full aggregate. Reject a corrupt clock, wrong worker
order or a value on the strict boundary. Don't translate hypothetical
scaling into measured throughput on imaginary hardware. If all four
crowded query-only means need more than 4×, narrow scalar tweaks
cannot be our main plan; prioritize combined cost and robustness.
Seconds expected, no new simulation or benchmark.

**R7H result, 09:56 UTC.** [Whole-tick sensitivity](prp02-headroom.md).
On four passes over 30 crowded frames, speeding only query staging
4× would miss on 117/120 observations. Also scaling seed and solve
still misses on 48/120. Query only would require >7.46× even for
the easiest crowded mean under frozen other clocks. Naive 2× worker
predictions already err by up to 40%. Favor combined integration
and failure-path fidelity; no hardware projection. 0.16 wall / 0.10
user s, no changed engine or human intervention. R7G published as
6341bd4a880e37df7d8a165fd1e02d945ed03d04; parent reproduced the receipt.
Next preflight the integrated portable C++ library, starting with
the exact collision API and deliberately unsupported queries.

## R8A: portable collision preflight, before the last live slot

R7H archived at 530ae797759b47872b5cb9b6b9953b3d67354b69, parent
report checksum verified. Rebuild the detached R7E pair-only path
as normal C++ with an OFF-by-default build selector. Keep original
algorithm choices when OFF. The previous script instrumented a
copied translation unit with duplicate scalar helpers. Consolidate
the helpers and route unusual fields and rounding modes to the
original projection. Predict the selected implementation reproduces
all 393,216 public query words including accounting in both builds,
sparse admitted/invalid/capacity cases with raw on/off, all 6,157,251
recorded raw pair witnesses plus reduced results and original *per
build* work counters. Test serial calls only before the wider worker
and history checks. Challenge signed zero, ties, static history and
label spill above 256 as part of the existing controls. Mode OFF
must reproduce the original R4B pair probe counts. Any unexplained
difference blocks the freeze. Minutes expected. Staging sources only:
no changed response is to flow into a subsequent substep.

**R8A result, 10:01 UTC.** [Native preflight](prp02-preflight-collision.md).
Both modes reproduced the original 393,216 public query image,
raw and suppressed sparse challenges, 6,157,251 raw SDF witnesses
and reduced results. 78,655,499 original vs 56,030,176 fixed field
probes, each matching the intended per-tick counters. The build
selector is off by default. Concurrent compile and checks 53.71 /
50.42 wall, 50.26 / 47.15 user s. This is a preparatory source
checkpoint, no changed World has been stepped. No intervention.
Next implement the in-step history policy in a standalone header
with a differential cache and stale-ownership challenge.

## R8B: collision history prepared across multiple ownership changes

R8A archived at 5332b87f52b79d1d1bfe8b952a1020ad3cef428e; parent
reanalysis matched. Challenge the exact native tick-history header
outside World. The old tests isolated advance or range construction.
Here use the **same object** for successive rounds of query indexing,
prior reads, moved query membership and survivor merging. Pre-register
1,024 independent seeds × eight rounds of changing sleep/revisions and
sparse old keys. Compare every row including signed-zero words, sorted
membership and all lookup spans against a two-pass map/set oracle.
Validate invalid-order and duplicate-row diagnostics without installing
a partial history. Force stale/missing/empty and margin-equality cases.
Check absence of extra workspace charges on the original path and
logical capacity floors in the fixed path. Reject even one mismatch;
ASan/UBSan separately, no altered engine stepping. Seconds to minutes.

**R8B result, 10:05 UTC.** [Native history](prp02-preflight-history.md).
Both policies matched 8,192 changing rounds including 223,548 lookups,
65,419 carried rows and seven deliberate rejections. Release, ASan +
UBSan and libstdc++ debug iterators agreed. Final builds after rejecting
temporary query lists at compile time took 2.91 / 5.99 / 9.90 wall
and 2.34 / 5.16 / 9.31 user s concurrently. No changed World or
intervention. Next share partition, eligibility and acceptance accounting
across native serial and fused response, checking both against archived
R4B behavior and R7G's ordered failure controls.

## R8C: reuse proposal logic with disjoint velocity staging

Parent repeated R8B Release and published 25a264f505ba0837d1e74b0c12ba838a7b49a245.
Move component partition, eligibility, proposal result and accounting
into shared native helpers. Keep the one-worker proposal and direct
sweep path. With multiple workers stage motions, solve disjoint dynamic
components and report the earliest canonical mass error before publishing
motion. Validate standalone against an archived copy of the R4B dispatch
and solver, not against the same refactor. Require the R7F and R7G
results at 1/2/4/8 including concurrent callers, malformed and re-use
probes, and fixed R4B 1,440 substeps/231,400 rows at all four counts.
Every seed and solved impulse, endpoint state and physical counter must
match. Check ordinary initializer too, perturb a reaction and velocity,
verify capacity accounting and run separate checked and threaded builds.
No timing, no changed World or trajectory, minutes of CPU forecast.

**R8C result, 10:11 UTC.** [Native velocity](prp02-preflight-velocity.md).
Release, ASan + UBSan and TSan agreed, 512 valid and 1,024 malformed
plans, zero changed physical counters or words in 1,440 detached
substeps per path and count. Both canonical error guards and executor
reuse passed. Concurrent builds + tests 24.98 / 49.92 / 44.96 wall,
23.70 / 56.02 / 53.86 user s. No World run, no human intervention.
Next check native assembly in isolation before freezing the last slot.

## R8D: wire the native handoff before committing to replay

Stage the World switch and compile both policies without running a
changed World. Last detached preflight: replay the assembled native
query index, match, proposal, solve, carry, integration and projection
from R4B tape inputs; discard each result before reading the next
input. Require the R7D frozen 63,861 calls, 231,400 rows, identical
pair and six groups of handoff words at 1/2/4/8 in both policies,
detection of one-bit faults, and no altered input hidden in the
handoff. Keep work counts separate. This does not cover waking or
floor opt-in and cannot qualify a live run. Cost minutes of CPU.

**R8D result, 10:15 UTC.** [Native handoff](prp02-preflight-assembly.md).
Both policies matched all one-substep controls and rejected the six
mutations. Independent parent reanalysis of R8C matched and its tree
was verified on remote 1382e69c257fe9c379f3f08fb7c84e09f8030609.
Concurrent map/fixed harness builds and controls 56.34 / 49.82 wall,
71.96 / 56.19 user s plus separate warning builds. No live fixed
run, no human intervention. Next expose a distinct opt-in build,
report its extra capacities and verify provenance before freezing.

## R9: final live candidate 3/3, frozen before execution, 10:21 UTC

Parent reproduced R8D and published a63669862c1c42e58302f6779f3ab3560d7a9319.
[Build and scope](prp02-fixed-work.md). Independent rebuild of the
last pre-native checkout 530ae797 at matching Make flags reproduces
the six original objects and both observer binaries (18.37 / 24.41
wall / user s). R9 ordinary + fixed compile and policy probes only:
27.33 / 47.67 s, then 9.69 / 16.59 s for observer rebuild. All
four mode/observer probes and their 52 deliberate bad declarations
passed, no simulation launched or thresholds changed. No user action.

**Hypotheses.** Reuse of identical pair calculations and complete
ordered ownership of the short-lived arrays should lower both
query and solver cost without changing any R4B states. Alternatively,
a stale hint, changed row order, response race, guard or numerical tie
will manifest only on feedback, wake or across worker counts.
Even if exact, expect the 4.5 ms ceiling to fail (R7H) rather than
claiming that an all-tick average is the real-time bar.

**Vetoes before the timing matrix.** Ordinary make test; CMake
research suites on both builds with original fixture assertions and
assessment tests, including the newly added history regression.
Also force the unchanged R4B config on legacy controls in an
instrumented copy and require the same suite. Preserve the direct
repeat-hit and miss controls under both settings, connected building,
floor epoch and wake tests. Verify reduced stock/R4B observer traces
and six-cube prerequisite: original 15/25 mm strict SAT/floor,
persistent sleep before tick 150, warm >90%, reset and replay.
Require matching physical output across the builds, deliberately
check wrong answers, inspect mass and thread guards and the tiny
floor-trial sort warnings with sanitizer controls. Failed safety or
semantic checks veto promotion; do not tune this frozen candidate.

**Full check.** Same stock and R4B physical configs, strict 216/216
by tick 300 sustained through 360, SAT/floor/solver <=25 mm,
original guards, interactions, one geometry pass per substep, no
refreshes, reset and 360 hashes exactly matching across builds and
1/2/4/8 workers at fixed config. Reproduce any stock or R6F transfer
failures rather than hiding them. Report warm, body travel, forecast
overruns, memory, no-sleep control and any disagreements. Independent
R4B observer and original eight transfer seeds if checks allow.
Run the old 530ae797 baseline B vs fixed F serially, opposed fresh
8-worker orders BF, FB, FB, BF, plus one pair per other worker count
and ordinary-build overhead controls. Primary comparison: paired
mean ratio F/B for whole and crowded (ticks 36–65); a clear measured
benefit requires median ratio <=.80 and >=3/4 wins in both 8-worker
windows and no 1-worker mean regression. Report active-only, P95,
P99, max and all missed deadlines; **not** a replacement gate.
Record historic engine and additional outer return clock on R9.
Strict timing requires *all* relevant measured ticks <4.5 ms.
No limit changes upon seeing noisy results; no parallel measurement.
Anticipate tens of minutes for suites + several minutes per matrix,
longer for transfer cases and sanitizer controls. Once judged,
preserve evidence and root-cause options, no fourth revision or
subsequent gate. Time cap still 2026-12-13 03:35 UTC.

### R9 safety cross-check, 10:26 UTC

The two 55-test suites, forced suite and 12 selected ASan/UBSan CTests
cleared. Because default world switches in a stock test might leave
parts of the fixed R4B enabled path untouched, additionally replay
the peak, stack and peer reduced controls independently under
ASan/UBSan and TSan, four workers, expecting byte-identical captures
with no sanitizer report. Mapping/launch failures are not passes;
a reproducible diagnostic or changed state vetoes the timing run.
Estimate ~1–2 minutes. No timing in parallel.

### R9 preconditions, 10:28 UTC

[Qualification control report](prp02-fixed-prereq.md): all three
55 + 10 suites and the focused 12 passed. All six reduced controls,
direct repeat-hit collections, six-body stock vs R4B and additional
four-worker sanitizer traces preserve their prior results. The legacy
adapter exposed only four impact activations and no slow-load trial,
so those tests alone are insufficient. Proceed to the frozen full
matrix. No physical edits, candidate slots remaining after R9: zero.
Freeze published as 6aa202c8777f2fedb564a7b5d3f332d547d679c2 after
exact-tree fetch. Consolidated command set, CTest durations and SHA
receipt linked above. No further human intervention.

### R9 execution order, 10:30 UTC

Committed runner [fixed_runs.py](../../reports/gate1-columns/fixed_runs.py)
before the first full R9 measurement. No source or fixture changes.
Preconditions published as cb01b59b0785a376fe57cb4f0940203c6d0da1ce.
Fresh B = published 530ae797, O = today's ordinary R9 policy,
F = today's fixed work. B/O/F run with R4B unless explicitly
stock. Primary serial pairs at 8 then 4/2/1 as preregistered,
then one O per count and all three stock builds at each count;
30 fresh processes in all. Check clean source, exact config,
unchanged binary and archived state digests before proceeding.
The old binary has no policy probe or outer clock; the new driver
records the output checksums and checks the old binary as well.
Observer time and replay are excluded from per-tick physics but
included in process cost. Save raw data only in the cloud build
directory. If semantic parity holds, finish the precommitted
four-worker no-sleep and R6F transfer challenges (all eight seeds
on both physics configs at eight workers in O/F, plus the old
selected index 1 at four) and the separate four-worker observer.
Expect ~8–12 minutes for the primary matrix, then similar time
or more for these challenges. They test the same frozen revision,
not further repairs. All contract limits and vetoes still apply.

### R9 primary result, 10:41 UTC

The [frozen serial matrix](prp02-r9.md) completed 10:39:41 UTC;
pre-registration published as acb1163bd1af3e74d8b4c7aa81b081969a56f970.
All 30 forward and reset comparisons reproduced the expected physical
trajectories, including the original stock failures. F/B paired mean
ratios at eight workers were 0.644585 overall and 0.624426 crowded,
both 4/4 wins. Single-worker 0.574250. The relative goal clears.
**Strict timing 0/30**, including 120/120 crowded fixed observations
missing the budget, even 86 tick indices missed in all four passes.
The worst 8-worker F inner/caller clocks were 74.315/77.680 ms.
Measured clock sensitivity identifies tick 34: even subtracting the
whole narrowphase, that tick exceeds the deadline in all four F
runs. No inference that the rest of the implementation can become free.

Queue 575.035 wall, 929.608 user, 9.589 system seconds, including
observation and replay; no competing planned benchmark. Full-receipt
SHA-256 44362cd6b42e9e8a2e9845e53f5d3e368e3337341b58a1be69ed16d69f2c9415,
primary sample dca757906c21e8c94fdc06899f3f502ef8d4896886e93a8077c4018bee25260a.
No fourth repair: complete no-sleep, observer and transfer controls
and record stop/options. In addition, challenge the saved peak pairs
directly with independent corner interval projections on all occupied
cells, not a new engine call. Negative controls: separated translation
and lifted floor; include known containment and threshold tests.
Check at 5e-12 m against the archive. No engine changes or intervention.

### R9 controls and stop review, 10:53 UTC

Primary release tree verified as published 9583b8a5782f840c268e9e9a5de7cdc5e3cc53e3.
The [full O/F state captures, no-sleep trials and 36 transfers](prp02-r9-controls.md)
match the R4B controls, including failed SAT i=1, late movement i=4/7.
Only 5/8 secondary layouts pass both physical checks, stock 0/8.
Saved primary and sixteen secondary peak pairs plus stock original pass
the independent corner analysis, including reversal and separated/lifted
controls. Six static captures available in-tree for independent review.
The initial static C++ *text* equality hypothesis failed: the single
SAT probe count is expected to change. Compare that separately and
preserve all other printed fields exactly. Failure and near-pass
verified without a World advance. No change to a physical comparison.
Controls SHA-256 120dd9164f2e419c660a572b7c80480517a7bf8bd2bf2ac1ae9c6b555bd9594e;
C++/corner receipt 105b3c9a4ccc6fca6aaa0f05e803c4560675f5503d3e87cefb218794316f66df.

Transfer queue 605.968 wall / 1382.587 user / 15.250 system seconds,
no-sleep 95.683 / 260.151 / 2.281, separate full observers 11.453
and 10.121 wall. Full 216-body ASan/UBSan run 145.108 / 189.567 /
3.758, no diagnostic, SHA-256 576f33e5b8d78cf1e495bc593ab3e74447268c9b9f72c4ee2ed82723e7653211.
First probe failed before stepping (LeakSanitizer unavailable); run
without leak analysis. [Clean rebuild](prp02-fixed-prereq.md#clean-checkout-replay)
600.996 / 1318.647 / 72.199 incl. repeats. Same three Make gate
binaries. Tasks overlapped deliberately, not timing evidence. No human
intervention, solver edits, acceptance changes or new live candidate.

[Post-hoc burst analysis](prp02-bursts.md): can isolated outliers
explain the misses? Even taking the fastest call **per tick** across
the four primary R9 F runs leaves 86 missed ticks, 12.068 ms crowded
mean, and 445.71 ms peak unfinished work with 4.5 ms per tick. This
mix cannot be executed and is not actual display latency. Integer
interval enumeration confirmed the recurrence. SHA-256
72cd6cae91a3d2746d1a6e18fc32e2d0be21af5f90def42ff6ddd668d265b8ff.
All planned live controls done. Stop engine work per the original
three-attempt rule; finish handoff, remote verification and next
bounded options. No later gates.

### Closeout, 2026-12-12 10:56 UTC

[Case study, frozen revisions, limits and next options](prp02-outcome.md).
Elapsed about 7 h 21 min of the 24-hour ceiling. Primary: 216/216
physical success in opt-in mode. Secondary: 5/8. Gate 1 **failed**
timing; stop reason is the bounded 3/3 attempts and completion of
planned read-only checks, not elapsed budget or a request for routine
approval. No further engine edits. No pending jobs. No user intervention
since launch, exact total compute/credits unknown. No Gate 2/3 work.

The publisher fetched the exact R9 controls tree at
66897774ee68f4cf02fddd1000788cf8500948b7 and reproduced the four
readers' digests on frozen data. Separate replay from a tracked-only
archive also succeeded. Scope clarification: the 8,622 accepted
no-sleep load trials are the **last second**, not the full trace;
all three no-sleep CSVs show 43,591/43,612 over 360 ticks. No score
changed. Next immediately executable audit: run fixed_snapshot.py and
fixed_bursts.py from the README, then use the full reproduction if
needed. A new attempt needs the PI's next bounded direction.
