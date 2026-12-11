# One connected frame, two separate falls

The opt-in `toy-building-v1` replay starts with **one connected 900-cell
voxel body** and a plane. Two offset decks project from a windowed L-shaped
frame. Each deck has two one-cell connections, A and B. Changing one A
affects just that level. The second falling deck can then hit the first
where it actually came to rest.

```sh
cmake -S . -B build/checkpoint -DCMAKE_BUILD_TYPE=Release \
  -DVOXICS_LAB_REPLAY=ON -DVOXICS_LAB_GATE2_TOY=ON
cmake --build build/checkpoint --target voxics_replay test_toy_building --parallel 2
build/checkpoint/voxics_replay examples/toy-building.voxreplay --threads 4 > building.jsonl
build/checkpoint/voxics_replay examples/toy-building-trim.voxreplay > trim.jsonl
ctest --test-dir build/checkpoint -R '^toy_building' --output-on-failure
```

## Change the inputs

```text
voxics-replay 1
scene toy-building-v1
until 540
cut 30 4 10 2
cut 210 9 20 2
```

Each optional `cut <boundary> <x> <y> <z>` removes one occupied cell.
Use 1–600 ticks, increasing edit boundaries from zero to one less than the
end tick, and at most one edit per level. Either level can go first.

| Level | A cell | Nearby trim instead | B (not editable) |
|---|---|---|---|
| Lower deck | 4 10 2 | 4 11 1 | 9 10 2 |
| Upper deck | 9 20 2 | 9 21 1 | 14 20 2 |

Changing only the last command to `cut 210 9 21 1` is the clearest
control. The first 210 steps match exactly. The upper deck stays attached
and the first piece never wakes, changes pose or receives a dynamic impulse.
Editing only trim on both levels leaves 898 cells and no loose bodies.

## What determines release

Every boundary uses the existing [scalar support graph](gate2-support-graph-result.md).
In the graph's toy units each 8×2×6 deck weighs
`96 × (2400 / 128) × 9.81 = 17,658`. The two paths have stiffnesses 1
and 2. Their initial loads of 5,886 and 11,772 are below capacities 8,829
and 14,000. Removing A by itself releases **nothing**. B now carries
17,658 and opens automatically. The native test also runs the **same
edits** with both B capacities set to 18,000: both reach 17,658 and hold.

| Ordinary replay | Observed result |
|---|---|
| Boundary 30 → tick 31 | Lower B opens; 802 fixed cells and one intact 96-cell deck. Upper A and B still carry 5,886 and 11,772. |
| Tick 86 | Lower deck first sleeps. It keeps its exact pose until contact, including through the next edit. |
| Boundary 210 → tick 211 | Upper B opens; 704 fixed cells and two intact 96-cell decks. |
| Tick 247 | First positive dynamic impulse and contact wake. Only these two bodies are dynamic. |
| Ticks 308–540 | Both sleep for 233 consecutive frames at unchanged poses. |

The pair carries positive normal impulse on **35 ticks**. After the
second release the first deck reaches 0.1365 m/s, but its final horizontal
shift is only **2.03 mm**. This is contact and persistent rubble evidence,
not a claim of large permanent displacement. Sampled voxel SAT peaks at
**2.760 mm**, floor intrusion at **2.917 mm** and solver residual at
**2.917 mm**. The native test checks all three against 25 mm, verifies
separation from every retained cell, compares packed voxel payloads and
checks the first six frames of each release against gravity alone.
The observations are discrete, not a continuous-collision proof.

## Reading and verifying the trace

[Support replay conventions](support-replay.md) apply: each `cut` records the
authored boundary *before* automatic opening. A `step` gives that boundary's
post-edit, pre-opening graph and the resulting native frame. The building
profile also records dynamic contact and positive-impulse pair counts,
contact wake events and solver residual. Packed masks appear initially,
after every edit and at each child's release. Use grid positions and
quaternions, not centers of mass, to place the cells. The final
`reset_verified` records a byte-identical second run after baseline reset.

All 540 native steps match at one and four total workers and after reset
for ordinary and stronger connections. Ordinary and trim JSONL also match
across workers. Adding `--support-cache` after `--threads 4` gives the same
ordinary trace. Release receipt SHA-256 on the test host:

- Ordinary: `ef793869d046aa1bb9669aac50e3f4a22683696b2c403dcdfaf171d94403ce19`
- Trim: `95a6f238bf352366d4a37e373e49a7c021312ad3e90109b26bd4e57f8e339210`

This is a bounded fictional game fixture, not arbitrary material failure or
a playable level. The paths and capacities are authored, and impacts do not
feed back into the static load graph. No change to ordinary world physics,
floor support, sleep or gate criteria is required. The separate 216-body
stock rerun matches the archived Cycle 6 initial state and 360/360 hashes;
**strict Gate 1 still fails** (26.871 mm SAT, 210/216 asleep, timing over budget).

## Edit again during free fall

Use the **same** executable, frame, graph and solver. Only the two input
records change. The first removes upper A at boundary 30. At boundary 48,
while the upper deck descends at 2.943 m/s, remove either lower A or a
neighboring trim cell. The first 48 frames are identical.

```sh
build/checkpoint/voxics_replay examples/toy-building-airborne.voxreplay --threads 4 > airborne.jsonl
build/checkpoint/voxics_replay examples/toy-building-airborne-trim.voxreplay > airborne-trim.jsonl
ctest --test-dir build/checkpoint -R '^toy_building_airborne$' --output-on-failure
```

- **Lower A:** the edit releases nothing directly. Lower B goes from
  11,772 to 17,658 and opens. Tick 49 has two falling decks and 704
  retained cells. At tick 55 the native solver first reports a dynamic
  contact, but no positive impulse yet. Both decks are still in free fall
  (4.0875 and 1.1445 m/s downward).
- **Tick 56:** the first positive impulse arrives while even the lowest
  corner is 0.880 m above the plane. Both decks still descend but now
  move sideways at +0.297 and −0.297 m/s. Subtracting the ordinary gravity
  increment gives equal and opposite velocity changes for the two equal
  masses. The pair records positive impulses on 33 ticks; both pieces
  sleep unchanged from tick 101 through 540.
- **Nearby trim:** both lower paths hold. The upper deck encounters the
  still-attached deck, not a second loose body. No dynamic pair is reported.
  801 cells remain attached; the upper deck sleeps from tick 109. Its final
  center differs from the two-release case by 0.280 m.

A separate Python check reconstructs the packed cube positions from each
receipt and applies a 15-axis SAT to candidate pairs, including the retained
frame. Peak sampled overlaps (mm) stay below the same 25 mm limit:

| Input | Between decks as dynamic bodies | Moving vs retained | Floor | Solver residual |
|---|---:|---:|---:|---:|
| Lower A | 1.740 | 0.019 | 2.513 | 2.513 |
| Nearby trim | No pair | 0.841 | 17.620 | 2.460 |

Both 540-step receipts match byte-for-byte at 1 and 4 workers and after
reset. The contact check distinguishes a predicted contact from an actual
positive impulse; it does not use a wake flag as a proxy for either.
