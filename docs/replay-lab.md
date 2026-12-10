# Authored voxel replay lab

This optional CLI runs the same synthetic prefab as the staged-wall acceptance
test. It is a data-only bridge to the existing laboratory split operation, not a
new fracture rule, general scene loader, production input binding, or structural
solver. It runs offline; the supplied file is never executed as code.

```sh
make build/voxics_replay
./build/voxics_replay examples/staged-wall.voxreplay > wall.jsonl
./build/voxics_replay examples/staged-wall.voxreplay --threads 4 > wall-four.jsonl
cmp wall.jsonl wall-four.jsonl
make replay-check
```

CMake equivalent (the option registers an integration test and requires Python 3 at configuration; the executable itself is native):

```sh
cmake -S . -B build/replay -DVOXICS_LAB_REPLAY=ON -DCMAKE_BUILD_TYPE=Release
cmake --build build/replay --parallel
ctest --test-dir build/replay --output-on-failure -R replay_cli
```

## Version 1 input

```text
voxics-replay 1
scene staged-wall-v1
until 330
cut 40   8 10 0   # decorative cell
cut 60   4  7 1
cut 140 19  7 1
```

Required headers are exactly those three forms, in that order. The only command
is `cut <tick> <x> <y> <z>` in the retained wall's local grid. Coordinates are
signed decimal integers; ticks are unsigned. The wall bounds are 24×11×4 cells.
The prefab warms through native tick 40 before any input is applied. End tick
must be 41–600, each cut must be at least 40 and strictly before the end tick,
and cut ticks cannot decrease. Same-tick cuts execute in file order before the
next world step. Blank lines and `#` comments are ignored. Input limits are 64
cuts and a 32 KiB ASCII regular file; worker count is an optional 1–8 (default
one). No worker count changes the simulation configuration.

The whole file is validated before the simulation starts, so a malformed last
line does not execute a valid first edit. A cut in air, including a repeat of
an already removed cell, is a no-op. Anchor removal and out-of-bounds edits are
rejected. Unsupported splits from the existing lab are also rejected. Every
no-op/rejection verifies the same before/after state hash and emits its reason.

## Output and exit status

The CLI writes JSON Lines to stdout. The header declares the schema, fixed
timestep, scene and start/end ticks. Each frame is the state **before commands
at that tick**. It includes the state hash (decimal string; avoid losing 64-bit
precision in JS), wall cell count and native body IDs, cell counts, grid
dimensions/origins, COM positions, orientations in w/x/y/z order, and sleep.
The preexisting small witness body is ID 2; new pieces begin at ID 3. Cut records
report the source line, target cell, status/reason, before/after hashes and new
body IDs. A run that completed includes an end record. No wall-clock timing is
serialized, so the trace is directly comparable on the verified host.

- **0**: completed with only successful cuts and/or no-ops.
- **2**: malformed input or usage; diagnostic on stderr, no trace output.
- **3**: completed but at least one cut rejected; unchanged cut boundary, other
  commands and ticks still run so the result remains inspectable.
- **4**: unexpected engine/IO failure; stderr diagnostic, possibly incomplete
  trace. Do not mistake an incomplete trace for a successful simulation.

The checked-in file produces 291 frame rows and three edit rows. It leaves 357
anchored cells and two asleep 64-cell pieces. Regression tests compare its
complete JSONL byte-for-byte across repeated runs and 1/4 workers, and reconcile
all 463 emitted step/edit samples with the native staged-wall fixture. Another
test adds duplicate cuts, an anchor cut, and an out-of-bounds cut without
changing any frame hash. Invalid grammar and limits are exercised by executing
the actual CLI. The default build and original Gate 1 benchmarks are unchanged.
