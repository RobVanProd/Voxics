# Keystone Isle game physics: attempt ledger

Game-grade runtime physics (`game/src/engine/rigid.ts`). This is not Gate 1 or
Gate 2 work, and nothing here qualifies either gate. The bounded rule still
applies: at most three distinct attempts per failing case, each frozen and
committed before its first measured run, with thresholds unchanged.

## Case: R4 masonry-drop settling is seed-sensitive

- **Test.** R4 drops a 16 × 8 × 16 masonry block 10 m onto flat ground and
  requires at least 80% of its fragments asleep at 5 s. The threshold is
  frozen.
- **Baseline.**
  - The 20-seed sweep (`tools/scratch/r4.ts`, seeds 1..20, built to
    `dist/r4.mjs`) passes 16/20.
  - Time to all-asleep: median 5.0 s, maximum 9.8 s.
  - Failing seeds leave stacked fragments either hovering at the sleep
    thresholds (0.12 m/s, 0.18 rad/s) or rocking at 0.2–0.35 m/s on one to
    three contacts.
- **Read-only mechanism check.** Solver iterations are the lever; substeps
  are not.

  | Setting | Seeds passing | Max time to all-asleep |
  |---|---|---|
  | 10 iterations (baseline) | 16/20 | 9.8 s |
  | 30 iterations | 18/20 | 7.5 s |
  | 60 iterations | 19/20 | 8.4 s |
  | 4 substeps | 16/20 | 15.0 s |

  Inference: the sequential-impulse solve does not converge for stacks within
  10 cold-started iterations.

### Attempt 1: warm starting (frozen before measurement)

- **Hypothesis.** Carrying each contact's impulse into the next substep gives
  stacks the convergence of many more iterations at the same cost. Contacts
  are rebuilt every substep and start from zero, which is why they don't
  converge.
- **Change.**
  - **Contact key:** (sample owner id, other body id or world, sample index).
  - **Stored value:** the world-space impulse, in the sample owner's frame.
  - **Warm start:** project the stored impulse onto the new contact basis,
    clamp the normal part to ≥ 0 and friction to μ·jn, and pre-apply it
    scaled by 0.9.
  - **Unchanged:** iterations, substeps, sleep thresholds and position
    correction.
- **Acceptance (all required):**
  - the 20-seed sweep passes ≥ 19/20 with the unchanged R4 check;
  - `node dist/tests.mjs` passes 17/17;
  - every hole's first caddie line in `dist/holes-check.mjs` still scores
    par or better with no penalty. Holes may not be retuned within this
    attempt;
  - the physics step time is reported.
- **Result:** pending.
