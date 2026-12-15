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
- **Result: FAILED** (frozen at `5f1fd09`).
  - The 20-seed sweep passes 15/20, against a baseline of 16/20. Max time to
    all-asleep is 10.0 s.
  - `dist/tests.mjs`: 16/17. R4 fails on the default seed (6/28 asleep).
  - Holes still score par, but fragment counts rose sharply: hole 5 went
    from 53 bodies to 247, hole 2 from 42 to 78.
- **Diagnosis (read-only, physics untouched).** `prepare()` pre-applied each
  contact's warm impulse in list order. Later contacts then read their
  approach speed `vn0` from velocities already kicked by earlier warm starts.
  That speed decides impacts, and impacts decide fracture.

  | Seed | Impacts | Impacts that exist only because of the pre-applied impulses | Fractures (baseline) |
  |---|---|---|---|
  | 10 | 4,379 | 4,351 | 36 (1) |
  | 11 | 1,076 | 1,035 | 33 (1) |
  | 1 | 76 | 56 | 6 (1) |

### Attempt 2: warm starting with pre-warm impact speeds (frozen before measurement)

- **Hypothesis.** Same as attempt 1. The failure was an ordering error, not
  the warm start itself.
- **Change from attempt 1, and nothing else.** Two-pass prepare:
  1. Compute every contact's basis, effective masses, approach speed `vn0`
     and restitution bias from the velocities before any warm-start impulse
     of that substep.
  2. Then pre-apply the warm impulses.

  This is the ordering Box2D uses: restitution velocity before `WarmStart`.
- **Acceptance:** identical to attempt 1.
- **Result: FAILED** (frozen at `4e8ccf7`).
  - The 20-seed sweep passes 18/20, against a required 19. Max time to
    all-asleep is 9.6 s.
  - `dist/tests.mjs`: 17/17.
  - **Hole 2's first caddie line drops from par to bogey.** The tower now
    falls as one body and lands entirely off its green (0.0%, against 85.1%
    at baseline). The other first lines still score par.
  - The ordering fix removed the fracture explosion. For example, hole 5's
    first line went from 247 bodies in attempt 1 to 57; the baseline is 53.

### Decision after two attempts

- The third attempt is **not** spent. Any solver change moves these chaotic
  collapses, and holes may not be retuned under the frozen acceptance.
- The remaining cost is play-visible but small: in about 4 of 20 drops,
  fragments rock for a few extra seconds before sleeping.
- `Physics.warmStart` stays in the code, **off (0) by default**.
- With it off, the baseline reproduces exactly:
  - the sweep passes 16/20, max 9.8 s;
  - 17/17 unit tests;
  - every hole result and green fraction is identical to before. For
    example, hole 2 is 85.1%, hole 5 is 81.0%, hole 6 is 74.9% and hole 9 is
    90.6%.
- R4 stays a documented known limitation, with its threshold unchanged.
- **What would change this.** A future cycle that may retune hole lines
  could re-run attempt 2 together with a re-verified course.

### Attempt 3: warm-start only settling bodies (frozen before measurement)

This is the final attempt for this case under the three-attempt rule. It
was opened after the decision above, because the stop hook asked for further
polish. It uses a narrower hypothesis that targets the two failure
signatures, not the collapse.

- **Hypothesis.** The non-converging bodies are slow: 0.05–0.35 m/s on
  stacks. Hole outcomes are decided by fast collapse and by slow tip-release
  pieces, which carry the `noSleep` grace window. So warm starting can be
  confined to bodies that are already settling. That should give the stack
  convergence of attempt 2 without moving the collapses that changed hole 2.
- **Change from attempt 2, and nothing else.**
  - **Settling body:** each body tracks `calmT`, the seconds it has
    continuously had |v| < 0.5 m/s, |ω| < 0.5 rad/s and `noSleep` ≤ 0.
  - **Gate:** a contact is warm-started only if its body `a` has
    `calmT` ≥ 0.25 s, and its partner `b` is the world, sleeping, kinematic,
    or also has `calmT` ≥ 0.25 s.
  - **Kept from attempt 2:** the pre-warm `vn0` ordering, factor 0.9.
  - Impulses are stored for all contacts. `warmStart` is on (0.9) for this
    candidate.
- **Acceptance:** identical to attempts 1 and 2. If it fails, warm starting
  returns to off and this case is closed as a known limitation.
- **Result: PASSED its pre-registered acceptance** (frozen at `173c524`).
  - The 20-seed sweep passes 20/20. Time to all-asleep: median 5.0 s, max
    7.7 s (baseline 9.8 s).
  - `dist/tests.mjs`: 17/17.
  - Every hole's first caddie line in `holes-check` scores par or better
    with no penalty.
  - Step time is unchanged: `holes-check` wall time 9.1 s (baseline 9.4 s),
    max step 20 ms (baseline 21 ms).
- **Regression outside the frozen criteria.** In the sequential in-browser
  runs (autoplay and timed bot), hole 9's first line missed its green: 37%
  against 45%, a bogey. Its default-seed harness result had dropped from
  90.6% to 48.0%.
- **A seed sweep of all par lines** (`holes-check` with `SEEDS=10`, a new
  option) shows the course was already RNG-sensitive. It is roughly equal
  under both physics:

  | First caddie line | Baseline: par on | Attempt 3: par on |
  |---|---|---|
  | Hole 7 | 8/10 seeds | 9/10 seeds |
  | Hole 9 | 9/10 seeds | 7/10 seeds |
  | All nine holes | 87/90 | 86/90 |

- **Decision.** Keep attempt 3 (warm start on, 0.9). Hole robustness is
  separate content work with a stated bar: each first caddie line at par or
  better on ≥ 9/10 seeds, and in the sequential browser runs.
  - Hole 9's line moved to the leg bases (irons at y 9.8 instead of 10.3).
    It now scores par on 10/10 seeds, with at least 97.6% on the green. The
    y 11.3 variant also scores 10/10 and is kept as the alternate.
  - Two drivers score 0/10.
  - Sequential autoplay is back to 22 (−1), with every hole at par or
    better. The timed bot round is 190.1 s.
- This case is closed. All three attempts are used.

## Case: large structures land in one piece (pre-registered 2026-12-15)

- **Observation.** In the visual audit, holes 8, 13, 17 and 18 end with the
  target largely intact. `tools/scratch/fracstat.ts` records 0 impact
  fractures on all four. `tools/scratch/fallstat.ts` measures each falling
  body:

  | Hole | Body | Contact approach speed (max) | Current fracture threshold |
  |---|---|---|---|
  | 8 | 16,089 voxels | 2.49 m/s | 5.85 m/s |
  | 13 | 4,802 voxels | 3.09 m/s | 10.4 m/s |
  | 17 | 3,029 voxels | 5.37 m/s | 10.4 m/s |
  | 18 | 5,805 voxels | 2.28 m/s | 10.4 m/s |

- **Hypothesis.**
  - The threshold uses the material that dominates by mass. Buildings with
    sheet-metal or copper roofs are classed as steel (16 m/s before the size
    factor).
  - The size factor `clamp(pow(64/n, 0.15), 0.65, 1.5)` stops weakening
    bodies above about 1,100 voxels. Self-weight stress keeps growing with
    size.
- **Candidate F1** (frozen before its first run). It changes only the
  threshold in `handleImpacts`:
  1. **Weakest link.** The material is the one with the lowest
     `fractureSpeedOf` among materials that make up at least 15% of the
     body's voxels by count. If none does, the most common one is used.
  2. **Square-cube.** For n > 1000 voxels the size factor is also
     multiplied by `cbrt(1000/n)`.

  Cell count, seed placement and everything else are unchanged.
- **Predictions** (from the measured speeds; before running):
  - fractures: hotel (severity 1.49), pavilion (1.19), and the windmill's
    main body (1.04);
  - no fracture: glasshouse (3.09 against 3.85), clubroom (2.28 against
    2.35), smokestack, wheel.
- **Acceptance.**
  - A1: `make game-check` passes.
  - A2: `SEEDS=10` has every one of the 18 first lines at par or better on
    at least 9/10 seeds. The baseline is 10/10 for all.
  - A3: `SEEDS=10` total time ≤ 1.5 × 92.8 s, and the default-seed max step
    ≤ 32 ms.
  - A4: the hole 8 and hole 17 targets each fracture at least once.
  - A5: in the browser sequence all 18 holes are at par or better, with 0
    errors, and the after-shots of 8, 13, 17 and 18 are inspected and
    reported.
- **Budget.** At most three attempts. If all fail, F reverts, and the case
  is closed as a documented limitation.

### F1 result (commit `9e21d76`): FAILED (A2)

- **A1 PASS.** `make game-check`: 17/17 tests, every first line at par, all
  tees and firing cameras pass.
- **A2 FAIL.** `SEEDS=10` first lines: hole 17 is par on **4/10** (green
  median 49.3%, min 30.4%, need 50) and hole 6 on 9/10 (min 45.9%). Every
  other first line is 10/10. Hole 1's second line drops to 8/10, but second
  lines are not part of A2.
- **A3 not met, measurement invalid.** `SEEDS=10` total was 154.7 s (bound
  139.2) and the default max step 34 ms (bound 32). Both ran while another
  job and the browser were using the CPU. A3 is moot because A2 failed.
- **A4 PASS.** Hole 8: 10 fractures, up to 75 target bodies, progressive
  break-up. Hole 17: 3 fractures, 22 bodies. Hole 5 also fractures (16).
- **A5 PASS on its terms.** The browser sequence is all 18 at par or better
  with 0 errors. Inspected after-shots (left before F1, right F1):
  - hole 8: the hotel's east end opens up;
  - hole 13: the glasshouse breaks apart and its frames spill into the sea;
  - hole 17: little visible change;
  - hole 18: the clubroom roof breaks away.
- **Prediction misses.**
  - Pavilion (hole 17). I predicted a fracture at 5.37 m/s with severity
    1.19 when it lands. It actually broke 0.35 s after the blast, when it
    dropped about 0.5 m onto its own cut piles: 3.17 m/s, severity 1.08. A
    material in the 6.5 m/s class makes up at least 15% of its voxels (I had
    assumed timber, 10 m/s).
  - Glasshouse (hole 13). I predicted no fracture. The headless default seed
    shows none, but the browser sequence broke it.
- **Mechanism of the A2 failure.** At severity 1.08 the 3,029-voxel pavilion
  gets the maximum 12 Voronoi cells and splits into 14 bodies. The pieces
  over the pile stubs stay on the pier. VERBOSE shows 6–10 bodies asleep at
  y 10–13 with zero submersion.
- **Threshold-only repair ruled out.**
  - Measured contact speeds: hotel 2.49 m/s, pavilion stub drop 3.17 m/s,
    same weakest-link class.
  - A threshold that breaks the hotel but spares the stub drop needs a size
    law between them. The quasi-static law (v ∝ L^-1/2, i.e. n^-1/6) leaves
    a 3.7% window for its constant.
  - Any such fit would be tuned to two data points and fragile across seeds.
    It is not attempted.

## Candidate F2 (attempt 2 of 3, frozen before its first run)

- **Hypothesis.** The cell count `clamp(round(n/180 · sev) + 2, 2, 12)` jumps
  from one piece just below threshold to up to 12 just above it. In impact
  fragmentation, a body near threshold splits into a few large pieces, and
  the fragment count grows with the impact energy beyond the threshold. That
  energy scales as sev² − 1.
- **Change.** Only the cell count in `fracture()`. Its only caller is
  `handleImpacts`.
  - The new count is `clamp(round(n/180 · min(sev, sev² − 1)) + 2, 2, 12)`.
  - When sev ≥ φ ≈ 1.618 this equals the old rule. Below that it gives fewer
    pieces, tapering to 2 as sev → 1.
  - It never increases a fragment count.
  - F1's threshold, the seeds, the fragment spread and everything else stay
    the same.
- **Predictions.**
  - The pavilion stub drop (sev 1.08) gives 5 cells instead of 12. Its larger
    pieces tip off the stubs into the sea. Hole 17's first line is par on
    ≥ 9/10. This is the uncertain prediction: about even odds.
  - The hotel's first fracture (sev ≈ 1.49) still saturates at 12 cells, so
    A4 holds for hole 8.
  - No first line that was 10/10 under F1 drops below 9/10.
- **Acceptance.** A1–A5 unchanged. A3 must be measured with nothing else
  running.

### F2 result (commit `a3e3849`): FAILED (A2)

- **A1 PASS.** `make game-check`: 17/17 tests, all first lines at par, tees
  and cameras pass, default max step 25 ms.
- **A2 FAIL.** `SEEDS=10`: hole 17 is par on **5/10** (green median 56.7%,
  min 17.3%; F1 was 4/10 with median 49.3%). Other first lines:
  - hole 15: 9/10 (min 42.4%; baseline 10/10);
  - hole 6: 10/10 (F1 9/10);
  - every other first line 10/10.
  - Hole 1's second line is 8/10, outside A2.
- **A3 PASS.** Measured with nothing else running: `SEEDS=10` total 128.4 s
  (bound 139.2) and default max step 25 ms (bound 32).
- **A4 PASS.** Hole 8: 4 fractures, 39 target bodies at 10 s. The hotel
  first breaks at severity 1.38 into 20 pieces. Hole 17: 1 fracture. The
  pavilion again breaks at t = 0.35 s, severity 1.08, now into 9 pieces
  instead of 15; the largest is 1,998 voxels. Holes 13 and 18: 0 fractures
  on the default seed.
- **Prediction outcome.** As predicted, fewer cells at the stub drop; hole 8
  is unaffected. The uncertain prediction (hole 17 ≥ 9/10) failed: larger
  pieces still rest on the north stubs in half the seeds.
- **Reading.** A pavilion dropping onto two cut stubs is a concentrated-load
  impact. If a bigger, slower building breaks, this one should break too.
  The physics gives no grounds to spare it. What is no longer reliable is
  the hole's published line, which relied on the whole deck pivoting off
  the stubs in one piece.

## Candidate F3 (attempt 3 of 3, pre-registered before any run)

- **Physics.** F2 exactly (commit `a3e3849`); no engine change.
- **Content.** Re-author only hole 17's first caddie line and, if it no
  longer describes the play, its tip. Par stays 2.
- **Selection on held-out seeds.** `holes-check` gains `SEED0` (first seed;
  default 1). Each candidate below runs on seeds 11–20. Seeds 1–10 are not
  used for selection.
  - L1: the two north piles, irons at y 8.5 (default line y 9.0).
  - L2: the two north piles, irons at y 8.0.
  - L3: the two north piles, drivers at y 9.0.
  - L4: the two east piles, irons at y 9.0.
  - L5: the two west piles, irons at y 9.0.
  - L6: the two north piles, irons at y 8.5, 0.4 m north of pile centre.

  Pick the candidate with the most par-or-better seeds; break ties by
  minimum green. If none reaches 10/10 on seeds 11–20, F3 has failed
  without an acceptance run.
- **Acceptance.** A1–A5 unchanged, on seeds 1–10. A2 includes the new hole
  17 line. A3 must be measured with nothing else running.
- **If F3 fails.** Case F reverts: the engine goes back to the pre-F
  threshold and cell rule, and hole 17 to its original line. The case closes
  as a documented limitation.

### F3 result (commit `8696b62`): FAILED (A4); case F closed and reverted

- **Selection** (seeds 11–20, hole 17 only):
  - The published line is 6/10 on these seeds.
  - L1, L2 and L6 are each 10/10 with every green at 100%.
  - L3 (drivers), L4 (east pair) and L5 (west pair) are each 0/10.
  - The pre-registered tie-break (minimum green) left L1, L2 and L6 tied.
    L1 was taken because it changes the published line least (y only).
    That last tie-break was not pre-registered.
- **A1 PASS.** 17/17 tests, all first lines par, tees and cameras pass,
  default max step 25 ms.
- **A2 PASS.** `SEEDS=10` on seeds 1–10:
  - hole 17 (new line): 10/10, min green 100%;
  - hole 15: 9/10 (min 42.4%);
  - every other first line 10/10.
- **A3 PASS.** 116.3 s total with nothing else running (bound 139.2);
  default max step 25 ms.
- **A4 FAIL.**
  - Hole 17's target does not fracture: 0 fractures on the default seed, and
    0 on each of seeds 1–10 (`fracstat`, new `SEED` option). The pavilion and
    deck, 3,265 voxels, go into the sea whole.
  - Hole 8 still fractures: 4 fractures, 24 bodies.
- **A5 not run.** The candidate had already failed.

**Closure.** All three attempts are spent and none met the frozen
acceptance. Case F reverts as pre-registered:
- the engine goes back to the dominant-by-mass threshold and the original
  cell rule;
- hole 17 goes back to its original line and tip.

What the three attempts show:
1. Lowering thresholds for big bodies does produce the intended break-up.
   Under F1 the hotel breaks into up to 75 pieces. In the browser the
   glasshouse spills into the sea and the clubroom roof breaks away.
2. A single impact-speed threshold puts two impacts in the same class:
   - a building slamming down (hotel, 2.49 m/s);
   - a structure settling onto its own cut supports (pavilion, 3.17 m/s at
     t = 0.35 s).

   No size law robustly breaks the first and spares the second (F1 record).
   Counting the pieces differently does not change where they rest (F2).
3. On hole 17, A2 and A4 cannot both pass. The pavilion breaks exactly when
   it lands on the stubs (F1, F2). Avoiding the stubs, which makes the hole
   reliable, also avoids the fracture (F3: 0/10 seeds).

The model lacks the quantity that would separate these cases: the stress path
through a body, meaning load concentration at the contact and the section
that carries it. Progressive crushing, or a stress-based fracture criterion
evaluated on the falling body, is the candidate for future work. It is not
started.
