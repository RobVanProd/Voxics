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
- **Ramming:** a fast hit carves untagged scenery with a small blast.
- **Course property:** during the course, hole targets and protected
  buildings are never carved by a vehicle.

## The course

| Hole | Name | District | Par | Green |
|---|---|---|---|---|
| 1 | The Boathouse | Saltmouth Harbour | 3 | Harbour water |
| 2 | The Signal Tower | The Stack | 2 | Open water |
| 3 | The Water Tower | Kirkvell | 3 | Walled east paddock |
| 4 | The Radar Mast | Gull Point | 2 | Below the north cliffs |
| 5 | The Windmill | Hollin Meadows | 3 | North meadow |
| 6 | The Smokestack | The Works | 2 | North haul yard and shore |
| 7 | The Conveyor | Quarry | 3 | Quarry floor |
| 8 | Hotel Coral | Coral Strand | 3 | Its own footprint |
| 9 | The Harbour Crane | Saltmouth Harbour | 2 | Harbour water |

Course par is 23. `T` skips travel to the next tee.

### Round length: what is measured and what is not

A **timed course bot** (`__vx.timedRound()`, `game/src/game/bot.ts`) plays the
nine holes through the live course state machine in game time.

- **How it moves.** It drives the real `Player` controller along A* routes
  over a layered walk grid at voxel resolution. The grid's footprint is the
  same 3×3 columns that `Player.collides` tests.
- **What it plays.** It sprints and plays each hole's first caddie line, with
  no hesitation.
- **To reproduce:** `make game`, then
  `node tools/play.mjs dist/keystone-isle.html <outdir> tools/timed-round.json`
  from `game/`.
- **Result** (2026-12-15):

  | Part of the round | Measured game time |
  |---|---|
  | Travel between tees | 82.6 s |
  | Walking up to charges (7 m reach) | 12.7 s |
  | Firing and settling | 97.6 s |
  | **Total** | **192.8 s** |

  - Navigation: 0 route failures and 1 re-plan.
  - Two navigation assists, both on the hole-9 leg against debris bodies,
    which the voxel walk grid does not see.
  - All nine holes at par or better.

Adding published Keystroke-Level Model times for the human steps:

- **Operators:** M = 1.35 s mental preparation, P = 1.1 s point, K = 0.28 s
  key.
- **Reading:** 230 words per minute, over the actual 247 words of hole intros
  and the result cards.
- **Actions counted:** the decision, aim and click for each of 22 charges.
- **KLM total:** 196.7 s.
- **Player who already knows every answer:** about **6.5 minutes** per round.

**The first-round time is not measured.** For the 15–20 minute target, a
first-time player needs about 57–90 s per hole to find a line, misfire and
replay. This is plausible, but no person has been timed.

The game now measures it: the scorecard and the round-complete card show
per-hole and round wall time, with pauses excluded. The first real round
settles the question.

## Evidence

The headless checks below run the real `Destruction` loop and the same
`score.ts` functions the game uses.

- **Solvability** (`node dist/holes-check.mjs`). Every hole's first caddie
  line scores par. Hole 3's line scores a birdie: 2 strokes on a par 3.
- **In-browser autoplay** (`__vx.autoplay()` in the dev build). It plays the
  same lines through the live course state machine. All nine holes finished:
  22 strokes against par 23, no penalties, every charge inside its hole
  region.
- **Green fractions vary with the RNG history.** Debris and fracture use a
  seeded RNG, and its state depends on everything that happened before. Hole
  6, for example, scored a 74.9% green in the harness and 84.3% in the
  sequential browser run. Both are par.
- **Tee audit** (`node dist/tee-check.mjs`). Every tee is open ground with
  86–100% line of sight to its target.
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
  caddie line is replayed over 10 destruction RNG seeds:
  - holes 1–6, 8 and 9: par or better on 10/10;
  - hole 7: par or better on 9/10.
  - Hole 9's line moved to the crane leg bases after the sweep showed the
    old line at 7/10.
- **Swimming out.** The bot found that a swimmer could not leave the water
  at the harbour quay or the Stack jetty. Space now climbs onto a supported
  spot up to 3.75 m above, with a prompt.
  - Verified with the controller from open water: the jetty from the east,
    and the harbour quay at 3.3 m above the float height.
  - The Stack stairs were walked from jetty to tee in 7.6 s.
- **Render cost.** Per-frame mean draw calls and triangles, measured in
  headless Chromium:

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
  clipboard. Headless SwiftShader gives a median of 316.6 ms, p95
  400.1 ms, 1,146 calls and 793k triangles at High, ratio 1, 1280×720.
  That is a software-renderer floor, not a hardware figure.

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
| Backspace | Replay hole |
| P | Pick up or skip (par + 4) |
| Esc | Menu |
