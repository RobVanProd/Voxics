# Fix 2: missing source features during pose advance

Engine source: **bc3705c2b57833a8491a374fec8af9d65bf2dc65** (`bc3705c`). Acceptance-run provenance is in `fix2.manifest.json`; diagnostic fingerprints and exact comparisons are in `fix2-repro-verification.json`.

The diagnostic replay used the unchanged 216-body fixture for 32 ticks. Every exported state hash matches `fix2.csv` exactly, and every exported SAT maximum has an exact zero difference from its recorded CSV value. This was a diagnostic run, not another physical fix or a gate pass.

## Evidence distinguishing retained-feature refresh from new contact discovery

| Measurement | Tick 25, bodies 28/64 | Tick 31, bodies 106/142 |
|---|---:|---:|
| Independent occupied-voxel SAT overlap | 0.064896464 m | 0.098475446 m |
| Before-step admitted candidates | 23 | **1** |
| Before-step retained contacts | 4 | **1** |
| Before-step omitted normal groups | 0 | 0 |
| Before-step speculative candidates rejected | 168 | 143 |
| Final fresh SDF minimum at old selected physical source points | **+0.000725769 m** | **+0.033093238 m** |
| Final minimum old-normal projected separation | +0.000436815 m | +0.019583232 m |
| Final fresh SDF minimum over all source samples | **−0.050690046 m** | **−0.055973386 m** |
| Final fresh manifold candidate count | 50 | 63 |
| Final fresh manifold omitted normal groups | 0 | 1 |
| Solver's global reported penetration | 0.006857710 m | 0.012499999 m |

Both old selected point sets remain outside the other body according to fresh SDF queries, while newly discovered source features penetrate deeply. Updating only the old normals and projected anchors cannot detect that missing region. Reallocating the eight contact slots alone also cannot fix the tick-31 before-step case: only one admitted candidate exists before reduction.

This is not solely a large-rotation case. At tick 31, body 142 moves downward by **0.08379375 m** with **zero orientation change and zero angular velocity**. Body 106 rotates by **0.037190383 radians**. The measurements support discovering fresh contacts as poses advance. They do not establish that the proposed update schedule passes stability or timing; only the next full gate can do that.

## Files

- `fix2-repro-tick-25.json`: full pair geometry and before/after states at the first deep breach.
- `fix2-repro-tick-31.json`: full pair geometry and states at the peak overlap.
- `fix2-repro-first-pair.json`, `fix2-repro-first-deep-pair.json`, `fix2-repro-pair.json`: threshold and maximum exports.
- `fix2-repro-verification.json`: engine/driver/binary fingerprints and state-hash comparison results.

The JSON field `after_sdf_at_before_selected_features` contains each old feature ID, its physical source body and point, its old projected separation, and a fresh final-pose SDF query. Pair order is ascending body ID, matching the solver's manifold-reduction frame.

The driver accepts `diagnose_gate1 [TICKS [OUTPUT_PREFIX]]`, defaulting to `reports/diagnostic-current`. The command used was `/tmp/voxics_diagnose_gate1_fix2 32 reports/fix2-repro`. Original first-run `repro*.json` files were preserved.

Broader provenance and the independent 15-axis SAT basis are documented in `docs/research/gate1_pair_diagnostics.md`. The first-run source is pinned separately to `8af3b8d`; these fix2 findings do not replace that evidence.
