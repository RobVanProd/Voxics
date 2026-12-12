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
