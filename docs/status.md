# Voxics current status — 9 December 2026

**Gate 1 FAILED Cycle 5. The six-cube prerequisite passes; the full gate does not.**
All three authorized physical candidates are exhausted. Engine changes are stopped
pending direction. Gates 2 and 3 remain blocked. Publication is authorized.

Final measured engine: `2b21edcf97fcdddf23c7404e686efdb93a9fd7fd`, branch
`research/gate1-baseline`. Later commits archive evidence and documentation.
All **22 component executables pass**, including the original 18.

| Check | Six-cube prerequisite | Full 216-body gate |
|---|---:|---:|
| Completed ticks | 360/360 | 360/360 |
| Maximum independent voxel-SAT overlap | **7.340305 mm**, limit <15 mm | **26.870541 mm**, limit 25 mm: FAIL |
| Maximum floor intrusion | **4.421018 mm** | **6.022347 mm**, limit 25 mm |
| Sleeping at 5 s / 6 s | **6/6 / 6/6** | **210/216 / 210/216**: FAIL |
| Persistent all-body sleep | **1.866667 s**, target <2.5 s | Not reached |
| Actual warm matches / all generated rows | **7,337 / 7,998 (91.7354%)** | **435,155 / 471,118 (92.3665%)** |
| Physics median / P99 / maximum | 0.014822 / 4.786353 / 6.648452 ms | **41.033283 / 180.709089 / 198.809268 ms** |
| Reset and replay | Exact reset; 360/360 hashes | **0.042514 ms exact reset; 360/360 hashes** |

The formal timing check is **maximum physics step <4.5 ms**, not P99 alone.
The full-gate maximum is 44.18 times that budget. Narrowphase takes **96.7572%**
of physics time. Peak contacts: **875**; engine-accounted memory:
**57,851,494 bytes**; process RSS: **60,387,328 bytes**.

The column median includes mostly sleeping ticks. Its 93 contact-active ticks
have median/P99 **4.096922 / 6.648452 ms**. The full-pile median falls from Cycle
4's 162.671625 ms as more bodies sleep; this is not a standalone narrowphase
speedup. No general performance work or threading was done in Cycle 5.

The engine now checks penetrating source features, matches cached contacts with
stable local identities and guarded one-to-one anchors, preserves valid fresh
support rows within an explicit area budget, and uses stable solver-row order.
Position corrections use bounded coherent per-body increments. Four substeps,
all solver settings and sleep thresholds remain unchanged. There is exactly one
discovery per substep and no mid-solver/final geometry refresh.

The remaining SAT peak is tick 34, bodies **137/173**. An exact static repro gives
**26.870541 mm SAT** and **23.735771 mm fresh SDF depth**, with six contacts.
The final awake island is **25/61/97/133/169/205**. At tick 360 every instantaneous
quiet check passes, but Body 205 has only 0.366667 s of the required 0.4 s quiet
time after its tick-338 speed violation. At five seconds it is still moving at
0.0931460 m/s. Correctness and timing both remain unresolved.

Read the [complete Cycle 5 report](cycle5-status.md),
[raw full gate](../reports/cycle5-attempt3-gate1.json),
[column result](../reports/cycle5-attempt3-column.json),
[component summary](../reports/cycle5-attempt3-suite.json),
[result audit](research/cycle5-final-result-audit.md), and
[debugging ledger](../reports/debug-ledger.md).

Historical reports remain in [Cycle 4](cycle4-status.md), [Cycle 3](cycle3-status.md),
[Cycle 2](cycle2-status.md) and [Cycle 1](status-cycle1.md). Frozen read-only diagnosis,
documentation and publication may continue. No Cycle 6 is authorized.
