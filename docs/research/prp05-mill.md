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
