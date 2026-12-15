# Keystone Isle: demolition golf on the Voxics web runtime

Keystone Isle is a browser game built on the TypeScript Voxics runtime in
`game/`. It is developed as its own thing, separate from UGE. Build it with
`make game` (writes `game/dist/keystone-isle.html`, one self-contained file)
and check it with `make game-check`.

## The angle

Most voxel destruction games reward total destruction. Keystone Isle rewards
precision. Each hole is a condemned structure. Every charge fired is a stroke,
and each hole has a par. The hole is finished when the target falls below its
"down" fraction. Then two more checks apply:

- the fallen material must land on the **green**, a marked drop zone, or the
  hole costs +1;
- damage to a **protected** neighbour costs +2 for being out of bounds.

You win by reading the structure: cut what carries the load, and choose which
way it tips. The structural analysis decides every outcome. Nothing is
scripted.

On the two **ram holes** (15 and 16) the works truck is a club. A run that
reaches the target at ramming speed (18 km/h and up) is a stroke. The truck
hits with its full weight from 27 km/h (7.5 m/s), where the ram radius stops
growing. Each run is one hit: after a ram the truck drops below ramming speed,
and it cannot ram again for 0.8 s.

Clubs are the charges:

| Club | Charge |
|---|---|
| Driver | Big blast |
| Iron | Medium charge for a leg or pier |
| Wedge | Small cut with a directional shove |
| Putter | Precise nick |

The **load scan** (R) is an X-ray of where the weight goes. It is a visual
heuristic, described below, not the solver. The **caddie** (H) shows the
reference line as ghost charges.

## The island

Keystone Isle is 240 × 216 m at 0.25 m voxels. Sea level is 8 m. It has six
districts and a sea stack:

- **Saltmouth Harbour:** quay, piers, clubhouse, Harbour Street, fish market,
  crane pier, breakwater and lighthouse.
- **Kirkvell:** plaza, fountain, church and cottages.
- **Gull Point:** cliffs, the battery bunker and the radar mast.
- **Hollin Meadows:** farm, fields, orchard and the windmill knoll.
- **The Works and the quarry:** silos, kiln shed, crusher, smokestack and
  conveyor.
- **Coral Strand:** beach, pool, beach bar and Hotel Coral.
- **The Stack:** a sea stack reached by skiff, with the signal tower.
- **Gannet Ledge and Cove Lawn:** the west shore, with a wrecked coaster on
  the ledge and the fairground wheel on the lawn above the cove.

**Ambient life** (`src/render/ambient.ts`) is render-only.

- **Gulls.** Twenty voxel gulls circle five coastal places: the harbour, the
  pier head, Gull Point, the Stack and Gannet Ledge.
  - Each flies above the tallest thing under its circle and banks into its
    turn.
  - It switches between flapping and gliding.
  - Every 2.5–8.5 s, one gull within 80 m of the camera calls: one to four
    synthesised "kyow" syllables (`Audio.gull`), panned and delayed from
    where that gull is. The choice uses its own RNG, so flight paths are
    unchanged. At the hole 1 tee this gives about 4 calls in 30 s; away
    from the coast there are none.
  - Checks:
    - an offline render of a 3-syllable call at 10 m lasts 0.89 s, peaks at
      0.10 and is panned toward the gull;
    - a 30 s real-time run at the hole 1 tee had 4 calls and 0 console
      errors.
- **Chimney smoke.** The 17 chimneys of the island's houses put up soft
  voxel smoke that drifts downwind.
  - A chimney smokes only while its cap stands and is open to the sky, so
    knocking it down or burying it in rubble stops the smoke.
  - A hole reset rebuilds the chimney, and the smoke comes back.
- **Effect on the game.** None. The layer has its own RNGs and never writes to
  the world, the destruction loop or the score. Generation only records
  where the chimney caps are.
  - `make game-check` rows are identical to the build before it, apart from
    wall time.
  - The browser timed round is identical: 471.7 s, 44 against par 45,
    0 errors.
  - The layer costs 4 draw calls and casts no shadows. The shadow map is
    still only re-rendered when the world changes.

**Heavy landings** (`Game.impactFeel`). When a body of 300+ voxels lands
with an impulse over 40 kN·s, it kicks up a ring of dust tinted by the
ground and shakes the camera, scaled by impulse and distance.
- It is rate-limited per body, and nothing is spawned over water, where the
  splash already plays.
- It is visual only, with its own RNG. `game-check` rows and the timed round
  (471.7 s, 44) are unchanged.
- It does not make big structures break. They still land whole (see Known
  weaknesses), but the landing now reads as heavy.

**Slow motion** (hold Q while a shot is going off or debris is moving).
Time eases down to a quarter of real speed. The physics, particles and
course logic still advance in the same fixed 1/60 s steps; the game just
takes fewer of them per second.
- Bodies are drawn between the pose at the start of the latest step and
  the pose after it, so they move every frame. Chips are drawn back along
  their velocity, and the sound is muffled.
- It is display only: the steps, and so the outcome and the score, are the
  same. The checks are in `tools/scratch/slowmo-check.mjs`, with criteria
  fixed before running:
  - **V1 (outcome): pass.** Hole 1's caddie line played through the real
    frame loop, once with Q held for the whole shot and once without,
    matches at the moment the course judges it: 209 steps from fire to
    judge, the same hashes of the hole region (materials and tags), of the
    body poses and of the chip positions, and Par at 7.1% standing.
  - **V2 (rate 0.22–0.28× in real time): failed as measured, 0.066–0.069×.**
    Headless SwiftShader draws 2.6–2.7 frames per second during the
    collapse. Below 10 frames per second the loop clamps each frame to
    0.1 s, at any speed, which predicts 0.065×. With the frame loop
    driven by a synthetic 60 Hz clock, the rate is 0.250×.
  - **V3 (smooth drawing): pass on the synthetic 60 Hz clock.** A moving
    body's drawn position changed on 96 of 98 frames while physics stepped
    on 24. A first version drew bodies back along their velocity and
    jumped 0.36 m in one frame after an impulse. Interpolating between
    stored poses spreads that jump over five frames of 0.03–0.09 m.
    In real time headless, physics steps every frame, so this cannot be
    seen there.
  - **V4:** 0 console errors.
  - **V5:** `game-check` rows are unchanged, and so is the timed round
    (471.7 s, 44).
  - Real-time smoothness on a real GPU is unmeasured, like the rest of the
    frame-time questions.

Vehicles:

| Vehicle | Where it starts |
|---|---|
| Club buggy | Clubhouse |
| Club buggy | Strand |
| Works truck | The Works |
| Harbour skiff | West pier |

The vehicles are arcade controllers, not rigid bodies. They do the following:

- **Ground:** wheels sample voxel columns for ground height.
- **Slopes:** a lookahead slope test stops climbs steeper than about 40°.
- **Collision:** the chassis face is swept against structures.
- **Ramming:** a fast hit carves untagged scenery with a small blast. Its
  radius grows with speed up to 1.5× at 7.5 m/s for the truck. The same
  function (`ramBlast`) is used by the game and the headless harness.
- **Climbing:** the chassis sweep starts 0.5 m above the wheels, so a truck
  cannot climb much past a 20% grade. Ram run-ups are kept under 15%.
- **Course property:** during the course, hole targets and protected
  buildings are never carved by a vehicle. The exception is the current ram
  hole's target, while that hole is in play.
- **Waiting trucks:** when a ram hole starts and no truck is within 40 m of
  its waiting spot, an idle truck is brought there. This way a truck lost in
  the quarry pit cannot make the barn unplayable.

## The course

| Hole | Name | District | Par | Green |
|---|---|---|---|---|
| 1 | The Boathouse | Saltmouth Harbour | 3 | Harbour water |
| 2 | The Signal Tower | The Stack | 2 | Open sea, west |
| 3 | The Water Tower | Kirkvell | 3 | East paddock |
| 4 | The Radar Mast | Gull Point | 2 | Below the north cliffs |
| 5 | The Windmill | Hollin Meadows | 3 | North meadow |
| 6 | The Smokestack | The Works | 2 | North haul yard and the shore below |
| 7 | The Conveyor | Quarry | 3 | Quarry floor |
| 8 | Hotel Coral | Coral Strand | 3 | Its own footprint |
| 9 | The Harbour Crane | Saltmouth Harbour | 2 | Harbour water |
| 10 | The Old Light | Saltmouth Harbour | 2 | Open water off the breakwater |
| 11 | The Wreck | Gannet Ledge | 2 | The deep water off the ledge |
| 12 | The Big Wheel | Cove Lawn | 2 | Lower lawn and the cove beach |
| 13 | The Winter Garden | Kirkvell | 3 | The bank below the lawn, down to the shore |
| 14 | The Pylon | Hollin Meadows | 2 | South wheat field |
| 15 | The Hopper | Quarry | 2 | The quarry pit (ram hole) |
| 16 | The Hay Barn | Hollin Meadows | 3 | The barn floor and the yard (ram hole) |
| 17 | Strand Pier | Coral Strand | 2 | The sea round the pier head |
| 18 | The Clubhouse | Saltmouth Harbour | 4 | The club lawn and its own footprint |

Course par is 45 (out 23, in 22). `T` skips travel to the next tee. The
scorecard is laid out in two nines, Out and In.

**Clean greens.** When a hole begins, wreckage from earlier holes that lies
on its green is cleared, with a toast. This covers loose bodies from course
structures whose centre is over the green, and their settled rubble inside
the green's box. Standing structures, terrain, untagged scenery such as the
moored boats, and the hole's own target are never touched.

This rule exists because holes 7 and 15 share the quarry pit. In one
measured autoplay sequence, hole 15 scored 0% on its green while hole 7's
wreckage was in the pit, and 47.3% after the sweep (2,090 voxels cleared).

**Every hole starts as built.** At tee-off, any voxel of the hole's target
that is missing or buried under settled rubble is put back, and loose
wreckage of the target or lying inside its box is removed, with a toast.
An intact target is not touched.

Why this rule exists: the sweep was not enough for hole 15.
- The bin perched on its front legs because hole 7's falling conveyor had
  chipped 10 voxels off the bin's rim.
- On a fresh island, with real truck drives, hole 15 scores par on 16/16
  seeds.
- With only those 10 voxels removed it scores par on 4/16.
- With the rule on and the voxels removed it scores 16/16 again, with the
  same green fractions as fresh.

Saved bests use a new storage key, because nine-hole bests do not carry
over.

### Round length: what is measured and what is not

A **timed course bot** (`__vx.timedRound()`, `game/src/game/bot.ts`) plays all
18 holes through the live course state machine in game time.

- **How it moves on foot.** It drives the real `Player` controller along A*
  routes over a layered walk grid at voxel resolution. The grid's footprint
  is the same 3×3 columns that `Player.collides` tests. It sprints and plays
  each hole's first caddie line, with no hesitation.
- **How it drives.** On ram holes it walks to the truck and gets in. It then
  drives with the same per-step vehicle controller the keyboard uses (W/S
  throttle, A/D steer): to a staging point under ramming speed, through a
  three-point turn if needed, then a full-throttle run. The pursuit
  controller is crude, so its drive time is an overestimate.
- **To reproduce:** `make game`, then
  `node tools/play.mjs dist/keystone-isle.html <outdir> tools/timed-round.json`
  from `game/`. `__vx.timedRound(true, from, to)` plays part of the course.
- **Result** (2026-12-15, final build):

  | Part of the round | Measured game time |
  |---|---|
  | Travel between tees | 201.9 s |
  | Walking up to charges and to the truck | 39.6 s |
  | Driving on the ram holes | 67.6 s |
  | Firing and settling | 162.6 s |
  | **Total** | **471.7 s (7.9 min)** |

  - Score: 44 against par 45. Hole 3 is a birdie and every other hole is
    par. The previous build's round was 470.8 s and 46: holes 7 and 15
    were bogeys before the hole 7 move and the tee-off repair.
  - Navigation: 0 route failures, 9 re-plans and 6 navigation assists.
    - An assist is a counted teleport along the route after 3 s without
      progress.
    - 3 happened within 6.5 m of debris the walk grid does not see.
    - 3 were the bot's own route-following stalls, away from debris.
  - 0 console errors.

Human steps come from the **Keystroke-Level Model**
(`game/tools/scratch/klm.ts`):

- **Operators:** M = 1.35 s mental preparation, P = 1.1 s point, K = 0.28 s
  key; reading at 230 words per minute.
- **Reading:** 916 words of hole intros and result cards.
- **Per charge:** M + P + 2K (choose the club, aim, click), 39 charges, plus
  M + K to fire on each charge hole.
- **Per ram:** M (5 rams). The drive itself is the bot's.
- **Per hole:** M + K to tee off and M + K to leave the result card.
- **KLM total:** 447.9 s.

On this accounting the front nine alone comes to 216.1 s, where the earlier
nine-hole estimate was 196.7 s. The difference is from the method: this one
also counts club selection and the result card.

**A player who already knows every answer takes about 919.6 s, or 15.3
minutes, per round.** That is 471.7 s of measured game time plus 447.9 s of
modelled human time.

**The first-round time is not measured.** A first-time player has to find
the lines, misfire and replay, so their round is longer than this floor. No
person has been timed. The game measures it, though:

- The scorecard and the round-complete card show per-hole and round wall
  time, with pauses excluded.
- **Copy round** on the round-complete card puts a JSON record on the
  clipboard. It holds:
  - the round number on this browser (`round: 1` is a first round);
  - per-hole strokes, penalties and wall time;
  - `play`: how the round itself ran on that machine (`src/game/framelog.ts`):
    - the WebGL renderer string, canvas size and pixel ratio;
    - frame-time median, 95th and 99th percentiles, worst and mean, for
      the whole round and for shots alone (firing and settling);
    - median, 95th percentile and worst frame time for each hole;
    - real seconds at each quality level;
    - real seconds in slow motion, which count toward the round time.
      Subtract them before comparing round length with the floor above.
  - the last frame benchmark run on that machine, if any.

  The round-complete card also shows the median and 95th-percentile frame
  time, and how much of the round was in slow motion.

  One pasted record from a first-time player answers both open questions:
  round length and real-hardware frame time. No benchmark run is needed.
  - The frame record is a histogram: 0.5 ms bins below 100 ms and 5 ms bins
    up to the loop's 1 s clamp. Unit test F1 pins its quantiles within
    0.3 ms of exact below 100 ms and 2.6 ms above, with the worst frame
    exact.
  - In a headless check, hole 1 was played in real time with Q held for
    4.3 s. The copied record was self-consistent:
    - 63 frames with a 431.2 ms mean, summing to the 27.2 s hole clock;
    - 27.2 s at High;
    - 5.7 s in slow motion: the 4.3 s held, plus the ease in and out,
      which at about 0.43 s per frame takes several frames.
    - The renderer string named SwiftShader.

## Evidence

The headless checks below run the real `Destruction` loop and the same
`score.ts` functions the game uses.

- **Solvability** (`node dist/holes-check.mjs`). Every hole's first caddie
  line scores par. Hole 3's line scores a birdie: 2 strokes on a par 3.
  - Ram lines use `ramBlast`, the game's own function. The harness settles
    and judges between rams, as the course does, and stops early when the
    target is down. Before this fix it fired every ram of a line at once,
    which made the committed hopper look solvable when it was not (see
    hole 15).
- **Real drives** (`__vx.ramRun(hole, k)`). These park the truck at a run-up
  behind ram k of the first line and hold W through the real controller.
  They report the contact point, the speed and what the course scored.
  - Hole 15: eight replays from a 16 m run-up, contact at 9.23 m/s, par 8/8,
    green 52–98%.
  - Hole 16: from an 8–9 m run-up, contact at 6.2–6.3 m/s, par.
- **In-browser autoplay** (`__vx.autoplay()` in the dev build). It plays the
  same lines through the live course state machine; ram lines are driven
  with `ramRun`. All 18 holes finished with every charge inside its hole
  region and 0 console errors.
  - Final build: all 18 holes at par or better (hole 3 a birdie), 0 errors.
    Hole 7 scored 96.1% green and hole 15 100%.
  - Before the hole 7 move, holes 7 and 15 were bogeys (18.7% and 47.3%).
- **Green fractions vary with the RNG history.** Debris and fracture use a
  seeded RNG, and its state depends on everything that happened before. Hole
  6, for example, scored a 74.9% green in the harness and 84.3% in the
  sequential browser run. Both are par.
- **Tee audit** (`node dist/tee-check.mjs`). Every tee is open ground with
  84–100% line of sight to its target. The audit now fails `make
  game-check` when an authored tee is not open dry ground, stands on its
  green, or sees less than 60% of its target. The audit flagged four back-nine
  tees (holes 10, 11, 17 and 18) as standing on their own green. They were
  moved to the audit's off-green spots.
- **Firing-camera audit** (`node dist/cam-check.mjs`, part of `make
  game-check`). On detonation the game cuts to the hole's camera, so that
  view is the collapse the player watches. Each camera must:
  - sit in open air;
  - see at least 85% of the target and 60% of the green;
  - frame both.

  Seven cameras failed the first run and were moved (holes 1, 2, 4, 6, 8,
  15 and 17). Hole 6's stack was behind a roof, and hole 15's camera sat
  inside a silo. All 18 now pass.
- **Visual audit.** Every hole was screenshotted from its firing camera
  before and after its first line, in one browser sequence (36 images), plus
  a 12-view tour of the districts and the island. All were inspected. The
  camera and hole 7 fixes came from this audit, and so did the weak
  finishes listed below.
- **Unit tests** (`node dist/tests.mjs`): 17/17 pass.
  - R4 is the masonry-drop settle check. Measured over seeds 1..20, 16/20
    seeds meet its 80%-asleep-at-5 s threshold. Time until every fragment
    sleeps ranges from 3.0 to 9.8 s.
  - Cause: the cold-started sequential-impulse solve did not converge for
    stacked fragments.
  - Attempt 3 of a pre-registered three-attempt sequence fixed it: warm
    starting only bodies that are already settling. R4 now passes 20/20
    seeds, and the max time to all-asleep is 7.7 s. See
    `docs/keystone-physics-ledger.md`. The threshold is unchanged.
- **Par-line robustness** (`SEEDS=10 node dist/holes-check.mjs`). Each first
  caddie line is replayed over 10 destruction RNG seeds, with each hole
  reset in between:
  - every hole: par or better on 10/10 (final build). The whole run takes
    91.5 s, measured on a 4-core container with nothing else running.
    Hole 7 was 8/10
    (min green 14.7%) until its conveyor moved off the hopper; it is now
    10/10, and 20/20 in a 20-seed run (min 92.9%).
  - Hole 9's line moved to the crane leg bases after the sweep showed the
    old line at 7/10.
  - The harness resets each hole. It cannot see one hole's wreckage on
    another's green, which the browser runs can.
  - It does report **collateral**: voxels of other holes' structures inside
    a hole's region that the line destroys. Every first line shows none.
- **Swimming out.** The bot found that a swimmer could not leave the water
  at the harbour quay or the Stack jetty. Space now climbs onto a supported
  spot up to 3.75 m above, with a prompt.
  - Verified with the controller from open water: the jetty from the east,
    and the harbour quay at 3.3 m above the float height.
  - The Stack stairs were walked from jetty to tee in 7.6 s.
- **Render cost.** Per-frame mean draw calls and triangles, measured in
  headless Chromium on the nine-hole island (the benchmark below has the
  18-hole figure):

  | View | Draw calls | Triangles | Frames that re-render shadows |
  |---|---|---|---|
  | Standing in plan view | 150 | 110k | 3% |
  | Walking | 447 | 325k | 23% |
  | Title orbit | 1,769 | 1.26M | — |
  | Detonation | 1,078 | — | 100% |

  - Plan view was 898 calls / 652k triangles before the shadow map was
    cached, and the title orbit was 2,947 / 2.09M.
  - Before caching, the shadow map was redrawn every frame and was 86% of
    the draw calls at the hole-1 tee.
  - **GPU frame time on real hardware is unmeasured.** Only a software
    rasteriser is available here. Its timings show a 2.3–2.4× lower frame
    cost with the cached shadow pass, but treat that as relative only.
- **Adaptive quality.** Four levels, each a pixel ratio and shadow-map size:
  High 2 / 4096, Medium 1.25 / 2048, Low 1 / 2048, Lowest 0.75 / 1024.
  - Auto is the default. It steps down one level when the smoothed frame
    time exceeds 24 ms (3 s cooldown), and probes back up after 10 s
    below 17.5 ms.
  - A step down within 15 s of a step up caps the level, so it does not
    oscillate.
  - The pause menu can fix a level instead. Fixed levels persist with the
    other settings.
  - Under the software rasteriser, Auto fell to Lowest and held, and a
    fixed Medium held. Neither tells us what happens on a real GPU.
- **Benchmark (the instrument for the unmeasured number).** Title →
  Benchmark, or Pause → Run the 20 s benchmark. It flies a fixed 20 s path
  over the harbour, the Works and Coral Strand. It reports:
  - median, 95th-percentile and worst frame time;
  - mean draw calls and triangles;
  - quality level, pixel ratio and canvas size;
  - the WebGL renderer string.

  It records from 0.75 s in, and "Copy result" puts the result on the
  clipboard. On the 18-hole island, headless SwiftShader gives a median
  of 316.7 ms, p95 433.3 ms, worst 983.3 ms, 1,184 calls and 820k
  triangles at High, ratio 1, 1280×720. The nine-hole island gave
  316.6 / 400.1 ms, 1,146 calls and 793k triangles. That is a
  software-renderer floor, not a hardware figure.

## Changes made after measurement

These design changes were made after a run had measured a failure, so each
is listed with the data that prompted it.

- **Hole 7 (Conveyor).** Its conveyor head stood 2.5 m from hole 15's
  hopper, which was added with the back nine. The falling belt came to rest
  on the bin, above the green's 13 m height limit. Both browser sequences
  ended at 18.7% green, and the harness was 15/20 seeds, with hopper
  damage on 5/20.
  1. The belt moved 2.5 m north. This failed: 0/20. The deck now met the
     crusher house wall beside the wall's conveyor port and hung from it.
  2. The port moved with the belt. Result: 20/20 (min 92.9%), with no
     collateral in the harness; hole 15 is unchanged at 20/20.

  Hole 7's tee and reset box keep their old absolute places. The tee then
  moved to the open south rim (100% line of sight), after the tee audit
  showed it had moved into the crusher house with the belt. In the browser
  sequence the belt still took 17 voxels off the hopper. The tee-off repair
  put them back.

- **Hole 10 (Old Light).** The 2,600-voxel concrete pad was tagged as part
  of the target, so the tower could never reach its down fraction. The pad
  is now untagged.
- **Hole 12 (Big Wheel).** The wheel lodged on the stubs of an A-frame
  stand, with 0% on the green. The south stand is now a two-post portal; the
  result is 10/10.
- **Hole 13 (Winter Garden).** The house stayed up as a cantilever after its
  stilts were cut. The cause was in the layer sweep:
  - its sill footing, embedded in the slope, counted as a side contact,
    which "braces" a section and skips its tip check;
  - hanging knee braces also counted as supports.

  Three engine variants of the support rule were tried and reverted (see
  below). Instead, the sill now sits on a levelled bed with no lateral
  ground contact. The green was then widened to x ≤ 43 m, after measuring
  where the house comes to rest (centred at x 39.6 m). Result: 10/10.
- **Hole 15 (Hopper).** Real drives found three problems:
  - a gravel heap blocked the run-up;
  - the tee stood on that heap;
  - a 1 m terrain step launched the truck into the deck instead of the
    legs.

  A levelled gravel apron with a 21 m ramp fixed these, and the heaps
  moved. Then the bounded attempts, now exhausted:
  1. Timber front legs 1.9 m behind the load: tipped at generation.
  2. Front legs 1.4 m back, plain steel back legs: 10/10 from 7.5 m/s,
     2/10 at 6.8 m/s.
  3. Same geometry. The tip names 27 km/h, the caddie line uses the
     real-drive contact point at 8 m/s, and the bot's run-up is 16 m.

  Two tooling and gameplay faults found on the way, both fixed:
  - the harness fired rams together (fixed: it now settles between them);
  - a ram kept the truck above ramming speed, so it rammed again
    (fixed: one ram per run).

  Under the corrected harness the committed design was 0/10. Attempt 3 is
  10/10 (min green 75.8%), and real drives 8/8.
- **Hole 16 (Hay Barn).** The truck's waiting spot was behind a stone wall,
  and a ground lip stalled one approach. The yard is now levelled to the
  barn floor, with a ramp under 15%.

### Known weaknesses

- **Big structures come down in one piece.** Holes 8, 13, 17 and 18 end with
  the target largely intact:
  - the hotel drops one storey;
  - the winter garden slides down the bank;
  - the pier pavilion and the clubroom tilt.

  They score correctly, but impact fracture never fires on them. The
  falling bodies' contact speeds stay below their thresholds
  (`tools/scratch/fallstat.ts`):

  | Hole | Falling body | Contact speed | Threshold |
  |---|---|---|---|
  | 8 | 16,089 voxels | 2.49 m/s | 5.85 m/s |
  | 13 | 4,802 voxels | 3.09 m/s | 10.4 m/s |
  | 17 | 3,029 voxels | 5.37 m/s | 10.4 m/s |
  | 18 | 5,805 voxels | 2.28 m/s | 10.4 m/s |

  A pre-registered fix, fracture case F in `docs/keystone-physics-ledger.md`,
  used all three attempts. All three failed and were reverted:
  1. **F1: weakest-material threshold, and weaker large bodies.**
     - What worked: the hotel breaks into up to 75 pieces, the glasshouse
       spills into the sea and the clubroom roof breaks away.
     - What failed: the pier pavilion breaks when it drops 0.5 m onto its
       own cut piles, and its pieces stay on the pier. Hole 17 is par on
       4/10 seeds.
  2. **F2: F1 with fewer pieces near the threshold.** Hole 17 is par on
     5/10 seeds.
  3. **F3: F2 with hole 17 cut at the waterline.** Hole 17 is reliable
     again (10/10), but the pavilion then never breaks (0/10 seeds).

  One impact-speed threshold cannot tell a building slamming down from a
  structure settling onto its own supports. Separating the two needs the
  stress path through the body, which the game's rigid-body model does not
  carry.
- **Hole 18 finish.** Take the four west piers and the clubroom drops onto
  its west end and rests at about 20°. A 5 m loggia was tried and reverted:
  it still came to rest as one 5,924-voxel body.
- **Collateral in sequence.** The harness shows no collateral for any first
  line, but in the browser sequence hole 7 still chipped the hopper (17
  voxels). The tee-off repair makes this harmless to scoring. It shows that
  seed sweeps alone do not cover the course's shared state.

### Rejected engine experiment: support rules in the layer sweep

To make hole 13 tip, three changes to `src/engine/structure.ts` were tried in
turn. All were reverted, and the file is unchanged from the nine-hole build.
- **Vertical-only supports.** This broke generation of holes 3, 5, 7 and
  10–14.
- **"Grounded" supports.** A support must have a monotone path down to an
  anchor. Hole 13 tipped, but hole 9's crane jib, held by its hanging hook
  line, tipped at generation.
- **Hanging members ride along with the failing piece.** Hole 17 was fixed,
  but holes 4 (0/6), 7 (1/6) and 9-low (0/6) regressed. Hinges moved up and
  left stubs standing.

## Physics honesty

The game uses game-grade physics:

- sample-based voxel contacts with sequential impulses;
- position correction, plus a sleep rule and a tip-release grace window;
- a structural pass that does connectivity, span and a lever-aware layer
  sweep (crush and tip).

It is **not** Gate 1 or Gate 2 qualified, and nothing here relabels those
gates:

- Gate 1 strict timing remains failed.
- Gate 2 remains failed on its frozen case set.
- Gate 3 remains blocked.

The load scan is a top-down tributary-load heuristic. Each voxel carries its
own mass plus the load above it. In each layer, unsupported voxels hand
their load to the nearest supported voxel. The scan shows that load relative
to compressive capacity, normalised within the structure. It is a reading
aid, and the game's failure decisions never use it.

## Controls

| Input | Action |
|---|---|
| Mouse | Look (click to capture) |
| WASD, Shift, Space | Walk, run, jump or swim; Space climbs out of the water |
| Left click | Place charge |
| F | Fire |
| Q (hold) | Slow motion while things are falling |
| Z or right click | Remove last charge |
| 1–4 or wheel | Choose club |
| R | Load scan |
| H | Caddie |
| E | Get in or out of a vehicle |
| M | Map |
| Tab | Scorecard |
| T | Skip to tee |
| W/S, A/D in a vehicle | Throttle and brake or reverse, steer |
| Backspace | Replay hole |
| P | Pick up or skip (par + 4) |
| Esc | Menu |

### Phones and tablets

Rob tried the published link on a phone and reported that it was not phone
friendly. That was accurate. The game had no touch input at all. On an
iPhone 13 held sideways (750×342 CSS px), the objective line ran over the
hole panel and the minimap took a large corner of the screen. The key hints
sat over the club bar, and the prompt said "Click to look around".

Touch mode switches on in either of two cases:
* at load, when the primary pointer is coarse (or the device has touch and no
  fine pointer);
* on the first finger press anywhere, including a card button.

In touch mode, auto quality starts at Low. A touch layer sits under the HUD,
so cards and the club bar stay on top.

| Touch | Action |
|---|---|
| Left thumb (left 42% of the screen) | Floating stick: walk, or drive; push to the rim to run |
| Drag on the right | Look |
| Tap the structure | Place a charge there (same 7 m reach as the mouse) |
| Club bar | Tap a club |
| Fire, Undo, Caddie, Load | Buttons, shown only in the plan phase |
| Slow motion (hold) | Shown while things are falling |
| Get in / Get out, Brake, Jump, Skip to tee | Shown when they apply |
| Menu, Map, Card | Top-left row under the hole panel |

**Small screens.** A media query below 520 px tall or 720 px wide shrinks
the hole panel, the minimap, the clubs and the cards.
* The objective line sits between the hole panel and the minimap instead of
  centring over both.
* The touch layer places the Menu row from the hole panel's measured
  height.
* Long cards scroll, and their main button stays pinned at the bottom.
* Holding the phone upright stacks the HUD under the top corners, puts the
  clubs in a column on the left, and shows a one-off toast suggesting
  sideways.

**One input bug found and fixed.** The tap rule (at most 10 px of movement,
under 400 ms) originally timed the press with `performance.now()` inside the
handlers. Any slow frame between finger down and finger up therefore
lengthened the press and dropped the tap. A probe dispatched a 60–80 ms
press through CDP during the headless renderer's ~0.5–0.9 s frames:
* the event timestamps were 80.1 ms apart;
* the handler times were 548–648 ms apart.

The old rule drops that tap; the new rule, which uses `event.timeStamp`,
keeps it. A phone running at a low frame rate is exactly where this would
have bitten.

The auto-quality controller used to ignore every frame over 250 ms as a hitch.
Five such frames in a row now count as a slow device (clamped to 250 ms),
so a very slow phone still steps quality down.

**Checks** (`tools/scratch/touch-check.mjs`, real touch events through CDP,
each tap sent as a 60 ms press):

| Check | Criterion |
|---|---|
| T1 | Stick forward 1.5 s moves the player more than 3 m |
| T2 | A drag on the right changes yaw |
| T3 | A tap on the screen point of a caddie charge spot places a charge within 0.75 m of it |
| T4 | A tap on a club selects it |
| T5 | The Fire button fires; holding Slow motion brings the time scale under 0.5 |
| T6 | Map opens and closes; Menu opens the pause card |
| T7 | No console errors |
| T8 | The result card's main button is on screen without scrolling, and a tap on it moves on |
| L1 | No two visible HUD boxes overlap by more than 4 px² in the travel, placed and slow-motion states |

`tools/scratch/scroll-check.mjs` adds S1: a finger drag scrolls the How to play
card, and its Back button stays on screen.

**Results on the final build** (emulated devices, headless Chromium, software GL):

| Profile | Viewport | T1 moved | T2 Δyaw | T3 offset | T4–T6 | T5 slow | T8 | L1 overlaps | Errors |
|---|---|---|---|---|---|---|---|---|---|
| iPhone 13, sideways | 750×342 | 10.19 m | 0.387 | 0.103 m | pass | 0.25 | pass | 0 | 0 |
| iPhone 13, upright | 390×664 | 10.09 m | 0.387 | 0.103 m | pass | 0.25 | pass | 0 | 0 |
| Pixel 7, sideways | 863×360 | 10.15 m | 0.387 | 0.103 m | pass | 0.25 | pass | 0 | 0 |

Notes on the results:
* Every profile scores hole 1 at Par 3 through touch.
* S1 passes on four profiles (iPhone 13 and Pixel 7, each upright and sideways): a 250 px drag scrolls the card by 156–235 px, and Back stays on screen.
* Desktop is unchanged:
  * `make game-check` passes 18/18 tests;
  * all 27 hole rows are identical apart from wall-clock fields;
  * every tee and firing camera passes;
  * the timed round is still 471.7 s, 44 strokes, 0 errors.

**How the checks got here.** Earlier runs of the same harness failed, and the
failures are kept on record:
* The first version of L1 found the objective over the hole panel in
  sideways mode.
* In upright mode it found the hole panel over the Menu row, the clubs over
  Fire, and the rotate banner over Undo.
* T8 found the result card's Next button below the fold.
* T3 failed on the Pixel 7 profile, and then on the iPhone 13 sideways profile
  too, once the harness waited for real event timing. That failure exposed
  the tap-timing bug above.
* Before the harness sent explicit event times, its taps arrived about 1 s
  long. Passes from that period were luck of frame timing, and do not count
  as evidence.

**Not verified.** No real phone has run this; no device is attached to this
session.
* Safari's own gestures, notch safe areas and real GPU frame times are
  unmeasured.
* The emulated frame times here are software rendering, and say nothing
  about a phone.
* After a round on a phone, **Copy round** records that phone's GPU string,
  frame-time histogram and round length. That is the first real
  measurement available.

### Round records saved to the artifact

A real round's length and a real device's frame times are the two numbers
this project still cannot measure, so the published game saves its round
record to the artifact's own database. The record is the same as **Copy
round**, plus:
* the round id and start time;
* the wall time since Play the course, with pauses included;
* the device's touch flag, viewport and pixel ratio.

The record is saved:
* at every hole result;
* at the finish;
* on quitting to the title, so a partial round still records how far it got.

| Item | Value |
|---|---|
| Module | `src/game/roundsync.ts` |
| Collection | `rounds/<id>` |
| Read and write | admin rules: the owner and editors only |
| Where it works | only inside the Claude artifact viewer, which provides `window.claude.use('db')` |
| Elsewhere | a local file or the test harness does nothing |
| Off switch | a box in the pause menu, which says what is saved; the setting is kept between visits |

**Checks** (`tools/scratch/sync-check.mjs`), against a fake `db` built to the
documented `doc(path).set(value)` API:

| Check | Result |
|---|---|
| D2 | Hole 1, played through frames, saves once at its result (1 write) |
| D2, switch off | Hole 2 saves nothing (still 1) |
| D2, switch back on | Saves again (2) |
| Quitting | Saved the partial round: 2 holes played |
| D1 | A full bot round ends with a record in phase `finished`: 18 holes, totals summing to 44, about 2 KB |
| D3 | 0 errors |

The bot does not advance the per-frame course clock, so D1's round time is 0
on both sides. That part of the check is vacuous. A human round fills it in.

**Not verified:** the real viewer's database. The viewer check here has WebGL
switched off, so the game stops at renderer creation and the save path never
runs. The database is declared and readable (it is empty). The first real
round is the end-to-end test.
