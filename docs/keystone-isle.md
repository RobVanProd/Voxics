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
Hole 15 is still under its 50% line in that sequence: see the known
weaknesses.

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
  | Travel between tees | 206.2 s |
  | Walking up to charges and to the truck | 37.5 s |
  | Driving on the ram holes | 67.6 s |
  | Firing and settling | 159.5 s |
  | **Total** | **470.8 s (7.8 min)** |

  - Score: 46 against par 45. Hole 3 is a birdie; holes 7 and 15 are
    bogeys. Both are explained under known weaknesses.
  - Navigation: 0 route failures, 10 re-plans and 7 navigation assists.
    Assists are counted teleports along the route, after 3 s stuck against
    debris bodies the walk grid does not see.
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

**A player who already knows every answer takes about 918.7 s, or 15.3
minutes, per round.** That is 470.8 s of measured game time plus 447.9 s of
modelled human time.

**The first-round time is not measured.** A first-time player has to find
the lines, misfire and replay, so their round is longer than this floor. No
person has been timed. The game measures it, though: the scorecard and the
round-complete card show per-hole and round wall time, with pauses excluded.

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
  - 16 holes at par or better.
  - Hole 7 was a bogey at 18.7% green.
  - Hole 15 was a bogey at 47.3% green, after the clean-green sweep.
- **Green fractions vary with the RNG history.** Debris and fracture use a
  seeded RNG, and its state depends on everything that happened before. Hole
  6, for example, scored a 74.9% green in the harness and 84.3% in the
  sequential browser run. Both are par.
- **Tee audit** (`node dist/tee-check.mjs`). Every tee is open ground with
  84–100% line of sight to its target. The audit flagged four back-nine
  tees (holes 10, 11, 17 and 18) as standing on their own green. They were
  moved to the audit's off-green spots.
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
  - every hole except 7: par or better on 10/10;
  - hole 7: par or better on 8/10, with min/median green 14.7/96.0%. The
    same min and median as the nine-hole build's 9/10; one borderline seed
    flipped.
  - Hole 9's line moved to the crane leg bases after the sweep showed the
    old line at 7/10.
  - The harness resets each hole. It cannot see one hole's wreckage on
    another's green, which the browser runs can.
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

## Back nine: changes made after measurement

These design changes were made after a run had measured a failure, so each
is listed with the data that prompted it.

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

- **Hole 15 in a full round.** Holes 7 and 15 share the quarry pit. Played
  in sequence, hole 7's wreckage lowers hole 15's green:
  - 57% after hole 7, against 78.5% alone, in one bot pair;
  - one full bot round and one autoplay ended in a bogey, the autoplay at
    47.3% after the clean-green sweep.

  The three-attempt limit for this hole is reached. A next step would be to
  give hole 15 a landing zone hole 7 does not use. It has not been tried.
- **Hole 7.** Par or better on 8/10 seeds in the harness. Both browser
  sequences ended at 18.7% green.
- **Hole 18 finish.** Take the four west piers and the clubroom drops onto
  its west end and rests at about 20°, largely in one piece. The scoring
  counts it as down and 100% on the green; it is not a spectacular
  collapse. A 5 m loggia was tried and reverted: it still came to rest as
  one 5,924-voxel body.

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
