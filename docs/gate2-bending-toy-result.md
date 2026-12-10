# Second opt-in Gate 2 proof: an actual planar toy moment

Voxics now tests a separate, opt-in bending rule **not** derived by comparing
total weight with a renamed threshold. From the native occupied voxel cells,
the controller forms the signed first mass moment about a marked horizontal
X neck, then takes its cross product with simulated local downward gravity.
It compares the magnitude of the resulting Z torque to the independently
authored capacity. All lever distances are in lattice-cell units and masses
are normalized toy weights. This is an abstract game rule, not calibration
of physical materials or real structures.

The short and long arms share *identical occupied shape*, total native
mass, link geometry, gravity, and capacity. Moving the same three
double-weight voxels from the nearest column to the farthest changes the
center of mass without adding weight. Thus both arms exert total normalized
downward weight **21**, while the effective lever changes from **66/21**
to **81/21** cell lengths.

| Test | Total downward weight | Signed Z moment | Capacity | Native result |
|---|---:|---:|---:|---|
| Short effective lever | 21 | −66 | 74 | Held for 220 ticks |
| Long effective lever | 21 | −81 | 74 | Native split at boundary 0 |
| Equality control | 21 | −81 | 81 | Held for 220 ticks |
| Zero gravity, long arm | 0 | 0 | 74 | Held for 220 ticks |
| Half gravity, long arm | 10.5 | −40.5 | 74 | Held for 220 ticks |
| Mirrored long arm | 21 | +81 | 74 | Native split at boundary 0 |

Both openings preserve the same rooted body's identity and all 27 anchored
cells, consume one marked connector, and insert 18 intact detached voxels
into the stock rigid-body solver. The first six positions and velocities
match the independent semi-implicit gravity trajectory and centroid. The
long plate first naturally sleeps at tick **121**, the mirrored plate at
**114**. Peak sampled floor intrusion is about **0.260 mm** or less in
engine coordinates; the last 60 poses are stationary and asleep. All six
cases replay all 220 native ticks exactly after rollback and with one and
four configured workers. Geometry with a redundant path, transverse
imbalance, sideways gravity or invalid metadata is refused before
mutating World. Neither the prior vertical-weight test nor stock World
adopts this horizontal toy mode.

The [independent acceptance oracle](gate2-bending-toy-protocol.md) was fixed
before running the new module. SHA-256:
`e5cf29b8432e4e5a3cf3759ac9bb842b980317837e839016c657c45dd8b4ebe8`.

```sh
make gate2-bending-check
./build/test_gate2_bending_toy bending-poses.csv bending-geometry.csv
```

CMake keeps both toy modes OFF by default. With
`-DVOXICS_LAB_GATE2_TOY=ON`, the existing weight test and the new
`gate2_bending_toy` test are both available. There are no new production
settings or stock solver changes. Pose rows provide actual positions,
quaternions, awake state, any opening and signed moments. The geometry
sidecar gives native occupied masks for the source, retained anchor and
each released part; use its body ID plus the time-series grid poses to
render the observed trial.

The rule is scoped to compact pieces, explicit unique X-neck load paths,
downward gravity, one downstream side and no torsion. It ignores shear,
mixed-mode failure, impacts, deformation, distributed redundant attachments,
and fatigue. It is not full Gate 2, a throughput claim, or new Gate 1
qualification.

Verification: 33/33 Release CTest cases with both toy modules disabled
(and the existing replay lab enabled); 35/35 with the two toy modules
explicitly opted in, including the unchanged gravity-link case. Make and
ten Python assessment regressions also passed. Address and undefined
behavior sanitizers passed with host leak checks disabled; both CSVs
match Release byte-for-byte. A data-only audit recomputed the moment and
trajectory from 1,320 native poses and 366 reconstructed mask rows.
Pose CSV SHA-256:
`10847977074a08bdaa0890c850cf7ec5616dbe7b74d1a0bec0826b8d4b3564fd`.
Native geometry CSV SHA-256:
`c27a2cff5e731925361fb04549c0df3c670702a6347d98aa69b5316da5700213`.
