# Gate 2 release wiring: result (S-series, attempt 1)

**The S-series passes. Gate 2 is not qualified by this.** The frozen
[protocol](gate2-release-protocol.md) was committed at `dfb7e36`, before any
code. Attempt 1 was committed at `f385cf6` before its first measured run.
It passes every criterion from S1 to S7, with 0 failures.

No fix attempt was used, and no criterion, expected set or fixture changed.

**What did not change.**
* Gate 2 itself remains failed on its frozen case set (the B1 edge-4
  control).
* Gate 1 timing remains failed.
* `World::step` and every default path are unchanged.

**Raw output.**
* [`reports/gate2/release-attempt1.txt`](../reports/gate2/release-attempt1.txt)
* [`reports/gate2/release-s7.txt`](../reports/gate2/release-s7.txt)

**Host.** 4 vCPU Xeon at 2.3 GHz, GCC 13.3, single run.

## What was added

**`StaticSplitExperiment::detach(world, source, pieces, anchors)`**
(`src/lab/live_split.cpp`).
* It moves each listed voxel set out of a static source into a new dynamic
  body.
  * Each set must be one face-connected island, occupied, disjoint from the
    others and free of anchors.
  * Voxels change owner only. Nothing is cut or crushed.
* The update is staged on a copy of the World and swapped in whole.
* It reuses the existing split machinery: fragment cropping, the retained
  map and journal, contact-cache cleanup and native body creation.

**`lab::releaseStructure(world, source, config)`**
(`src/lab/structural_release.cpp`).
1. It validates the source, anchors and queued events.
2. It runs `structure::analyze` on the source map, read-only.
3. It detaches every reported component, in report order.

The test is `tests/test_structural_release.cpp`; run it with
`make release-check`.

## Results (measured)

| Criterion | Case | Measured |
|---|---|---|
| S1 holds is a no-op | C, L = 4.6 m | No body added. Source voxels and `stateHash` unchanged. |
| S1 | F intact | Same. |
| S2 exact sets | C, L = 4.7 m | 1 child, equal to the expected 940-voxel beam. Retained 160 = source − set. Packed values kept. |
| S2 | F after the undercut | 1 child, equal to the expected 2,048-voxel left bay. Retained 3,648 = source − set. Packed values kept. |
| S3 exact mass and pose | C | Child 2,256 kg (rel 0). COM error 4.2e-15. Inertia rel 3.8e-14. Velocities exactly 0. Voxel positions moved at most 8.9e-16 m. Retained 384 kg (rel 5.9e-16). |
| S3 | F | Child 4,915.2 kg (rel 0), centroid (1.325, 5.250, 0.200) m. Inertia rel 3.7e-14. Velocities 0. Positions at most 8.9e-16 m. Retained 8,755.2 kg (rel 0). |
| S4 the piece falls | F, 30 steps | Descent 1.236469 m against discrete free fall 1.236469 m: ratio 1.000000000. Horizontal motion 0, rotation 0°. Maximum child/static overlap 3.6e-16 m. No guard raised. |
| S5 replay and threads | F, full scenario | 42 state hashes identical on repeat, and between 1 and 4 narrowphase threads. |
| S6 atomic rejection | four cases | Dynamic source, unoccupied anchor, queued events and `block_edge` 3 all throw. `stateHash` and body count unchanged. |
| S7 existing suites | n/a | `make test` passes. `test_live_split` passes under Make and CMake. `test_structural_debris` passes. |

**Beyond S7.** The 15 CMake research tests that link the modified
`live_split.cpp` all pass: staged wall, rubble contact/chain/spread, the
Gate 2 support toys, structural debris, multimodule isolation, field reuse,
batch checkpoint and toy building.

**S4 is a weak test of contact.** The released bay touches the retained
frame only on the vertical break planes. Free fall has no horizontal load,
so the shared faces should carry no impulse, and they carried none. S4
shows the release introduces no spurious contact force or overlap. It does
not test landing or settling: the fixture has no floor.

## Cost (measured, reported only)

| Step | C (1,100 voxels) | F (5,696 voxels after the undercut) |
|---|---:|---:|
| `structure::analyze` | 0.13 ms | 0.9 ms intact, 1.2 ms undercut (3 rounds) |
| `detach` (staged split) | 109 ms | 601 ms |
| `World::cutVoxel`, per voxel | n/a | 645 ms ([probe](../reports/gate2/cut_cost.cpp), [output](../reports/gate2/cut-cost.txt)) |

**Where the time goes.**
* The structural decision is about 1 ms. The World-side work around it
  is 100–1,000× larger.
* `detach` builds new collision fields for the retained source and the
  child. The time is inferred to be almost all field building, by the same
  route as `cutVoxel`: its profile is the full field rebuild
  (`BoundaryDistanceTree::nearest` under `CollisionShape::rebuild`).
* The undercut of 256 single-voxel cuts takes about 165 s.
* The full S-series takes 17 minutes because it performs that undercut six
  times.

So the core destruction loop is correct and deterministic on these
fixtures, but not interactive. The bottleneck is the Gate 1 collision-field
rebuild per edit, not the structural solver.

## Stress overlay

[`reports/gate2/f1-stress-overlay.png`](../reports/gate2/f1-stress-overlay.png)
is produced by [`overlay.cpp`](../reports/gate2/overlay.cpp). It is a front
view of F1, coloured by the first-solve governing utilization of each
block's node, from blue at 0 through green to red at 1, and magenta above 1.
* **Left panel, intact.** Maximum 0.127.
* **Right panel, after the undercut.** Maximum 1.270.
  * The two broken interfaces at x = 4.0 m are drawn black.
  * The detached left bay is hatched.

This is a diagnostic picture, not Gate 3 rendering.

## Limits

* Static sources only. Children start at rest, and no impact or dynamic load
  enters the analysis.
* One analysis per call. Progressive failure is the solver's sequentially
  linear scheme, inside one analysis.
* The solver's own limits carry over: linear elastic, failure planes at
  block boundaries, and non-determinate stresses on split sections (the
  open B1 edge-4 issue).
* Two fixtures, both with expected sets fixed in advance.

## Smallest next steps

* **Edit cost, first.** Batch all of a tick's cuts into one field rebuild.
  The lab already has a retained-field reuse path. This is engine
  performance work and is proposed, not started.
* **Gate 2b.** A new case set with a split-section clamp bound derived
  before running. Not started until that derivation exists.
