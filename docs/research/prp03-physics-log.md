# PRP-03 / Physics ledger

**Opened 12 Dec 2026 12:36 UTC.** [Scope](prp03-physics.md).
Base `d34ef9632ec46a4a3f39544f6fca317bda6b6e67`; initial
physics-only branch tip `8c43185dcc507a61eeb05a5e74679ef907fac481`.
Original Gate 1 contract and fixed-work implementation frozen.
This separate direction allows at most **three** distinct engine candidates;
freeze each before the first measured execution. No promotion or merge.
Diagnostic observers and offline counterfactuals cannot feed a World. No
single-tick or reduced replay can qualify an engine change.

## P0 – predictions and vetoes before fresh reproduction

1. Rebuild R9, use `scripts/run_gate.py --research-fixed-work
   --research-load-horizon` for the mandatory 216-body fixture and R6F
   seed indices 0–7; compare reset and every hash to archived sequences.
   Expect 216 asleep and 22.510 mm on mandatory, 5/8 additional passes,
   i=1 exceeding 25 mm at 34, i=4/7 awake at 300. Inspect i=5 *before*
   changing impact activation. Record component, time, build and output
   identities. Runs for physical correctness can overlap other correctness
   work, never the separate timing campaign. No speed claim.
2. Distinguish a **coverage deficit** (fastest approaching surface is
   not represented in current constraints) from an **impulse deficit**
   (the coupled solve is inaccurate). Measure the free normal velocity
   field on loaded and newly exposed features and on the retained anchors
   at 34.2 and 34.3, then check other contacts, not only i=1 and i=5.
   A solver trigger must be intrinsic, not body IDs, known seeds, tick
   number or future trajectory. Reject a blanket patch expansion.
3. Distinguish **late drift from poorly coupled response** from **physical
   loss of support earlier**. Trace the births of the side-linked groups
   and their first load, time history of work, velocities and sleep vetoes.
   Are ordinary solo columns *before* coupling drifting toward the link?
   Does a loaded path exist already? Test a detached side-aware response
   against earlier untouched states, including controls, before a new
   live policy. Do not erase existing lateral reactions.
4. Run the original plus i=0…7 with 1/2/4/8 workers for a qualifying
   candidate. Require exact within-configuration hash comparisons after
   reset and across workers, complete 360 ticks, no guard violations,
   persistent 216 sleepers by tick 300, occupied / floor / solver peaks
   at or below 25 mm. Reopen peaks independently. Include prerequisite
   column, repeat hit/misses, support and no-sleep controls. For transfer,
   reserve the first eight SHA256-derived 32-bit seeds of ASCII
   `Voxics/PRP-03/Physics/{i}`, with i decimal 0–7, big endian. Do not
   use these as inputs to implementation design. Report, do not infer a
   population guarantee from 8/8. The independent full-tick 4.5 ms
   maximum remains in force for Gate 1.

## P0 result • all nine starting states and trajectories reproduced

The failing set is unchanged. Full native R9 fixed-work+horizon, 8
workers including caller, original 360 ticks **and** reset/replay.
Every initial+360-state sequence matched R4B (mandatory) or R6F
(indexed). All floor, anchor, finite-state, travel and correction
checks passed. The i=5 clearance is only **0.011324 mm**. The i=7
residual is too large to hand-wave as quiet jitter.

| Layout | SAT mm | Floor mm | Anchor mm | First all asleep | Asleep 300 / 360 | Peak speed / spin ticks 301–360, m/s / rad/s |
|---|---:|---:|---:|---:|---:|---:|
| mandatory | 22.510046 | 6.022347 | 10.687298 | 140 | 216 / 216 | 0 / 0 |
| 0 | 21.149235 | 5.284980 | 11.177465 | 225 | 216 / 216 | 0 / 0 |
| **1** | **25.217914** | 5.113605 | 9.680001 | 195 | 216 / 216 | 0 / 0 |
| 2 | 23.531043 | 5.983164 | 11.541787 | 197 | 216 / 216 | 0 / 0 |
| 3 | 22.252652 | 5.273197 | 11.161506 | 199 | 216 / 216 | 0 / 0 |
| **4** | 18.047710 | 5.025753 | 8.467057 | — | **198 / 192** | **0.077249 / 0.067950** |
| 5 | 24.988676 | 5.590484 | 12.070317 | 170 | 216 / 216 | 0 / 0 |
| 6 | 19.463954 | 5.105098 | 15.561848 | 202 | 216 / 216 | 0 / 0 |
| **7** | 20.145602 | 5.414936 | 11.294710 | — | **198 / 198** | **0.796942 / 0.417911** |

No strict gate passes. Every native exit was 1, including physically
passing cases: whole-tick maxima exceed 4.5 ms. These are correctness
runs, not an isolated speed experiment. Measured 103.72 s summed wall,
197.82 s child CPU (runner, setup, forward and replay), 12:38–12:40 UTC
12 Dec. No human intervention. **0/3** physical attempts.
[Receipt with all output hashes](../../reports/prp03/physics/p0.json);
peak pairs and ticks are included, distances are metres in that file.
The local pre-registration measurement commit in the receipt has
tree `289e414b5aebd63f80c1ba079b592297e5a718d0`, identical to published
`de9efe87ec59065b5da06e2b5d6a1a347a7f28f1` (remote commit metadata
differs). Reproduce at this checkpoint before engine changes:

```sh
make -j2 research-fixed
OPENBLAS_NUM_THREADS=1 python3 reports/gate1-columns/prp03_physics.py build/p0
```

[Collector](../../reports/gate1-columns/prp03_physics.py) reuses the R9
executor, takes each native gate label through the original observer,
reassesses the CSV with positive and deliberately corrupted controls
and retains raw files locally. It exits successfully on reproducing
the expected failures, never reclassifies them. No source or benchmark
settings changed. Next: observe fast missed witnesses, and the first
lateral load **before** late wake/sleep diverges.

## P1 • missing impact coverage and real lateral motion are distinct

**Passive only.** [Capture generator](../../reports/gate1-columns/prp03_tape.py)
+ [observer](../../reports/gate1-columns/prp03_tape.hpp) export the *existing*
discovery's candidates and the exact rows, bodies and velocities before
and after solving. No new discovery in a substep. Every four-worker,
360-tick forward trace matches the corresponding P0 eight-worker trajectory
including the initial state. Two extra runs disable sleep on i=4 and i=7.
[Analysis](../../reports/gate1-columns/prp03_passive.py) ·
[Receipt](../../reports/prp03/physics/p1.json).

### Impact

Recheck the paired, isolated [R6G pre/post correction evidence](prp02-transfer-coverage.md)
and the [R6I failed intervention](prp02-transfer-impulse.md). At 34.3, before
applying any warm impulse, detect a simultaneous turnover on a still-loaded
patch: a **warm opening** witness coexists with a **cold closing** one on
a completely closed patch. In addition require a missing one-substep
warning: worst current free depth estimate over raw points exceeds one field
quantum while even the worst retained estimate stays at least one base
contact margin below that quantum. Estimate = −gap − h normal speed;
h=1/240 s, quantum 0.25 voxel and margin 0.05 voxel. This is a heuristic
about representation, **not** an error bound or a geometry oracle.

| Case, pair at 34.3 | Warm opening / cold closing | Raw / kept one-h depth mm | Integrated → corrected occupied depth mm (R6G) | Alert |
|---|---:|---:|---:|---|
| 1, 113/149 | 1 / 2 | 28.175 / 9.022 | 25.2772 → 25.2179 | yes |
| 5, 137/173 | 1 / 0 | 24.402 / −0.287 | 25.0305 → 24.9887 | no |

This uses **no** body ID, tick, seed, look-ahead or SAT measurement. Among
558,643 dynamic pair discoveries with a nonempty manifold (nine original
runs), a broad 2h prior-loaded, in-margin all-positive hidden-depth rule
finds 284 events, 1h alone finds 63, the 1h closed turnover condition
finds 19, and the extra visibility margin leaves four. The other three
are **not labelled successes**: i1/168:204 at 37.1, i5/151:187 and 177:213
at 37.2. Test them too. These are exploratory choices using known
layouts, not independent evidence of generalization. Even i5 is only
just under the frozen *tick-end* limit. P1 does not replace the
independent occupied-voxel checks. The new rule would *seed* the existing
coupled solve, not add contact rows or change a contact target.

### Lateral load and energy

Track the **same 18** bodies before a link appears and after, rather than
counting changing membership as energy. Use initial bottom indices 27,
28, 34 (i4) and 1, 7, 13 (i7), all six levels. Count a lateral row when
dynamic endpoints came from distinct initial columns, including work at
the selected group's boundary. Positive 208/214 thrust first appears at
46.1; 187/193 at 49.0. i7 also exchanges impulse with 158 at 48.3,
long before 145/151 loads at 251.2. The side reactions are real.

| Ticks 301–360 | ΔK J | ΔU J | Position stage J | Side work J | Peak linear m/s |
|---|---:|---:|---:|---:|---:|
| 4 | −2.67 | +8.39 | +62.18 | −2.60 | 0.0756 |
| 4, never sleep | −0.83 | −7.08 | +76.86 | −3.20 | 0.0832 |
| 7 | +343.40 | −459.79 | +387.56 | −78.19 | 0.7969 |
| 7, never sleep | +305.08 | −460.51 | +418.12 | −94.18 | 0.6879 |

K includes world rotation. ΔK, ΔU sum pre-gravity to post-position
per substep, excluding any subsequent sleep operation. Position is
the *subset* after integration, including rotation's effect on K. Side
work is only the side rows' velocity-stage contribution, using midpoint
relative velocity for the total solved impulses. The work summed over
**all** row endpoints in the selected bodies agrees with velocity-stage
ΔK to 2.3e−12 J; peak speed here is after the velocity solve, not P0's
full-world tick-end speed. Do **not** add the last two work columns to
ΔK+ΔU. The late rise of K in i7 occurs alongside a larger drop in U,
even without sleeping; it does not establish an energy source. Nor is
all position work erroneous: gravity and the velocity stage also act.
Late i7 tipping and [missing load paths](prp02-load-cones.md) argue
against a late quiet-rule fix.

Next, compare **discarded** side-aware seeds on fresh copies of these
same states, preserving every side target and reaction and the four
ordinary sweeps. Test support before the fall, require a loaded path
to a static plane and distance beyond the four-sweep horizon, initially
requiring each body's incoming kinetic energy to be no more than falling
through the unchanged slop. Also test the four alerts and controls.
No live physics revision yet; **0/3**.

Reproduce on the P1 tree (P0 engine), with approximately 2 GB of
scratch. Arm the observer only on this diagnostic binary. Use one process
per trajectory; do not launch during timing measurements.

```sh
make -j2 research-fixed
f=reports/gate1-columns; d=build/p1
OPENBLAS_NUM_THREADS=1 python3 "$f/prp03_tape.py" "$d" compile \
    i4 i7 i1 i5 mandatory i0 i2 i3 i6 i4-awake i7-awake
OPENBLAS_NUM_THREADS=1 python3 "$f/prp03_passive.py" "$d" > "$d/result.json"
cmp "$d/result.json" reports/prp03/physics/p1.json
```

The tape is scratch native 64-bit doubles; do not use it across ABIs.
The JSON stores the tape SHA256 and reduced windows. Capture calls ran
sequentially in shared campaign slots, 12:44–12:48 UTC, 11 full forward
passes (15,840 substeps); observer speed is not an engine benchmark.
