# Lateral rubble spread: two live release stages

This bounded fictional-game regression tests nonvertical debris motion
independently from the three-piece contact chain. A corner-notched piece and a
stepped piece drop at tick 40. A wide piece with a raised lip drops at tick 125.
All three detach from the same initially connected voxel prefab through the existing
live edit transaction, with zero launch velocity and the same captured birth
poses in both runs. Two fixed deflectors are angled crosswise in opposite
directions and a third redirects in depth. The only control difference is a
translation of those same deflectors clear of all three drop paths.

| Piece | Cells | First above-floor turn | Signed downhill travel at rest | Peak turn from birth | First sleep |
|---|---:|---:|---:|---:|---:|
| Left, corner notch | 46 | tick 62 | 0.966 m left | 1.751 rad | tick 155 |
| Right, stepped | 48 | tick 62 | 1.214 m right | 2.625 rad | tick 185 |
| Depth, raised lip | 48 | tick 147 | 0.735 m away | 0.967 rad | tick 245 |

The lowest occupied points were 0.770–0.785 m above the floor at the first
turn, with native contact rows and no dynamic/dynamic impulse. An independent
sampled voxel overlap check confirms the isolated lanes never intersect. The
off-path control records no sideways speed before nearing the actual floor;
its three pieces exhibit at most 0.0721 m of horizontal travel after floor
contact. Peak sampled floor intrusion is 1.270 mm for deflected pieces and
14.533 mm for the vertical controls. These are observed poses in the existing
engine, not continuous-collision or production acceptance measurements.

The test verifies packed cell shapes and material mass across every cut,
48 cells in the retained prefab, unchanged debris payload throughout the
simulation, and 90 final ticks of exact stationary poses and sleep. The full
480 setup-relative ticks and all three cut boundaries replay exactly after
snapshot rollback and with one/four configured workers.

```sh
make rubble-spread-check
./build/test_rubble_spread lateral-poses.csv lateral-geometry.csv
```

The optional trace records velocities, actual voxel body positions and
quaternions, lowest occupied world y, contacts, sleep, and state hashes. All
piece motion comes from standard native gravity and contact. The sidecar
exports occupied cell coordinates and packed values, including deflectors,
the source prefab before/after each cut batch, and each detached mask at its
birth. It is enough to replay geometry without a procedural reconstruction.

For a debug render, join pose rows and debris masks by `(case, body)`. For
each occupied local cell, multiply `p + (0.5,0.5,0.5)` by its `edge`, rotate
by the pose row's `qw,qx,qy,qz` quaternion, and add its `grid_x,grid_y,grid_z`
(not its center of mass). Apply that pose to all cube corners, not just
centers. `step` rows are post-step at the displayed tick; a same-tick `edit`
row initializes a newly created body before its later steps. Deflectors
are fixed; use the matching case's geometry rows and pose, and use the
latest `prefab-after` snapshot at or before the selected tick (when showing
the pre-edit view at tick 40, use `prefab-before`). The analytic floor is
at world y=0 and has no voxel rows. The files contain no rendered animation.

Launch times and edits are authored, not structural failure. No real-world material response,
interacting debris-pile scaling, interactive rendering, production changes,
or new qualification of the unchanged strict benchmark is claimed.

Verified in the cloud: **33/33 Release CTest tests** including replay passed.
The data-only audit independently transformed occupied cube corners and
reproduced the measured first-contact heights. Native pose CSV: 2,716 rows,
SHA-256 `1c121506e9ff8ee52becea312f8fc5d8f2c6a62af90bfd32a905f74f427c18e9`.
Geometry CSV: 2,640 rows, SHA-256
`756a58b34a77c50cf29b93244a54ed93f70044fb1e823156e75e84a3830465a5`.
