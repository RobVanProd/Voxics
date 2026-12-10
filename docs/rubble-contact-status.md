# Dynamic rubble contact: paired live-world receipt

The same split, geometry, gravity, floor, materials and engine settings are used
twice. The only intentional difference between runs is the lateral position of
the 108-cell receiver, which naturally sleeps before the release. The 64-cell
upper block starts with zero velocity after an ordinary lab topology edit.
Neither case injects an impulse or prescribes a trajectory.

| Measured result | Aligned receiver | Offset miss control |
|---|---:|---:|
| First dynamic contact after release | tick 19 | none |
| Receiver first awake through contact | tick 19 | never |
| First positive normal-impulse pair | tick 20 | none |
| Ticks with a dynamic contact pair | 28 | 0 |
| Ticks with a positive dynamic normal-impulse pair | 27 | 0 |
| Receiver peak speed | 7.459 mm/s | 0 |
| First tick both bodies asleep | 46 | 55 |
| Upper COM at rest | 0.499527 m (on receiver) | 0.199978 m (on floor) |
| Upper bottom relative to support top | -0.770 mm | -0.083 mm |
| Peak independent sampled voxel overlap | 0.194 mm | 0 |
| Peak independently sampled floor intrusion | 0.920 mm | 2.191 mm |

Exactly two dynamic bodies exist after release, so the native
`dynamic_contact_pairs` and `dynamic_impulse_pairs` refer to the two
pieces, not floor or the fixed anchor. The first observed receiver wake
must coincide with the native contact-wake signal. The independent overlap
reader examines voxel geometry from the sampled body poses and is not used
to generate or resolve contacts. It does not certify continuous collision.

Both cases keep original packed cell payloads after release, first-six-tick
free fall matches the closed-form discrete result, and both rest positions
and orientations stay bit-identical for the last 90 ticks. The miss receiver's
pose never changes at all. Each rollback restores the original connected
source and removes its child; 240 post-release states, contact/impulse/wake
counts, and the release boundary match exactly on repeat and across one/four
configured workers.

```sh
make rubble-contact-check
./build/test_rubble_contact rubble-trajectory.csv
```

The trajectory CSV has the two native voxel grid positions, quaternions and COM
poses at the cut and every later tick. Reconstruct the receiver and upper
piece as fully filled 6×3×6 and 4×4×4 grids (edge 0.1 simulation units).
Use the supplied true orientation, rather than an authored animation.

This is supporting gameplay evidence for a two-piece stack, not a
multi-body pile, a structural-stress law, a production integration, or a
new Gate 1 performance run. No engine defaults changed.
