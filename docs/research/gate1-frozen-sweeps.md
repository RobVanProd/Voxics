# Gate 1: eight extra sweeps miss the frozen-row target

**Do not promote a blanket increase from four to twelve sweeps.** The
independent four-sweep reconstruction is bit-exact. Eight more sweeps of
the same interleaved normal and friction updates help the five-body control
but miss the six-body target at the reset and on the held-out tick. This is
a test of repeated sequential updates on coupled contacts, **not** a direct
block solve or a live rerun with new settings.

## Test fixed before examining tick 134

At baseline `eb61358`, the [work ledger](gate1-column-work.md) ended at
133. Hold out the next four substeps (tick 134). Reuse the same six bodies
and exact bottom five. For **each** case require at least 25% reduction in
absolute loaded normal residual work on 132–133 and on 134 separately.
Also require valid Coulomb bounds and no rise in positive pre-correction
energy on the failing column. Do not select a favorable intermediate sweep.
Ticks 116–133 as a whole are context, not the acceptance window.

| Bodies / ticks | Absolute residual, 4 → 12 (J) | Reduction | Signed D, 4 → 12 (J) |
|---|---:|---:|---:|
| Six / 132–133 | 2.876922 → 2.564683 | 10.85% | +1.403812 → +0.910167 |
| Six / held-out 134 | 1.320827 → 1.325304 | **−0.34%** | −0.006411 → +0.006677 |
| Five / 132–133 | 2.081679 → 1.352793 | 35.01% | −1.374218 → −0.854133 |
| Five / held-out 134 | 0.705879 → 0.462008 | 34.55% | −0.548657 → −0.313315 |

The six-body average over 116–133 improves **25.49%**, hiding a 0.78%
regression on 133 alone. At 134 the sum of positive substep D values
falls from 0.085298 J to 0.045804 J, but the positive part of the **signed
total** increases from zero to 0.006677 J. Both must be nonincreasing. The
lower two interfaces (floor/25 and 25/61) account for 1.011830 → 1.039338 J
of the held-out residual; the upper interfaces improve in aggregate.

At 133, 205 still exceeds 0.05 m/s on substeps 1, 2 and 3 (zero-based)
in both calculations. On the last recorded input its speed changes
0.058807 → 0.057585 m/s. The five-body tip stays below the limit. These
are independent evaluations of stock inputs. They do not establish what a
changed trajectory, the full sleep predicate or the 216-body gate would do.
If testing a distinct coupled approach later, preserve both lower interfaces,
the five-body control and a new holdout. This result does not reject all
coupled solvers.

## What was actually measured

For each of 152 original substeps, the Python calculator creates a fresh
copy of the fixed contact problem. It uses the stock post-gravity velocities,
inverse masses, full inertia tensors, row order, lever arms, separations,
directions, targets, warm impulses, 1/240 s step and friction 0.7. Unloaded
rows are retained, including their directions. Four sweeps must reproduce
every recorded velocity and accumulated impulse bit **before** continuing
the eight additional sweeps. The warm start is applied once. No calculated
state crosses a substep boundary or returns to the engine.

Let `u+` be post-solve relative velocity at the fixed anchors and λ the
nonnegative normal impulse. Sum over rows and then substeps:

```text
A = Σ |λ (normal · u+ − target)|
D = Σ (λ normal + Jt) · u+ − ½ Σ (m |Δv|² + Δω · I Δω)
```

A uses each solution's loaded set. The detailed table also records loaded
counts and the maximum velocity error, including unloaded closing rows.
For D, increments span pre-gravity through post-solve at fixed inertia.
An independent calculation checks Δ kinetic energy plus the gravitational
potential change implied by free translation at that post-solve speed.
Neither orientation remapping nor position correction is included in D.
In particular the stock correction cannot be recycled as a candidate result.
The largest energy identity discrepancy was below 1.3e-15 J; friction cone
and tangency roundoff were below 1.8e-15 N·s. Numerical checks at 1e-9
do not modify any engine criterion.

## Reproduce

GCC 14.2 and Python 3.12 standard library. First record the **unchanged**
native solver into a fresh build directory. This extends the hash-pinned
observer with matrix and warm-row reads plus the held-out tick. It does
not compile any proposed solver into the engine.

```sh
d=build/columns
cmake -S . -B "$d" -DCMAKE_BUILD_TYPE=Release
cmake --build "$d" --target voxics -j2
python3 reports/gate1-columns/freeze_rows.py > "$d/frozen.cpp"
c++ -Iinclude -Itests -Isrc -O3 -DNDEBUG -std=c++20 -ffp-contract=off \
  "$d/frozen.cpp" reports/gate1-columns/observe.cpp "$d/libvoxics.a" \
  -pthread -o "$d/row_capture"
for name in stack five; do
  for threads in 1 4; do
    "$d/row_capture" "$name" "$threads" \
      > "$d/$name-$threads.trace" 2> "$d/$name-$threads.frozen" || exit 1
  done
done
```

Then run the offline calculator, which only reads those files:

```sh
python3 reports/gate1-columns/frozen_sweeps.py build/columns
```

Optionally append `--csv build/columns/sweeps.csv` to write a new 304-row
table. The calculator checks both original 360-tick traces, reset and 1/4
worker equality, the published 116–133 ledger bytes and full frozen digests.
It matched **836** body velocity pairs and **3,344** row impulse vectors
plus scalars against the native four-sweep results. Exit 0 means the
experiment ran and its integrity checks passed; the expected decision is
`"meets_prediction": false`. Strict Gate 1 is unchanged and still fails.
