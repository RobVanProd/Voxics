# Voxics PRP-05: a playable multistory collapse
Rob's latest direction supersedes the old research-only stopping point on this new research branch: “I feel we are setting the goal too small. Let's set our end result, the multi story build collapsing as we envisioned. Then have it work and meet that goal. That may force it to find the bigger picture quicker.”

Deliver a single reproducible, interactive, fictional Voxics game scene at whole-building scale. Make a connected building with multiple clearly recognizable stories (start with at least three), player camera and a local in-game edit action. In a matched pair on the same scene, a meaningful edit initiates physics-driven failure across stories and subsequent pieces interact with earlier rubble; a small trim or no-edit control leaves the building standing. Demonstrate a different edit or edit order producing a different credible outcome. No animation or pre-timed failure pretending to be simulation. Use stylized fictional geometry/materials, not real buildings or real demolition guidance. The existing playable/main/default paths and all earlier branches remain unchanged. Game shell and reference scene can be built now to expose actual blockers, without marking any historical gate as passed. Read AGENTS.md and prior evidence; this is a separate end-to-end experiment authorized by Rob, and not an extension or rewrite of previously closed cycles. Apply PRP method: competing hypotheses, measured tests, adapt, save evidence and honest stop criteria. You own the whole outcome and may redesign subsystems if the full scene demonstrates a need. Don't wait for routine permission.

Work from research/prp05-multistory-playable only. Begin with a runnable whole scene and baseline it even if it fails; instrument time by stage and use that scene to pick what to work on. Keep prior rubble/contact/overlap tests as guardrails and prior successful cases as controls, not finish lines. Preserve exact reset/replay and worker-count parity; independent geometry/finite-state checks and original physics pass limits; do not lower thresholds to pass. Qualify repeat-run frame times with whole frame, physics, p50/p95/p99/max, hardware, build, warmup, misses, and discarded world time; keep the existing 4.5 ms historical physics target visible. Report what was verified in headless/CPU software render versus native interactive. First deliver a one-command playable candidate and actual capture if the scene earns it; a replay by itself is not playable. Prior reference link: https://drive.google.com/file/d/1m8jHORQu3eNCgH9dlvNgmlm52XIgMDxq/view?usp=drivesdk. Don't block implementation on Drive access; do not claim reference parity without viewing it.

Use only this Dot cloud checkout; never attach to Rob's computers. Keep working tree/build under the cloud workspace and comfortably below 20 GB. No production changes or force push. Commit and push coherent, checked milestones to research/prp05-multistory-playable only and fetch/read back the exact SHA; if publication access fails, preserve commits and precise blocker. Keep a durable docs/research/prp05-multistory.md ledger from the first runnable baseline. Work through reversible blockers yourself. Test through the entry point Rob will use, and say what you couldn't verify. Continue beyond the first scene until measurable acceptance or a real blocker/exhausted budget; checkpoints aren't stopping points.

## First native baseline: three-story diagnostic

This is a 1,230-voxel connected fictional prefab and a plane in the existing support-graph lab. It is **not** a playable or scale-qualified result. The three stories deliberately reuse independently supported decks to expose what the current graph can and cannot express. No simulation core or default changed.

| Input | Automatic release ticks | First debris-to-debris impulse tick | Retained cells | Loose pieces settled permanently by tick |
| --- | --- | --- | --- | --- |
| One edit | 31 | None | 1,132 | 1 by 79 |
| Matched trim | None | None | 1,229 | No pieces released |
| Three separately entered edits | 31, 49, 67 | 56 | 936 | 3 by 117 |

All 540 ticks replayed byte-for-byte at one and four workers; the replay executable independently reset and reproduced each full trace. The original airborne and trim traces were byte-identical before and after the fixture change. The staged arm's maximum *reported solver residual* was 6.133 mm; this is not an independent overlap measurement. No timing or whole-building qualification yet.

Build with the existing replay and toy-gate flags from [the two-story example](../toy-building.md). Run `python3 tests/test_toy_three_story.py build/checkpoint/voxics_replay examples` or launch the replay with any of the three `examples/toy-three-story*.voxreplay` inputs. The test pins this negative result, not the final acceptance target.

The key gap is visible at scene level: the first edit releases one piece, not a cascade. Three player inputs can demonstrate native falls and interacting debris, but do not satisfy the one-edit result. Next, hook player input and a view up to a live fixed-step world, and exercise a procedurally connected fictional structure whose remaining support state actually changes as each simulated release propagates. Compare a matched trim and stronger hold under the same camera/input harness before using the full scene to prioritize timing work.

## Whole-scene collision baseline

The next scene is an original four-level, 4 × 2 bay fictional kit. Each of its
124 intact members has a Voxics BrickMap (264,624 cells in total at 0.1 m).
This is the branch's first full-size workload. The previous three-story
control still passes, including its negative result. The 57 CMake checks on
`c2af016` also passed locally.

Two costing hypotheses were that loading the collision fields once would
suffice, or that ongoing witness searches would dominate. Using the unmodified
four-substep World and four total workers, cold map generation took 59–66 ms
and reference field preparation took 35.0–36.9 s. With only one room's
members dynamic, [eight steps](../../reports/prp05/stock-room.csv) cost
5.36–11.37 ms each. With all original pieces dynamic, [five steps](../../reports/prp05/stock-assembly.csv)
cost 141.96–213.70 ms each and narrowphase alone cost 136.62–204.67 ms.
These short stationary-start workloads are diagnostics only. They do not
trigger structural failure or measure a rendered frame.

```sh
cmake -S . -B build/checkpoint -DCMAKE_BUILD_TYPE=Release
cmake --build build/checkpoint --target voxics --parallel 2
c++ -Iinclude -std=c++20 -pthread -O3 -DNDEBUG -ffp-contract=off \
    reports/prp05/stock_scene.cpp src/lab/collapse/building.cpp \
    build/checkpoint/libvoxics.a -o build/stock_scene
./build/stock_scene
./build/stock_scene 5
```

The opt-in scene will exploit the exact tiling of its fixed fragment library.
A transformed run represents only occupied cells. Multi-run members, including
window reveals and fracture steps, retain their concavities. The existing
general SDF engine and historical benchmark stay separate. In particular, a
timing result for this restricted kit cannot qualify the 216-piece gate.

## Native structural and collision checkpoint

Run `make -j2 collapse-check` or configure CMake with
`-DVOXICS_LAB_COLLAPSE=ON` to build the opt-in lab. The stock targets still
use the same World. All original Make tests, 57 existing research CTests,
the earlier three-story diagnostic and 10 Python assessment tests passed.

The four stories share a grounded spring graph. Unit weights come from the
intact Voxics brickmaps. Each link carries a signed reaction. An edit changes
the matrix, overloaded links accumulate damage in proportion to excess
load, and disconnected members enter rigid motion. There is no list of
release times or destination poses. Opposite impulses on the two remnants
of a crushed joint draw on the link's elastic energy. High-speed impacts
can fracture loose or retained members. Cell counts include crushed
material sent to visual debris. Those fine chips do not carry load.

The first four-substep trial moved all floors but a single supporting edge
swapped endpoints under load. Peak solver overlap was 55.58 mm and 169 of
176 pieces were still awake after nine seconds. Increasing iterations or
substeps alone gave 24.13–155.12 mm peaks or a motion-budget abort. Clipping
the nearly parallel support faces, retaining more compound floor witnesses
and solving coupled split displacements brought four front trials below the
25 mm solver limit but left late rolling. A 20 mm rolling contact radius
and six substeps gave 17.14 mm independently measured maximum moving overlap
on the left pier, with sleep only at tick 534. Varying friction alone did
not reliably fix both overlap and settling.

The next experiment integrates free rotation at the midpoint and chooses
4/6/8/10 substeps **from surface speed**, on fixed 60 Hz boundaries. The
contact impulses rescale with substep duration. Each discovery uses exact
oriented occupied runs, clips against real faces and retains at most eight
witnesses per pair. The material has a 0.62 Coulomb coefficient, zero
restitution and rolling resistance limited by normal impulse × 35 mm.
Every loose member of a supported island must stay below 0.05 m/s and
0.05 rad/s (including split correction rates), with at most 3 mm discovery
overlap, for 24 ticks before the island sleeps. No air drag or forced rest.

| One local input | Final loose | Last moving tick | Moving / retained / ground / solver peaks (mm) | First strike on earlier rubble |
|---|---:|---:|---:|---:|
| Pier | 175 | 432 | 9.523 / 0.900 / 15.986 / 24.200 | 74 |
| Upper bay | 6 | 281 | 0.288 / 0.524 / 1.494 / 1.505 | none |
| Corner | 170 | 398 | 16.344 / 0.094 / 9.999 / 22.943 | 52 |
| Trim or no action | 0 | none | no loose pieces | none |

Every 540-step trace above with loose parts matches after reset and at one
and four workers. The independent test checks the occupied-cell partition,
six-connectivity, finiteness, material accounting, floor corners and voxel
SAT at moving tick boundaries. Static poses need no repeat SAT scan. The
solver peak covers discovery at substeps. These samples are not a proof
of continuous collision safety. The original assertion that the *first*
cross-story contact must occur after step 1 was wrong for a direct cut
through a deck with a member resting on it. The stronger check now counts
only a subsequent strike between different stories with one member having
touched ground, one still airborne, closing speed over 1.25 m/s and a
normal impulse above 0.25 times the smaller mass.

This is a scalar game load model on a modular kit, without arbitrary
fracture surfaces or a full elastic continuum. The primary pier and corner
run reached persistent sleep within 8 s. In a separate survey of all eight
lowest pier choices only **two of eight** reached full sleep by 8 s, all by
10.37 s. The whole-assembly result is sensitive to the edit, and this
checkpoint does not qualify every possible input or the older 4.5 ms gate.

## Playable Yard 04

Run `make -j2 play` from the repository root with SDL2 development files.
The Linux build uses `sdl2-config`. CMake can discover an installed
`SDL2::SDL2` config target. The headless `make -j2 collapse-bench` needs
only the C++20 toolchain. The desktop executable uses the same software
renderer and presents its pixels to an SDL window. The main thread handles
input and draws the previous complete snapshot while a simulation thread
writes the next one. It joins once per produced frame. On slower machines
the game retains its accumulated simulation debt and catches up in batches.

The dockside scene is original. The linked reference was viewed to compare
floor readability, partial versus total failure and rubble density. This
experiment uses larger modular members and a separate layer for decorative
shards. Each concrete member owns an authored rest-space mesh. Glass and
lightweight infill break on impact. Dust, glass, aggregate and the synthesized
sound are event driven. They carry no collision impulse. Exterior art can
extend beyond solid cells and can visually intersect the ground or other
skins. The harbor, barriers, distant cranes and water are scenery outside
the playable target area. The physical floor is an infinite plane.

A mouse ray intersects the current visible surface mesh. A painted access
plate selects the corresponding fixed joint. The numbered keys reset and
pass one existing member identifier through exactly the same input code.
The recorded tape stores identifiers and tick boundaries. An edit during
replay branches the tape. R clears the world, tape and particle state.
The height score compares current and intact mass-weighted elevations of
surviving solids. The zone score uses loose mass with centers in the
10.1 × 6.0 m half-extents. Players may keep cutting after settlement.

### Contact checks beyond the four shortcuts

At the first native checkpoint, a quick pass over 124 individual cuts and
40 multi-input sequences found two single and three repeated cases with
discovery overlap over 25 mm. The worst was 47.615 mm. Adding friction
iterations globally still reached 38.329 mm in the worst sequence. Extra
normal iterations alone left 26–28 mm in two difficult cases. High rolling
torques applied after all velocity constraints could reintroduce substantial
closing velocity. The revised solver applies bounded rolling and spin
resistance two iterations before the end of the eight velocity passes.
The moment limits use the current normal impulse times 40 and 20 mm,
respectively, plus an energy-minimizing bound. For a still-growing predicted
overlap over 20 mm, a local refinement solves extra nonnegative normal
impulses on the existing witnesses for the pair and one ring of neighbors.
Only 25 substeps in the entire audited corpus needed refinement. No second
geometry pass, change to the 25 mm check or early sleep.

A one-ulp rotation library difference between native and Wasm changed
the first browser pile from 172 to 170 bodies. The opt-in substep now
evaluates the exponential map with a bounded polynomial in a fixed order.
The component test compares 10,001 rotations with the original library.

| Current preset | Released / fractures | Last moving tick | Asleep at 8 s | Independent moving / retained / floor, solver peak (mm) | First later rubble strike |
|---|---:|---:|---:|---|---:|
| Pier | 124 / 48 | 466 | 172/172 | 12.549 / 0.024 / 7.787, 13.000 | 91 |
| Upper bay | 5 / 1 | 183 | 6/6 | 1.548 / 0.269 / 0.007, 1.548 | none |
| Corner | 124 / 47 | 446 | 171/171 | 4.600 / 0.179 / 10.745, 18.546 | 52 |
| Trim or none | 0 / 0 | none | no loose parts | no moving pairs | none |

[Native results](../../reports/prp05/physics-verified.txt) include exact
one/four-worker and reset replay. `make yard-check` also tests actual plate
picking, all visible mesh transforms, branching input, odd screen dimensions,
camera extremes and image equality with one and four render workers.
A separate X11 test in Xvfb drove the SDL window with mouse and keyboard
events, including the plate at (643, 541) at 1280 × 720. It checked the load
view, partial failure, pause, reset, orbit, full failure, replay and quit.
This verifies virtual window input and presentation, without a physical
monitor, display scanout timing or a test on Rob's hardware.

### Complete edit survey

Build `make build/edit_survey`, then run

```sh
./build/edit_survey --geometry > survey.csv
./build/edit_survey --geometry --range 290 291 --follow > follow.csv
```

The [18-second audit](../../reports/prp05/edit-survey.csv) covers all
124 original members plus 40 deterministic tapes that choose live pieces
over a four-second input window. Full motion, mass accounting and the
independent voxel oracle were observed at moving tick boundaries.
371,623,200 voxel tests yielded maxima of 19.005 mm moving, 4.141 mm
retained and 20.909 mm floor. Peak substep discovery was 21.645 mm and
maximum surface travel 0.1352 m. All 164 cases passed those geometry checks.
Six individual and seven multi-edit cases still had motion eight seconds
after the input window. An earlier quick survey stopped on apparent rest
and missed late failures in two multi-edit cases.

The strict 18-second all-asleep diagnostic **returns 1** for the complete
survey. Case 290 had 149 of 150 asleep, with the final part quiet for
14 of the required 24 ticks. The [60-second follow-up](../../reports/prp05/late-follow.csv)
on this case recorded the last moving tick at 1,090. All 150 were then
asleep through tick 3,600. Earlier in this same run, all 19 loose pieces
were asleep at tick 300 while an overstressed joint continued accumulating
damage. Its later release grew the pile to 150 bodies. The game now
withholds the settled state until overloads are gone, and the test suite
explicitly replays that quiet interval. No threshold was changed.

## Offline player and art pipeline

[Build and usage](../yard-art.md) · [test receipts](../../reports/prp05/web-checks.txt)

The single-file web player embeds the C++ engine, UI, shaders, sound
generator and two local worker entry paths. One worker owns the physics
state, the tape and recording. An accelerated WebGL 2 view draws the rest
meshes by instancing faces with each piece's current pose. Software-only
machines use a second worker with the native rasterizer. Only immutable
pose and effect buffers cross to that renderer. View delivery is bounded
during stalls. The simulation never depends on the view's reduced precision.

Emscripten 4.0.23, GCC 14.2 and Chromium 156 on x86-64 Linux were used here.
All five 540-tick sequences matched native 64-bit physical hashes in the
WebAssembly build and on replay. The default Make tests and all 60 enabled
CMake tests passed. In an isolated browser, a real mouse click selected
piece 45. Pause, step, view changes, slow motion, replay, three kinds of
GLB download, reset, the short controls and a portrait layout passed.
The automated test supplied the complete HTML contents to Chromium. The
managed browser blocked direct file navigation. No network dependency,
physical GPU measurement or double-click test on a user's PC is claimed.
The multi-pass WebGL path ran a shorter UI test with software emulation.

The native and web GLB writer preserves independent piece origins, rotations,
family IDs, voxel counts and local centers of mass. Replacing an original
with children, or shedding infill, uses stepped visibility. The Khronos
glTF validator 2.0.0-dev.3.10 reported zero errors, warnings, hints and
infos on native intact, animated and harbor files and the three browser
downloads. A real import into Blender 4.3.2 matched all 95,053 visible
poses of the 601-sample native export and the packaged Blender scene.
A second import matched the 87,613 visible poses common to the browser
replay and the native run after its one-second lead-in. Maximum position
and quaternion component-vector errors were 6.60e-7 m and 4.82e-8.

### First whole-frame timings

[All summaries](../../reports/prp05/frames/initial.txt) and adjacent
gzip CSVs cover the initial desktop build at `3ec31e1` (`stable`) and the
next rasterizer (`raster`). The cloud machine exposes a virtual Xeon
Platinum 8573C with five logical processors and a four-core CPU quota.
GCC 14.2, GNU Make defaults (`-O3 -DNDEBUG -ffp-contract=off`), SDL
2.32.4, X11 in Xvfb and dummy audio were used. Reproduce each run with

```sh
make -j2 build/voxics_collapse
SDL_AUDIODRIVER=dummy xvfb-run -a -s '-screen 0 1600x1000x24 -nolisten tcp' \
  ./build/voxics_collapse --bench --window --scenario pier --csv run.csv
```

These are uncapped 1280 × 720 window presentations with three rendering
workers including the caller, one simulation thread, 60 intact warm-up
frames and a reset before 600 timed steps. The preset enters at boundary
30. Each frame includes event polling, a full step, rendering, presentation,
audio and the join. Per-stage times overlap. The display contains the
previous completed state. No discarded ticks. Filter `awake > 0` for
the 466 moving samples in each run. Timing excludes CSV writing, and
no recording or hashing runs in these measurements.

A convex polygon's two edge chains can be paired once for their common
scanlines. The new path matched every pixel of the original during a
400-frame comparison at 853 × 481 and 1280 × 720. It also shares the
procedural tiles across view sizes. A Wasm SIMD build produced identical
hashes but did not give a consistent speedup, so it was left out.

Initial moving throughput was 104.0–117.2 frames/s with 14 of 1,398 frames
over 16.67 ms. The second set reached 107.7–114.8 frames/s with 30 misses.
Its slowest moving frame took 100.15 ms, including 89.56 ms for the sun
pass. Another run had a 50.99 ms SDL presentation. Average throughput is
above 60. A hard frame limit and the historical 4.5 ms physics target both
remain unmet. The virtual display measures submission, without scanout.

The initial software browser run measured with `--runs 3` at a 1280 × 720
viewport delivered 59.41, 48.02 and 57.77 moving canvas updates per second.
The cloud system has no hardware GPU. The first active view was 768 × 432.
Adaptive resolution continued across resets and fell as low as 384 × 216.
The lowest-throughput run had 32.6 ms P95 software draws and 16.2 ms P95
per-tick physics as observed by the worker. See the three `web-*.csv.gz`
files for actual sizes, display timestamps and tick numbers. The CPU
fallback works but did not reach 60 across the three plays.

## Tracked camera and repeat-run measurements

The original fixed framing obscured the front of the rubble with the
toolbar. A vertical lens shift now follows the measured loss of mass height.
The eye stays put. The camera uses the same off-axis projection for picking,
shadow lookup, terrain and particle placement. V fixes the framing. C moves
to the close-up and F restores the original tracking view.

Continuous rotation invalidates the cached background. The first moving
orbit run averaged 64.27 frames/s with 70 misses. Reusing sky samples
and clipping the apron against each row before filling constant runs of
water gave an exact pixel match on 260 moving views. The next two tests
diverged sharply at 44.75 and 78.34 frames/s. The first also had a 34.28 ms
P95 physics time. [Trial summaries](../../reports/prp05/frames/orbit-trials.txt)
and their raw CSVs include that slow run.

The repeat runner includes CPU counters for context, not for subtracting
time from a frame. Linux VM steal time is the fraction of all virtual CPU
ticks withheld by the hypervisor during the invocation, including setup
and teardown. It cannot assign any particular stall to the host. The
three sets below have the same binary SHA-256, starting from `aa4cf75`
with the camera, renderer and timing changes in this checkpoint. Hardware,
compiler, resolution, audio and warm-up match the first desktop runs.
Each test advances the pier scenario for 600 fixed steps, 466 with moving
pieces. The pointer test casts a fresh ray through the surface mesh every
frame and uses the actual picked ID for the edit. The orbit test moves the
camera for all 600 frames. The edit in that test uses the preset.

| Series | Moving work throughput (frames/s) | P95 frame (ms) | P99 frame (ms) | Moving frames over 16.67 ms out of 466 |
|---|---|---|---|---|
| [Pointer](../../reports/prp05/frames/pointer/summary.json) | 114.01 / 124.41 / 131.17 | 11.83 / 9.32 / 9.24 | 18.98 / 11.65 / 11.41 | 6 / 0 / 0 |
| [Orbit](../../reports/prp05/frames/orbit/summary.json) | 83.21 / 76.79 / 69.00 | 14.46 / 16.05 / 18.72 | 25.82 / 39.47 / 23.97 | 12 / 18 / 63 |
| [Paced pointer](../../reports/prp05/frames/paced/summary.json) | 108.39 / 95.52 / 99.83 | 11.13 / 15.58 / 16.39 | 15.92 / 37.31 / 25.60 | 4 / 22 / 22 |

Pacing targets 60. Each paced run submitted 600 frames in 10.0001 seconds
with zero discarded ticks. 18, 71 and 48 submissions missed their absolute
deadlines including accumulated delay. The table uses frame work only.
The JSON includes p50, p95, p99, worst frame, submission intervals,
physics with the original 4.5 ms limit, counters and binary hashes. The
gzip CSVs are per tick. This supports a 60 Hz real-time game on the tested
desktop path with occasional hitches. It does not establish a guaranteed
16.67 ms ceiling or qualify any previous physics gate.

```sh
make -j2 build/voxics_collapse
python3 scripts/bench_yard.py build/follow --xvfb --motion pointer
python3 scripts/bench_yard.py build/orbit --xvfb --motion orbit
python3 scripts/bench_yard.py build/paced --xvfb --motion pointer --paced
python3 tests/test_yard_desktop.py --out build/window-test
```

Use `--window` instead of `--xvfb` on a native desktop. Omit both for
`build/collapse_bench` without presentation. The optional window input
test starts its own Xvfb display and requires Python Xlib, Pillow and xauth.

The Windows x64 cross-build uses MinGW-w64 GCC 14 POSIX and the SDL2
2.32.4 MinGW development archive. With the same compiler arithmetic
settings, its 540 hashes per preset matched Linux for all five presets.
The isolated SDL input check also passed under Wine 10.0. This exercises
the Windows executable through a compatibility layer. Native Windows
hardware, drivers and sound playback through speakers remain untested.

## Replacing meshes in the live game

The mesh attachment API first had two consumers, the built-in facade and
the GLB exporter. That left a gap for someone bringing their own work
back from an editor. The browser and SDL game now load an OBJ onto piece
IDs, including separate infill and fracture descendants, while keeping
the current physical state and input tape. The same triangles drive
drawing, shadow casting where enabled, mouse selection and GLB export.
Only visual art and selection change. See the
[Blender and OBJ guide](../yard-art.md#put-your-changes-back-into-the-game).

Two import trials addressed different failure modes. A single red triangle
allowed a ray and pixel test on each side of the diagonal of its bounding
parallelogram. Reimporting the entire Blender scene exposed discontinuities
on the shutters and joint markings. Keeping the per-corner UVs fixed the
triangular pattern. All 14 images in the Blender file are packed. Its
embedded exporter uses evaluated local vertices even when the animated
object is hidden or moving.

| Native picked input, 600 ticks at 1280 × 720 | Parts with imported art | Imported triangles | Final state hash |
|---|---:|---:|---:|
| Original | 0 | 0 | 1682030754925061412 |
| Blue cladding and fan units | 26 | 2,164 | 1682030754925061412 |
| All parts seen in the Blender pier take | 220 | 13,600 | 1682030754925061412 |

All 600 physical hashes, contact counts, overlaps, rubble hits and scores
matched throughout. The Linux SDL window accepted a real Xdnd file drop,
rejected an invalid replacement without changing the picture and restored
the original on O. The Windows executable passed the ordinary input test
under Wine. That check excludes native Windows shell file drops.
Chromium's CPU path and emulated WebGL 2 loaded and restored custom meshes
while paused on the second tick. A malformed OBJ preserved the prior GLB
byte for byte. The browser also saved the complete animation with the
blue cladding added after settlement. Khronos glTF Validator
2.0.0-dev.3.10 reported zero errors and warnings for both versions.

```sh
python3 scripts/yard_blue.py build/Yard-Blue.obj
python3 tests/test_yard_art.py --blend build/Yard-04.blend
python3 tests/test_yard_desktop.py --drop build/Yard-Blue.obj
make web yard-parity
python3 tests/test_yard_web.py --out build/web-test
python3 tests/test_yard_web.py --renderer gpu
```

[Verification output](../../reports/prp05/mesh-checks.txt) includes all
five 540-tick native vs WebAssembly comparisons and replays with the new
meshes. Importing that blue animation in Blender matched 87,613 visible
poses. The ordinary Make suite, both Yard checks and all 60 configured
CTest cases passed.

## Full HD rendering investigation

On `d37b447` at 1920 × 1080, the three tracked
[pointer runs](../../reports/prp05/frames/hd-before/pointer/summary.json)
averaged 60.81, 65.48 and 66.96 frames/s during motion. A continuous
[orbit](../../reports/prp05/frames/hd-before/orbit/summary.json)
fell to 35.26, 35.29 and 41.38. The rest of the protocol matches the
earlier native window test. All 466 moving frames missed the budget in
each orbit. In one profile over 250 measured ticks plus warm-up, the
original shadow loop used 3.83 seconds of combined thread CPU time.
The background cost even more when it had to be redrawn every frame.

[Development trials](../../reports/prp05/frames/optimization.csv) used
the same three render threads unless marked 4, always with one simulation
thread. Each row is a single Xvfb window invocation. Timings are ms,
including the median projection, paint and presentation columns. The
labels identify successive changes to the display only.

- **sky** batches shadow map reads, bounds dust compositing, reuses
  repeated water samples and bakes the apron color lookup. Four render
  threads produced one fast orbit and one poor fixed view. The fast
  shadow loop used 0.92–0.96 s of thread CPU on the profiling workload.
- **direct**, **directr**, **directs** use a compatible SDL surface
  directly and only compute visible scenery during camera motion. On the
  first orbit the median presentation cost dropped from 2.93 to 1.43 ms.
  The three orbits still varied from 53.54 to 71.91 frames/s.
- **contact** batches the screen-space ambient shading taps.
- **span** batches longer textured spans after depth testing. The vector
  path uses an x86-64 runtime AVX2 check and has a portable fallback.
  None of these changes reduces resolution, material detail or physics work.

The last trial matched the unmodified `d37b447` pixels with the HUD off
for 600 frames of a 1920 × 1080 orbit, 540 of a 961 × 543 corner orbit
with the blue OBJ and 355 at 1280 × 720 with Blender artwork and pointer
picking. The normal test now also compares the portable and automatic
paths with one and four render workers, direct storage canaries, orbit
changes, off-axis views and a view held still after a move.

The [recording command](../yard-art.md#record-game-footage) starts a
fresh world per shot. It uses the same game drawing, picking highlight,
event audio and preset input path. The four-shot video has 1,578 actual
snapshots and 26.3 s of 48 kHz mono audio at the same timestamps.
It is encoded offline and supplies no frame-time evidence.

The Make tests, the two lab checks, 60 configured release CTests and
five native vs WebAssembly traces with custom mesh replays passed. GCC
14.2 and Clang 22 compiled the desktop renderer. AddressSanitizer and
UndefinedBehaviorSanitizer passed the two lab tests plus an odd-size
216-frame blue orbit and a complete GLB export. That export matched the
release GLB byte for byte. The Linux and Wine desktop input tests passed.

### Whole-window results at `9f18fdc`

Same host, 60 warm-up frames, 600 measured, 466 moving, three rendering
threads and one simulation thread. Each series used the same GCC 14.2
Make release executable in SDL2/X11 under Xvfb with dummy audio.
Only the final series used a different OBJ. Every invocation checked in
the raw data used the direct AVX2 path. The throughput column counts
active frames divided by their total work time. Each miss is one moving
frame over 16.67 ms. Follow the links for the complete frame and physics
distributions, binary hash, machine counters and individual compressed CSVs.

| View | Moving work rate (frames/s) | Frame P95 (ms) | Frame P99 (ms) | Moving misses |
|---|---|---|---|---|
| [720p picking](../../reports/prp05/frames/direct/720-pointer/summary.json) | 157.2 / 139.82 / 157.59 | 8.96 / 9.5 / 8.85 | 12.76 / 12.25 / 13.5 | 2 / 2 / 2 |
| [720p orbit](../../reports/prp05/frames/direct/720-orbit/summary.json) | 125.01 / 132.1 / 123.45 | 10.44 / 10.08 / 10.45 | 18.74 / 13.33 / 17.74 | 5 / 3 / 5 |
| [1080p picking](../../reports/prp05/frames/direct/1080-pointer/summary.json) | 102.85 / 92.92 / 112.46 | 12.29 / 18.57 / 11.53 | 15.31 / 24.36 / 26.73 | 4 / 36 / 8 |
| [1080p orbit](../../reports/prp05/frames/direct/1080-orbit/summary.json) | 81.8 / 73.07 / 76.69 | 15.94 / 16.93 / 15.92 | 27.56 / 21.1 / 20.92 | 19 / 28 / 10 |
| [1080p paced picking](../../reports/prp05/frames/direct/1080-paced/summary.json) | 84.6 / 84.5 / 93.09 | 13.93 / 24.95 / 13.87 | 18.16 / 29.33 / 17.25 | 7 / 82 / 7 |
| [1080p blue picking](../../reports/prp05/frames/direct/1080-blue/summary.json) | 88.67 / 91.36 / 75.25 | 16.41 / 16.87 / 22.55 | 25.63 / 22.62 / 37.54 | 23 / 27 / 52 |

The three paced runs each submitted 600 frames in 10.0001 s. Accumulated
delay made 31, 177 and 12 submissions late against the absolute deadline.
No simulation ticks were discarded. These results exceed 60 frames/s on
average at both resolutions, including continuous camera movement. There
are late frames, including a 125.30 ms worst full-frame stall on the first
1080p orbit. The 4.5 ms physics limit still fails. The desktop figures do
not measure a physical monitor, hardware GPU, browser or native Windows.
The blue trial used the 26-part sample at this measured commit.

## Keeping artwork through a fracture

A parent-only OBJ used to disappear at fracture, exposing the stock
children. Requiring an artist to pre-cut every variation made rapid
iteration difficult. The kit already specifies the two exact occupied
runs on each side of a stepped break. Use those boundaries once at import
to clip the artist's surface and interpolate its UVs, including overhangs.
An explicit child body or infill wins independently. Solid replacements
get core faces at the physical boundary. Detail layers retain the underlying
skin. The runtime swaps existing mesh IDs and does no clipping on impact.

The ceiling is 65,536 input triangles plus 131,072 clipped triangles and
three core quads per solid replacement child. A rejected import leaves
the prior art intact. This uses this kit's stepped slab and crushed pier
pattern. A hollow or much wider custom mesh can require artist-made
interiors. No material, strength, mass, contact or collision data changes.

**Checks**

* `test_yard` paints each of the 64 parent members. Across all 128 children
  it checks area, containment, source UV coordinates, exposed core coverage
  and precedence for an authored child.
* The blue example now covers 34 pieces. Press **Z** to view the new roof
  and **F** to return. The first overhead check found that equipment
  occluded two numbers and that quads without explicit UVs had a diagonal
  texture seam. The revised placement and shared quad UV chart address both.
* Chromium's CPU path exports the painted clip and verifies extra geometry
  on both children of every roof slab broken by the pier input. The
  WebGL 2 smoke test runs the same import and overhead controls on software
  GL. Both the stock and painted clips have zero Khronos validator errors,
  warnings, hints or info messages. Blender 4.3.2 matches all 87,613
  visible poses in the first 541 samples of the painted clip and 95,053 poses of the
  601-sample supplied project. Maximum position error is 0.000000660 m,
  maximum quaternion component error 0.000000049.
* Native SDL2 tests exercise drag-and-drop, the overhead view and restoring
  art. Windows x64 under Wine and Linux match all 2,700 ticks over five
  inputs. `make test`, `collapse-check`, `yard-check` and all 60 opt-in
  CTest cases pass. The previous timing series remains labeled with its
  measured version and original OBJ.
* `make yard-parity` matches Linux and the wasm module on the original and
  reskinned input tapes. A pointer applied to the original kit, 34-piece
  sample and 220-piece Blender round trip gives identical hashes at all
  600 ticks. [Test outputs](../../reports/prp05/mesh-checks.txt).
* [The three game frames](../assets/yard-04.jpg) in the README are center
  crops of frames 28, 164 and 579 (zero-based) in the pier take of
  `scripts/capture_yard.py --reel --width 3840 --crf 18`. The capture
  has 1,578 frames with 48 kHz audio, 26.30 seconds at 1920 × 1080,
  60 frames/s. Recording waits for the encoder, so use the separate
  live-window reports for performance.

## Replayable cut plans

To test whether timing alone matters, use the same two IDs and the same
initial scene, changing only the tick of the second input. The [.yard
format](../yard-art.md#save-and-edit-a-cut-plan) holds an ordered list of
60 Hz inputs. A file cannot specify movement, impulse, failure, sleep or
score. The player starts from reset and runs the same integration as a
mouse cut. Manually editing during replay branches the plan. An unavailable
piece counts as missed. Invalid files leave both the pile and tape intact.

[Full check results](../../reports/prp05/plan-survey.csv) include the
independent oriented voxel observer, solver limits, maximum surface travel
and all 1,080 ticks per case with one and four workers. The binary exits 1
for this pair because the second plan fails the 8-second sleep check.
That check is relative to the **last input**.

| Second input | Rubble strikes | Height drop | Inside | Last moving tick | Awake at +8 s | Peak moving / retained / floor / solver (mm) |
|---|---|---|---|---|---|---|
| [90](../../examples/yard/Interval-90.yard) | 198 | 80.55% | 83.30% | 536 | 0/170 | 6.435 / 0.269 / 5.814 / 11.100 |
| [180](../../examples/yard/Interval-180.yard) | 156 | 80.52% | 77.62% | 697 | 165/170 | 8.136 / 0.269 / 6.425 / 10.854 |

Both runs release all four stories, produce 46 fractured members and
settle all 170 bodies. Only the first meets the game objective. Two of
six exploratory intervals (180 and 240) produced the same pile and the
same final hash once the upper bay had settled. The time difference alone
does not guarantee different outcomes.

```sh
make -j2 build/plan_survey build/yard_export build/collapse_bench
./build/plan_survey examples/yard/Interval-90.yard examples/yard/Interval-180.yard
python3 scripts/yard_blue.py build/Yard-Blue.obj
./build/yard_export build/interval.glb examples/yard/Interval-90.yard --frames 780 --skin build/Yard-Blue.obj
python3 scripts/capture_yard.py build/interval.mp4 --plan examples/yard/Interval-90.yard --frames 780 --left --skin build/Yard-Blue.obj
```

### Cross-platform checks

* Both supplied blue-skin plans match between Windows x64 under Wine and
  Linux for all 780 ticks per plan. Final hashes are 10588924528222589195
  and 8625762262571984671 at tick 780. The survey CSV hashes correspond
  to its longer window. Interactive keyboard tests verify two saves in
  separate files. Linux also exercises Xdnd plan import and failed import.
* `make yard-parity` matches all 660 steps of a third plan (second input
  at tick 120), including a failed import followed by resaving the tape.
  The earlier 2,700 native/wasm steps and custom replay are also covered.
* Comparing exported bytes uncovered a visual difference even with identical
  physics and animation. C++ allows different orders of evaluation of the
  random draws for a piece of aggregate or metal. Sequencing the draws
  explicitly retains GCC's original art and gives **identical GLBs** in both
  implementations. The 660-step blue and stock clips are 4,949,700 and
  4,683,264 bytes respectively. Byte comparison is now part of `yard-parity`.
* For the single-cut browser comparison above, 541 samples were the shared
  range with the native CSV. Extending that native plan to the browser's
  last dust tick covers the entire 577-sample take. Blender matches all
  93,805 visible poses with maximum translation error 0.000000660 m and
  maximum quaternion component error 0.000000049. The painted GLB at
  576 ticks is 4,853,724 bytes after sequencing the draws.
* The Windows command-line exporter under Wine and Linux also produce an
  identical 4,768,608-byte file for the blue 90-tick interval and 780
  frames. The Khronos validator reports no issues. Blender 4.3.2 checks
  all 123,818 visible poses with maximum position error 0.000000944 m.
  The full Make suite, both Yard checks and 60/60 CTest cases pass.

## Live cadence and time left for fracture

The measured build at `63470de` could average above 60 on Linux and still
show uneven motion. Two causes were worth separating. One was the cost of
a frame and the other was the number of poses advanced per presentation.
See [the three raw trials](../../reports/prp05/pace) for these diagnostics.
The machine is the same four-CPU-quota Xeon Platinum 8573C VM, GCC 14.2
with `-O3 -DNDEBUG -std=c++20 -ffp-contract=off -pthread`.

* `clock.csv.gz` records the SDL loop under X11/Xvfb at 1280 × 720.
  A trace buffer captured 600 presentations per trial including idle,
  with XTest motion to (643,541) and one mouse click after about 720 ms.
  No warmup exclusion. In the moving window (displayed ticks 1–466),
  rounding elapsed steps down advanced exactly once on 271 and 428 of 466
  frames. Rounding to the nearest step and carrying **all** signed debt
  gave 466 and 454. The longer stall in the latter still incurred a
  six-step catch-up. No fixed step is discarded. This experiment measures
  app cadence, without access to a monitor's scanout.
* `physics.csv.gz` isolates the worker with thread CPU timers at each
  substage. Four runs of Pier then Corner with no warmup, all step hashes
  identical. Over 3,656 ticks with candidate pairs per implementation,
  mean/median/P95/worst CPU ms fell from 3.84/3.68/6.41/18.04
  (baseline) to 3.35/3.23/5.48/14.83 (final2). Reuse result storage,
  batch parallel dispatch and retest the last separating feature before
  the full SAT search. A hint can only reject on a fresh separation.
  Stale-feature tests and the full 164-scene geometry survey, late follow
  and two-plan survey produced the same results.
* `frames.csv.gz` uses 1920 × 1080 CPU output with three draw workers
  overlapping one simulation worker and no SDL presentation. Per trial
  there are 60 warmup frames, reset and 550 consecutive ticks, zero
  discarded. The camera orbits from the left with the blue mesh and
  90-tick interval plan. Each row below pools 536 moving frames from
  each of three shuffled repetitions. Shared-host spikes are included.

| Variant | Whole frame ms median / P95 / P99 / max | Above 16.67 ms | Physics ms median / P95 / P99 / max | Above 4.5 ms |
|---|---|---:|---|---:|
| pre, before pixel changes | 11.08 / 14.70 / 17.94 / 37.58 | 27 | 4.25 / 7.27 / 8.64 / 19.08 | 690 |
| w, water | 10.78 / 14.22 / 17.78 / 58.48 | 22 | 3.26 / 6.98 / 11.63 / 50.26 | 394 |
| m, dust | 9.77 / 12.55 / 18.41 / 107.81 | 20 | 4.21 / 6.90 / 7.77 / 21.38 | 665 |
| wm, both, retained | 9.24 / 11.38 / 15.12 / 28.09 | 15 | 4.18 / 7.00 / 7.77 / 10.88 | 686 |
| wms, also sky | 10.68 / 13.21 / 17.63 / 77.01 | 19 | 3.07 / 4.94 / 7.28 / 64.22 | 203 |

The combined water and dust path reproduced every pixel of 600 orbit
frames at 1920 × 1080 and 780 blue two-cut orbit frames at 961 × 543.
These results leave both the strict per-frame deadline and historical
physics budget unqualified. Neither test changes a frozen gate.

## Reference-driven local damage experiment

The supplied video motivates another workload alongside Yard 04.
[The Mill ledger](prp05-mill.md) follows the first whole scene, failed
separation and moment experiments, native SDL benchmark and independent
checks. `make -j2 mill` starts the opt-in local edit player. Yard 04 and
the frozen benchmarks keep their original entry points.

The [terrace checkpoint](prp05-mill.md#the-terrace-and-the-falling-roof)
adds an editable stair and roof load transfer. The ten-edit scenario
has 43 resting rigid pieces, 11,190 resting chips, a 7.80 mm peak in
the independent checks and 2,700 equal hashes across worker counts.
Its last native X11 window trial averaged 78.6 fps with rigid motion
but 58.95 fps in the high-load five-second interval. Further work on
frame timing remains.

### Material publication checkpoint

The [interactive Mill](prp05-mill.md#material-ownership) now exposes
provenance for every chip and a material revision for each frame. A
[standalone replay](prp05-publication.md) accepts original sources and
host decisions. It regenerated all 183 changes with identical assignments,
ordered solids, mass properties and exposed surfaces. All 732 isolated
timed calls completed within 16.67 ms. The first three window runs using
parallel hierarchies met the update budget on 547 of 549 changes and
averaged 72.74–83.05 work fps in the busiest five seconds. Whole-frame
tails and the 4.5 ms physics target still need work. No production or
earlier research gate has changed.

### Sparse sources and surface reuse

An alternative to voxelizing another engine's geometry is to keep the
native interval catalogue, visit every remainder and derive draw ranges
from the original surface pages. The [native interface](prp05-publication.md#native-primitives-and-resident-surfaces)
uses a separate index so a traversal job never changes physical grouping.
The tests include owners split between multiple destinations and 100
randomized neighbor assignments checked against single-sample visibility.

In the Mill the former patch boundary search rescanned six neighboring
labels for every boundary cell and marked an entire released component
twice. Cache the possible cross-patch edges at construction or patch
repair, and recheck their labels on separation. A newly exposed face
cannot create an adjacency. The generated input capture and revision
receipts remain byte-identical across all 183 updates. All 2,700 reference
states, collision shapes, ordered visible surfaces and 238 sampled images
match. The independent 359,838 contact checks still peak at 7.7971 mm.
The broader frame and physics targets stay open.

### Present the same material revision

The previous renderer overlapped the entire step by using an older skin.
The [new handoff](prp05-mill.md#same-tick-handoff) waits for ownership,
collision and visible surfaces, then overlaps only motion. Compare with
`--direct` for sequential drawing after integration. All 183 revisions were
submitted in their own tick on each of five measured runs. Two of 549
changes on three unpaced default runs took longer than 16.67 ms to publish.
Drawing and joining caused additional misses. The default teams produced
72–78 work frames/s over the busy five seconds with 43–51 late frames.
The 4.5 ms physics goal and a sustained 60 Hz deadline remain open.

Sorting once per center axis and stably partitioning by the original
median beat repeated median selection for large collision trees. Bin
assignment is only a sorting aid. A recursive full sort is the test oracle.
Parallel chip flight still commits landings in order. Screen bands reduce
chip redraw work. Across 2,700 ticks the physical trace, transformed
geometry and 238 sampled post-step pictures matched `e93ee92` at one,
two and four workers. The Linux SDL interaction test passed including
manual edits, pause, a single step and a saved take.

### Cuts without moving bodies

A selection of outgoing parts cannot enumerate every post-cut survivor.
[Partitioning the complete source catalogue](prp05-publication.md#native-primitives-and-resident-surfaces)
also visits a source with no transfers and supports cuts with zero releases.
A range mask can keep old vertex offsets when a cut removes samples.
The host still builds exposed caps, validates the physical result and pays
for any new vertices. The tests expand masked ranges sample by sample on
100 randomized memberships and check the complete standing complement
against independent assignments.

### Checking host-supplied drawing and collision lists

The [host binding checks](prp05-publication.md#binding-the-outputs-to-the-solver)
treat the physical groups and surviving catalogue as the reference.
A caller can supply a list of the right length with a different interval,
swap two entries, or associate an intact mesh with the wrong split part.
The oriented-board control also places two pieces at one centre with
equal local dimensions. Changing a rotation leaves the counts unchanged
and drops coverage at an interior probe. All of these substitutions
are rejected by `make publication-check`. The controls use generated
pieces. They do not establish that a historical release contained a fault.

The same tests exercise inserting contiguous source spans into the dense
ordinal set, including repeats and crossings of 64-bit word boundaries.

### Rebuild the affected screen and light bands

A local edit can expose a deeper surface on either the screen or the
shadow map. Keep the fixed geometry of each tile and invalidate every
band touched by the old **or** the new projection. Redraw all candidates
there in the original order. Continue to depth test moving pieces and
compute lighting, contact shadows and dust on each frame. Tests compare
a warm renderer to a new renderer after removing a tile, moving another,
changing fragment material and size, restoring the scene and orbiting.

Large releases emit contiguous runs in source order. The struck member
still sums its impulse in flood order first. The collision search can test
both children with conservative integer bounds on SSE2. Only the original
double bounds admit a leaf. The portable search and a separate exhaustive
enumerator check the same ordered leaves, including exact contact,
rotations and out-of-range coordinates. The [reference replay](../../reports/prp05/mill/bands/reference.txt)
matches `e93ee92` at one, two and four workers over 2,700 ticks and 238
sampled images per run.

[Raw traces](../../reports/prp05/mill/bands) and [distributions](../../reports/prp05/mill/bands/results.txt)
use 1280×720 SDL software rendering, 60 warmup steps, then 2,220 steps
with no discarded world time. On the four-CPU quota the two runs with
two physics and three rendering workers completed all 366 material
updates within 16.67 ms. At the largest transfer, 92,746 cells changed
owner and 132,383 were rebuilt. Ready time was 8.65 and 9.76 ms.
The complete frame took 21.38 and 32.05 ms. The busy 300 ticks delivered
72.72 and 74.70 work frames/s with 51 and 46 late frames. Giving physics
a third worker increased those misses to 103 and one material update
also ran late. The earlier 4.5 ms physics target and sustained whole-frame
60 Hz remain open.

### Reuse collision candidates between substeps

A coarse list can outlive one rigid substep if the relative translation,
both turns and the new search margin fit inside the original wider
search. This experiment tried 8, 25 and 65 mm of extra search range.
The 25 mm list kept the best balance of work on retry-heavy ticks.
It expires at a tick boundary, a pair change or an unbounded transform.
Every use checks today's double-precision run bounds in the original
traversal order. No separation distance, motion limit or physics
substep changes. A retry also retains the current effective masses and
unscaled warm start while restoring the original velocities.

An early prototype diverged at tick 1,808. The merge could consult an
already consumed slot, missing ten candidate pairs. The corrected merge
advances both cursors on a hit. The regression shrinks the pair keys
from [2, 6] to [2], then grows them to [1, 2, 6] with new geometry.
A second control compares every ordered leaf with a fresh walk through
500 changes of relative pose and reach. Smaller debris grids cost more
than the previous grid. The existing grid stays in place, with a second
conservative check in the tilted member's own frame.

### Draw during the material update

Cells leaving the standing structure debit their material and first
moment in source order. Once the new fragments are known, the renderer
can project them while the structural skins and collision trees finish.
If those are still busy after projection it can also prepare an unlit
fragment depth layer. Only the complete current frame may reach the
screen. Inputs include camera, positions, rotations, sizes, seed,
material and order. Any mismatch causes a fresh draw. An equal depth
still belongs to the earlier structural surface. Retained tiles keep
their original relative order when an empty tile disappears. A single
large moving mesh may now span several drawing jobs.

`make mill-check` covers stale fragments, changing cameras, tile
deletion and order, and scalar versus AVX2 depth and smoke. In
`build/test_mill --full` the four-worker path compares all 183 changes
against cold draws at 813 × 467, varying the camera and alternating
projection and full layer preparation. All assertions passed. The
359,838 independent overlap checks still peak at 7.7971 mm. The
[reference](../../reports/prp05/mill/sweep/reference.txt) matches
`e93ee92` across 2,700 ticks and 238 images per worker count. The
2-worker event capture and receipts are byte-identical to the earlier
183-event stream and pass the 4-worker replay audit.

[Every run](../../reports/prp05/mill/sweep) uses the same SDL X11
software executable under Xvfb, 1280 × 720 with HUD, two physics and
three drawing workers, 60 warmup steps and 2,220 measured steps. No
world time was discarded. `early_render_ms` is already included in
`render_ms` and can overlap `ready_ms`. Whole time is measured directly,
ending after both submission and integration. The paced runs sleep
after the measured work, completing 37 seconds in 37.0001 seconds each.
A work rate describes capacity, while submission timing measures what
the application actually supplied. Neither measures display scanout.

| Run | Busy work FPS | Busy late / 300 | Late material / 183 | Late changed submissions / 183 | Largest transfer ready / whole, ms |
| --- | ---: | ---: | ---: | ---: | ---: |
| 23a | 93.78 | 13 | 1 | 5 | 13.51 / 21.92 |
| 23b | 72.10 | 63 | 3 | 42 | 23.94 / 41.36 |
| 23p paced | 86.94 | 12 | 0 | 8 | 13.26 / 21.60 |
| 23q | 85.49 | 18 | 0 | 10 | 9.97 / 19.60 |
| 23p2 paced | 87.87 | 9 | 0 | 6 | 9.23 / 19.43 |

Across these five runs, all changed revisions reached the same painted
tick, 911 of 915 material updates were ready within 16.67 ms, and 844
of 915 reached submission in that time. The 92,746-cell release still
missed the whole-frame deadline five times. See the
[distributions](../../reports/prp05/mill/sweep/results.txt) for the full
tails including the variable unpaced run and the separate 4.5 ms
physics target. Neither target is met on every frame.

### Split the largest material update and check the display boundary

A large fracture can leave one job with nearly all the mass, runs and
panels while the other worker finishes small tiles. On two or more
lanes the largest list of at least 8,192 entries gets separate jobs for
solid geometry and exposed faces. The two results must agree on survivor
count before any slot changes. The inertia reduction, greedy run boundaries
and face order stay intact. A trial that changed the mass origin failed
the transformed-geometry check and was discarded. The new test changes
a slotted member in two waves, holds the prior reader and compares the
complete outputs with one lane.

Other changes tested on the same scene include the following.

* Connect sorted fracture cells in contiguous rows. Join overlapping
  intervals on neighboring rows, retaining the first source as the seed.
  Small fragments still follow the source flood order for chip formation.
  Unsorted releases keep the original flood. In an isolated pass, median
  total time for 127 sorted partitions fell from 9.19 to 5.55 ms. The
  89,373-cell partition alone went from 1.03 to 0.75 ms.
* Solve the final standing graph alongside the last large separation when
  no other unsupported component remains. In an alternating trial the
  median edit, structure and build sum at tick 1616 fell from 10.32 to
  7.94 ms. In a further seven-pair trial the split geometry stage alone
  took 4.29 vs 5.38 ms. These trials measure different builds and overlap.
  Do not add the savings.
* Prepare projection and shadows from a frozen surface snapshot while
  the collision indexes finish. The renderer must pass the publication
  barrier before painting. A failed barrier leaves the destination
  untouched and invalidates the affected caches. Retain horizontal depth
  runs for unchanged chips, preserving the scalar depth increments.
* Record frame start to commit and check it separately from the start of
  the material step, first display submission and whole frame. The
  [commands](prp05-mill.md) include gates for single late or missing
  samples. The earlier executable lacks the frame start to commit clock.

[Raw results](../../reports/prp05/mill/ribbon/results.txt) and the
[alternating baseline runs](../../reports/prp05/mill/ribbon/baseline/results.txt)
use the same settings as the preceding 720p X11 runs. In chronological
order below, the first three are repeat runs. The last eight alternate
the prior executable (sweep, `6ef864a`) and this revision (ribbon).
`p` denotes pacing. Steal is the difference in /proc/stat CPU steal ticks
divided by the difference in total ticks across the entire VM. This
describes conditions during the run. No sample is corrected or dropped.

Work FPS and frame misses cover the 300 ticks from 1601 through 1900.
Ready, commit and first submit misses each cover 183 material changes.
The final column gives step to ready and whole frame at tick 1616 in ms.

| Run | Steal | Work FPS | Frame misses | Ready | Commit | Submit | 1616 |
|---|---:|---:|---:|---:|---:|---:|---:|
| ribbon23a | 9.03% | 76.71 | 48 | 1 | 1 | 28 | 19.62 / 28.11 |
| ribbon23b | 10.19% | 75.99 | 55 | 1 | 1 | 27 | 13.02 / 23.82 |
| ribbon23p | 10.44% | 46.48 | 205 | 5 | 5 | 106 | 34.73 / 49.02 |
| sweep23u1vs | 8.87% | 76.04 | 27 | 0 | - | 15 | 12.88 / 24.10 |
| ribbon23u1vs | 9.91% | 76.13 | 36 | 1 | 1 | 29 | 12.96 / 21.66 |
| ribbon23u2vs | 20.03% | 30.79 | 269 | 11 | 13 | 141 | 50.98 / 65.71 |
| sweep23u2vs | 13.49% | 70.10 | 53 | 2 | - | 41 | 12.13 / 21.43 |
| ribbon23p3vs | 15.67% | 39.96 | 279 | 3 | 3 | 156 | 15.33 / 40.50 |
| sweep23p3vs | 15.75% | 37.10 | 292 | 2 | - | 168 | 19.00 / 44.49 |
| sweep23p4vs | 16.15% | 38.69 | 267 | 4 | - | 167 | 24.39 / 40.52 |
| ribbon23p4vs | 14.14% | 40.07 | 288 | 1 | 1 | 165 | 17.56 / 37.46 |

All seven ribbon runs painted each material revision at its source tick
and discarded zero simulation time. Of 1,281 changes, 1,258 reached
step readiness on time, 1,256 committed within budget from the start of
the frame, and 629 reached display submission within budget. All seven
missed the whole-frame limit at tick 1616. The host varied markedly
even across adjacent runs. Both builds fell below 41 busy work FPS in
the last two pairs. The isolated gains do not establish a sustained
end-to-end win. The 4.5 ms physics target still fails as well.

[Reference comparison](../../reports/prp05/mill/ribbon/reference.txt)
matches all 2,700 ticks and 238 sampled images at one, two and four
workers. Additionally both 2,220-frame X11 pixel streams, with and
without orbit, match the previous build in full. The demo generated
the same event file and receipts for all 183 changes. The separate
four-worker correctness run with audit saw three apply times above
budget under concurrent load. See the [checks](../../reports/prp05/mill/ribbon/checks.txt).

### Keep settled debris and measure a player's own cut sequence

When 11,190 chips have accumulated, a small active fraction still used to
reinsert every sleeper into the contact grid. Keep their highest entry in
each bin and its source ID. Recheck support in the original order every
active step. On a wake, rebuild the settled layer so even previously hidden
entries can support an incoming piece. A newly settled grain can have a
lower ID than one already present. An equal height must still select the
later source. Active arrivals only change a per-step copy. Added a tie,
wakeup and uncovering control for this case. The interior contact shortcut
checks two cells only where the radius bounds the ray and the empty apron
makes both reads safe. All other probes use the old walk.

Each draw band now shades its own surfaces before contact shadows read
neighboring depths. Once depth is complete, contact and airborne dust can
share the second pass. In the timing columns, paint ends when the last
band finishes rasterization. Light ends when the last band completes
contact shading. Some shading overlaps rasterization and some dust work
overlaps contact. Total render includes all three stages.

#### Comparisons

[Frame data, commands, machine counters and exact reference](../../reports/prp05/mill/fabric/).
Debian 13, Xeon Platinum 8573C, 5 vCPUs, quota 4, GCC 14.2
`-O3 -DNDEBUG -ffp-contract=off`, SDL2 X11 on Xvfb, 1280 × 720 CPU
with HUD. Two physics and three drawing participants. 60 warmup steps,
2,220 measured with no world time discarded. Compare the same high-motion
ticks 1601–1900. Each pair alternates old and new. The last two use
60 Hz pacing outside the measured interval. Work fps is count over
summed busy time. Table medians average the middle pair, while the raw
reports use nearest ranks. Columns before and after refer to `7d97eab` and
the settled-layer change respectively.

| Order | Old / new chip median ms | Old / new physics median ms | Old / new work fps |
|---|---:|---:|---:|
| old, new | 5.53 / 4.28 | 14.44 / 12.42 | 43.62 / 44.31 |
| new, old | 5.63 / 4.05 | 15.04 / 13.14 | 38.33 / 49.52 |
| new, old paced | 4.96 / 2.63 | 15.26 / 8.71 | 47.05 / 44.31 |
| old, new paced | 6.01 / 4.19 | 15.61 / 13.72 | 46.28 / 46.06 |

The chip stage improved in all four pairs. Whole-frame improvement
was inconsistent. The VM reported 12.8–18.7% CPU steal over these
runs. Of 732 changes, 718 committed within 16.67 ms, 135 made submission
by that time. The old build managed 720 and 140 respectively. A separate
reversed compiler comparison kept all 2,700 physical hashes. The high
window ran at 53.18 / 54.38 work fps on the portable build, 53.17 / 48.15
with GCC x86-64-v3 and 50.43 / 56.08 with Clang x86-64-v3. There is no
clear case to require newer CPU features. No alternate build ships.

#### Player entry points

Both launchers used 2,700 measured steps with pacing, 60 warmup and
zero discarded steps. The same [one-cut input and four runs](../../reports/prp05/mill/fabric/launch/)
exercise a filename with a space and a demo whose main failure happens
much later. Both platforms end at hash `4714515491351418793` on the
5,625-cell custom cut and `5355057393628312585` on the ten-edit demo.
The player reports the most expensive contiguous 300 steps. The CSV
report independently found all four windows, all changes, their painted
revisions and the peak transfer ticks. Reporting runs after measurement.

| Demo | Work fps, full / slowest 300 | Full frame ms p50 / p95 / p99 / max (misses) | Physics ms p50 / p95 / p99 / max (misses above 4.5 ms) |
|---|---:|---|---|
| Linux X11 | 84.88 / 53.99 | 10.52 / 20.73 / 30.17 / 114.31 (364) | 0.55 / 13.56 / 23.08 / 43.62 (537) |
| Windows x64 under Wine | 64.54 / 38.91 | 13.76 / 28.23 / 40.18 / 81.49 (1036) | 1.54 / 21.27 / 32.83 / 71.44 (897) |

Linux saw 180 of 183 changes commit on time, 78 submit and 68 complete
within budget. The largest release changed 92,746 cells at tick 1616.
That frame committed at 22.86 ms and completed in 32.35 ms. Frame-rate
averages alone would hide the failure. Wine checks execution of the
Windows player and launcher. Native Windows and monitor scanout remain
unmeasured. The independent four-worker event replay applied all 183
updates in budget with a maximum of 9.275 ms. This excludes simulation,
file reads, drawing and the independent audits.

The [checks](../../reports/prp05/mill/fabric/checks.txt) include every
tick and 238 sampled views at one, two and four workers and full-stream
byte comparisons of 2,220 fixed and 2,220 orbiting 720p frames against
`7d97eab`. The latter exclude the HUD because it shows live timing.
The demo event file and all receipts stayed byte-identical. Existing
simulation targets and the game's timestep remain unchanged.

### Drawing immutable panels on the desktop GPU

The slowest software windows spent most of their time in projection,
shadow and depth work. I tested whether a second renderer could leave
the simulation, collision and ownership revisions alone and consume the
existing skin as an instance buffer. `make mill ARGS=--gl` selects the
OpenGL 3.3 path. The default continues to use the software renderer.
See the [player checks](prp05-mill.md#optional-opengl-player).

Two risks are a valid panel count paired with stale buffer contents
and an incorrect pose when two instances share storage. A small window
test checks both. It deliberately mutates a panel flag without changing
the array address or length. Verification reads the actual buffer and
rejects the mismatch. In the pose test, rotating only one instance of a
shared panel changes only the intended half of the framebuffer. Other
controls cover retirement, coplanar tie order and throwing at the
commit barrier. The chip test keeps the cast shadow on the same side
as the chip so that it can check for old pixels in the opposite half.

[Evidence](../../reports/prp05/mill/lumen/checks.txt) includes Make,
CMake, the core suite, sanitizers, the Linux and Wine window tests
and the reference comparison. All 2,700 ticks and 238 sampled images
of the software reference matched at one, two and four workers.
The GL and software runs matched each other on all 36 physical and
publication fields, including full-precision world hashes, through
all 183 updates. The peak transfer moved 92,746 cells at tick 1,616.
The raw output repeated within each renderer. The two images differ
between renderers.

Recording the ten edits again reproduced the event file and receipts
byte for byte. Four-worker replay independently audited all 183 material
updates. The maximum application time was 14.892 ms in this run. The
isolated application clock excludes file reads, motion, drawing and the
audits. The same result at this boundary can still miss a full frame.

The [timings](../../reports/prp05/mill/lumen/results.txt) are from
correctness runs with competing CPU work, full-frame readback and raw
output streamed to a digest. OpenGL ran on Mesa llvmpipe on this
four-core-quota VM. The verified GL run completed 3.92 work frames per
second and missed all 2,700 frame deadlines. The verified one-worker
software draw completed 20.98 work frames per second. GL also checked
each panel and chip buffer. Neither number estimates normal play.
The hardware hypothesis still needs a physical GPU measurement.
The GL benchmark waits for submitted drawing to finish. It includes
no monitor scanout measurement. Physics thresholds, simulation time
and past gate status are unchanged.

### Whole moving members and unchanged contact pairs

The shape released at tick 1,616 contains 89,373 of the 92,746 cells
changing owner. The serial builder reads six owner IDs per cell. A
separate [moving surface pass](prp05-publication.md) now reads a sorted
list of the whole member. It cancels a touching pair of faces in one
visit. Greedy panel order and the distinction between a fracture and an
original exterior remain intact. On that member, 160 alternating pairs
gave 1.43 vs 1.16 ms median thread CPU for the face pass alone. Three
other snapshots also took less CPU. Each pair checked every panel field.
A single large fixed tile and many small fixed tiles force both paths
in a new regression. It removes and restores a random subset and checks
the order of all surviving panels, boxes and mass properties. A wrong
owner or reordered input at the split threshold leaves both old output
pointers in place.

Two other costs were repeated collision searches and drawing debris.
A candidate list can survive a tick boundary only while the local shapes
remain immutable and a bound on translation plus rotation still covers
every corner. ID zero can change shape and clears the saved lists on
replacement. The additional 70 mm applies only to the initial search.
Every candidate still needs the same current overlap test, contact
margin, SAT and manifold selection. A larger allowance also admitted
more work. The 70 mm variant beat the earlier 25 mm search on median
paired discovery time in an eight-way diagnostic over 1,445 substeps.
An attempted finer debris occupancy grid cost more than it saved.

The software renderer now starts expensive strips first, checks up to
four fragment depths together within a strip and can keep a prefix of
resting parts with the standing structure. Both the exact pose and
immutable surface have to match. The prefix preserves first-wins depth
ties. Controls cover odd-sized strips, equal depth, a shared skin with
different poses and waking a body. Projecting groups of panel corners
together in a separate trial was slower and was dropped.

[Four paced player runs](../../reports/prp05/mill/linen/timings.txt)
used the same ten inputs, 60 warmup ticks, 2,700 measured frames, HUD,
720p Linux X11 software drawing and three drawing plus two physics
workers. Each completed with zero discarded simulation time. Reference
is the published `e8c51b2` binary. The report includes both binary
digests, full percentiles and the earlier 4.5 ms physics test.

| Order | Work fps overall / moving / slowest 300 | Late commits / submissions out of 183 changes | Frame misses out of 2,700 | Cgroup CPU seconds |
|---|---|---|---:|---:|
| Candidate 1 | 86.94 / 70.89 / 51.25 | 3 / 106 | 306 | 58.57 |
| Reference 2 | 81.75 / 67.32 / 50.64 | 2 / 127 | 548 | 65.48 |
| Reference 3 | 83.65 / 66.34 / 51.91 | 1 / 98 | 469 | 64.67 |
| Candidate 4 | 79.78 / 52.13 / 35.36 | 5 / 158 | 520 | 62.10 |

The candidate consumed less aggregate CPU in both runs. The first
comparison improved elapsed time and the repeat went the other way.
The peak release in the last run took 51.38 ms to commit and 69.84 ms
to submit. Busy periods still miss the requested 60 Hz. On this VM
the comparison does not establish a consistent whole-frame improvement.

Replaying the 183 decisions alone for 12 trials at each worker count
produced a separate result. Every event with at least 10,000 transfers
finished inside 16.67 ms, 288 at two workers and 288 at four. The two
maxima were 10.67 and 14.71 ms. Across all sizes, two of 2,196 updates
at two workers and four of 2,196 at four exceeded budget. The timer
brackets application through the swap of the complete revision. It
excludes the original support decision, integration and painting. The
independent receipt check runs outside the timer. Recheck any of the
compressed CSV files with `python3 scripts/report_mill_frames.py FILE`.

[Correctness checks](../../reports/prp05/mill/linen/checks.txt) matched
the frozen reference at all 2,700 steps and 238 sampled views at one,
two and four workers. The full CPU output matched the previous release
with a stationary and an orbiting camera. The OpenGL run on Mesa
llvmpipe also matched its own previous readback. The two renderers
matched on all 36 physical and publication fields, including every world
hash. Recording again produced identical volume and receipt files. Each
of the 183 changes passed independent expansion and material accounting.
The checks include Linux, Windows under Wine, CMake, sanitizers and
the existing core suite. Real GPU and native Windows performance remain
unmeasured. No previous engine gate changed status.

### Keep fracture, contact and drawing order during a large fall

The Mill now visits consecutive cells on each X run in order. It shares
the Y and Z terms of the fracture plane and skips roughness only when
even the maximum perturbation cannot change the side or make a chip.
The AVX2 contact path projects four axes at a time in double precision.
It applies the scalar face and edge tie rules in their original order.
The fallback and packet paths agree bit for bit in the axis controls,
including the two sides of a contact threshold.

During a flight the workers can deposit each finished prefix of loose
pieces while later flights continue. Only one worker writes the bed, in
source order. The render workers can share the screen and shadow bands
after the material commit. On supported CPUs they also test sixteen
bilinear shadow footprints together. Each footprint uses its own four
depths. The odd-width tests cover the end of the buffer.

[Frame and update measurements](../../reports/prp05/mill/twill/timings.txt)
compare this revision with `16ac35d` in candidate, reference, reference,
candidate order. Both use the same paced 1,280 × 720 SDL software path,
HUD and 2,700 inputs on the four-CPU quota VM. Work rate excludes the
intentional wait. The slowest 300-tick windows improved from 54.97 and
49.07 to 57.86 and 55.53 work fps. **The 60 fps target remains open.**
Of 366 changed frames, seven missed 16.67 ms through material commit,
up from two. Through window submission 206 missed, down from 232.
At tick 1,616 the 92,746 transferred cells committed in 28.18 and
11.78 ms and reached window submission in 38.31 and 21.35 ms.

Cold file input and independent checks sit outside the isolated replay
timer. Reapplying the same 183 edits and releases twelve times each at
two and four workers gave 4.97 and 4.53 ms P99. Twelve of 4,392
applications exceeded budget, including six of 576 with at least
10,000 transfers. The longest took 104.86 ms, including 100.96 ms
in product construction. The records retain all outliers.

[Reproduction checks](../../reports/prp05/mill/twill/checks.txt) match
the earlier physical state and every one of the 238 sampled views at
one, two and four workers. Both complete software views and the full
OpenGL readback matched their own reference frames. The two renderers
agreed on all 36 simulation and publication fields every tick. The
volume and receipt files remained byte-identical. The GUI runs used
Linux and Wine with software Mesa. Native Windows, display scanout and
hardware GPU timings are unmeasured. No engine gate changes.

## Checked ownership spans

A host that already knows the contiguous range of an edit can set or
clear those bits with at most two masked boundary writes and one bulk
fill. This also lets the Mill surface builder mark its dirty strip
ranges in the same order as before, including duplicate detection and
the second level that locates occupied words. The range API checks the
logical and storage bounds before touching either endpoint.

[The isolated mixed grant and clear test](../../reports/prp05/mill/spans/paired.csv)
touched a table of 1,048,579 bits. The median for four operations over
24 trials was 2.840 ms bit by bit and 0.0084 ms using spans. The table,
unrelated bits and dirty tail matched in every trial. The previous Mill
builder already used a loop over words. This test estimates the gain
for a host moving from per-bit writes. It cannot predict a frame gain.

[Replay and controls](../../reports/prp05/mill/spans/checks.txt)
preserved the volume and receipts byte for byte and all reference
ticks and views at one, two and four workers. Eight of 4,392 isolated
updates took longer than 16.67 ms, including three of 576 updates with
at least 10,000 transfers. The worst took 80.27 ms. The 4.5 ms physics
and 60 fps whole-frame goals stay open.

## Consecutive surface edits

The [range consumer](../../reports/prp05/mill/carry/README.md) now
replays the Mill's captured transfers from one initial allocation.
It checks every drawn sample against a fresh neighbor scan while
the volume audit independently expands the collision and surface
products. Across 183 updates, it retained 45,873,218 of 46,876,164
sample observations. On 125 updates, at least one group needed a
new neighbor list while its draw addresses stayed the same.

The test separately rejects overlapping writes, repeated ranges,
missing reader IDs and inconsistent visibility. The example runs
offline. The playable renderer, physics, timing thresholds and
engine gates are unchanged.

## Ordered contact footprint

The Mill still takes the deepest contact first, retains distinct
penetrating normals and then spreads witnesses over the contact area.
When a pair supplies at least eight candidates, an AVX2 worker scores
four at a time. A lane keeps its first positive maximum. Choosing the
earliest source index across tied lanes restores the scalar order.
The last group excludes padding using the same negative distance as
an already selected witness. Short lists and other CPUs retain the
scalar loop. Face clipping also stops at the first empty polygon.
No time step, admissible motion, fracture rule or solver work changed.

[Checks and matched query records](../../reports/prp05/mill/footprint/checks.txt)
cover both sides of the normal, distance and speculative thresholds,
ties across lanes, coincident points and reused storage. In ticks
1,601–1,900 the two policies saw the same 183,018 pair slots, ordered
witnesses and retry limits. Across 289 ticks with queries the median
ratio of packed to scalar time was 0.909 with one worker and 0.956
with two. That comparison times the complete contact search, including
dispatch. It measures neither the impulse solver nor a whole frame.

[Window and replay measurements](../../reports/prp05/mill/footprint/timings.txt)
use two paced 1,280 × 720 runs per player with the same software display
and visible HUD, in candidate, 6106916, 6106916, candidate order. On
the candidate, the fixed heavy interval averaged 98.57 and 87.64 work
fps. The slowest rolling 300 ticks averaged 93.62 and 86.50 versus
93.78 and 97.61 on the reference. The VM had much less stolen CPU
time than in the preceding series. There is no demonstrated gain in
whole-game speed in these runs.

All 366 edited or released frames committed in 16.67 ms or less on
the candidate. Through window submission, 21 were late. The reference
missed once through commit and 16 times through submission. At tick
1,616 the 92,746 transfers committed in 16.46 and 9.47 ms, with
submission at 23.77 and 17.72 ms. Across all 5,400 frames, including
the unchanged ones, 64 exceeded 16.67 ms of work. **Sustained 60 fps
without late frames remains open.** The 4.5 ms physics target also
remains open. Work rate excludes intentional pacing and measures no
display scanout.

The isolated volume test applied 4,392 updates with six overruns,
including two of the 576 updates with at least 10,000 transfers. A
separate instrumented 8,784-update pass found 17 overruns with zero
minor page faults during those events. Four used less than 12 ms of
process CPU. Wall and CPU clocks alone cannot assign all overruns to
a specific cause. The records include every miss. The capture and
receipts stayed byte-identical, including all secondary material.
The engine gates remain unchanged.

Each of the two HUD-free readback streams matched the corresponding
6106916 stream across all 2,700 images. The software and OpenGL players
also agreed on all 36 checked world fields at every tick. Desktop
controls passed on Linux and Win64 under Wine. Mesa used software
rendering. Hardware GPU and native Windows performance are unmeasured.

## Reusing connected patches across a release

The Mill remains an opt-in experiment. When support lets go of at least
32,768 cells without a direct strike, it transfers the patch lists and
their current interfaces to the release. An intact patch stays connected.
Only patches cut at the seam need another cell walk. The mixed traversal
starts at the first surviving cell of each component in the original
patch order. Larger pieces drain in source order, and small pieces replay
the six-neighbor walk so grain creation and mass accumulation stay exact.
The release checks that survivors plus the crushed cells equal the input.
Crushed material still enters the debris layer. Direct strikes retain the
full path, including its impulse order.

For new owners, sufficiently compact sets of filled boxes now populate
the coarse debris filter directly in rest space. A positive still needs
an exact owner lookup. The CPU player can fill private shadow bands
while the matching collision index is being built. It waits before
touching the displayed pixels and invalidates the private cache on a
failed publication.

[Checks](../../reports/prp05/mill/harbor/checks.txt) include comparisons
against a separate full flood, the debris filter built both ways,
a failed index after shadow work, scalar and dispatched physics,
sanitizers, and desktop controls under Linux and Wine. CPU and OpenGL
each reproduced their entire 2,700-frame readback from 6106916 with the
HUD hidden. The standard capture and receipts were byte-identical.
Two additional 18-edit plans match the previous player at the event and
receipt level, including a recut during motion. To exercise the dense
plan with the built tools, run

```sh
p=reports/prp05/mill/harbor
build/mill_events --plan "$p/dense.mill" --ticks 176 --record dense.vol --receipt dense.receipts --workers 1
build/mill_events --replay dense.vol --expect dense.receipts --audit --workers 4
```

Use `recut.mill` and 2,700 ticks for the longer plan. These cover 39 and
218 updates respectively.

[Grouping probe](../../reports/prp05/mill/harbor/group.csv.gz) records
32 alternating pairs at each large release. Starting from the captured
patches and known crushed cells, the cell method assembles the list,
marks it, removes the crushed entries and groups the remainder. The
patch method starts with the lists and interfaces retained during
support removal. Each ordered output matched. Median thread time fell
from 1,269 to 704 µs for the 92,746-cell release and from 1,311 to
843 µs for the 96,306-cell release on the dense plan. This is a repeated
grouping measurement. It excludes patch collection, seam selection,
mesh generation, collision and rendering.

[Full comparison](../../reports/prp05/mill/harbor/full/timings.txt) at
1,280 × 720 used a paced software window with HUD. The candidate ran
first and last, with 0923a6b twice in between. Out of 366 changed ticks
per player, each missed 16.67 ms three times through commit. Through
first window submission the candidate missed 71 and the reference 24.
The candidate runs differed substantially, with 63 and 8 late submissions.
The slowest 300-tick windows averaged 62.74 and 102.18 work fps. Of all
5,400 candidate frames, 190 exceeded the budget. At tick 1,616 the
3,370 crushed and 89,376 other released cells committed in 18.41 and
22.07 ms. Their frames reached submission in 29.14 and 28.01 ms.
**The grouping savings do not establish a full-frame gain.**

The isolated publication replay met 16.67 ms in 4,383 of 4,392 updates.
P99 was 6.128 ms on two workers and 5.884 ms on four. The worst
update took 101.804 ms. Replay excludes live structural work,
rendering and file I/O. The [initial filter trial](../../reports/prp05/mill/harbor/timings.txt)
and intermediate worker comparisons on the
[standard](../../reports/prp05/mill/harbor/workers/main.txt) and
[recut](../../reports/prp05/mill/harbor/workers/recut.txt) plans are
retained separately. The default stays at two physics workers and
three drawing workers. No engine limits or gates changed.

## Preparing a possible large release

The lab can use the interval after motion to prepare one large group
for the next tick. This is a local option in the interactive player.
No core setting or gate changed. There is no input read ahead. At
least two physics workers are required. Use `--no-prepare` for the
control on the same executable.

1. After a support failure, borrow the patch lists and run the
   unsupported search with the existing bond states. Otherwise check
   current loads and shocks on moving members. A source must have at
   least 32,768 cells. Use the original seam order or the body's actual
   impact plane. Do not change the source's pose, material or ownership.
2. A candidate member of at least 8,192 cells gets a private skin.
   The shape pass checks every source owner. The face pass checks
   neighbors against the proposed member, including the newly exposed
   interface. Both use the same immutable material field. The pass
   never decides how the future member will move.
3. Any intervening edit discards the work. On the next tick the normal
   support and damage decisions run again. A standing group must match
   its full ordered source and crushed list. A moving body must match
   its ID, full ordered source and computed plane. Otherwise repeat the
   grouping. The product has its own check against the actual released
   member and every live owner. A match still gets its own pose and
   collision hierarchy. Unmatched pieces take the ordinary path.
4. Finish all current geometry, update the physical acceleration
   structures and publish at the usual barrier. Discard everything
   unused. Charge preparation to physics on the proposing tick. A
   proposal cannot extend the publication deadline.

The support solve also stores the free displacements in contiguous
slots in the same order. The warm displacement stays on its original
patch. The fixed boundary occupies slot zero. Spring order and the
order of the floating point reductions are unchanged.

[Controls](../../reports/prp05/mill/tide/checks.txt) compare every
step with e4a535a and the same player with preparation disabled. A
second world checks cuts into the proposed standing group or moving
member, permuted members, invalid sources and changed fracture inputs.
A rejected partition is deliberately emptied to expose any use after
rejection. The independent geometry audit reconstructs every occupied
run and exposed face and checks debris as well as intact sources.

[Timing and raw runs](../../reports/prp05/mill/tide/timings.txt) include
the preceding frame and the release frame. The standard 1,280 × 720
paced desktop route alternated the previous build and the candidate in
ABBA order. All four preparation pairs met the whole-frame limit on both
passes. The 92,746-cell transfer committed in 5.67 and 5.61 ms versus
14.37 and 11.78 ms. It included 3,370 crushed cells. The candidate reused
89,373 cells of geometry on that tick. All remaining material was handled
by the live path. The median total work over those two frames was 28.39
versus 29.05 ms.

For the dense route four ABBA groups used the same executable, toggling
only preparation. The 98,038-cell transfer committed in a median 4.92
versus 8.49 ms. The prior frame took 11.02 versus 9.57 ms. The median
two-frame sum was 23.42 versus 25.81 ms. Across 312 changed ticks the
candidate missed one commit and 11 submissions. The control missed
three commits and 21 submissions.

**There are still deadline misses.** On the standard route two of 366
changed ticks missed commit and nine missed submission. The previous
build missed zero and three respectively. Whole-frame misses were 40
versus 47 of 5,400. The 4.5 ms physics limit was exceeded 471 times on
the candidate. The slowest 300-tick windows averaged 112.05 and 110.74
work fps. This is CPU work on a shared VM, including submission.
Display scanout and hardware graphics performance remain unmeasured.
