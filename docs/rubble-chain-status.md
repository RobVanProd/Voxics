# Staged three-piece rubble chain

A generic game fixture tests a settled two-piece stack in a running world.
The first manual voxel edit at tick 45 releases the middle piece onto a
sleeping dynamic receiver. By tick 140 both pieces are naturally asleep.
Before the second edit, the comparison run has the exact same state hashes
and contact counters. The second edit is the only difference: release the
upper prefab over the settled stack, or release an identical offset prefab.
Nothing injects an impulse, changes the solver, or prescribes a trajectory.

| Measured result after second edit | Aligned chain | Offset miss |
|---|---:|---:|
| First positive dynamic impulse, world tick | 163 | none |
| First wake of middle / bottom, world tick | 163 / 163 | never |
| Ticks with two positive dynamic impulse pairs | 30 | 0 |
| Middle / bottom peak linear speed | 0.133 / 0.0918 m/s | 0 / 0 |
| First tick all three are asleep | 192 | 203 |
| Upper COM at rest | 0.849241 m (on stack) | 0.149668 m (on floor) |
| Peak independent sampled voxel overlap | 1.387 mm | 0.100 mm |
| Peak independently sampled floor intrusion | 2.022 mm | 2.935 mm |
| Unchanged, asleep tail | 90 ticks | 90 ticks |

There are just three dynamic bodies after the second edit. The aligned
outer pair (the upper piece and the bottom receiver) stays vertically
separated by at least 0.397 m. Thus two distinct positive normal-impulse
pairs in the same fixed tick identify the upper/middle and middle/bottom
links, not a spurious direct contact between the outer bodies. This counts
links within a native tick, not necessarily at the same solver substep.
In the miss, both originally sleeping bodies keep their exact poses and
the small overlap measurement can include their preexisting settled
interface. The SAT observer inspects actual cell poses and is separate
from the solver; it does not certify continuous collision.

Both branches preserve every retained and released cell payload and its
pose at handoff, maintain all rubble payloads through the simulated
settling, and recover both cuts after rollback. All 345 native steps and
both edit boundaries match between reset/replay and one/four configured
workers. The two branches match one another through the first 95 steps
and up to the second edit. The retained wall has 429 cells at the end.

```sh
make rubble-chain-check
./build/test_rubble_chain three-piece.csv
```

The optional CSV records case, tick, edit boundary, body dimensions, COM
and grid poses, quaternions, sleep, native pair/wake counters, independent
voxel overlap, and state hash. Capturing data does not affect simulation
decisions. This is a bounded three-piece demonstration, not broad pile
stress, throughput, real structural behavior, or new Gate 1 qualification.
The strict benchmark and production defaults are unchanged.

Sandbox verification: 32/32 Release CTest tests (including opted-in replay),
the original 24 Make native tests, and ten Python assessment tests passed.
The independent audit of the raw CSV reconstructed bounds from body poses,
confirmed both wake/impulse branches and the 90-tick tail, and reconciled
all 1,890 recorded body rows. Reference trace SHA-256:
`2b40ca361040d6cc7c6e8dfcb999c323062ef7ca3c718d8d2066fe7be5a9d7f8`.
