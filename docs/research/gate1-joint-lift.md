# Gate 1: reject simultaneous relief across the column

**The floor and the bottom two interfaces improved, but lift and an
upper overlap got worse.** On the late six-body slip records, jointly
projecting the retained rows raised the floor work from **0.561829 to
7.668006 J**. The occupied-voxel overlap at 97/133 increased in **all 64
active sweeps** even though the worst retained anchor depth for that
pair improved in all 64. The five-body controls were unchanged.

| Six-body inputs | Original lift (J) | Target ≤ (J) | Joint lift (J) | Lower bound from first sweeps alone (J) | Worse independent SAT |
|---|---:|---:|---:|---:|---|
| Stock 133–141 | 2.443120 | 2.198808 | 32.988428 | 2.353561 | 97/133 on 63 of 72 |
| Slip 133–141 | 0.561829 | 0.505646 | 7.668006 | 0.002794 | 97/133 on 64 of 64 active |
| Held-out stock 115 | 0.674010 | 0.606609 | 8.005791 | 3.973318 | 169/205 on 8 of 8 |

The bounds rule out the work target on the stock window and holdout
under the stated linearized requirements, even before asking for
unchanged independent overlap. **The slip bound is inconclusive.** Its
one specified projection fails, not every possible column response.
The sums are over detached substeps, not the work along a new live path.

At tick 133, substep 0, second sweep on the slip inputs:

* 97/133 retained maximum: 1.520186 → 1.507839 mm.
* 97/133 occupied-voxel SAT maximum: 1.616512 → 1.674385 mm.
* Across all active six-body samples, the floor, 25/61 and 61/97
  independent depths all decreased. At held-out 115.0, second sweep,
  169/205 instead worsened from 0.719791 to 1.288314 mm. The held-out
  pair's retained depth also increased, but remained inside 1.5 mm.

A better fit to the stored rows therefore is not a certificate of
improved geometry. The local [floor result](gate1-floor-lift.md) is
unchanged: that bound covered the floor patch alone. Simultaneously
insisting on relief at every loaded interface is stronger than sequential
projection, which lets later rows undo part of earlier corrections.

## Single comparison, fixed before row capture

Use the exact [late fork](gate1-live-slip.md) on stock and slip inputs,
ticks 133–141. Reserve **115** on the stock prefix of both fixtures
for one held-out tick, all four substeps. Its original tick-end states
existed, but not these substep rows. Require at least 10% less summed
upward floor potential work in **each** six-body window, with no
increase on any corresponding five-body control (1e−9 J precision).
For every sampled sweep require no increase in each body's floor
intrusion, each dynamic pair's independent maximum occupied-voxel SAT
overlap or each retained pair's maximum depth (1e−12 m precision).
Keep the 25 mm ceiling. A nonpositive six-body baseline cannot qualify.

The copied observer only adds exact local anchors, offsets, radii,
integrated travel and discovery budgets, plus the held-out tick. The
projection process never steps a World. For each recorded post-integration
pose, replay the original two position sweeps, then compare to **two**
joint sweeps starting from that same pose. Each branch carries its own
first pose into its second sweep. Transform only the original local
anchors, preserving the discovery offset and normal. Never feed the
result to another substep. All four witnesses per interface participate:
floor, 25/61, 61/97 and every remaining support to the top. Eight
late slip sweep slots at 141 have no rows because the six are asleep.

With generalized inverse mass P and full current world inertia, build
K = J P Jᵀ. The required change b is depth minus 1.5 mm for a slack
row; for a violated row it is 0.25 times that excess, capped at 5 mm.
Use the existing bounded complementary pivot path once per sweep to
obtain the minimum mass-norm position change:

```text
λ ≥ 0,   Kλ ≥ b,   λᵢ ((Kλ)ᵢ − bᵢ) = 0
displacement = P Jᵀ λ
```

Check residuals in both matrix and rigid-body coordinates. Keep 5 mm
row scalar and row/body surface caps, discovery envelope and original
cumulative motion budget. Worst rigid-body residual <6.6e−19 m,
maximum scalar 2.098 mm, row surface 1.732 mm, sweep surface 0.514 mm,
envelope fraction <0.397 and total motion <0.012 voxels/substep.
No mid-solve query. Only **after both sweeps** evaluate all saved
poses against the occupied corners and independent 15-axis voxel SAT.

## Why the work target cannot hold on the two stock tests

The position multipliers have floor work coefficients c = mass × 9.81 ×
inverse mass on the four floor rows, zero on internal rows. For **any**
nonnegative y, if Kλ ≥ b − ε, λ ≥ 0, and λᵢ ≤ 0.005/Kᵢᵢ:

```text
cᵀλ ≥ (b − ε)ᵀ y − Σᵢ max(0, (Kᵀy − c)ᵢ) × (0.005/Kᵢᵢ)
```

Use a dual linear program to obtain y, then recompute this inequality
with rational arithmetic on the recorded doubles, including ε = 1e−12 m
and the dual defect term. This only bounds the answer; the LP never
generates a pose. First-sweep inputs are identical regardless of the
second sweep, which cannot subtract floor work. The bound does not
assume complementarity and does not apply to different targets or
unrecorded geometry.

**Decision:** stop this counterfactual. What remains unresolved on the
slip fork is whether the retained 97/133 witnesses represent the true
limiting voxel pair. No further correction search, engine feature,
threshold edit or 216-body rerun. Strict Gate 1 remains failed.

## Reproduce

Use a fresh directory, GCC 14.2, Python 3.12, NumPy 2.3.5 (OpenBLAS
0.3.30) and SciPy 1.17.0. From the repository root:

```sh
d=build/joint
f=reports/gate1-columns
cmake -S . -B "$d" -DCMAKE_BUILD_TYPE=Release
cmake --build "$d" --target voxics -j2
python3 "$f/joint_copy.py" > "$d/joint_world.cpp"
python3 "$f/live_copy.py" observer > "$d/joint_observer.cpp"
c++ -I. -Iinclude -Itests -Isrc -O3 -DNDEBUG -std=c++20 -ffp-contract=off \
  "$d/joint_world.cpp" "$d/joint_observer.cpp" "$d/libvoxics.a" -pthread -o "$d/joint_probe"
c++ -I. -Iinclude -Itests -Isrc -O3 -DNDEBUG -std=c++20 -ffp-contract=off \
  "$f/joint_patch.cpp" "$d/libvoxics.a" -pthread -o "$d/joint_patch"
OPENBLAS_NUM_THREADS=1 python3 "$f/joint_lift.py" "$d/records" "$d/joint_patch" \
  --capture "$d/joint_probe" --tables "$d/tables"
# Audit only, without running a World:
OPENBLAS_NUM_THREADS=1 python3 "$f/joint_lift.py" "$d/records" "$d/joint_patch"
```

Expect `passes: false`. The original traces and row streams matched the
prior full digests after removing only the additional observations.
Reset repeats and 1/4 workers matched. The native offline projection
reproduced each original committed pose. All five-body overlap samples
matched exactly, with zero floor lift. Release and ASan/UBSan offline
checks (leak detection disabled) produced identical JSON, 304 sweep
rows and 5,472 pair rows. JSON SHA-256:
`a94f9d0fdbb118d469386f6ef62878809a66c1c5026430a813ddd8535097a799`.
