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
