# Run a native toy support replay

The headless replay runner can run a fixed, abstract support puzzle without
editing C++ or recompiling between scenarios. This is test tooling for
fictional voxel behavior. It is not a level editor, a general structural
solver, or a playable build.

```sh
cmake -S . -B build/toy-replay -DCMAKE_BUILD_TYPE=Release \
  -DVOXICS_LAB_REPLAY=ON -DVOXICS_LAB_GATE2_TOY=ON
cmake --build build/toy-replay --target voxics_replay --parallel 2

build/toy-replay/voxics_replay examples/toy-support-weak.voxreplay --threads 4 > weak.jsonl
build/toy-replay/voxics_replay examples/toy-support-strong.voxreplay --threads 4 > strong.jsonl
build/toy-replay/voxics_replay examples/toy-support-held.voxreplay --threads 4 > held.jsonl
```

Copy any sample and edit its text. The complete example is:

```text
voxics-replay 1
scene toy-support-v1
until 220
capacity-b 9
cut-a 20
```

- Run **1–600** ticks. Optional `cut-a` removes path A between ticks at
  a boundary from zero through one less than the end tick. Omit it to hold
  both original paths. B cannot be cut by this profile's input.
- Set B capacity to an integer **8–24**. The geometry, gravity, cargo
  and other parameters are fixed. Separate **8** and **12** loads on B
  match the pre-edit and post-edit native report; at exactly capacity
  the path holds. Use `#` for comments. No other scene commands are supported.
- Both build options are off by default. A replay-only build still accepts
  the existing [staged-wall profile](replay-lab.md) unchanged but does
  not recognize this one.
- Add `--support-cache` after the optional worker argument to try the
  [quiet-step cache](support-cache-result.md) on this profile. It is
  off unless requested. The JSONL is deliberately unchanged; any
  cached solve is physically identical to the direct path.

Each JSONL event is one line, with no nondeterministic timing metadata.
To print the edit area instead of opening the entire trace:

```sh
python3 -c 'import json,sys; [print(r) for r in map(json.loads,sys.stdin) if r.get("source_tick")==20]' < weak.jsonl
```

| Row | Meaning |
|---|---|
| `header`, `initial` | Parsed settings plus the native initial source pose and packed voxel mask. |
| `cut` | An **authored** edit at `source_tick`, with before/after hashes, source voxel counts and any native released body IDs. |
| `step` | The support graph **after** any authored edit and **before** automatic failure; `automatic_cut` and `released` are the actual native outcomes. Its source/dynamic poses and hashes are **after** the step, at `tick = source_tick + 1`. |
| `end` | Final tick and native hash. `reset_verified: true` means the same world was restored to its native baseline and a second full serialized trace was byte-identical. |

Support link `signed_load` points from the first node index to the
second; magnitude is what compares to capacity. The graph values are
normalized toy potentials and loads. Poses and `[x,y,z,packed_value]`
masks are taken from native body maps. A pose's quaternion is
`[w,x,y,z]` and the grid position is the local voxel origin, not
center of mass. The initial and automatically split masks are explicit;
subsequent rows carry their mask hashes and current poses. Hashes are
decimal strings so 64-bit values are not rounded by a JSON reader.

Input errors return 2 with a diagnostic and no stdout. Native simulation
or reset failures return 4. This profile buffers the bounded receipt
and prints it only after verification. Legacy staged-wall rejection
semantics are unchanged.

## Verified behavior

| 220-tick profile | Before edit (A+B) | Boundary 20 | Final native state |
|---|---:|---|---|
| Weak (B=9) | 4+8 | Authored A cut releases nothing; B carries 12 and opens automatically | 8 rooted cells, 12 detached cells; asleep at tick 134 and persistent |
| Strong (B=13) | 4+8 | Same authored A cut; B carries 12 and holds | 21 rooted cells, no detached body |
| No edit (B=9) | 4+8 | Neither path is cut | 22 rooted cells, no detached body |

At the first weak post-step frame (tick 21), the detached chunk's native
vertical velocity is `-0.016666666666666666` and it starts falling.
Across the three traces, **660/660** native step tuples (including state
hashes and selected body poses) matched the independent
[earlier fixture](gate2-support-graph-result.md). Native masks and poses
also matched the archived geometry. All receipts are byte-identical
at 1 and 4 total workers and under in-process reset. Equality at
capacity 12 holds, and moving the authored cut to boundary zero moves
the resulting weak failure to tick one. A fresh cloud verification
compared unchanged legacy output byte for byte to the pre-code run.
The user-level test rejects 24 malformed or unsupported inputs without
a partial receipt. See the [frozen protocol](support-replay-protocol.md).
