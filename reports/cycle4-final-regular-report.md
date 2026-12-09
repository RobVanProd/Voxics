# Final Cycle 4: six-cube dynamic failure reproduction

This is one read-only reproduction on unchanged engine `b7853470860729a88fc20f7ca617a00122eb5614`.
It is not a fourth physics candidate or a Gate 1 qualification run. No solver,
geometry, configuration or fixture settings were changed. The fixture agent's
static reproduction finished before this dynamic observer ran.

## Result

| Measurement | Final engine result |
|---|---:|
| Completed ticks | 360/360 |
| Maximum independent occupied-voxel SAT overlap | 41.471532 mm, tick 245 |
| SAT limit | **FAIL**, unchanged 25 mm limit |
| Maximum exact floor intrusion | 14.762954 mm, tick 247 |
| Floor limit | PASS, unchanged 25 mm limit |
| Sleeping at five seconds, tick 300 | **0/6 — FAIL** |
| First all sleeping | Tick 351, 5.85 seconds |
| Sleeping at tick 360 | 6/6 |
| Sleep persisted from tick 351 through 360 | Yes |
| Final maximum linear / angular speed | 0 m/s / 0 rad/s |
| Measured physics median / P99 | 4.441835 / 6.489580 ms |
| Maximum physics time | 9.607093 ms |
| Narrowphase / total measured physics time | 95.434% |

The scene still reproduces excessive occupied-voxel overlap and failure to
settle within five seconds using only six regular cubes. Its small-scene timing
must not be substituted for the 216-body acceptance result. Fresh diagnostic
contacts, independent SAT, exact corner-floor checks and CSV output remain
outside the existing `World::step` timer.

## Wake repair comparison

All saved body-state rows are identical to the earlier frozen Attempt 1
six-cube trace through tick 344. The first difference is body 1 at tick 345:
the final engine leaves it asleep, whereas Attempt 1 woke it despite no dynamic
contact. Body 2's former false wake at tick 348 also disappears. No wake is
observed after tick 340. All bodies sleep from tick 351 through the final
observed tick 360; Attempt 1 ended with only four asleep.

The earlier wake at tick 314 remains. At that stage bodies are still moving
and an incoming interaction exists; the repair does not suppress this wake.
The earlier maximum overlap, floor intrusion and five-second sleep failure are
unchanged. The evidence therefore distinguishes the repaired wake policy from
the unresolved contact/stack convergence problem.

## Exact reproduction

The observer source is `reports/cycle4-final-convergence-observer.cpp`. Its
contents after the first provenance-comment line are byte-identical to
`reports/cycle4-convergence-observer.cpp`; its `regular` fixture and configuration
are unchanged. It constructs six solid 5x5x5 cubes at 100 mm voxel size, identity
orientations, initial center heights 0.80 + 0.75 * level metres, an infinite
plane, and the frozen configuration with friction .7, restitution zero and
sleeping enabled.

Compile against the unchanged final engine objects:

```sh
g++ -Iinclude -Itests -O3 -DNDEBUG -std=c++20 -Wall -Wextra -Wpedantic -ffp-contract=off reports/cycle4-final-convergence-observer.cpp build/brickmap.o build/collision.o build/manifold.o build/plane.o build/world.o -o build/cycle4_final_convergence_observer
```

The single executed command was:

```sh
./build/cycle4_final_convergence_observer regular reports/cycle4-final-regular
```

Observer source SHA-256:
`c31fc3b973cb6162be6c443a7fc159d661446e27c63a1e35f539b7a1c09487f2`.

Observer binary SHA-256:
`ebe22c64aaab6cb87bf400f47fa81685ff3aedae3ce4a29de6d4a87f52a8532b`.

`reports/cycle4-final-regular-manifest.json` records all engine source/header
and object hashes, compiler flags, exact command, output hashes and unchanged
engine verification before/after execution. Engine source hashes match the
measured final benchmark manifest. The run exited zero and took
1822.748318 ms wall time, including setup and observations. No irregular
scene or alternate setting was executed.

Raw evidence: `cycle4-final-regular-ticks.csv`, `-bodies.csv`, `-contacts.csv`,
and `.log`. `cycle4-final-regular-summary.json` includes all sleep/wake events,
comparison results and unrounded measurements.
