# PRP-03 / Physics A • live entry point

**First physical revision (1/3).** This is a physics result, not a strict
Gate 1 pass, a default change or a performance measurement campaign.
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
