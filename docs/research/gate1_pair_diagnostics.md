# Independent Gate 1 pair diagnostics

These are diagnostic replays of failed acceptance runs, not additional physical fix attempts or successful gates. They change no engine behavior or acceptance threshold.

## Provenance and reproducibility

The first failed full run used source commit **8af3b8dbacdc039a38d40ab9ecbcf6725440ba0b** (`8af3b8d`); its build and source fingerprints are in `reports/fix1.manifest.json`. The first pair exports are `reports/repro-first-pair.json`, `reports/repro-first-deep-pair.json`, and `reports/repro-pair.json`. Their ticks are 24, 25, and 47. Each exported state hash exactly matches the corresponding row of `reports/fix1.csv`; independent SAT overlap differences are exactly zero.

The second failed run used source commit **bc3705c2b57833a8491a374fec8af9d65bf2dc65** (`bc3705c`), recorded in `reports/fix2.manifest.json`. Its engine hashes during the diagnostic replay were:

| Source | SHA-256 |
|---|---|
| `src/world.cpp` | `df799ca5c8811f00cd4cccc74df6eb07335944adaf1de4ec9dd6c70718ef5a58` |
| `src/collision.cpp` | `478156cafadf462638cb5e83375c5d76c3713d280a2530945c7f2879098ff863` |
| `src/brickmap.cpp` | `9f05f06390f72f527706362e644c992f1bd6861a0294498a247c3a9a48637a3a` |

`apps/diagnose_gate1.cpp` reproduces the same 216 shapes, RNG, centered rotations, voxel sizes, floor, initial transforms, solver settings and fixed timestep as the acceptance fixture. It checks the expected initial state hash `9926884330063492863`. The diagnostic adds observations after steps and does not alter physics.

Build and run against the relevant source checkout:

```sh
c++ -std=c++20 -O3 -DNDEBUG -ffp-contract=off -fno-fast-math \
  -Wall -Wextra -Wpedantic -Iinclude -Itests \
  src/brickmap.cpp src/collision.cpp src/world.cpp \
  apps/diagnose_gate1.cpp -o /tmp/voxics_diagnose_gate1
/tmp/voxics_diagnose_gate1 32 reports/fix2-repro
```

CLI: `diagnose_gate1 [TICKS [OUTPUT_PREFIX]]`. The default output prefix is `reports/diagnostic-current`, so an ordinary run cannot replace the saved original `repro*.json` evidence. Exports include the first 25 mm breach, first 50 mm breach, maximum pair, and fixed comparison checkpoints at ticks 25 and 31. A different engine revision will generally produce different trajectories; the initial fixture hash alone does not prove the engine code matches a historical run.

## Independent geometric basis

`tests/overlap_oracle.hpp` uses full oriented-cube separating-axis tests on actual occupied voxels. The primary mathematical reference is [Gottschalk, Lin and Manocha, OBBTree, SIGGRAPH 1996, section 5](https://www.cs.cornell.edu/courses/cs667/2005sp/readings/gottschalk96.pdf): three face axes from each box and nine edge cross products. Projection axes are normalized so reported distances have metre units. Body bounds and target-grid ranges only cull candidates. Neither the SDF nor the solver supplies the reported geometric overlap.

The reported `max_overlap` is the maximum, over occupied voxel pairs, of the pair's minimum separating translation. It is not whole-body penetration depth or overlap volume. It observes sampled poses and does not prove continuous collision detection between them.

## First run: fresh-versus-retained geometry mismatch

| Tick | Pair | SAT overlap | Fresh final SDF minimum | Solver's global retained-contact penetration |
|---:|---|---:|---:|---:|
| 24 | 38 / 2 | 0.027064907 m | −0.023080397 m | 0.012499993 m |
| 25 | 59 / 23 | 0.065405577 m | −0.050520683 m | 0.012499976 m |
| 47 | 80 / 116 | 0.112515749 m | −0.080679130 m | 0.035494912 m |

At tick 47, the original pair manifold already reports a −0.068820312 m separation before the step, from 156 candidates reduced to eight contacts with no omitted normal groups. The final fresh SDF query reports greater penetration. Body 80 changes orientation by 0.348955 radians and body 116 by 0.205151 radians during that tick. These pose changes and the fresh-versus-retained penetration mismatch are direct measurements. Intermediate velocity and position corrections were not instrumented, so assigning a precise share of the rotations to split position correction would be an inference.

The original first-run exports preserve the oracle's pair order. The peak pair 80/116 matches World order. The early pairs 38/2 and 59/23 are reversed relative to World's ascending-ID reduction order, so their exported old reduced manifolds should not be treated as exact copies of the solver's selection. Symmetric SAT and all-surface minimum-SDF comparisons remain valid. Updated diagnostic exports always use ascending body IDs, matching World.

## Second run: retained features miss the penetrating region

All `fix2-repro-*.json` exported state hashes match `fix2.csv` at their reported ticks. The key files are `fix2-repro-tick-25.json` and `fix2-repro-tick-31.json`.

| Measurement | Tick 25, pair 28/64 | Tick 31, pair 106/142 |
|---|---:|---:|
| SAT overlap | 0.064896464 m | 0.098475446 m |
| Original admitted candidates | 23 | **1** |
| Original retained contacts | 4 | **1** |
| Original omitted normal groups | 0 | 0 |
| Rejected speculative normals | 168 | 143 |
| Minimum fresh final SDF at **old selected source features** | **+0.000725769 m** | **+0.033093238 m** |
| Minimum final old-normal projected separation | +0.000436815 m | +0.019583232 m |
| Minimum fresh final SDF across **all** source samples | **−0.050690046 m** | **−0.055973386 m** |
| New admitted candidates at final pose | 50 | 63 |
| New manifold omitted normal groups | 0 | 1 |
| Solver's global retained-contact penetration | 0.006857710 m | 0.012499999 m |

The positive retained-feature SDF values are decisive: none of the previously selected physical source points detects the deep overlap at the final pose. Updating only those points' normals or projected anchors cannot detect the missing region. At tick 31 there is only one admitted candidate before reduction, so changing the eight-slot allocation alone cannot recover the missing support at that point either.

The second case does not require large rotation of the falling body: body 142 has zero angular velocity and zero measured orientation change while translating downward by 0.08379375 m. Body 106 rotates by 0.037190383 radians. The evidence supports regenerating contact geometry as poses advance so newly penetrating features can enter the manifold. It does not establish that a particular regeneration schedule will pass stability or performance criteria; that remains the next measured experiment.

## Interpreting floor reports

The first observer classified any lowest corner below `y=-0.6` as floor tunneling. Because the floor spans only `[-1.6,5.6]` in X/Z, falling off the pad also satisfies that height condition. Thus the first run's late −21 m height must not be described specifically as 21 m of intrusion through the floor. The second observer separately reports pad escape and intrusion over covered floor. Both remain acceptance failures; this is an observation correction, not a relaxed criterion.
