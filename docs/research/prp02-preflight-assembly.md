# R8D: the complete contact handoff at a fixed input

[Harness](../../reports/gate1-columns/preflight_native.py) ·
[Receipt](../../reports/prp02/r8d-assembly.json) ·
[Staged switch](../../src/world.cpp)

Both the ordinary map and fixed-work implementations reproduced the
recorded R4B response **one substep at a time**, at 1, 2, 4 and 8
workers. Each run covers 1,440 detached substeps, 63,861 queries
(57,537 with history, 61,505 with retained contacts), and 231,400
solver rows. No new World trajectory was executed by this preflight.

## What crosses the boundary

Start with recorded body state and old contact history. Discard the
captured input rows and poison the travel vector before discovery.
Query real R4B shapes, not the oracle. The native response sees
the actual sorted rows, movement allowance and scheduled-pair set
from discovery, including scheduled misses. Match the handoff before
the warm application; then compare **after** ordered velocity
sweeps, updating the cache, integration and position projection.
Requiring ascending unique full keys before encoding the output
prevents map conversion from hiding a reordering.

As in [R7D](prp02-handoff.md), apply one-bit negative controls on
query poses, margins, old hints, retained features and anchors.
Individually corrupt each nonempty output family: endpoint state,
constraints, contact history, impulse pairs, physical counters and
path. All six families rejected the corruption in each run. Check
each tick's work and memory fields against the corresponding old
map or reduced-probe policy and worker count. The receipt removes
clocks from the output digest, not counters: **different** probe
counts are expected.

## Limits

This uses generated fragments of the staged World and its linked
native projection and query code. The no-wake tape has floor-support
opt-in off. This test cannot verify wake, persistence across substeps,
contact epoch tracking, final tick cleanup, sleeping, actual rollback,
or wall time. Its purpose is to catch wiring errors before the last
live slot. The ordinary build remains selected. No live qualification
or new physical parameters.

## Reproduce

In a separate checkout of `530ae797759b47872b5cb9b6b9953b3d67354b69`
run [the original recovery script](../../reports/gate1-columns/recover_join.sh).
Set P to that checkout's absolute path. From the root of this revision:

~~~sh
set -eu
d=build/r8/d1
f=reports/gate1-columns/preflight_native.py
for m in map fixed; do
  python3 "$f" "$m" "$d" --post "$P/build/r5p/export/post.bin" --calls "$P/build/r5/export/calls.bin"
done
python3 "$f" report "$d" --post "$P/build/r5p/export/post.bin" --calls "$P/build/r5/export/calls.bin" \
  --live "$P/build/prp02-r4b" --raw "$P/build/r5/raw.out" --lookup "$P/build/r5l2/lookup/raw.out"
~~~

The two local builds ran concurrently, with the byte-identical World
pair read via --stage build/r8/stage and recovered inputs already at
their default paths. GCC 14 again warns about inlined sort on the
four-slot floor trial; this tape cannot clear that path. Separately
run checked opt-in fixtures after the build freeze.
