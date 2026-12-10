# Optional quiet-step reuse for the toy support graph

On unchanged inputs the native graph driver no longer needs to repeat
connectivity labeling, map copying, graph assembly and equilibrium
when its caller explicitly supplies a one-entry analysis cache.
The direct reference path remains the default. Both share the same
failure selection, atomic native split and `World::step`. No core
physics, timing, edit order, acceptance numbers, or default/legacy
outputs changed. This does not optimize real edits, the actual
collision system, or production frame latency.

## Measured work

These are full inspections (each has two connectivity passes and
one equilibrium solve), not inferred from an estimated time.

| Native fixture, per 240-tick pass | Direct inspections | Cached inspections | Genuine hits |
|---|---:|---:|---:|
| A/B/C cascade | 240 | 4 | 236 |
| Stronger matched control | 240 | 2 | 238 |
| No-edit control | 240 | 1 | 239 |

On the cascade the full inspections were at source ticks 0, 24,
25 and 26. After the sole authored A edit, B opens at 24 and C
remains below capacity. At 25 the **rebuilt** graph sees C's load rise
from 9 to 18 and the separate native release occurs at that boundary.
The following inspection excludes the detached token. The complete step
hashes, graph, failure/action order and poses matched the uncached
reference over native rollback and at 1 and 4 workers. Read the
[cascade fixture](gate2-support-cascade-result.md) for its geometry
and physical acceptance limits.

One retained entry checks source/world identity, immutable shape
ownership plus map revision, fixed-step continuity, exact orientation
and gravity bits, rounding mode and model anchors, stiffness and
capacity. It does not hash the voxel map per quiet tick or retain
an old shape strongly. An automatic edit discards the entry. The
authored/native edit paths already replace their shape; a queued
stock cut runs in the original phase and is observed on the next
iteration. Rollback with the same cache object is supported, including
a branch that recreates the same tick and map revision but has a
different occupied cell. Invalid metadata still fails without advancing
the native world. The cache uses the engine's ordinary IEEE floating
environment and tracks its standard rounding mode; it does not
introduce a portability claim across arithmetic implementations.

## Timing context

On the tiny existing 22-cell sample, two interleaved comparison runs
per mode (reference / cache / cache / reference, 32 trials each,
1,280 quiet samples per run) gave:

| Structural wrapper only | Reference median | Cached median |
|---|---:|---:|
| Before edit (includes startup) | 3.735–3.835 µs | 0.201 µs |
| First read after native split | 10.16–12.84 µs | 12.80–13.09 µs |
| Actual automatic analysis + split | 30.95–31.27 ms | 30.52–31.62 ms |

The wrapper is the enclosing steady-clock span minus stock step
service time. The quiet result excludes file I/O, rendering, and
other simulation time; the same tiny test used about 2.6 µs for the
stock quiet step. There is **no** measured improvement for real topology
edits, and the cold miss has overhead. Run-to-run variation, sampling
and the tiny fixture make these unsuitable as budget or scaling claims.
The inspection counts are the primary result.

## Run it

With both lab options enabled as in [the replay guide](support-replay.md):

```sh
build/toy-replay/voxics_replay examples/toy-support-weak.voxreplay --threads 4 --support-cache > cached.jsonl
build/toy-replay/voxics_replay examples/toy-support-weak.voxreplay --threads 4 > direct.jsonl
cmp cached.jsonl direct.jsonl
```

The weak, strong and no-edit receipts are byte-identical for cached
and direct runs at 1 and 4 workers. The original staged-wall output
and help are also byte-identical to the before snapshot. The cache
switch is only accepted for the new toy support profile.

To repeat the bounded timing diagnostic from a Release build:

```sh
b=build/research-correctness
bash scripts/run_research_correctness.sh "$b"
c++ -std=c++20 -O3 -DNDEBUG -ffp-contract=off -Iinclude -pthread \
  reports/support-cache-profile.cpp "$b/libvoxics_lab_support_graph.a" \
  "$b/libvoxics_lab_live_split.a" "$b/libvoxics_lab_fragments.a" \
  "$b/libvoxics_lab_connectivity.a" "$b/libvoxics.a" -o "$b/profile-support"
"$b/profile-support" reference
"$b/profile-support" cache
```

The diagnostic also checks exactly 3 inspections and 77 hits in
each 80-tick cached trial, and prints a stable native end hash for
the comparison. It is not registered as a performance gate.
[Pre-code protocol and raw baseline summary](support-cache-protocol.md).
