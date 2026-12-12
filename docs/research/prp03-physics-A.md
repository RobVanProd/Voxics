# PRP-03 / Physics A • live entry point

**First physical revision (1/3).** This is a physics result, not a strict
Gate 1 pass, a default change or a performance measurement campaign.
**Decision:** the three named physics failures are closed on these
fixtures, 36/36 native runs. [Fresh challenge](#fresh-challenge)
is 4/8 for both versions, and timing still fails. Do not promote.

The [prior](prp03-physics-log.md) was 6 of 9. A gives **9 of 9** at
eight workers, including the original; same 216-body fixtures, 360
ticks, plus exact native reset and 360-tick replay. All are asleep
by tick 300 and stay asleep through tick 360. Cross-worker tests and
holdouts are separate checks.

| Fixture | SAT peak mm | Floor mm | Solver mm | First all asleep, before → A | New impact / linked seeds |
|---|---:|---:|---:|---:|---:|
| mandatory | 22.510046 | 6.022 | 10.687 | 140 → 140 | 0 / 0 |
| i0 | 21.149235 | 5.285 | 11.178 | 225 → 225 | 0 / 95 |
| **i1** | **24.330110** | 5.114 | 9.680 | 195 → 195 | 2 / 0 |
| i2 | 23.531043 | 5.983 | 11.542 | 197 → 188 | 0 / 47 |
| i3 | 22.252652 | 5.273 | 11.162 | 199 → 160 | 0 / 110 |
| **i4** | 18.047710 | 5.026 | 8.467 | never → **162** | 0 / 103 |
| **i5** | **24.988676** | 5.045 | 12.070 | 170 → **286** | 2 / 202 |
| i6 | 19.463954 | 5.105 | 15.562 | 202 → 202 | 0 / 183 |
| **i7** | 20.145602 | 5.415 | 11.295 | never → **190** | 0 / 283 |

A uses the existing contact rows. A fast incoming patch may be poorly
represented even when all retained rows are closed: when a closing
raw feature forecasts travel into overlap by more than a quarter voxel
and the retained contacts do not, an opening loaded witness plus a cold
closer can justify a coupled impact seed. This is not blanket activation
one substep early. It reduced i1 from 25.217914 to 24.330110 mm
without moving i5's 24.988676 mm peak. **i5 is still precarious**:
it has only 0.011324 mm spare and took 116 more ticks to settle,
with 12 reported contact wakes. Its trajectory is not unchanged.

Separately, slow, deep, multiply grounded groups can receive a joint
contact/friction seed using the entire linked graph, including lateral
and positive-gap rows. No velocity is overwritten, and no support
is dropped to make the graph a chain. The ordinary sweeps still run.
Failed seeds fall back, not to a looser threshold but to the original
path. No threshold, timestep, contact budget or sleep rule changed.
See [the freeze](../../reports/debug-ledger.md) and
[detached tests](prp03-physics-log.md) for selection and limitations.

## No-sleep check

All 216 remained awake with sleeping disabled. Maximum residual over
**all bodies** at ticks 301–360 at 4 workers, not merely the
instantaneous speed of one selected tip:

| Case | m/s | rad/s |
|---|---:|---:|
| mandatory | 0.00496968 | 0.0116639 |
| i4 | 0.00178257 | 0.00105580 |
| i7 | 2.46e-8 | 3.52e-8 |

The late excursions of i4 and i7 are absent even with sleep disabled
in these runs. No-sleep controls explicitly do **not** pass the
216-asleep predicate. The native strict gate still exits 1 in every
row, including all 9 normal runs since their observed worst physics
tick remains over 4.5 ms. No timing runs were selected or dropped.

## Reproduction and evidence

* Measured frozen GitHub commit `bc898f157f348d03839b2c28b773f728eae80540`,
  tree `396ab7795797b3d837d5e1b5b069cb6e692dc8a6`.
  Local source ID `f43e0d04f8ac62686f9ec6d0df0bc8224de1f518`
  differs because the connector publishes identical trees with its own
  commit metadata. UTC 12:58:49–13:01:46, 12 Dec 2026, ~369 child CPU
  seconds on the shared cloud host for these 12 runs, zero human
  interventions. [Native receipts](../../reports/prp03/physics/a8.json)
  and [no-sleep receipts](../../reports/prp03/physics/a-awake.json)
  include all peak ticks, state-sequence SHA-256 (initial + 360 LE
  uint64s), artifact checksums, CPU, clocks, solver work and exit status.
* Ordinary make tests and fixed-policy six-piece column passed; the
  column first slept at 98, peak 7.340305 mm, 360/360 reset replay.
* The readback helper now normalizes in-memory tuples to JSON arrays
  before checking saved receipts. It does not change any metric or
  engine decision. Use a **fresh**, clean checkout and output folder;
  the driver will not overwrite evidence.

```sh
make -j2 research-fixed
f=reports/gate1-columns/prp03_live.py
d=build/live-a
python3 "$f" "$d" mandatory i1 i5 i4 i7 i0 i2 i3 i6 --workers 8
python3 "$f" "$d" i4 i7 mandatory --workers 4 --awake
python3 "$f" "$d" mandatory i1 i5 i4 i7 i0 i2 i3 i6 --workers 8 --read
python3 "$f" "$d" i4 i7 mandatory --workers 4 --awake --read
```

## Qualification • unchanged A

The first normal run was not selected from repeated attempts. The
same frozen implementation subsequently ran with 1, 2 and 4 workers.
The comparison checks the initial state plus every tick, **not just
the final pose**; for each seed the 361 integer hashes and all non-time,
non-storage, non-scheduling observations agree exactly. Each process
also performed its own 360-tick replay from reset.

* [Nine fixtures × four worker counts](../../reports/prp03/physics/a-nine.json).
  All 36 physical checks pass with unchanged limits. For every run,
  independently reconstruct all occupied cube corners from the saved
  peak poses and quaternion, reproject on fixed and crossed SAT axes,
  check the same penetration with endpoints swapped and zero when
  separated, and independently lower-bound the floor from the lowest
  corner. Tie each peak to the native state hash and tick. Checks
  reject artificial 25.1 mm overlaps, dropped ticks, nonfinite values,
  trial motion over budget, broken discovery budget, a late wake, and
  a single changed digest word. This cross-check addresses the captured
  maxima, not unseen continuous-time contacts.
* [Impulse after rest](../../reports/prp03/physics/a-wake.json).
  Run the unchanged fixture all the way to 360 and compare its entire
  prefix to the command-line run. Apply an impulse of mass × 0.2 m/s
  to the top piece at its center; observe 120 more ticks. With i7
  twelve bodies woke, 122 linked seeds were accepted on the continuing
  path and all settled by 392. i4, the original and i5 woke six bodies
  each and slept again at 386, 386 and 387. No distant whole-world wake.
  At 1/2/4/8 workers, each continued trajectory, including the post-
  impulse state, matched the other workers and its own full reset.
* [Repeat hit and misses](../../reports/prp03/physics/a-repeat.json).
  The untouched test assertions pass for two hits, two offsets, and a
  hit followed by an offset, with floor support enabled. All three
  layouts match the stock dynamic states (12,315 dynamic body records
  serialized in hexadecimal), including sleep timers. Full hashes match
  across workers and reset **within** each configuration; enabling A
  changes the configuration hash. The second hit moves the top block
  0.56436 m; the second miss leaves all three original pieces put.
* [Column](../../reports/prp03/physics/a-column.json), ordinary Make
  tests, fixed research CMake suite, and the separate [test-only
  constructor adapter](../../reports/prp03/physics/a-corpus.json) all
  pass. Each CMake run covered 56 tests plus 10 Python tests. In 38
  instrumented tests reporting 156,743 completed steps, including 48,992 with
  floor support and 762 with no sleep, the four impact seeds and zero
  load seeds are sparse coverage. These tests do not replace the native
  linked-group trials above.

### Is it actually still, or merely marked asleep?

The [separate read-only audit](../../reports/prp03/physics/a-post.json)
matches the real command-line prefix exactly, including every tick in
both no-sleep runs. It observes 1,440 substeps per trial and never
returns a constraint to the World. For the same 18 bodies fixed before
revision A, the first positive side reactions remain at 46.1 (208/214)
and 49.0 (187/193). From ticks 45–59 the side normal impulses total
260.96 and 107.56 N·s respectively. Side rows were not silenced. With
sleep disabled at 301–360 on i7, accumulated side normal impulse is
still 288.77 N·s, while the measured kinetic change is effectively
zero instead of +305.08 J. On i4 the original group is also quiet; its
late side load has fallen to zero. The work sum matches the velocity
stage kinetic change on the touched bodies within 2.28e−12 J. This is
a check of impulse accounting, **not** proof of global conservation or
physical uniqueness. Late speeds for these groups are not maxima over
the whole world; see the direct body-wide checks separately.

The paired impact also survives inspection. At 34.3 the independent
peak for i1 is 24.364407 mm after integration and 24.330110 after
position correction. For i5 it is **25.030505 → 24.988676 mm**. The
25 mm contract is at tick end; this does not mean no intermediate pose
ever crossed it. A's two i5 impact alerts occurred later at 37, not in
the near-limit event. Its twelve contact wake events are six reported
at tick 121 and six at 177, not necessarily twelve distinct pieces.

### Limits of the result

The qualification samples above were run against the original frozen
candidate tree. The normal matrix used ~771 child CPU seconds on the
cloud host. No timing pass in any of these 36 native runs. The direct
timings in the receipts include competing correctness work; the
performance branch must measure its own changes in isolation. An
independent new layout set has already found exceptions to the nine-
case result. **No generalization, merge or default activation.**

Reproduction: from a clean checkout run
`bash reports/gate1-columns/prp03_qualify.sh`. The
[script](../../reports/gate1-columns/prp03_qualify.sh) serializes the
checks so the CLI can verify a clean tree between runs; cloud collection
also used isolated copies of that same clean tree and the identical
binary for separate input arms. Keep native exit 1 in the record;
qualifying physics is not a strict timing pass.

## Fresh challenge

Reserved *before* the candidate: first four bytes of SHA-256 of
`Voxics/PRP-03/Physics/{i}`, big endian, indices 0–7. Same profile,
body count, time and acceptance limits. [PRP-02 reference, 4
workers](../../reports/prp03/physics/a-prior.json) versus [A, 8
workers](../../reports/prp03/physics/a-blind8.json), each including
360-tick reset replay and independent re-open of both peak artifacts.
The comparison concerns **physics only**; wall times cannot be
compared across these runs. Both use the exact same binary with
the new opt-in respectively off and on. The reference fixture
comparison was not used to revise the candidate.

| Case | Seed | SAT mm both / tick | First all asleep, ref → A | 300 / 360 both | Physical result both |
|---|---:|---:|---:|---:|---|
| h0 | 1125012099 | 24.590776 / 31 | 185 → 185 | 216 / 216 | pass |
| h1 | 2109067682 | 18.634236 / 34 | 213 → 213 | 216 / 216 | pass |
| h2 | 1181481397 | 25.680784 / 34 | 207 → 207 | 216 / 216 | overlap |
| h3 | 3545804423 | 25.326328 / 34 | 181 → 173 | 216 / 216 | overlap |
| h4 | 2894729980 | 20.385731 / 28 | 183 → 183 | 216 / 216 | pass |
| h5 | 2646311226 | 24.274960 / 34 | 201 → 200 | 216 / 216 | pass |
| h6 | 1549424321 | 76.423209 / 37 | never → never | 211 / 213 | SAT, solver depth and sleep |
| h7 | 1527261364 | 23.563240 / 31 | never → never | 213 / 214 | sleep |

These are real failures. Of eight new layouts, four pass on both,
four fail on both. The independently observed maxima and ticks
are identical, not the trajectories. h6's worst occupied overlap
is on bodies 157/193; it also hits 56.201 mm solver penetration
on tick 38. At ticks 301–360 h6 and h7 respectively reach 1.118
and 1.187 m/s, 3.223 and 3.725 rad/s. The existing controls rule
out calling the three original fixes a universal cure.

**Complete:** original plus eight known cases, exact reset/replay and
worker comparison, independent peak checks, native perturbations,
repeat-hit and offset controls, default and adapted research suites.
All nine [sleep-disabled controls at 4 workers](../../reports/prp03/physics/a-awake4.json)
pass their original end-window speed, depth and guard checks; maxima
are 0.007380 m/s and 0.011664 rad/s. These checks do not claim the
asleep predicate passes with sleeping off.

**Open:** qualify the remaining worker counts on fresh and no-sleep
cases, check all opt-out trajectories against P0, and finish auxiliary
sanitizer diagnostics. The ordinary 4.5 ms gate remains open outside
the scope of this track. No new physical revision was made after A.
