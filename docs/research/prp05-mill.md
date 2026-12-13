# PRP-05 • The Mill

This continues the [end-to-end game experiment](prp05-multistory.md).
The previous Yard 04 and every frozen gate remain separate workloads.
The visual target is the *behavior* in the supplied 46.52 s, 1280 × 720,
60 Hz reference. The video is not redistributed here.

* At about five seconds there are rough holes in different stories, debris in
  motion and a largely intact end wall. A click needs a position and a radius.
* By 16 seconds there are connected islands of masonry around an exposed
  room section. The roof and the interior need to be made from the same
  editable volume as the outside.
* Around 30–34 seconds a section several rooms wide travels together,
  strikes earlier rubble and breaks down. At 42 seconds parts still stand.
  Count distinct contacts, retained volume and final motion. A whole
  building disappearing at once wouldn't reproduce this behavior.

## Early diagnostic runs

These are development measurements on the same four-core-quota Xeon
Platinum 8573C cloud machine as Yard 04. Tests here isolate individual
stages and cannot establish end-to-end frame rate.

The original mill asset is a connected set of 342,114 occupied 0.1 m cells.
An independent count gives 345,996 exposed unit faces. The initial greedy
mesh reduced that to 11,275 quads and the 2,566 exact occupied runs
reproduced the volume. A test opening at (1.5, 8, 3.8) exposed 286 new
cross-section faces. A new ray reached the partition at z = 0.2 and the
entire skin still matched the independent face count, 345,064.

The first support-only prototype distributes weight through 1,529 free
elastic nodes plus the grounded ones. Peak demand was 0.76 of capacity
on an untouched building. One rough spherical edit left 337,555 cells
attached. Over ten edits, gravity and redistribution eventually separated
a 70,715-cell island. This test had no contact response.

### Clearance and load transmission

Enabling the rigid solver revealed an important failure. Merely removing
a connection creates two perfectly interlocking surfaces. Most large
sections stayed wedged in place after separating. In this diagnostic
the final detached collection averaged just 0.07 m of downward motion
weighted by surviving rigid mass. Converting one, two and three layers
near failed interfaces to loose crumbs was insufficient. Even three
layers only produced 0.30 m. Breaking individual bonds earlier also left
large sections wedged in place.

The next experiment applied the moments of actual contact impulses to
the free section. Sustained bending and sudden impact energy could each
fracture a connected piece. A low resistance cleared the jam but left
only 461 cells in two surviving rigid bodies. Smaller fragments needed
a higher ratio of fracture energy to mass. A sweep of three bending
limits and three size corrections exercised the same ten edits. One
intermediate case retained 39,051 cells in 99 rigid bodies, with 9.09 m
of mean vertical motion, 417 impulses against previously grounded
debris and a sampled solver overlap of 12.24 mm. These were impulse
events, not 417 distinct pairs. There was no independent penetration
audit at this stage. Small chips were counted but not simulated yet.

## First playable mill

Build with `make -j2 mill`. `make mill-check` checks the standing building,
a trim, interior picking, mesh accounting, worker parity in the renderer,
input round trips, branching and reset. `build/test_mill --full` adds an
independent 15-axis voxel overlap test and a one-versus-four worker
comparison after every tick. `python3 tests/test_mill_desktop.py` uses
Xvfb, Python Xlib and Pillow to send real mouse and keyboard events to
the Make target. Pass `--exe build/voxics_mill` to exercise save and drop
in a temporary folder. The portable build script uses POSIX MinGW-w64
and a supplied SDL2 MinGW x86-64 development tree.

### Optional OpenGL player

Run `make mill ARGS=--gl` with a desktop OpenGL 3.3 core driver. Leave
off `--gl` to use the software player. Both use the same camera,
input, collision system, 60 Hz integration and `.mill` takes. Press D
to run the example, then click to take over. A new opening can expose
a room or the far side of the structure. K saves inputs. T replays
them. R starts over. The GL option requires a window.

The renderer uploads a panel list once for each immutable skin. A
strong reference keeps the skin alive as long as its buffer is in
use. Every view walks the current instances in order, with separate
poses even for instances that share a skin. Chips use a separate
instance stream. The shadow and eye passes consume the same geometry.
The collision index can finish during upload and the shadow pass.
The renderer checks publication before painting the scene. The
camera view receives material textures, contact shading, dust and
the same controls as the software player. The two renderers have
different lighting and rasterization.

Use these commands to test a driver and compare the entire demo.
Run the desktop test in an environment with Xvfb, Python Xlib and
Pillow. It creates its own X display. The GL fixture uses the
current desktop. In a headless X11 job use `xvfb-run -a make mill-gl-check`.

```sh
make -j2 build/voxics_mill build/test_mill_gl
make mill-gl-check
python3 tests/test_mill_desktop.py --exe build/voxics_mill --gl
build/voxics_mill --bench --verify --frames 2700 --csv cpu.csv
build/voxics_mill --gl --bench --verify --frames 2700 --csv gl.csv
python3 scripts/report_mill_frames.py --same-world cpu.csv gl.csv
```

For a saved session add `--plan take.mill` to each run. Increase
`--frames` for a longer take. The comparison checks every simulation
hash at integer precision, physical and material counts, painted
revision and motion phase. The GL verification path also reads the
actual panel and chip buffers back on each view. The small fixture
changes a panel without changing its length and checks that verification
rejects stale storage. It also checks a cancelled publication, instance
retirement, coplanar draw order and two poses of one panel using
framebuffer pixels. These checks cover different failure modes.

For a timing run omit `--verify` and `--raw`. GL benchmarks call
`glFinish` before swapping so the total includes pending driver work.
The individual GL pass timers measure CPU command submission. Interactive
play leaves synchronization to the driver. Use `--paced` to include the
60 Hz pacing policy. The report separates active work and intervals
between submissions. Inspect the SDL driver line for software rendering
before interpreting any measurement as hardware performance.

### Cut and fracture model

The fixed 60 Hz tick is independent of draw time. A click traces through
the visible surface into a rough sphere in world space. Only the edited
tiles and their neighbors rebuild the greedy skin, new exposed faces and
exact box decomposition. A local cut can split a patch. Face adjacencies
are rebuilt and the new fragments inherit previous bond damage. A
preconditioned conjugate gradient solve distributes weight through
vertical elastic degrees of freedom. Directional compression, hanging
and shear capacities depend on material and the remaining face area.
Overload accumulates. Contact shocks can also break nearby bonds.

Connected free regions inherit their parent velocity and rotation. The
rigid solver uses oriented occupied solids, clipped manifolds, up to
eight contacts per pair, full inertia, gravity and friction. Two layers
at separated interfaces crumble. Small regions go to a distinct one-way
ballistic chip simulation that samples moving pieces, standing cells,
the floor and earlier deposits. These give mass and visual volume to
the pile but cannot arrest a falling room. The independent clearance
numbers are for rigid pieces against each other, the building and floor.
No rigid-contact accuracy claim applies to the chips, dust or artwork.

### Whole-frame diagnosis

[Logs and frame records](../../reports/prp05/mill/initial) include the
baseline, two subsequent measurements and the timing of intermediate
trials. The command was `build/voxics_mill --bench --csv run.csv` on a
private 1600 × 1000 Xvfb screen with an SDL2 2.32.4 X11 window, 1280 × 720
software rendering, input polling, center picking, HUD and surface update.
Debian 13, GCC 14, `-O3 -DNDEBUG -ffp-contract=off`, Xeon Platinum 8573C
VM, four-core quota. Three draw workers and one physics worker unless
specified. Physics and capture run concurrently with the presentation
of the previous immutable frame. Times overlap and cannot be added.
No GPU, display refresh or audio was measured here.

Each unpaced diagnostic used 60 warm-up frames, reset, 2,220 consecutive
one-tick frames, no skipped simulation time and ten edits. Moving frames
end with at least one awake rigid body. The five-second interval covers
ticks 1,601–1,900 whether or not a body is awake. These are single trials
subject to host load. Placing two workers on physics in addition to three
on drawing oversubscribed the quota and gave the worst result.

| Version | Moving fps | Main change |
|---|---:|---|
| baseline | 48.14 | full software draw and SDL default presentation |
| present1 | 51.24 | explicitly request the software window surface |
| present2 | 33.32 | same with a second physics worker |
| lit1 | 54.33 | cache ground and use vector shadow and contact passes |
| prism0 | 68.01 | replace chip box draw lists with triangular prisms |
| prism1 | 68.86 | small-region threshold 320 cells, substep travel target 95 mm |

| Moving | samples | whole p50 / p95 / p99 / max ms | >16.67 ms | physics p50 / p95 / p99 / max ms | >4.5 ms |
|---|---:|---|---:|---|---:|
| baseline | 600 | 19.95 / 29.57 / 39.25 / 92.20 | 453 | 11.08 / 26.57 / 33.66 / 85.64 | 439 |
| prism0 | 600 | 14.16 / 23.75 / 31.28 / 87.50 | 139 | 8.15 / 21.09 / 26.96 / 86.37 | 401 |
| prism1 | 667 | 13.17 / 23.88 / 46.07 / 76.34 | 137 | 8.07 / 21.09 / 34.58 / 73.20 | 449 |

The first five versions share hash 9122482425529435722. Both the
substep choice and the treatment of small fragments affect the trajectory.
A 12-way physics-only sweep (`tuning.txt`) measured 300 active frames,
checking maximum solver overlap and the fate of detached material. The
61 mm / 320 case exceeded 47 mm and was excluded. Independent checks
of prism0 gave 9.48 / 4.54 / 2.22 mm maximum overlap and 99/99 settled.
Prism1 had 13.86 / 11.99 / 2.76 mm and 58/58 settled. The first 95 mm
trial used hash 16028787253707043448. Including stored load, strain, chip
state and dust in the hash gave 9431021622571351019 on the same trajectory.

Prism1 took 24.37 s for 37 s of simulation. The busiest five seconds
averaged **59.8 fps**, with 112/300 frames over budget. The moving mean
alone is insufficient evidence of consistent 60 fps. Another visible
issue was excessive roof overhang once an entire side fell. The scalar
elastic model can carry vertical force without accounting for the
associated lever arm. Both problems need further work. Historical
gate status is unchanged.

## The terrace and the falling roof

[Run records](../../reports/prp05/mill/terrace) cover these experiments.
The site now has 348,751 occupied cells. Each landing, tread, window and
handrail has material, mass, visible surfaces and collision volume.
The switchback opens into rooms. Its first version put 6.28 times the
capacity through a decorative connection before a single edit. Correcting
where the stairs actually join the wall and grouping short sections of
each flight allowed the complete undamaged building to stand.

Three observations informed the next solver revision.

1. **Overhang.** In a damaged test case 92.6% of the original roof stayed
   attached despite much of the structure beneath it having fallen.
   Simply weakening the roof produced excessive motion on some trials.
   Each elastic patch now transmits the horizontal first moment of its
   weight and its incoming reactions. Descending sag order is acyclic.
   The residual moment about the actual outgoing faces increases demand
   on the supporting connections. This is a game approximation to bending.
   It has one elastic degree of freedom per node, with empirical joint
   capacities. It does not solve deformation of a continuum.
2. **Contact.** A new mix of wide panels and long beams exposed two cases
   of motion outside the two-cell guard. Every pair of near runs now
   stores a separating feature, including when the clipped witness set
   is empty. The proposed change in projected support uses the linear
   rotation of the original corners plus a conservative half-angle-squared
   remainder times radius. An inadmissible step retries a shorter interval
   from the original velocities and warm start, on the same candidates.
   Only accepted intervals commit impulses, damage and pose. There is no
   extra geometry discovery in the solver. The two failing trajectories
   then finished with 64/64 and 59/59 bodies settled, independent overlap
   peaks of 8.84 and 7.75 mm. The 200 mm travel guard remains active.
3. **Fragment scale.** The first stair trial left 40 resting rigid pieces
   out of 103 at peak and 14,916 small chips. It had 379 secondary
   fractures and 234 impacts into earlier rubble. Independent peaks were
   6.72 / 2.64 / 6.68 mm for moving, retained and ground contacts.
   Its busiest five seconds ran at just 42.86 fps. A sweep varied the
   cutoff for the granular layer, bending resistance and response at
   roof and gable joints. A single scale for all gable joints repeatedly
   overburdened the thin seam to the roof. The retained trial uses a
   560-cell cutoff, distinct gable-to-roof and gable-to-wall coefficients,
   and full collision runs for the remaining connected bodies. It leaves
   10.4% of the original roof attached and 42,138 cells in 43 rigid
   fragments. The independently measured peak was 7.80 mm.

`joints.txt` records the initial peak, untouched failures, first failure,
first and last moving ticks, retained roof percentage, voxel and body
counts, impact and fracture events, percentage height loss, solver and
independent overlap (mm), run time, structural cost, five-second physics
mean (ms), travel (mm), final hash and any retries. A zero SAT column on
a sweep is **unmeasured**. `islands.txt` records the scale and connection
sweeps. Entries marked early or with a motion error are rejected trials.
Times for these single-world diagnostics exclude presentation.

### Rubble and rest

The granular layer keeps its one-way approximation. A fragment is a
small oriented prism for drawing and an approximate sphere for motion.
It can land on the top of a hashed granular bed, on the analytic floor,
or against current cell ownership in a moving piece's local frame.
This model does not feed momentum back into a wall. A falling wall can
displace loose chips, and can hit other rigid rubble. The penetration
audit applies to the exact rigid runs and standing volume only.

An initial long run had hundreds of chips still chattering. Higher
friction alone left over a hundred moving. The code now tests whether
the static friction and rolling resistance bounds can cancel translation
and spin at an actual contact. It reuses a hold only while the support
remains at rest and gravity is within that cone. Scanning intervening
cells along each axial probe stopped wider pieces passing halfway through
thin surfaces. The last chip in this test was caught between two walls.
A weighted combination of the two supporting normals can hold a wedged
piece. Either support disappearing or waking invalidates that hold.
There is no elapsed-time cutoff on a flying chip. See `chips.txt` for
the coefficient tests and the 3,000-tick check.

### Software performance

The recurring comparison is the original ten-input take at 1280 × 720
under the same X11 and SDL conditions as above. The first cache trial
on the old site reached 71.82 fps for the five-second interval without
changing the simulation hash. Opaque static color, depth and sun depth
can be reused, with moving geometry, relighting, dust and HUD drawn on
top. A cold-vs-cached comparison found 36,254 stale sky pixels after
orbit, home and an edit at 959 × 541. Keeping the horizon associated
with the current view on a cache hit corrected it.

On the larger building the first two 560-cell trials gave 46.79 and
38.37 fps for the same interval. Instrumentation counted about 156,700
hierarchy visits per tick, rising to 298,400 during the largest impacts.
A common rotation basis for each pair avoids rebuilding the 15 axes for
every run. The new test compares the resulting witnesses against 12,800
individually transformed run pairs. Branchless bounds, packed floats,
SIMD bounds and temporal lists of nearby runs did not consistently
reduce collision cost (`bvh.txt`). The latter retained too many candidates.
A coarse bit mask for occupied blocks and their six axial neighbors
cheaply rejects empty chip probes without skipping any actual owner.
Old bits can add work, but never suppress a hit.

| Trial | Draw + physics | Moving fps | Five-second fps | Frame p50 / p95 / p99 / max ms in five seconds | Misses / 300 |
|---|---|---:|---:|---|---:|
| rest1 | 3 + 1 | 93.70 | 65.06 | 12.98 / 26.29 / 54.99 / 134.84 | 76 |
| rest1-22 | 2 + 2 | 88.14 | 67.30 | 14.02 / 22.05 / 27.04 / 36.07 | 91 |
| rest1-31 | 3 + 1 | 82.06 | 60.62 | 15.16 / 27.69 / 41.70 / 56.09 | 114 |
| rest1-21 | 2 + 1 | 70.23 | 56.97 | 16.33 / 25.72 / 34.72 / 47.03 | 136 |
| rest1-32 | 3 + 2 | 93.64 | 73.78 | 13.21 / 20.26 / 24.66 / 37.17 | 64 |

These runs precede the idle-bed skip and sky correction. They all ended
at tick 2,220 with hash 978272044109666142. Each contained 880 moving
frames and used the same 300-frame interval. The first 3 + 1 run took
10.52 / 25.78 / 38.81 / 118.70 ms of physics during this interval,
exceeding 4.5 ms on 287 frames. All run distributions, host counters
when available and compressed per-frame CSVs are alongside
`measurements.txt`. The large run-to-run variation and long frames
motivate more work. No historical physics gate is reclassified.

A further test replayed the same 300 immutable frames through multiple
rasterizers. Binning debris by 48-pixel row groups was pixel-exact but
took 26.21 ms vs 26.20 ms on one worker. Changing the group to 24
pixels also changed 24,018 pixels in total due to scanline rounding.
Neither was adopted.

### Checkpoint checks

The [verification log](../../reports/prp05/mill/terrace/verification.txt)
contains the 2,700-tick run. One and four physics workers match after
every tick. The 119 counted strikes are impulses between falling rigid
material and previously grounded debris. Rigid motion ends at tick
2,122 and the last moving chip at 2,586. All 43 rigid pieces and 11,190
chips are at rest through tick 2,700. Of the original mass, 37.39% is
still part of the structure. Mass-weighted height fell by 57.61%.
Independent peak overlaps were 7.7971 / 3.2171 / 2.5906 mm. Maximum
substep travel was 95.1 mm. Other sequences of cuts can produce different
contacts and need independent checks.

The Make default build and tests, `yard-check`, `collapse-check`,
`mill-check` and the earlier collapse benchmark also ran. The interactive
desktop tests used Xvfb with both the Make entry point and the native
Linux program, then the cross-built Windows executable under Wine.
The latter checks the Win64 client code path without measuring a Windows
PC or a physical display.

A final post-fix 3 + 1 trial (`rest2`) gave 78.6 fps in motion,
58.95 fps for the busy interval and 106 misses in those 300 frames.
The five-second frame percentiles and maximum were 14.78 / 32.32 /
48.61 / 62.79 ms. Physics took 12.19 / 28.10 / 36.03 / 61.80 ms
and exceeded 4.5 ms on 286 frames. Timing is still a work in progress.

## Material ownership

The [capture and replay guide](prp05-publication.md) includes an independent
input and the same-host reference check. The [first measurement series](../../reports/prp05/mill/ownership/frames.txt)
keeps all trials, including stalls. [Context](../../reports/prp05/mill/ownership/context.txt)
records worker counts, SDL backend, completion, host CPU and cgroup counters.
[Correctness](../../reports/prp05/mill/ownership/tests.txt) and
[material receipts](../../reports/prp05/mill/ownership/live.txt) are separate
from time trials.

We tested three explanations for the largest hitch. Sorting by cell after
each split was expensive. A sparse set of source ordinals retains the exact
reduction and greedy meshing order. Precise tile invalidation alone was
insufficient. The large connected release was also paying for per-cell
support repair. Each support patch now remembers its tile coverage and
potential outside faces. A whole patch can retire in one operation.
A scan of X runs labels large components. The original flood order stays
in force for small fragments and impulse sums. The third issue was
serializing independent work. After the final ownership decisions the
load solve and private geometry jobs can overlap. Both products for every
changed owner come from the same immutable map. A shape-count check
precedes handoff. The rigid and chip collision indices are available
before the first contact query. Solver membership, cut radius, physics
timestep, limits and history are unchanged.

Every removed source maps to a specific secondary recipient. Its original
tag is retained even for chips with multiple finishes. At all 183 material
changes the tests checked parent identity, all 348,751 cells, the inventory,
the occupied boxes and every exposed unit face. The builds also ran the
default tests, Yard and collapse controls, the independent contact audit,
and the opt-in CMake address and undefined-behavior sanitizer checks.

### First update timings

Debian 13 cloud VM, Xeon Platinum 8573C, five visible CPUs with a four-core
quota. GCC 14.2 with `-O3 -DNDEBUG -ffp-contract=off`. Native SDL2 X11 under
Xvfb, 1280×720 software rendering, 60 warmup and 2,220 consecutive measured
ticks. No discarded simulation time. Use the following commands for the
three draw and two simulation worker setting.

```sh
make -j3 build/voxics_mill
build/voxics_mill --bench --workers 3 --physics-workers 2 --csv build/window.csv
python3 scripts/report_mill_frames.py build/window.csv
```

`ownership_ms` runs from step entry through the last change of owner.
`ready_ms` continues through surface and collision publication including
the spatial indices. It includes contemporaneous structure work.
`tree_ms` measures just the index stage. `tree_caller_cpu_ms` covers
only the issuing thread where available. All durations are wall time
except that one CPU column. Mesh and structure timings apportion an
overlapping interval. Summing the column percentiles is invalid. In this
first series, the renderer painted the previous immutable scene concurrently
with the next simulation step. For the current handoff see below.
Window work includes input,
drawing and presentation. Work rates exclude a deliberate rate limiter.

| Trial | Updates within 16.67 ms | Update p50 / p95 / p99 / max, ms | Ticks 1601–1900 work fps | Late frames in those 300 |
| --- | ---: | --- | ---: | ---: |
| dual1 | 182/183 | 2.279 / 8.673 / 12.532 / 17.872 | 72.74 | 51 |
| dual2 | 182/183 | 2.262 / 7.041 / 15.984 / 28.386 | 75.95 | 46 |
| dual3 | 183/183 | 2.135 / 7.126 / 12.293 / 15.357 | 83.05 | 31 |

The `hand` trials used serial hierarchy construction. These
used the draw and simulation team sizes recorded
in the context file. One of 915 updates missed, at tick 908 in `hand3`,
35.69 ms including 32.25 ms building collision indices. The same update
in the two `watch` trials with a caller CPU clock spent 2.05 and 1.29 ms
on those indices. The cause of the stall remains unknown. The `dual`
trials parallelized independent trees. Their misses were tick 1616
(92,746 transfers, including 89,373 in a single new body) and tick
1201 (18,722 transfers). The historical 4.5 ms physics objective is
still exceeded often. Average throughput alone cannot establish a frame
deadline guarantee.

`event1` applies the 183 captured updates four times using the same
products and hierarchy algorithms with two workers. It includes input
validation, material tracking, residual geometry, all new member shapes,
the hierarchy and the swap. The 732 calls took 0.831 / 2.601 / 4.208 /
8.013 ms at p50 / p95 / p99 / max, 0 misses. These isolated updates
start with the host's release decisions. They exclude the solve, input
decoding, image generation and presentation. A separate correctness run
compared live and replay receipts after every change.

### Same-tick handoff

With a frame already in flight the previous pipeline could paint through
an edit with the old surface. In the current default a cut, release or
impact split must finish its ownership transfer, exposed faces, mass,
collision shapes and spatial indices before rendering starts. The renderer
takes a read-only snapshot at that point. Motion then integrates concurrently
against those exact shapes. Mesh references in the picture stay valid
through the join. The two default teams include three draw workers and
two physics workers. Use `--direct` to wait for integrated motion as well.
Paused single steps also show the integrated result.

In the benchmark, `painted_tick` counts the current tick and
`painted_revision` identifies the last ownership change. The default
`pose_tick` is one less than `painted_tick`. This is the actual pose when
that tick's geometry commits. The reference image test uses completed
poses. `begin_ms` and `submitted_ms` bound the first window submission
for a change, including the snapshot, paint, HUD and SDL update. This
interval can end before the physics join. The benchmark advances once per
submission. In interactive play the clock may require multiple steps before
one paint. Every step still publishes complete products for physics.

The [handoff results](../../reports/prp05/mill/handoff/results.txt)
contain nearest-rank p50/p95/p99/max, misses, physics (4.5 ms), the full
frame and the change-to-submission interval. Reproduce the summaries with
`python3 scripts/report_mill_frames.py reports/prp05/mill/handoff/*.csv.gz`.
The same CPU VM, X11 on Xvfb at 1280 × 720, SDL2 software drawing,
60 warm-up ticks, 2,220 measured ticks, no discarded time. Runs A–C
were unpaced. P used `--paced` and ran for 37.000 s. D used `--direct
--workers 4 --physics-workers 4`. Hardware and counters are in
[context](../../reports/prp05/mill/handoff/context.txt).

| Run | Changes ready within 16.67 ms | Ready p50 / p95 / p99 / max, ms | First submissions within 16.67 ms | Moving work fps | Ticks 1601–1900 work fps | Late frames in those 300 |
|---|---:|---|---:|---:|---:|---:|
| A | 183/183 | 1.437 / 6.045 / 8.282 / 8.991 | 134/183 | 96.64 | 72.16 | 51 |
| B | 182/183 | 1.432 / 5.103 / 12.595 / 17.299 | 140/183 | 95.63 | 74.63 | 48 |
| C | 182/183 | 1.411 / 5.254 / 8.793 / 19.594 | 146/183 | 97.76 | 78.38 | 43 |
| P | 182/183 | 1.466 / 6.000 / 10.664 / 19.401 | 111/183 | 85.14 | 66.74 | 84 |
| D | 183/183 | 1.558 / 5.176 / 12.565 / 13.855 | 84/183 | 83.24 | 59.04 | 126 |

Each of the five runs submitted all 183 current revisions. All three
late publications occurred at tick 1616. Even the fastest of those five
publications still needed more time to draw and submit. In A, the
largest frame took 110.64 ms with 101.67 ms for physics. Further work
is needed on the worst frames.

The input and receipts were byte-identical to the earlier volume test.
An audited replay checked all 183 receipts. Applying those inputs five
times at two workers took 0.524 / 1.934 / 4.527 / 7.597 ms. All 915
transactions fit, including the 120 with at least 10,000 transfers.
Those timings exclude the host's solve and the window.

### Measuring a cut from input to display

For a 45 second test on a player machine, extract the package into a
writable directory. On Windows, open `measure_mill.cmd` to run the demo
or drop one saved `.mill` file on it. On Linux, run `./measure_mill.sh`
with an optional take path. From the checkout, build the player first
and run the corresponding file in `scripts`. Each run creates a new
`Mill-measure-*` directory beside the Windows launcher or a
`Mill-measure.*` directory in the Linux working directory. The player
writes `report.txt` and `frames.csv` locally. The normal game and saves
stay separate.

Read the pending edit count at the end. A nonzero count means the first
2,700 steps did not cover the whole take. Use `--bench --paced --plan
path/to/take.mill --frames 5400 --csv longer.csv` for 90 simulated seconds,
or choose the length you need. A run can take longer in real time. Closing
the window early leaves a partial result and a nonzero exit code.

The player reports all frames, frames with moving rigid bodies, the 300
consecutive ticks with the largest total frame time, and separate costs
for material changes. The rolling window follows your take. In the Python
report, `high` still means the original demo's fixed ticks 1601–1900 and
`slowest-A-B` is the window on this run, inclusive. The largest transfer
is chosen by cell count. Compare both the full frame and submission with
16.67 ms, including their misses. Work FPS excludes pacing sleep.

The current display can work on a private projection of the new panels
and fragments while the world finishes the collision trees. Only the
completed physical revision may write to the framebuffer. A rejected
commit leaves the destination untouched and invalidates the affected
cache. Use the following to measure the same edit timeline at 60 Hz.

```sh
make -j3 build/voxics_mill
build/voxics_mill --bench --paced --csv build/display.csv
python3 scripts/report_mill_frames.py build/display.csv
python3 scripts/report_mill_frames.py --enforce commit build/display.csv
```

The optional `--enforce` check exits with a failure for **any** miss
at the selected boundary. Run it once for each boundary of interest.
It also rejects missing measurements. Earlier CSVs can be read without
requiring a column that was added later.

| Boundary | Start | Finish | Samples |
| --- | --- | --- | --- |
| `ready` | World step | Surface, collider and ownership work is complete | Changed ticks |
| `commit` | Frame before input polling | World and display snapshot available together | Changed ticks |
| `submit` | Frame before input polling | First window submission showing that revision | Changed ticks |
| `frame` | Frame before input polling | Submission and integration both complete | All frames |
| `physics` | Simulation request on the worker | Simulation complete, excluding the snapshot | All steps, 4.5 ms |

The first four limits are 1000/60 ms. `frame_to_commit_ms` includes
input handling and queueing. In `--direct` it also includes integration
and final capture. `surfaces_ms` is elapsed time from step entry to the
private projection handoff. Zero means that handoff did not run.
`early_render_ms` and `commit_wait_ms` are already included in drawing
time. The latter includes checking the display barrier, even if the
collision index is already available. A measured submission ends at SDL
and gives no information about hardware scanout.

### How early preparation is charged

With at least two physics workers, the Mill can prepare one possible
large split at the end of the current tick. It uses only completed
stress, load and motion results. A new edit discards the proposal.
The next tick still decides which material leaves and where it goes.
The collision index and visible surfaces must commit for the current
tick even when a proposal misses.

Use `--no-prepare` with the same player and input tape to turn this
off. In the CSV, `prepare_ms` is part of the current `physics_ms`,
including the search and grouping even when no member qualifies.
`prepared_cells` counts the future member geometry built this tick.
`reused_cells` counts geometry accepted from the preceding tick.
It is included in `rebuilt_cells`, the amount published, including
replacement tiles. A proposed cell is never an extra physical cell.
The report shows any unused work and the slower **whole** frame of
each proposal and consumption pair. See the
[measurements](../../reports/prp05/mill/tide/timings.txt) for both
frames and their combined cost.

For an equivalence check use a different output file per run. Hashing
is expensive, so collect timing separately without `--verify`.

```sh
build/voxics_mill --bench --verify --frames 2700 --csv build/early.csv
build/voxics_mill --bench --verify --frames 2700 --no-prepare --csv build/late.csv
python3 scripts/report_mill_frames.py --same-world build/late.csv build/early.csv
```

### Drawing and lighting

The CPU renderer builds the shadow map and paints the unlit scene in
parallel after the collision index commits. Each worker owns complete
bands and respects the original order of panels and fragments. Lighting
begins after all shadow samples and neighboring depths are available.
Each band finishes its own contact shading and dust. On supported x86-64
processors the renderer tests up to 16 pixels at a time. The existing
eight-pixel and scalar paths remain available.

The CSV records elapsed time until the last shadow band finishes in
`shadow_ms`, including any concurrent painting. The remaining time until
both passes join is in `paint_ms`, along with any earlier preparation of
a private chip layer. The next two intervals end with the last contact
shading pass (`light_ms`) and the end of drawing (`dust_ms`). Some dust may
already have been drawn during lighting. These are wall-clock intervals.
For comparisons with older schedules use total drawing and frame times.
