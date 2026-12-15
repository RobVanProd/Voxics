# Pre-registered sweep: does brittle glass change the Mill demonstration's collapse?

Frozen before any run, at the commit that adds this file. Nothing below may
change after the first run. The result is appended as a separate section.

## Why

Brittle glass is opt-in (`--glass`). It stays opt-in whatever this sweep
finds (decision of 2026-12-14). The question is whether it may be described
as neutral for the demonstration's collapse.

**Earlier evidence.**
* The exact demonstration (variant 0) misses its collapse check with glass:
  drop 0.1827.
* 11 of 12 shifted variants collapse
  ([mill-glass.md](mill-glass.md), `reports/mill-glass/variants.txt`).

**Why that is not enough.** Those 12 variants were run after the variant-0
failure was seen. They are exploratory, too few, and are excluded here.

## Design

**Variants.** 24 fresh variants.
* Every scripted action is delayed by T ticks, T ∈ {1, 2, 3, 4, 5, 6}.
* Every action is moved D centimetres along x, D ∈ {−1.5, −0.5, +0.5, +1.5}.
* No variant equals one of the 12 earlier variants, which used
  D = T, a whole number of centimetres. Variant 0 is excluded.

**Runs.**
* Each variant is run twice: glass off and glass on.
* 2,700 ticks, one physics worker, preparation on.
* The source is the commit that freezes this file. Engine and settings
  are unchanged.

**Tools.**
* Driver: `reports/mill-glass/sweep.cpp`.
* Runner: `reports/mill-glass/run_sweep.sh`.

Every run is deterministic, so each variant and mode is run once.

## Measures (per run)

* **complete**: 2,700 ticks with no exception.
* **lost_ticks**: ticks where detached + grains + fixed ≠ total cells.
* **finite**: the drop and retained scores are finite.
* **collapse**: exactly the shipped demonstration check:
  `loose > 10 && 0.12 < retained < 0.7 && drop > 0.25`.
* **Reported only**, for context:
  * drop, retained and loose;
  * fractures and shattered glass cells;
  * glass fixed and rigid;
  * bodies awake at tick 2220 (37 s);
  * maximum solver overlap and travel;
  * the final hash.

## Criteria

**G1.** All 48 runs are complete, with lost_ticks = 0 and finite = 1.

**G2.** Count the paired variants where glass off collapses and glass on
does not. That count is at most 1 of 24.

**G3.** The median over the 24 variants of (drop on − drop off) lies within
[−0.05, +0.05].

**Verdict.**
* If G1, G2 and G3 all hold, brittle glass is "neutral for the
  demonstration collapse on this sweep".
* Otherwise it is "not shown neutral", reported with the measured counts
  and paired differences.
* If G1 fails, the failure is a defect and is reported first.

**Other reporting.**
* Variants where glass off itself misses the collapse check are reported.
  They count against neither mode.
* No criterion, variant or threshold changes after the first run.

## Interpretation limits

* One building, one script and 24 small perturbations.
* A pass says nothing about other content.
* A fail says the opt-in rule changes the demonstration's outcome. It does
  not say the rule is wrong.

## Result (sweep 1, run at `7e1367c`, appended after the run)

Raw output: [`reports/mill-glass/sweep-7e1367c.txt`](../../reports/mill-glass/sweep-7e1367c.txt).

**Criteria (measured).**
* **G1 holds.** All 48 runs complete, with no lost cells and finite scores.
* **G2 holds.** All 24 pairs collapse in both modes: off-only 0, on-only 0,
  neither 0.
* **G3 holds.** The median of drop on − drop off is +0.0136. The range is
  −0.0405 to +0.0938.

By the frozen rule, the verdict is "neutral for the demonstration collapse
on this sweep".

**Design defect, found after the run (measured).** The 24 variants are
not 24 independent perturbations.
* For each D, all six delays T give identical retained fraction, loose
  bodies, shattered glass and maximum solver overlap, in both modes.
* Their drops differ by at most 0.004.
* Their hashes differ, and the delay is not an exact time translation.
  Even so, material outcomes do not change with T.
* So the sweep holds **4 materially distinct trajectories per mode**, one
  per D.

I did not anticipate this; the protocol assumed T and D both perturb.
The formal pass therefore rests on 4 perturbations, not 24. That is no
stronger than the exploratory 11 of 12. Brittle glass is **not described
as neutral** on the strength of sweep 1.

A second pre-registered sweep with 24 distinct x shifts and an explicit
distinctness gate is in
[mill-glass-sweep2-protocol.md](mill-glass-sweep2-protocol.md).

Other measurements over the four distinct trajectories:
* **Solver overlap.** Maximum 16.32 mm with glass off and 14.73 mm with
  glass on.
* **Awake bodies at 37 s.** Two of the four D values have bodies still
  awake at 37 s in each mode:
  * glass off: 34–40 bodies;
  * glass on: 5 or 41 bodies.
