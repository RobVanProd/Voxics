# First opt-in Gate 2 proof: total downstream weight

**What passed:** a compact fictional hanging voxel piece loses its unique
anchored load path under simulated gravity alone. The same geometry stays
connected with a stronger toy link. There is no scripted cut, impulse, timer,
or motion keyframe. **This tests total downstream weight against abstract
link capacity. It does not test bending, lever arms, mixed-mode stress,
progressive damage, redundancy, or a complete engine.**

The new controller virtually removes each marked connector on a read-only
copy of the retained map, finding the only detached island. It adds the
detached cells' normalized masses (toy reference density 128) and multiplies
by the magnitude of local downward gravity. If the load **strictly** exceeds
capacity, it commits a single highest-utilization opening at that fixed
boundary. Ties use canonical (z,y,x) order. The existing atomic static split
keeps the anchor body and cell identities, consumes just the marked connector
cell, then inserts the intact detached cells as a native rigid body. The
controller calls an ordinary World step. It has no remembered history outside
the world: marked cells that no longer exist are skipped.

The eligible input is intentionally narrow: a compact static connected
voxel body, at most 4,096 occupied cells and 64 cells along any axis, at most
32 marked links and 32 explicit occupied anchors. Each eligible link is an
unbranched vertical neck with exactly one independent island below it; the
model rejects alternate paths, nonlocal-down gravity, and unsupported
requests without advancing World. The general World, solver and defaults
were not changed. This lab rebuilds connectivity for its small fixture and
does not qualify performance or the historical strict Gate 1 benchmark.

| Frozen expectation | Observed load | Capacity | Outcome |
|---|---:|---:|---|
| Unit gravity, weak | 37 | 36 | Open at native boundary 0; 18 retained, 33 released |
| Equality control | 37 | 37 | Held intact for 220 ticks |
| Stronger matched control | 37 | 38 | Held intact for 220 ticks |
| Zero gravity, weak link | 0 | 36 | Held intact for 220 ticks |
| Half gravity, weak link | 18.5 | 36 | Held intact for 220 ticks |

The detached body follows the independently derived center of mass and
gravity-only trajectory through the first six ticks. It first naturally
sleeps on the native floor at tick **93**, with **0.751 mm** maximum sampled
floor intrusion in engine coordinates. Packed occupancy is retained, and
the last **60** state samples are at the exact same asleep pose. The
controller and World trajectories match for **220/220** ticks after reset
and across one and four configured workers in all five cases. Two competing
links also match the pre-frozen utilization/tie order. Bypass, sideways
gravity, bad metadata, and a queued cut on the source are rejected
without mutation. A plain World without the controller never opens a link.

The [independent protocol](gate2-gravity-toy-protocol.md) was frozen before
implementation tests. SHA-256:
`1bacb388aff66c4ce2116d201e924217e693a0d9707a9621d1130966c22bc4ff`.

```sh
make gate2-gravity-check
./build/test_gate2_gravity_toy gravity-poses.csv gravity-geometry.csv
```

The CMake lab is OFF by default. Opt in with
`-DVOXICS_LAB_GATE2_TOY=ON`, build, and run `ctest -R gate2_gravity_toy`.
Pose CSV records the evaluated source tick, number of live readings, load
(zero placeholder when reading_count is 0), any opening, rooted cells, native
grid/COM poses, orientation, velocity, sleep, and state hash. The geometry
sidecar exports the true intact, retained and released voxel masks, with
the native grid pose at the saved sample. The floor is analytic at y=0.
These exports observe simulation state; they do not animate it.

Verification: 33/33 existing Release CTest tests with the new lab disabled
(and the existing replay lab enabled), 34/34 with the new lab enabled,
the original Make suite and ten assessment regressions. Combined address
and undefined-behavior checks passed with host leak checking disabled;
both native CSV exports matched Release byte-for-byte. A separate data
audit read all 1,100 poses and 311 geometry rows and independently
reproduced the 37-unit payload, first-six-tick free fall, and settled tail.
Pose SHA-256:
`c4bcc0476c657ed92c84d014c2e3f2111e8f35b9b698e0b3c15b04229867ec13`.
Geometry SHA-256:
`65045856748438463d8857b9211820a69680d82b4039faccc2129623cc4cde91`.
