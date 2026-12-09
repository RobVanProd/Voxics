# Cycle 3 Attempt 1: raw contact geometry and nine-bucket failure

## Result and scope

The frozen replay reproduces **all 28 completed state hashes and all 28 independent SAT values exactly**, then raises the identical exception during tick 29, substep 0, pair 72/108. The replay was shared with the persistence investigation: **one full replay**, not a second independently instrumented pile run. Production source is unchanged.

The failure is a real conflict between the current generated contact directions and the eight-row preservation contract. It is not a counting error: nine distinct original normal buckets contain negative rows. It is also not a false occupancy sign: **all 132 negative witnesses lie inside actual occupied voxels**. However, the nine bucket minima are poor geometric contact directions. Each fails the opposing source-feature normal-cone check, and each interior SDF ray disagrees with the exposed target face it reaches.

A separate, earlier support failure is exact and simpler: pair 55/91 has four identical penetrating constraints under different feature IDs. The strict raw-candidate priority count keeps one row and excludes all 123 speculative candidates, although every independent penetrating constraint is already represented.

This document records diagnosis only. It neither changes contact admission/reduction nor proposes treating the independent occupancy audit as collision response.

## Reproduction integrity

- Tested source: `6d853fe6ba78482283ff48c4901c1ab885fd6423`; production physics introduced by `14669aaf16d5705cd33e98774eee512559225ab7`.
- Isolated source directory: `/tmp/voxics-cycle3-attempt1-overflow-14669aa`.
- `cycle3-attempt1-overflow-hooks.hpp` serializes candidates and results. The collision hook runs after an admitted contact has been appended; the manifold hook runs after class sorting and before the unchanged overflow guard.
- The hooks make no extra SDF queries and do not change a contact, solver row, body, threshold, or candidate order.
- The persistence agent owns World instrumentation, the single replay, snapshots, and dynamic subsets. Its `cycle3-attempt1-overflow-world-verification.json` confirms 28 matching hashes, exact SAT values, and the exact complete exception.
- The raw JSONL contains 64 logged SDF calls. `real_discovery` distinguishes the real World discovery from diagnostic queries at intermediate poses.
- The independent Python audit enumerates exposed voxel rectangles from archived occupancy. It measures nearest-boundary distances, incident face normals, source/target normal-cone agreement, and exact/roundoff-equivalent duplicate geometry. It makes zero engine calls or World steps.
- Separate analytical checks verify the audit's unit-cube nearest face, outside corner distance, inside classification, incident face mask, feasible surface derivative, and opposing-cone calculations.

The exception is unchanged:

```text
NARROWPHASE_CONTACT_FAILURE: pair=72,108 MANIFOLD_PENETRATING_BUCKET_OVERFLOW: required=9 capacity=8 deepest_features=0:9223372036854776776,1:474,3:9223372036854776778,4:9223372036854776172,5:9223372036854776784,8:9223372036854776534,9:9223372036854776782,12:1204,13:716
```

## 1. Exact duplicate starvation before the first SAT failure

At **tick 28, substep 1, pair 55/91**, real discovery call 51 admits:

| Class | Raw candidates |
|---|---:|
| Penetrating | 4 |
| Separated within existing 25 mm base margin | 121 |
| Farther motion-margin candidates | 2 |

The four negative candidates, indices 76/100/101/102, have **exactly equal A/B anchors, world normal, and separation**. No geometric tolerance is needed to identify them as duplicates.

| Candidate | Feature ID | Origin |
|---|---|---|
| 76 | `9223372036854775814` | Exposed lattice corner |
| 100 | `14130759154780364757` | Optimized patch witness |
| 101 | `15589727894503478031` | Optimized patch witness |
| 102 | `14514862242504220701` | Optimized patch witness |

Their penetration is **0.0177876796611 mm**, or approximately 17.788 micrometres. The reducer retains the corner. Its area test correctly finds no geometric gain from the other three identical points, but the class-completion test compares one retained row with four raw rows. It therefore stops before either speculative class. Only **one of eight available pair slots** is populated.

This is a concrete violation of the intended *one penetrating point plus additional speculative support* behavior, caused by counting feature aliases as independent constraints. Every independent penetrating geometry is present, yet 123 separated candidates cannot compete for the three remaining support positions in the same bucket.

The World trace supplies the downstream result: this pair's independent SAT overlap grows from **0.017787674 mm to 32.301441209 mm during the following integration**. The sole retained point becomes separated by **0.648204 mm**. No relevant position correction causes that increase. The fresh manifold measures 42.798736 mm of interior-ray depth.

This does not prove that duplicate canonicalization alone makes the scene pass; it proves the precise accounting defect and supplies a minimal regression input.

## 2. The preceding 72/108 discovery already has inconsistent directions

At **tick 28, substep 1, pair 72/108**, real discovery call 52 admits 18 negative and 123 separated candidates. It retains five negative rows from two buckets. The negatives represent **12 exact geometric groups**, so seven independent negative geometries remain unselected. Unlike the 55/91 case, duplicate removal alone cannot permit the lower class under the recorded strict raw-completion rule.

All 18 negative points are physically inside occupied voxels. All target exit anchors lie exactly on exposed rectangles. The target exit faces' original world-normal bucket is **3 for every negative candidate**.

| Current bucket | Negative rows | Source-cone compatible at existing 5° tolerance | Target exit-cone compatible | Deepest ray penetration |
|---|---:|---:|---:|---:|
| 3 | 17 | 16 | 16 | 1.062868899 mm |
| 12 | 1 | 0 | 0 | 1.369964655 mm |

The sole bucket-12 witness is optimized feature `14301295906585586915`, source-local position `(0.4263364502233802, 0, 0.1)` on body 108. Its target anchor is on body 72's top face. Its response ray departs from that face's normal by **44.533462°** and from the source's permitted opposing cone by **44.223695°**. Its true nearest-boundary distance is **0.976566942 mm**, while its ray length is 1.369964655 mm.

The deepest bucket-3 witness also has a smaller disagreement: **8.803542°** at the source and **9.882241°** at the target. Both minima survive because the reducer honors the recorded deepest-per-bucket contract.

The World trace then shows SAT overlap growing from **1.397544 mm to 31.698896 mm during integration**. All five retained points become separated. The fresh post-integration query already contains the exact nine-bucket overflow that the next real discovery reports. No relevant correction intervenes.

## 3. The overflowing nine buckets

At **tick 29, substep 0, pair 72/108**, real discovery call 64 contains:

| Quantity | Measured value |
|---|---:|
| Total admitted candidates | 157 |
| Negative candidates | 132 |
| Near separated candidates | 8 |
| Far separated candidates | 17 |
| Exact negative geometric groups | 93 |
| Groups after roundoff-equivalence audit | 92 |
| Negative normal buckets | 9 |
| Negative samples actually inside occupied voxels | 132 / 132 |
| Ray exit anchors on exposed rectangles | 132 / 132 |
| Samples with both source and target cones compatible at existing 5° tolerance | 84 / 132 |

**All 84 compatible samples belong to original bucket 3. None of the other eight active buckets contains a source-cone-compatible sample.** This is not permission to discard them: their points are truly penetrating, and a valid repair must account for that geometry through coherent contact witnesses or prevent the damaging incoming trajectory.

The deepest required candidate in every bucket is geometrically inconsistent with a common source/target contact normal:

| Bucket | Negative rows | Ray depth, mm | Nearest boundary, mm | Source-cone departure | Target exit-face departure | Exit face's original bucket |
|---|---:|---:|---:|---:|---:|---:|
| 0 | 3 | 18.251443 | 16.243103 | 59.233485° | 27.131444° | 0 |
| 1 | 1 | 11.352825 | 10.434168 | 63.385308° | 23.207863° | 1 |
| 3 | 111 | 29.927130 | 25.730247 | 28.470106° | 30.709988° | 3 |
| 4 | 1 | 2.439503 | 2.422001 | 84.666489° | 6.867282° | 4 |
| 5 | 2 | 5.663224 | 4.821367 | 56.911266° | 31.641554° | 5 |
| 8 | 7 | 39.529173 | 28.257315 | 40.745663° | 44.369328° | 3 |
| 9 | 3 | 17.503791 | 13.792949 | 36.634822° | 38.001208° | 3 |
| 12 | 1 | 24.709305 | 19.574822 | 35.774467° | 37.607997° | 3 |
| 13 | 3 | 30.718582 | 23.266204 | 45.844512° | 40.764624° | 1 |

The target exit faces occupy only original buckets `{0,1,3,4,5}`. That table maps ray anchors to actual geometry **for diagnosis**; no candidate is relabeled and no bucket is merged. Even the side-facing physical exit faces are not necessarily valid *pair* contact directions: the source's opposing surface cone also matters.

The source points all lie on real exposed source surfaces. At every negative query in calls 51/52/64, the target query lies in the interior of a field interpolation cell, not on a field-grid derivative discontinuity. At the fault, all 132 recorded field gradients have a downhill feasible direction along an actual incident source face. Thus these witnesses are not stationary minima over the complete adjacent source surface, though some are local extrema within an individual voxel-face patch and many have sufficiently small angular error to pass the existing 5° cone approximation.

The recorded masks have a secondary accuracy issue: six overflow witnesses and one preceding-discovery witness have an incident mask different from the exact faces meeting their source point. The edge-mask construction intersects endpoint masks, which can carry a normal that exists at both endpoints but not along the edge interior. This does not cause the present negative-admission overflow because negative candidates bypass the source-cone filter entirely. It would matter to any future attempt to make that filter authoritative.

## 4. Where the inconsistency enters

`evaluateField` returns the normalized analytic gradient of the trilinearly interpolated quantized field at the **interior query**. Except for its explicit zero-boundary fallback, this is not a newly sampled normal at the exit surface.

`projectInside` follows that fixed direction to the first field-surface exit and changes the distance to the ray length. It retains the original interior gradient as the response normal. The observed rays reach genuine flat exposed faces, but an interior blended gradient can point 30–44° away from those faces. Longer oblique rays can outrank better-aligned witnesses when the reducer sorts by penetration.

`emit` rejects a nonnegative candidate whose direction is incompatible with the opposing source feature. Every negative candidate bypasses this check. The bypass preserves real overlap information but also admits nonstationary, incompatible directions into the deepest-per-bucket obligation.

These facts explain why increasing the cap, collapsing the bucket set, or deleting the ninth minimum would conceal the symptom. The upstream witness/normal contract needs examination.

## Root-cause options, not implemented

1. **Canonicalize genuinely identical constraints before class accounting.** Preserve a deterministic canonical feature/cache identity and treat exact corner/patch aliases as one geometry. The frozen 55/91 case then tests the intended one-negative-plus-support behavior. Near but distinct negative constraints must remain distinct; the 72/108 case proves this option is incomplete by itself.
2. **Make candidate geometry and normals agree before reduction.** Investigate converged surface-feature minima and an SDF-derived boundary normal/separation pair that is compatible with both bodies. A penetrating sample that fails the geometric check needs refinement or an explicit unresolved-contact result, not silent deletion. The ordinary quantized SDF remains the response representation; exposed rectangles and SAT remain validation tools.
3. **Audit what it means for a higher-priority constraint to be represented.** Exact duplication is the proven first case. More general coplanar geometric redundancy would require a real constraint-dominance proof before it could unblock speculative support; spatial proximity or a convenient count is insufficient. Any change from raw identity accounting must be recorded as the next physical hypothesis, not slipped into this diagnosis.
4. **Preserve the overflow guard.** If nine genuinely independent penetrating buckets remain after valid contact generation, the eight-contact cap and nine required minima are mathematically incompatible. An explicit failure is correct. Preventing the preceding contact loss may avoid this state, but that requires measured verification. No fixed-six-bin substitution, dynamic merging, cap increase, or hidden row eviction is justified by this trace.

## Concrete regression contracts

- The four frozen 55/91 negative aliases must be recognized as one exact geometry without changing its source corner, normal, depth, or deterministic canonical identity. With suitable noncollinear near supports present, duplicate IDs must not alone leave a one-point manifold.
- Distinct negative geometries remain strict higher-priority candidates; the 18-row/12-geometry 72/108 case prevents a duplicate repair from silently treating all omissions as redundant.
- Preserve every required negative bucket minimum and the global minimum after the chosen valid-generation contract. The frozen nine-bucket reducer input must still throw under the existing generation semantics.
- Geometry changes must explicitly preserve finite inside/exit information for all captured negative points and test source/target normal consistency; no failing candidate may disappear merely to meet capacity.
- The persistence agent's warm four-body fixture `{0,36,72,108}` from completed tick 26 or 27 reproduces the exact tick-29 overflow. Use it for the next candidate before rerunning the unchanged pile.
- The two-body 55/91 and 72/108 cold/warm cases must retain independent SAT measurements and discover/retained comparisons. A pose already overlapping at the start is a static input, not proof of the incoming dynamic mechanism.

## Research references

- Macklin et al., *Local Optimization for Robust Signed Distance Field Collision* (2020): the standard closest-point construction assumes a true signed Euclidean distance field, and their contact method searches for minima over mesh elements rather than treating arbitrary samples as complete surface contacts. This supports auditing both point selection and the distance/normal relation; it does not prove that a bounded local search converges on this fixture. https://mmacklin.com/sdfcontact.pdf and https://di.ku.dk/english/research/groups/simulation/research-results/local-optimization-for-robust-signed-distance-field-collision/
- NVIDIA PhysX `sdfCollision.cuh`: `PxVolumeGrad`, `PxSdfSampleWithGrad`, and the triangle/segment searches explicitly distinguish field-gradient evaluation from surface-element search. The reference informs diagnosis only; its arbitrary-gradient fallback is not adopted. https://github.com/NVIDIA-Omniverse/PhysX/blob/main/physx/source/gpunarrowphase/src/CUDA/sdfCollision.cuh
- Project Doc 02, section 3.2: quantized local SDF response, stable field normals, normal-bucketed support reduction, and the 4–8 contact cap remain the governing architecture.

## Evidence index

- `cycle3-attempt1-overflow-raw.jsonl`: complete admitted candidate/SDF/reducer records.
- `cycle3-attempt1-overflow-analysis.json`: per-negative exact geometry audit, bucket minima, and duplicate groups for every logged call.
- `cycle3-attempt1-overflow-world-verification.json`: exact replay verification.
- `cycle3-attempt1-overflow-world.jsonl`: discovery/integration/correction context.
- `cycle3-attempt1-overflow-world-maps.json`: authoritative occupied voxels used by the independent audit.
- `cycle3-attempt1-overflow-world-states.json` and `cycle3-attempt1-overflow-world-clusters.json`: captured states and subset results.
- `cycle3-attempt1-overflow-hooks.hpp`, `cycle3-attempt1-overflow-instrument.py`, and its manifest: nonmutating geometry instrumentation.
- `cycle3-attempt1-overflow-analyze.py`: reproducible static audit; no physics simulation.
