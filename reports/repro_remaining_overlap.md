# Minimal reproduction of the final remaining overlap failure

**Engine source:** `84b4ab644d91dd43ebca0508f03793f4e71fcbb2`.

The final acceptance run's largest independent voxel overlap occurs at **tick 329**, between original bodies **5 and 41**. The unchanged diagnostic replay reached the exact archived world-state hash **2237723250406284698**. Engine and oracle source hashes match `fix3.manifest.json`.

`repro_remaining_overlap.cpp` embeds only those two bodies' exact occupied voxels and final grid transforms from `final-repro-pair.json`. It constructs collision shapes, queries their final geometry, and performs **zero simulation steps**. It does not change any solver setting, acceptance criterion, or physics method.

## Run

From the repository root with the recorded engine source:

```sh
c++ -std=c++20 -O3 -DNDEBUG -ffp-contract=off -fno-fast-math \
  -Iinclude -Itests src/brickmap.cpp src/collision.cpp \
  reports/repro_remaining_overlap.cpp \
  -o /tmp/voxics_repro_remaining_overlap
/tmp/voxics_repro_remaining_overlap
```

The process returns zero when it reproduces the **archived failure**. It does not report a Gate 1 pass. The single verification run is saved in `repro_remaining_overlap.log`.

## Reproduced measurements

| Measurement | Result |
|---|---:|
| Occupied voxels in original body 5 | 110 |
| Occupied voxels in original body 41 | 104 |
| Maximum independent occupied-voxel SAT overlap | **0.038723826412194365 m** |
| Fresh pair SDF manifold minimum separation | **−0.010339414967915704 m** |
| Minimum SDF over all surface samples in both directions | **−0.010339414967915649 m** |
| Admitted candidates / retained contacts | 1 / 1 |
| Omitted normal groups | 0 |
| Independent overlap acceptance limit | 0.025 m |

The offending occupied voxels are local coordinates **(0, 3, 0)** in body 5 and **(0, 0, 1)** in body 41. The static pair reproduces the archived fresh manifold and all-sample SDF minimum within `1e-12 m`.

The diagnostic canonicalizes the pair to body order 5/41; the acceptance oracle used order 41/5. The corresponding SAT values differ by only **1.3877787807814457e-17 m**, from floating-point summation order. The world-state hashes agree exactly. No simulation tolerance was changed.

## What the case establishes

The engine's sampled SDF constraints can have a small fresh residual while the exact occupied voxel geometry still violates the independently specified overlap tolerance. No omitted normal group is needed for this particular failure.

**SAT overlap depth and sampled SDF distance are different quantities.** SAT reports the minimum separating translation of an overlapping pair of oriented voxel cubes. Each SDF value reports an interpolated, quantized point-to-body distance at one selected surface sample. The case demonstrates that the current sampled-distance criterion does not bound the independent cube-pair overlap measure. It does not assign the discrepancy entirely to quantization, nor does it prove that either measure should be relabeled as the other.

The final export also retains the diagnostic driver's historical before-pose probe fields. In fix3, the engine discovers contacts more frequently and uses substep travel. Therefore `before_manifold_with_original_speculative_margin` and its old-feature follow-up in this final export are diagnostic outer-tick-margin probes, **not** a trace of fix3's internal contact selections. The static reproduction uses only final occupied geometry, final poses, fresh final SDF queries, and the independent SAT oracle.

This is the failure export requested at the three-attempt stop. It is not a fourth fix or a new gate candidate. No further physics experiment was performed.
