# Four toy modules in one native world

Four copies of the existing [abstract support/debris fixture](structural-debris-result.md)
shared one native World and plane. Their authored edits were staggered;
they were never simulated as separate worlds and pasted together.
Independent single-module worlds at the **same absolute positions**
were the comparison oracle. No engine code, default options, replay
formats, performance gate, or existing workflow files changed.
See the [frozen acceptance](multimodule-isolation-protocol.md).

| Module | Authored source boundary | Automatic release frame | Receiver wake | All relevant pieces sleep |
|---|---:|---:|---:|---:|
| Aligned A | 72 | 73 | 138 | 168 |
| Offset miss | 80 | 81 | Never | 194 |
| Stronger | 88 | None | Never | Already asleep |
| Aligned D | 96 | 97 | 162 | 192 |

All four authored edits removed just A and released nothing. Three
weak survivors then failed through the native controller; the stronger
survivor held. The miss receiver, stronger receiver and **all four
unrelated witnesses** retained their warmed sleeping state and exact
poses. All loose bodies held exact states through the final 60 frames.
The overlap observer recorded a peak voxel SAT depth of 0.208 mm and a
peak floor intrusion of 0.248 mm at the abstract fixture's display
scale. No body left its predeclared module corridor.

Across **300 consecutive shared steps**, every per-role position,
orientation, velocity, sleep timer/flag, packed-map state/revision,
graph and release decision matched the isolated reference **bit for
bit**, after mapping body IDs to source/receiver/witness/cargo roles.
The native whole-world replay (including global IDs and pair-cache state
in its hash), decisions and work counters match exactly after rollback
and across 1 and 4 total workers.

## Observed work (not a performance benchmark)

| Counter over 300 shared ticks | Observed |
|---|---:|
| Bodies after warm-up / at end | 13 / 16 |
| Native shared World steps | 300 |
| Read-only per-source graph inspections / native-wrapper inspections | 1,200 / 3 |
| Narrowphase pair calls | 632 (248 voxel SDF, 384 plane) |
| Max narrowphase pair calls in one tick | 20 |
| Contact rows | 2,502 |
| Unique positive dynamic pair-ticks | 62 |
| Ticks with two simultaneous positive impulse pairs | 7 (162–168) |
| Native contact wakes | 2 |

The pair calls, contact rows, positive impulse pairs and wakes are
exactly the sum of the four isolated references, **per step**, not an
estimated aggregate. The test uses all four graph scouts each boundary
and deliberately adds three inspections inside the existing structural
wrapper. This is a bounded work receipt for four separated modules;
it establishes no frame-rate or general scaling claim.

## Next engine limit: two structural sources on one boundary

A separate diagnostic authored A in two independent modules at
boundary 60. Read-only inspection showed both B paths overloaded at
that same boundary. One call to the current public
`stepToySupportGraph` released the first and immediately advanced the
whole World to tick 61, leaving the other B intact and still
overloaded. The diagnostic stops there; it does **not** serialize the
second failure and call it simultaneous.

The practical next design problem is a deterministic way to apply
structural decisions from multiple sources **before one shared native
physics tick**, with explicit conflict/rollback behavior. The existing
single-source wrapper and quiet cache do not supply that transaction.
This result does not implement one or qualify the full structural
engine.

## Reproduce

```sh
bash scripts/run_research_correctness.sh
build/research-correctness/test_multimodule_isolation steps.csv roles.csv events.csv
```

The receipts include single/shared native work and state hashes,
role-mapped body poses and sleep, and separate authored/automatic/wake/
sleep markers. The optional executable is absent from default builds.
