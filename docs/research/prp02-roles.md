# R5M: can we remove either family of surface witnesses?

**No, not as an exact acceleration.** Surfaces have fixed corner
and face-center samples, plus a bounded continuous search over each
exposed rectangle. The optimized witnesses include many duplicates,
but turning that search off loses the deepest penetration in 12,803
of the 52,337 recorded dynamic pair calls. Losing all ordinary samples
also fails. The counterfactuals were not used as physics.

[Reproducer](../../reports/gate1-columns/role_replay.cpp) ·
[Exact data including time windows](../../reports/prp02/r5m-roles.json)

## Experiment

Read each ordered R4B raw dynamic contact and run the original
reducer, including its original history, pose, class margins, tie
rules and capacity. Reproduce the original selected words and semantic
reducer counters before doing that call's comparison. Flipping the
feature-family bit and perturbing a separation by one representable
step must both be detected. Then remove just the contacts from one
family and reduce again. These are conditional experiments on the
*same* 52,337 inputs. An altered World might later take an entirely
different path. Floor calls are excluded.

Of these calls 50,000 originally returned at least one row and 49,460
returned at least one penetration. All changes below count **calls**
unless the row explicitly says buckets or rows.

| Result | Without patch minima | Without ordinary samples |
|:--|--:|--:|
| Any selected word/order changed | 33,547 | 49,770 |
| A geometry disappeared or count changed | 32,743 | 38,192 |
| Original **rows** not present geometrically | 50,653 | 68,180 |
| Priority-class counts changed | 1,785 | 85 |
| Penetrating **buckets** lost | 271 | 10 |
| Surviving penetrating **buckets** shallower | 12,542 | 15,240 |
| Maximum selected depth reduced | 12,803 | 15,240 |
| Maximum selected depth reduced by ≥1 mm | 133 | 15 |
| All penetration lost | 267 | 0 |

At tick 37, substep 0, pair 164/200 loses 2.707 mm of selected
depth without the patch search (3.021 → .314 mm). At 35.3,
134/170 loses 1.863 mm without the fixed samples (7.529 → 5.666 mm).
These compare solver distances, **not** independent SAT overlap.
A geometry uses the original numeric equality predicate, including
both anchors, world normal, contact kind and separation, not the
feature ID. Bucket assignment is the engine's original 14-way rule.

## Where the selected witnesses come from

| Source | Raw | Selected | Selected negative |
|:--|--:|--:|--:|
| Fixed corner | 1,703,520 | 135,664 | 133,983 |
| Fixed center | 1,405,124 | 15,007 | 14,842 |
| Patch at corner | 1,903,042 | 0 | 0 |
| Patch on edge | 921,842 | 47,683 | 46,859 |
| Patch at center | 9 | 0 | 0 |
| Other patch interior | 223,714 | 1,433 | 1,378 |

These **labels** alone use a 10⁻¹⁰-voxel coordinate tolerance and
the known .1 m voxel spacing. The ablations above use the exact
feature-family bit, never a tolerance. A point close to an edge
may not have taken the optimizer's exact edge branch. Zero corner
patches selected here does **not** authorize removing the entire
bin: absence of an exact matching fixed witness, a different mask,
a reverse contact or alternate geometry changes that argument.
Test suppression of *proved, later, noncanonical* aliases separately.

## Reproduce

Start with the [two R5A tapes](prp02-cost.md#reproduce), original
reducer and a matching toolchain. No World object is linked.

```sh
mkdir -p build/r5m
python3 reports/gate1-columns/role_replay.py build/r5/export build/r5m >build/r5m/role.json
sha256sum build/r5m/role.json
```
