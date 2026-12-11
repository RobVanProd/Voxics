# Gate 1: simultaneous normals remove the residual, not the energy gain

**Reject the normal-only correction with retained friction directions.**
Solving all normal contacts together closes the measured normal constraint
error. It reduces but does not remove the six-body energy gain at the timer
reset, more than doubles the gain on the held-out six-body tick and turns
the five-body control from a loss to a gain at reset. No result below is
a live trajectory, a sleep fix or a change to strict Gate 1.

| Column / ticks | Absolute residual A, stock → coupled (J) | Signed D, stock → coupled (J) | Pair-only A (J) |
|---|---:|---:|---:|
| Six / 132–133 | 2.876922 → 1.16e−13 | +1.403812 → +0.360284 | 2.796389 |
| Six / held-out 135 | 1.392006 → 4.99e−14 | +0.300952 → +0.664514 | 1.238668 |
| Five / 132–133 | 2.081679 → 8.31e−14 | −1.374218 → +0.772154 | 3.951543 |
| Five / held-out 135 | 0.193646 → 2.84e−14 | +0.140922 → +0.134437 | 4.227166 |

At 132–133, six-body signed normal work drops from +1.540018 J to
numerical zero. The tangential term changes from −0.076977 to +0.729377 J,
exceeding the 0.369093 J quadratic cost. At 135, **floor contacts account
for +1.217913 of +1.463942 J** of the coupled tangential term. Cone bounds
alone do not ensure dissipation at the new slip velocities. This is a
failure of the *comparator*; it doesn't assign the stock error to friction.

The tip (205) still exceeds 0.05 m/s on exactly substeps 1, 2 and 3 of
133 (zero-based); the control tip never does at 133. On the last input
of 133, tip spin falls from 0.035067 to 0.012597 rad/s, but speed only
changes from 0.058807 to 0.058406 m/s. No corrected state is propagated.

**Next decision:** if another offline comparator is warranted, solve the
tangential reaction against the **resulting** slip as well as the normal
complementarity. Check each sticking/sliding law and signed tangential
work, including the floor. Do not add more normal sweeps or promote this
correction. This test does not rule out other coupled solutions.

## Test fixed before recording tick 135

At baseline `74e0b93`, use the published [frozen rows](gate1-frozen-sweeps.md)
for 116–134 and hold out the next four substeps, tick 135. For **each**
column on 132–133 and 135 separately require ≥90% reduction in A, no
increase in either the sum of positive substep D or the positive part of
total D, and a nonpositive total D for the six-body reset window (1e−9 J
roundoff). All 24 coupled substeps in those four windows have positive D.
Across the context alone (116–134) signed D changes from −5.240111 to
+2.448125 J for six and −12.855178 to +5.377309 J for five.

Each calculation starts with a new copy of the recorded 1/240 s problem.
Keep the contact rows, targets, arms, post-gravity inputs, mass and inertia,
and friction μ = 0.7. First reconstruct four native sweeps bit-for-bit.
Then let λ₀ and t₀ be those stock accumulated normal and tangent impulses,
and g₀ the post-solve normal velocity minus target. Use full world inverse
mass / inertia P. Let J contain normal velocity Jacobians, and U the same
Jacobians along μ times the stock tangent direction (zero if absent).
Solve one simultaneous linear complementarity problem per input:

```text
Aₙ = J P Jᵀ,     B = J P Uᵀ,     c = |t₀| / μ
0 ≤ λ ⟂ g = g₀ + Aₙ(λ − λ₀) − B y ≥ 0
0 ≤ y ⟂ y + λ − c ≥ 0
```

Thus y = max(0, c − λ). Retain t₀ unless its length must be reduced to
μλ. No tangent grows or changes direction. This is **not** a full
friction solution. The pair-only negative control zeros only inter-pair
blocks of Aₙ and B, not the original g₀ or initial loads. All results
are checked by applying total impulses once to fresh post-gravity bodies
with **all** physical couplings restored. The pair-only answers then fail
normal complementarity in every window. No rows are discarded.

The pivot path uses positive row scaling, no compliance and at most 300
pivots (107 observed). A vanishing pivot is skipped, not a contact.
No uniqueness or convergence claim is made for general inputs. Check
unscaled conditions and replay: nonnegative λ, loaded |g| and unloaded
closing below 1e−8 m/s (observed maximum 3.32e−16 m/s or less), friction
cone and tangency errors below 1e−9 N·s. Define A = Σ|λg|. With all
recorded targets zero, D = Σλg + Σ(t · u⁺) − quadratic cost, using the
[fixed-inertia ledger](gate1-frozen-sweeps.md) and actual post-solve
relative velocities u⁺. The independent kinetic plus implied translation
potential check closes within 5.5e−16 J. D excludes orientation remapping
and position corrections; never reuse the stock correction on changed
velocities. These numerical checks do not change any engine threshold.

## Reproduce

GCC 14.2, Python 3.12, NumPy 2.3.5 (OpenBLAS 0.3.30, diagnostic only).
Run in a fresh directory to preserve any prior 134 captures:

```sh
d=build/coupled
cmake -S . -B "$d" -DCMAKE_BUILD_TYPE=Release
cmake --build "$d" --target voxics -j2
python3 reports/gate1-columns/freeze_rows.py --through 135 > "$d/rows.cpp"
c++ -Iinclude -Itests -Isrc -O3 -DNDEBUG -std=c++20 -ffp-contract=off \
  "$d/rows.cpp" reports/gate1-columns/observe.cpp "$d/libvoxics.a" \
  -pthread -o "$d/capture"
for name in stack five; do
  for threads in 1 4; do
    "$d/capture" "$name" "$threads" \
      > "$d/$name-$threads.trace" 2> "$d/$name-$threads.frozen" || exit 1
  done
done
OPENBLAS_NUM_THREADS=1 python3 reports/gate1-columns/coupled_normals.py "$d"
```

The final command reads files only. Optionally append `--csv build/coupled/detail.csv`
for 480 rows. Expect `"meets_prediction": false`; exit zero certifies the
experiment, not a gate pass. The original 360-frame traces, reset halves,
1/4 workers and the 116–134 row projection must match exactly. The four
stock sweeps matched 880 body velocity pairs and 3,520 impulse rows across
160 substeps. The 4-worker ASan/UBSan observer produced identical bytes
(leak detection disabled). The default 134 observer and prior sweep report
are byte-unchanged. No proposed solver is compiled into the engine.
