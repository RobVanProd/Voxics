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

Round length is an estimate, not a timed human playtest. The straight-line
legs from the spawn through the nine tees total 543 m: about 2 minutes on
foot at 4.6 m/s, or 70 s sprinting. Roads and the skiff leg to hole 2 add
some of that back. The rest of a round is reading each structure, walking
up to it (charges reach 7 m), and watching 23+ strokes settle (2.5–16 s
each). We expect 15–25 minutes for a first round; a timed playtest would
settle it.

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
  - Cause of the slow cases: fragments resting on each other with few
    body-body contacts. This is a known game-grade limitation. The threshold
    is unchanged.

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
| WASD, Shift, Space | Walk, run, jump or swim |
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
