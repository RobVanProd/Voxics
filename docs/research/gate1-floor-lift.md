# Gate 1: the floor moved for a real penetration

**Reject stale or redundant floor rows as the source of the extra lift
in this fork.** Every one of the 64 active position sweeps on the
[late six-body slip fork](gate1-live-slip.md) had exactly one floor
witness beyond the 1.5 mm slop. It was the deepest occupied corner,
within 4.7e−17 m. Correcting all four retained floor witnesses
simultaneously cost the same +0.561829 J as stock position projection.
That is also a lower bound **for this local relaxed floor problem**.

The important interaction was with the neighboring body. The later
25/61 position rows put back **89.56%** of the depth the floor correction
would have removed alone. This is a fraction of penetration distance,
not energy. The actual correction still helped on every active sweep.
The previous full-step gain of +0.451526 J remains unexplained by a
floor-row error; this test does not establish global energy necessity.

| Original record | Active floor sweeps | Pre-sweep depth (mm)¹ | Native lift = simultaneous lift = local lower bound (J) | Floor depth removed alone / restored by later rows (mm)² |
|---|---:|---:|---:|---:|
| Six stock | 72/72 | 1.590002–1.774551 | 2.443120161 | 2.803385 / 2.364352 |
| Six slip | 64/72 | 1.521044–1.588112 | 0.561829222 | 0.644923 / 0.577580 |
| Five stock | 0/72 | 1.193481–1.334730 | 0 | 0 / 0 |
| Five slip | 0/72 | 1.170922–1.184004 | 0 | 0 / 0 |

¹ Sweeps with floor rows. The remaining eight six-slip samples were asleep
at tick 141, with no rows and an unchanged 1.520769 mm intrusion. The
native sleep depth predicate uses twice the slop, not the slop itself.

² Sums of local before/after differences, **not** a continuous net
trajectory. For example, at 140.3, second sweep, six-slip depth went
from 1.521044 mm to 1.515783 mm with the floor increment in isolation.
The actual combined pose ended at 1.520769 mm. The engine commits one
combined pose, not two physical movements. The comparison uses the
logged neighboring increments; no reordered trajectory was run.

## One predeclared test and controls

Use only the original 133–141 records from `32cfd81`. Call the local
artifact hypothesis supported if a floor correction occurs with no
occupied corner beyond slop, or if simultaneous projection reduces
summed lift by more than 1e−9 J without increasing any isolated post-floor
depth by more than 1e−12 m. These are measurement tolerances, not changes
to the solver. Keep both stock traces and both bottom-five controls. An
analytical positive control repeats an identical centerline row at 2 mm:
sequential projection moves 0.21875 mm, the block 0.125 mm. This
distinguishes redundant updates without adding a contact to any replay.

The observer rebuilds body 25 from the benchmark RNG and original map.
It checks mass, full inverse inertia and exact discovery arms, resolving
stored features by ID. It uses the native row function on the original
floor-first ordering at each recorded post-integration and mid-sweep
pose. All 136 nonzero floor increments match bit-for-bit. Adding the
logged 25/61 increments reproduces every committed bottom pose.
An independent scan transforms all eight corners of **every occupied
voxel** at the input, each isolated floor result and the actual committed
pose. Its tick ends match the original floor observer. None of its
results enter the projection. No World steps, new live trajectories,
geometry rediscovery, or edits to runtime, contacts or thresholds.

For the counterfactual, retain all four floor rows. Write e for depth
minus slop. Require upward row change b = min(5 mm, 0.25 e) when e > 0;
otherwise b = e, permitting use of slack only. With J the frozen floor
Jacobians and P generalized inverse mass, solve

```text
K = J P Jᵀ
λ ≥ 0,   Kλ ≥ b,   λᵢ ((Kλ)ᵢ − bᵢ) = 0.
```

This gives the minimum mass/full-inertia norm displacement. The four
rows span at most three directions (vertical, roll, pitch); check all
rows after solving independent active subsets. Preserve both the scalar
and surface caps. Separately, since all λ are nonnegative, their sum
is at least max over positive bᵢ of bᵢ / maxⱼ Kᵢⱼ. Multiplying by
mass × 9.81 × inverse mass bounds upward potential work, independent
of the minimum-norm objective. Both six-body branches reached the bound
within 7e−18 J per sweep. This certificate is for the retained floor
patch at a fixed pose, **not** a bound on a coupled column solve.

**Decision:** stop the floor-patch lane. If a subsequent diagnostic is
authorized, test whether the *same* floor and 25/61 relief targets
conflict when imposed together, accounting for body 61's other supports.
Do not suppress floor correction or infer a physical fix from sleep.
Strict Gate 1 remains failed.

## Verify

Use the [late fork's records](gate1-live-slip.md#reproduce-outside-the-engine-build)
and its stock Release library. From the repository root:

```sh
d=build/live
c++ -I. -Iinclude -Itests -Isrc -Wall -Wextra -Wpedantic -O3 -DNDEBUG \
  -std=c++20 -ffp-contract=off reports/gate1-columns/floor_block.cpp \
  "$d/libvoxics.a" -pthread -o "$d/floor_block"
OPENBLAS_NUM_THREADS=1 python3 reports/gate1-columns/floor_lift.py \
  "$d/records" "$d/floor_block" --csv "$d/floor.csv"
```

The driver checks the complete prior worker/reset digests and work ledger
before using them. Expect `local_artifact: false`. GCC 14.2, Python 3.12,
NumPy 2.3.5, OpenBLAS 0.3.30. Release and ASan/UBSan (leak detection
disabled) matched byte-for-byte. JSON SHA-256:
`717d75e0ec787b748eb3114bbdbf267b49e1c57854d87c9b6549924b0a86e739`.
Optional 288-sweep CSV SHA-256:
`67f685c306c0ae94a2ad5ff6f1da65268d4822be8fde38e534cba9edfe7bec16`.
