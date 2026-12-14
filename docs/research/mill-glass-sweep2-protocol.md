# Pre-registered sweep 2: brittle glass against the demonstration collapse

Frozen before any run, at the commit that adds this file. Nothing below may
change after the first run. The result is appended as a separate section.

## Why a second sweep

Sweep 1 ([mill-glass-sweep-protocol.md](mill-glass-sweep-protocol.md))
passed its criteria. However, delaying the script left material outcomes
unchanged, so its 24 variants held only 4 distinct trajectories. This sweep
uses distinct spatial shifts only. It also adds a distinctness gate: a
sweep without enough independent outcomes gives no verdict.

## Design

**Variants.** 24 variants.
* Every scripted action is moved D centimetres along x, with no delay
  (T = 0).
* D ∈ {−4.75, −4.25, −4, −3.75, −3.25, −3, −2.75, −2.25, −2, −1.75,
  −1.25, −1, −0.75, −0.25, +0.25, +0.75, +1.25, +1.75, +2.25, +2.75,
  +3.25, +3.75, +4.25, +4.75}.
* None of these shifts was run before. Earlier runs used D = 0,
  whole centimetres 1–11, and ±0.5 and ±1.5.

**Runs.**
* Each variant is run with glass off and glass on.
* 2,700 ticks, one physics worker, preparation on.
* The engine source and settings are those of sweep 1.

**Tools.**
* Driver: `reports/mill-glass/sweep.cpp`. Its only change is the
  printing of D to two decimals.
* Runner: `reports/mill-glass/run_sweep2.sh`.

## Criteria

**V (validity).** With glass off, at least 20 of the 24 variants have
distinct material signatures. A signature is the pair (retained fraction to
4 decimals, loose bodies). If V fails, the sweep is reported as
underpowered, with no verdict.

**G1, G2 and G3.** As in sweep 1:
* **G1.** All 48 runs are complete, with no lost cells and finite scores.
* **G2.** At most 1 of 24 variants collapses with glass off and not with
  glass on.
* **G3.** The median of (drop on − drop off) is within [−0.05, +0.05].

The collapse check is the shipped one:
`loose > 10 && 0.12 < retained < 0.7 && drop > 0.25`.

**Verdict.**
* If V, G1, G2 and G3 all hold, brittle glass is "neutral for the
  demonstration collapse on sweep 2". It stays opt-in regardless.
* Otherwise it is "not shown neutral" (or "underpowered" if V fails), with
  the counts and paired differences.

## Result (run at `555c190`, appended after the run)

Raw output: [`reports/mill-glass/sweep2-555c190.txt`](../../reports/mill-glass/sweep2-555c190.txt).

**Criteria (measured).**

| Criterion | Holds | Measured |
|---|---|---|
| V | yes | 24 of 24 glass-off signatures are distinct, as are 24 of 24 glass-on |
| G1 | yes | 48/48 runs complete; no lost cells; finite scores |
| G2 | yes | Off-only collapse: 0. Both: 23. On-only: 1. Neither: 0. |
| G3 | yes | Median drop on − off +0.0124 (range −0.1143 to +0.4917, mean +0.0342) |

**Verdict:** brittle glass is neutral for the demonstration collapse on
sweep 2. It stays opt-in by decision.

**The one discordant pair goes the other way (measured).** At D = −2.75 cm
the *default* mode misses its own collapse check: drop 0.1645, loose 17.
Glass collapses there, with drop 0.6562.

Taken together with variant 0, where glass alone missed with drop 0.1827,
the check fails about once in 25 shifted takes in either mode. That points
to fragility of the demonstration's collapse threshold under centimetre
shifts. The glass rule does not appear to suppress collapse. This reading is
inferred from two single misses, one per mode, and is not a measured rate.

**Not a criterion, reported (measured).**
* **Drop medians.** 0.5774 with glass off, 0.5906 with glass on.
* **Solver overlap.** Maximum 16.91 mm with glass off and 16.07 mm with
  glass on.
* **Bodies still awake at tick 2220 (37 s).** 8 of 24 variants in each
  mode: up to 36 bodies with glass off, up to 42 with glass on. The long
  take's "asleep at 37 s" assertion holds for the exact demonstration
  only. It is as fragile under centimetre shifts as the collapse check,
  with or without glass.

**Limits.**
* One building, one script and one perturbation family (x shifts of the
  whole script).
* One run per variant. Every run is deterministic, so a repeat would match
  exactly.
