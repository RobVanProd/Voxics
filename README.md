# Voxics

## Play The Mill

On `research/prp05-multistory-playable`, try **`make -j2 mill`** with
a C++20 compiler, GNU Make and SDL2 development files. Click anywhere
on the four-story mill. Cut through a window, orbit around the hole
and click the newly exposed room. A falling section can itself be cut.

| Control | Action |
|---|---|
| Left click / drag / wheel | Cut / orbit / zoom |
| Middle drag / F | Pan / home view |
| 1–4 / Shift + wheel | Select radius / fine adjustment |
| D / T / R | Play the example / replay your own cuts / reset |
| Space / period / S | Pause / one tick / quarter speed |
| K / drop a .mill file | Save next to the executable / play a take |
| F1 / H / Escape | Help / hide overlay / close |

Play the example and click to take over at any time. The timeline stores
edits. The simulation computes the falls, impacts and subsequent fractures
live. See [how The Mill works and what was measured](docs/research/prp05-mill.md).

For engine integration, [record and replay material transfers](docs/research/prp05-publication.md).
The CPU tool rebuilds colliders and visible surfaces from the original
material and the host's ownership decisions. Run `make -j2 publication-check`
for the independent coverage and rollback tests.

## Play Yard 04

![Three game frames from one pier cut. Four stories before the edit, the falling floors and the settled heap.](docs/assets/yard-04.jpg)

On `research/prp05-multistory-playable`, a connected four-story building
responds to individual cuts. Try to lower its mass-weighted height by 75%
while keeping 80% of the loose mass inside the yellow lines. The structure
redistributes load, joints fail and falling pieces can fracture other parts.
Motion is simulated live at 60 fixed ticks per second.

**Browser** · Open `Voxics.html` from the download. To generate it locally
with the Emscripten SDK activated and Python 3 installed, run `make web`
and open `build/Voxics.html`. It is a single offline file. Click **Pier**
for a full collapse, **Upper bay** for a local fall, or **Trim** for the
standing control. Click or tap the actual building to try your own cuts.
Press **G** to try the blue cladding, load an OBJ, open an editable cut
plan or save the current model or run as a GLB. You can change the meshes
during a collapse.
Press **Z** for a roof view. When a panel fractures, its painted surface
splits along the stepped seam and follows the two falling pieces.

**Desktop** ·
With a C++20 compiler, GNU Make and the SDL2 development package
(`libsdl2-dev` on Debian or Ubuntu), run

    make -j2 play

| Control | Action |
|---|---|
| Click a surface or striped plate | Cut that piece or joint |
| Drag / wheel | Orbit / zoom |
| 1 / 2 / 3 / 4 | Restart with one pier, upper bay, trim or corner edit |
| Space / period / S | Pause, advance one tick, toggle quarter speed |
| R / T | Reset or replay your actual input tape |
| K / drop .yard | Save a cut plan / start a new run from that plan |
| X / C / Z / F | Joint load, closer camera, overhead view or initial camera |
| V | Toggle height tracking and fixed framing |
| M / H | Mute or hide the overlay |
| Drop OBJ | Apply replacement meshes to the current scene |
| O on desktop | Restore the original meshes |
| G / ? in the browser | Models, animation and plans / view controls |
| Escape | Exit the desktop game or dismiss a browser dialog |

**Try a timing challenge** · Drop [Interval-90.yard](examples/yard/Interval-90.yard)
on either player, then [Interval-180.yard](examples/yard/Interval-180.yard).
Both runs cut the same two pieces. Only the gap changes. One keeps enough
of the debris inside the zone to meet the goal. Pause and hover to see
piece IDs, then [edit a plan](docs/yard-art.md#save-and-edit-a-cut-plan).

For Blender and game-engine integration, see
[Working with the building meshes](docs/yard-art.md). Run
`make -j2 yard-glb` for self-contained intact and animated models.

**Windows x64** · The portable `Voxics.exe` includes SDL2. To cross-build
from Linux, use the POSIX MinGW-w64 compiler and SDL2's MinGW development
archive. Run `SDL2_MINGW=/path/to/SDL2-2.32.4/x86_64-w64-mingw32 bash scripts/build_yard_win64.sh`.
The game, command-line exporter `YardExport.exe` and SDL2 notice go in
`build/win64/`.

The desktop display starts at 1280 × 720. Try
`make play ARGS="--width 1920 --height 1080"` for a larger window.
The renderer uses AVX2 on supported x86-64 processors with GCC or Clang.
Use `--portable` to compare the scalar output. Both paths use the same
simulation. For a [60 Hz game capture](docs/yard-art.md#record-game-footage)
on Linux, run `make -j2 build/collapse_bench` followed by
`python3 scripts/capture_yard.py build/Yard-04.mp4 --reel`.

The **same scene** runs without SDL through `make -j2 collapse-bench`.
Use `make -j2 collapse-check yard-check` for independent geometry,
determinism, picking, mesh attachment and replay tests. In CMake, enable
`VOXICS_LAB_COLLAPSE` for the optional targets. See the
[PRP-05 ledger](docs/research/prp05-multistory.md) and
[mesh attachment contract](include/voxics/lab/collapse/skin.hpp).
The stock C++20 engine and its default builds remain separate.

## Earlier Gate 1 experiment

With the research options, **216/216 pieces settle** on the required
pile and peak overlap falls from 26.871 to 22.510 mm. **Timing still
fails** and only five of eight additional layouts pass the physical
checks. Stock behavior remains the default. [Result and limitations](docs/research/prp02-outcome.md)
· [Reproduce both builds](docs/research/prp02-r9.md#reproduce)

To recheck three saved collisions (including one failure) and inspect
the recorded burst costs without running a simulation, use Python with
NumPy from the repository root:

    python3 reports/gate1-columns/fixed_snapshot.py
    python3 reports/gate1-columns/fixed_bursts.py

## Try a native checkpoint

    cmake -S . -B build/checkpoint -DCMAKE_BUILD_TYPE=Release -DVOXICS_LAB_REPLAY=ON -DVOXICS_LAB_GATE2_TOY=ON
    cmake --build build/checkpoint --target voxics_replay --parallel 2
    build/checkpoint/voxics_replay --batch-checkpoint settled reuse --threads 4 > settled.jsonl

The tape shows the authored edits, two same-boundary releases, actual
plane contact rows, persistent sleep and exact rollback. Change **reuse**
to **serial** to compare the old field build with the same executable.
[Cases and exit statuses](docs/batch-checkpoint.md) include atomic
rejection/retry and the larger cases that contact the floor but do **not**
qualify settling by tick 600. The strict historical timing gate still fails.

To see [two decks fall separately from one connected frame](docs/toy-building.md),
use the same build. Change the second edit to the nearby trim cell to keep
the upper deck attached and the first piece asleep.

    build/checkpoint/voxics_replay examples/toy-building.voxreplay --threads 4 > building.jsonl

## Current acceptance on the research branch

| Verified | Scope |
|---|---|
| **Historical Gate 1 correctness floor** | The frozen four-substep fixture replays exactly for 360/360 ticks. The strict historical geometry/sleep and timing gate did **not** pass. [Baseline results](docs/cycle6-status.md) |
| **Live voxel edits and rubble** | An anchored part stays put as detached pieces fall and persist. Separate fixtures verify [staged release](docs/staged-wall-status.md), [a three-piece contact chain](docs/rubble-chain-status.md), and [lateral spread versus an offset control](docs/rubble-spread-status.md). |
| **Opt-in authored replay** | The fixed-tick runner accepts edit data and reproduces the native staged wall; rejected/no-op commands are visible. [Replay format and checks](docs/replay-lab.md) |
| **Gate 2 structural solver (not qualified)** | Rigid-body-spring macro-block equilibrium with Rankine/Mohr-Coulomb failure. 72 of 73 frozen analytic criteria pass (cantilever, fixed-fixed convergence, column, shear, tilted friction, two-story undercut). The B1 edge-4 control fails at 5.7e-3: a split section's root stress is not determinate. `make structure-check` [Result and diagnosis](docs/gate2-structure-result.md) |
| **Gate 2 release wiring (opt-in lab)** | `lab::releaseStructure` moves each component the solver detaches out of a static World body into a new dynamic body, atomically. The pre-registered S-series passes on attempt 1: exact B1 beam and F1 bay sets, exact mass and pose, free fall with no overlap, and replay identical across 1 and 4 threads. The solve takes about 1 ms; each `cutVoxel` takes 645 ms and each split 0.1–0.6 s in collision-field rebuilds. Not a Gate 2 qualification. `make release-check` (17 min) [Result](docs/gate2-release-result.md) |
| **Opt-in Mill brittle glass** | `--glass`: a cut or impact shatters the whole pane into glass-only shards. Exact-set controls pass on 34 panes and 28 debris strikes; the default Mill stays bit-identical. A pre-registered sweep of 24 distinct script shifts finds glass neutral for the demonstration collapse (23 collapse in both modes; the one miss is the default's). Glass stays opt-in. [Behaviour, evidence and decision](docs/research/mill-glass.md) |
| **Opt-in Gate 2 gravity rule** | A 37-unit downstream load opens a capacity-36 toy link. The stronger, equal-capacity and zero-gravity controls hold. [Gravity proof](docs/gate2-gravity-toy-result.md) |
| **Opt-in Gate 2 bending rule** | Both arms weigh 21 and have capacity 74; the shorter arm's moment magnitude is 66 and holds, while the longer arm's 81 opens and the piece settles. [Bending proof](docs/gate2-bending-toy-result.md) |
| **Runnable toy support presets** | Run weak, strong and no-edit scenes from short text files. Native authored cuts, automatic failures, loads, masks and poses are visible as JSONL receipts. [Run the sample scenes](docs/support-replay.md) |
| **Opt-in alternate support paths** | The same toy cargo shifts from path loads 4 + 8 to 12 after a single native edit. A weak survivor opens and a stronger survivor holds. [Redistribution proof](docs/gate2-support-graph-result.md) |
| **Opt-in support changes across steps** | One authored toy edit raises loads from 6+6+6 to 9+9, opening B. Recomputing on the next boundary raises C to 18, releasing one native token while another stays attached. [Multi-boundary proof](docs/gate2-support-cascade-result.md) |
| **Opt-in quiet support cache** | The same two-boundary toy outcome uses 4 exact analyses and 236 safe reuses instead of 240 analyses; authored and automatic changes still rebuild. [Cache scope and measurements](docs/support-cache-result.md) |
| **Automatic break into native debris** | A toy support release wakes an already settled prop through a measured native impulse, then both sleep again. The matched offset misses, a stronger support holds, and an unrelated prop stays asleep. [Integrated proof](docs/structural-debris-result.md) |
| **Four modules in one native world** | Staggered hit, miss and stronger-hold outcomes match isolated references bit for bit. Two independent dynamic impulse pairs coexist; that checkpoint exposed the same-boundary API limit. [Measured isolation and API limit](docs/multimodule-isolation-result.md) |
| **Opt-in same-boundary support batch** | Two independent toy sources release in one native physics step. Reversing input order preserves child IDs and invalid/conflicting batches leave the caller world unchanged. [Batch contract and measured proof](docs/support-batch-result.md) |
| **Runnable shared-batch checkpoint** | Native JSONL combines the existing fixture, serial/reuse selection, contacts, exact reverse/rollback and explicit accepted or limited outcomes. [Commands and limits](docs/batch-checkpoint.md) |
| **Diagnosed large-fixture settling limit** | The offset narrow toy remains supported but physically rocks above the angular sleep limit. Removing coordinate sensitivity from contact ranking did not fix it; runtime unchanged. [Native evidence](docs/slab-sleep-diagnosis.md) |
| **Opposite-edge support (rejected)** | Scratch support coverage settles the two larger toys, but fails the 216-body sleep regression. No runtime promotion. [Native results](docs/plane-support-coverage-result.md) |
| **Opt-in exact collision-field reuse** | Native same-tick releases no longer recompute many duplicated halo nodes when explicitly enabled. The paired toy profile measured about half the release time, with identical field bytes and native replay. [Work counts, scope, and reproduction](docs/fracture-field-reuse-result.md) |
| **Independent field-reuse corpus** | Six masks, including disconnected padded islands, jagged and holed volumes, preserve all signed bytes and 9,062 exact query receipts. [Work and storage coverage](docs/field-corpus-result.md) |
| **Opt-in exact distance-tree bound reuse** | Keep already computed child bounds in the native field builder. The dense and holed toy masks improved about 28% against halo reuse alone, with exact field/query and native replay parity. [Measured result](docs/field-bound-reuse-result.md) |
| **Opt-in independent field preparation** | Build independently owned fragment fields in parallel, publish the same IDs in native order, and take one stock physics step. The small and larger double-release medians fell 25.33 → 8.07 ms and 152.78 → 61.37 ms on the test host, with exact replay. [Measured result and limits](docs/parallel-field-prep-result.md) |
| **Opt-in single-release field workers** | Spend the existing worker budget inside one cold field, then publish the same halo bytes and certificate. Larger single-release median dropped 51.95 → 32.91 ms on the test host; no physics behavior or default changed. [Measured result and limits](docs/intra-field-result.md) |
| **Opt-in retained crop validation without its map** | Native static split keeps the retained source and journal, but no longer builds a discarded cropped copy when explicitly requested. Largest toy non-field preparation fell 4.42 → 2.47 ms; collision fields still dominate. [Measured result and limits](docs/retained-fragment-result.md) |
| **Opt-in exact retained field reuse** | Reuse only old signed field bricks entirely beyond the clipped influence of all removed voxels, and rebuild the projection certificate. Largest local cut median fell 125.53 → 79.01 ms with exact fields and replays. [Measured result and limits](docs/retained-field-reuse-result.md) |
| **Opt-in retained reuse in shared native batches** | Two independently prepared retained fields use their own old shape or safely rebuild; publish child IDs and take one stock step. Two compatible sources cut the tested batch median from 81.27 → 47.23 ms; mixed fallback remains exact. [Measured result and limits](docs/batch-retained-reuse-result.md) |

**Still unqualified:** full structural mechanics, a playable game or
production renderer, and the strict Gate 1 timing ceiling. The
[late-impact pile test](docs/settled-pile-rejected.md) woke debris but
didn't meet its rearrangement threshold; it remains a rejected opt-in
diagnostic, not a passing regression. Replay and the toy load rules
remain off in the default build.

**Two separate checks.** [Research correctness](docs/research-correctness.md)
runs ordinary regression tests plus the opted-in replay, gravity, bending and
support-graph labs, without enforcing a timing budget. The
[historical Gate 1 workflow](.github/workflows/gate1.yml) still runs the
216-body checks with the original strict performance requirement.
A green correctness check cannot turn the historical gate green.

## Historical Gate 1 result: Cycle 6

The retained engine improved narrowphase throughput **7.55×** over the
frozen Cycle 5 run. At eight total threads, the recorded physics timing was
**8.196 / 32.693 / 44.227 ms** median/P99/maximum against the unchanged
maximum target of **<4.5 ms**. All three Cycle 6 candidates are complete.
The two-substep experiment is rejected; four substeps remain the default.

Archived baseline branch: `research/gate1-baseline`. Retained measured
engine: `7c0a60e4c18e8c38d25c75f6fac8beb8d9594dfd`. See the
[Cycle 6 report](docs/cycle6-status.md),
[machine-readable summary](reports/cycle6-summary.json),
[thread matrix](reports/cycle6-attempt2-results.json),
[independent audit](reports/cycle6-attempt2-audit.json), and
[debugging ledger](reports/debug-ledger.md).

| Check | Four substeps, tested at 1/2/4/8 threads |
|---|---:|
| Fixture | 216 unchanged irregular chunks over an infinite analytical plane |
| Completed ticks | 360/360, finite state, no motion-budget abort |
| Independent SAT overlap / floor intrusion | **26.870541 / 6.022347 mm** |
| Sleeping at five / six seconds | **210/216 / 210/216 (97.2222%)** |
| Actual warm matches / generated rows | **435,155 / 471,118 (92.3665%)** |
| Reset and replay | Exact reset; **360/360** within and across thread counts |
| Physical trajectory versus Cycle 5 | Exact initial state and all **360 hashes** |
| Geometry work | One discovery per substep; zero mid-solver/final refreshes |
| Eight-thread peak engine capacity / process RSS | **59,284,116 / 62,210,048 bytes** |

The user's explicit Cycle 6 regression floor is SAT <=27 mm and >=97% sleeping
at five seconds, with exact reset/replay. It passes. The historical strict
25 mm/all-body-sleep gate remains separately recorded as a failure; the timing
goal has not changed.

| Candidate 2 total threads | Median ms | P99 ms | Maximum ms | Narrowphase % |
|---:|---:|---:|---:|---:|
| 1 | 35.012675 | 131.675195 | 148.175604 | 95.8238% |
| 2 | 18.059477 | 78.713676 | 93.454421 | 92.3364% |
| 4 | 12.502544 | 43.174859 | 46.404231 | 86.8170% |
| 8 | **8.196379** | **32.692717** | **44.227276** | **79.1673%** |

The fresh Cycle 5 baseline is 43.466228/197.885571/236.734792 ms. These are
sequential single observations on a shared AMD EPYC 9V74 host with nine logical
CPU slots available. N threads includes the caller. Independent geometry
observers run outside physics timing. Results do not guarantee another machine's
latency.

Profiling led to scalar-only field probes, conservative ordered projection
pruning and deterministic parallel pair discovery. Results merge in sorted pair
order before serial wake, cache and solver work. The accepted runs preserve
collision arithmetic, solver settings, sleep conditions and physical trajectory.

Two substeps fail substantially: **81.236104 mm SAT**, **17.123801 mm floor
intrusion**, **1/216 asleep at five seconds**, and **15/216 at six seconds**.
Their mutually identical 1/8-thread hashes establish deterministic failure, not
qualification. The [rejected experiment](reports/cycle6-attempt3-results.json)
and [minimal static peak repro](reports/cycle6-attempt3-peak-repro.cpp) are retained.

The unchanged six-cube prerequisite still passes: **7.340305 mm SAT**,
**91.7354% warm reuse**, persistent 6/6 sleep at **1.866667 s**, and 360/360 replay.
The full report explains memory accounting, the remaining serial solver cost,
static-repro limits and all measured configurations.

## Build and verify

A C++20 compiler, the standard library and platform thread support are sufficient.
The evidence wrappers also use Python 3 and Git. No API key, graphics driver or
network connection is needed to build or run the engine. The default is four
substeps and one thread.

```sh
make -j2
make test
python3 tests/test_cycle6_assessment.py
python3 scripts/run_cycle5_column.py --label local-column
python3 scripts/run_gate.py --label local-t1 --threads 1 --substeps 4
python3 scripts/assess_cycle6.py --label local-t1
python3 scripts/run_gate.py --label local-t8 --threads 8 --substeps 4
python3 scripts/assess_cycle6.py --label local-t8 --reference reports/local-t1.csv --require-performance
```

Run these as separate commands. `run_gate.py` retains the historical strict gate
and currently returns nonzero. `assess_cycle6.py` separately checks the current
user-authorized floor; `--require-performance` also enforces the unchanged timing
target. Evidence labels cannot be reused. Smaller body/frame counts are diagnostic
runs and cannot qualify the 216-body gate.

From a source archive without Git metadata, use the benchmark directly:

```sh
./build/gate1_bench --output reports/local --threads 8 --substeps 4
```

An alternate CMake setup is supplied:

```sh
cmake -S . -B build/cmake -DCMAKE_BUILD_TYPE=Release
cmake --build build/cmake --parallel 2
ctest --test-dir build/cmake --output-on-failure
./build/cmake/gate1_bench --output reports/local-cmake --threads 8 --substeps 4
```

The Make build and tests were executed; CMake was not executed in this sandbox.
CI retains historical strict results, assesses the Cycle 6 floor and serial-vs-
parallel replay, and still fails while the maximum-step performance gate fails.

## Project layout and engineering rules

Specifications live in [docs/specs](docs/specs/), plans and research in
[docs](docs/), the engine in `include/voxics/` and `src/`, benchmarks in `apps/`,
components and the independent SAT observer in `tests/`, evidence runners in
`scripts/`, and measurements/reproductions in `reports/`.

- The brickmap remains authoritative. Tier-1 contacts use quantized local SDFs
  and bounded manifolds with explicit failures.
- Full mass/inertia updates and dirty-brick reset preserve replay-relevant state.
- Fixed ticks, canonical action/contact order and state hashes make failures
  reproducible. Thread scheduling must not change physics.
- No hidden damping, forced sleeping, box-only collision substitutes, scripted
  structural failure or premature graphics work qualifies a gate.
- Budgets are targets; reports distinguish observations from broader guarantees.

Historical reports remain available for [Cycle 5](docs/cycle5-status.md),
[Cycle 4](docs/cycle4-status.md), [Cycle 3](docs/cycle3-status.md),
[Cycle 2](docs/cycle2-status.md) and [Cycle 1](docs/status-cycle1.md).
This engine implements its algorithms from cited primary literature and does
not embed an external rigid-body engine.

### Headless support-edit smoke test (not Gate 2)

`make support-check` exercises the shipped event queue, static voxel edits,
sleep/wake, free fall, contact, and snapshot replay in a tiny paired scene.
One edit clears 24 side voxels from a shelf. An equal-sized edit under the
same resting block takes away contact support. The block is a separate rigid
module from the start: this does not claim structural fracture, rendering,
or a change in the Gate 1 qualification. The two cases must pass exact
180-tick replay after a warm reset and match across one and four threads.
To inspect both trajectories, run
`./build/support_edit_check /tmp/voxics-support.csv`.

### Read-only voxel connectivity lab

`make connectivity-check` tests an optional research analyzer against a dense
voxel oracle. It labels face-connected islands *within* each active 8³ brick,
then joins only matching occupied faces across bricks. Provide any explicit
anchor coordinates; an island is anchored exactly when it contains at least
one of them. Edge/corner contact alone does not join islands. Component
coordinates and cells are canonical, independent of insertion order.

The fixtures include a formerly connected shape whose side edit stays
anchored while a bridge cut disconnects ten cells. This is a full topology
rebuild and returns cell lists, not incremental fracture or capacity/stress
simulation. It does not spawn rigid bodies, change World, or pass a gate.

### Isolated island-to-body handoff

`make fragment-check` starts with one 162-cell anchored shape. After removing
one side cell or one bridge cell, the lab crops the surviving islands out of the
edited `BrickMap` and initializes a **new** physics world with the returned
geometry and poses. The side edit emits one fixed island. The bridge edit emits
an anchored island and a free 4³ voxel body: actual engine gravity and contacts,
not animation, determine its motion. Run
`./build/test_fragment_handoff fragments.csv` for both 180-tick traces.

The adapter preserves packed materials (including flag bits), voxel size,
world-space cell locations, and the parent's instantaneous rigid velocity
field. A rotated, mixed-material test independently sums individual cube mass,
linear/angular momentum and kinetic energy and compares them to native child
bodies. Optional anchors only classify islands: no force, capacity, strength
calibration, sleeping transfer, or ongoing World mutation is introduced here.
The next integration question is how to replace a live body at a fixed tick
without retaining stale contacts and while preserving snapshot/reset semantics.

Optional visual receipt (Python/Pillow only for the contact sheet):

```sh
./build/test_fragment_handoff fragments.csv geometry.csv
python3 scripts/fragment_contact_sheet.py geometry.csv fragments.csv handoff.png
```

The sheet plots measured body cell centers and orientations at ticks 0, 12 and
180. Teal/amber are diagnostic anchor states rather than material colors. The
engine and all native tests build without Python or image dependencies.

### Live-world static split experiment (sandbox research)

`make live-split-check` applies a single cut to an existing static voxel body
between simulation steps after 40 ticks. The side cut leaves the structure in
place. The bridge cut keeps the anchored 97 cells on the same body ID and
releases a 64-cell rigid body into the same world. The test covers unrelated
sleeping bodies, waking an old support neighbor, rejection without state
mutation, exact rollback to the warmed pre-edit snapshot, and 180 subsequent
ticks matching across both replay and one/four total threads.

This lab path copies the entire world for atomic publication and rebuilds
connectivity. It is not the latency-bounded engine path. It accepts connected
static parents with one retained anchor island; dynamic parents, absent or
split anchors, and pending events on the parent fail closed. It does not add
stress-driven fracture or change the normal cut or solver. Gate 1 acceptance
criteria and status are unchanged. No renderer or gameplay is implemented here.

### Staged live wall lab

`make staged-wall-check` applies three individual voxel edits to a single
live 488-cell wall: a side edit releases nothing, then two later edits
separately free 64-cell pieces. The retained wall keeps its original ID,
anchor cells, and grid pose; the first piece is already asleep when the
second is released. The test checks every surviving packed cell and world
position at each handoff, per-edit mass conservation, free-fall at the
first six ticks of each release, landing/sleep, and exact rollback across
all three edits. The 290 live ticks and three edit-boundary hashes also
match between one and four workers.

Optional measured trajectory and grid-space/world-space voxel snapshots:

```sh
./build/test_staged_wall wall-trace.csv wall-geometry.csv
```

These are synthetic controls for the isolated static-body split transaction.
They do not implement stress fracture, production edits, or a playable level.

### Dynamic rubble-contact lab

`make rubble-contact-check` cuts the same 64-cell piece loose in two otherwise
matched live worlds. The aligned case lands on an already sleeping dynamic
108-cell piece and wakes it through real contacts; the offset control misses
it and goes directly to the floor. The test requires a native positive
normal-impulse pair in one case and none in the other. Measured snapshots,
independent voxel overlap, material preservation, final rest, exact rollback
and one/four-worker traces are documented in
[the dynamic rubble receipt](docs/rubble-contact-status.md).

`./build/test_rubble_contact rubble-trajectory.csv` emits per-tick body
transforms, contact/impulse counts, settling flags and state hashes.

### Optional authored replay driver

Play through the synthetic staged wall from a small data file, without editing
or recompiling a C++ scene:

```sh
make build/voxics_replay
./build/voxics_replay examples/staged-wall.voxreplay --threads 4 > wall.jsonl
make replay-check
```

The default build does not build or run this executable.
[Replay format and exit codes](docs/replay-lab.md).

### Three-piece staged rubble chain

`make rubble-chain-check` exercises two live staged edits. The first makes a
two-piece stack; the second either drops a third piece onto that stack or
releases an identical offset piece. The hit wakes both sleepers, transmits
positive contact impulses through both dynamic links, and settles into a
persistent three-piece stack. The miss does not move the earlier stack.
[Measured receipt and raw trace instructions](docs/rubble-chain-status.md).

### Lateral rubble spread

`make rubble-spread-check` releases three differently shaped voxel pieces in two
stages. In the contact case, native collisions against fixed deflectors send
pieces left, right, and away in depth; in the offset case they fall to the floor
with only small lateral motion after landing. Neither case adds angular or
linear launch impulses. [Measured receipt and trace instructions](docs/rubble-spread-status.md).

### Opt-in synthetic gravity links

`make gate2-gravity-check` runs the first **bounded** Gate 2 proof. An optional
controller reads a toy link's total downstream weight and automatically calls
the existing native split only when that weight strictly exceeds the link's
authored capacity. The same geometry holds with a stronger matched setting
and at zero gravity. This is neither bending nor full Gate 2.
[Protocol](docs/gate2-gravity-toy-protocol.md) · [Measured results](docs/gate2-gravity-toy-result.md)

### Opt-in synthetic bending links

`make gate2-bending-check` tests a planar bending moment rather than the
vertical gravity-link weight threshold. Both matched shapes carry the same
total weight and have the same link capacity; a mass shift farther along the
same voxel arm changes the moment and opens only the long effective arm.
[Protocol](docs/gate2-bending-toy-protocol.md) · [Measured results](docs/gate2-bending-toy-result.md)

### Opt-in synthetic support redistribution

`make gate2-support-graph-check` verifies an actual change in load when a
native edit removes one of two routes to an anchor. The same 12-unit cargo
starts with loads 4 and 8. After one authored edit the surviving route
carries 12 and opens only if its own capacity is lower.
[Protocol](docs/gate2-support-graph-protocol.md) · [Measured result](docs/gate2-support-graph-result.md)

### Isolated floor support (research branch, opt-in)

See the [integration and test record](docs/plane-support-epoch-integration.md).
The benchmark option `--research-floor-support` is off unless requested; it
does not mark the unchanged strict Gate 1 as passed.
