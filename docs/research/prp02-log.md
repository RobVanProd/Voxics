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
