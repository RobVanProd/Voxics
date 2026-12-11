# Two gravity-released pieces strike a settled rubble pile

This is an opt-in synthetic research fixture, not a building demo, performance
benchmark, or result for the frozen 216-body Gate 1. There are no runtime,
default-physics or existing threshold changes.

Three blocks are freed from authored static sources by the lab cut interface.
The raised block falls onto the lower block and both settle; a third block lies
beside them. The lower/upper resting height difference and lateral alignment
are checked at the first release. Everything in the scene is authored before
stepping. Each of two further 120-cell pieces is released by the toy support
graph (gravity-derived load 22,072.5 in graph units; capacity one unit below).
The chosen evaluation ticks are authored (220, 620). There is no post-launch
insertion, velocity injection, forced sleep, or change to the ordinary solver.
The test therefore proves evaluation-driven fracture and contact in one staged
layout, not automatic selection of fracture time or arbitrary structures.

## Results (metres unless noted)

| Release | First native impulse / prior rubble wakes | Lower block travel | Upper block travel | Side block travel | All resting from tick | Exact stationary tail |
|---|---:|---:|---:|---:|---:|---:|
| First | 249 / 249 | 0.060072 | 0.072451 | 0 | 309 | 312 ticks |
| Second | 655 / 655 | 0.055404 | 0.564359 | 0.003572 | 744 | 257 ticks |

Travel means horizontal centre-of-mass displacement from that release's
resting baseline, not peak motion. Both hits exceed the earlier 25 mm durable
rearrangement criterion for two prior pieces. The second dislodges the upper
block from the stack. The side block wakes only during the second impact and
does not pass the rearrangement threshold. The sampled independent voxel SAT
maximum is 13.301 mm, sampled floor intrusion 10.635 mm, both below the existing
25 mm fixture ceiling. These are discrete samples, not continuous bounds.

Controls: offset both releases, or keep the first hit and offset the second.
Each offset fragment still breaks and falls; it produces no dynamic impulse
or wake in its phase and the old pile holds its prior poses exactly. The
second-only miss leaves the first impact and its resettling unchanged.
All three layouts compare 1,000 full world hashes and impulse/wake counts
exactly after baseline reset and across 1 and 4 workers. The simulation checks
packed debris data throughout.

The earlier rejected single-hit layout is unchanged. This fixture is a new
authored setup meeting the same overlap and durable-motion thresholds; it does
not retroactively pass that setup.

## Reproduce

```sh
cmake -S . -B build-rubble-research -DCMAKE_BUILD_TYPE=Release \
  -DVOXICS_LAB_GATE2_TOY=ON -DVOXICS_LAB_REPLAY=ON
cmake --build build-rubble-research -j2
./build-rubble-research/test_rubble_repeat
ctest --test-dir build-rubble-research --output-on-failure
```
