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
