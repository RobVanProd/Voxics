# R5C: cheaper evaluation of the same patch descent

**Scope.** Further screen on the held R4B call tape, not a World
or a change to the solver. The [R5B combined variant](prp02-detached.md)
is the new paired control. Same raw and semantic checker. No changed
output updated a trajectory.

* **Address:** after the original bounded coordinate checks, convert
  truncation to floor by subtracting one only when the integer exceeds
  the argument. C++20 signed shift by three implements floor division
  by eight. No switch from multiplication by the spacing reciprocal
  to direct division.
* **Central:** the symmetric derivative vector is used as a normal
  only at a reconstructed sharp boundary, where we still need the full
  vector. Otherwise it enters a near-zero test inside. One squared
  component already at or above the threshold suffices for that test;
  include the other components in the original order if needed.
* **Patch:** preserve the eight scalar terms and exact sequence of cells
  and branch decisions. Save the winning scalar's fractional coordinates
  and immutable brick pointer. The patch iteration consumes the scalar,
  derivative and availability but not a normalized response. Revisit the
  same eight nodes to evaluate slopes without locating them again.
  The final witness uses the original transform and full evaluator unless
  it has the exact admitted alias checked in R5B. Unavailable or unsupported
  coordinates take the original path. No shortcut in the test for the
  explicit stationary medial-axis failure.
* **AVX2:** a separate compiler-only screen for the copied collision
  translation unit. No fast-math, no FMA contraction. The remaining
  evaluation and comparison code is unchanged.

| Variant over R5B | SDF seconds, forward | Reverse | Relative savings |
|---|---:|---:|---:|
| R5B combined | 6.191 | 6.199 | — |
| Address | 5.903 | 5.772 | 4.7–6.9% |
| Central | 5.711 | 5.851 | 5.6–7.8% |
| AVX2 | 5.654 | 5.811 | 6.3–8.7% |
| Address + central | 5.345 | 5.595 | 9.8–13.7% |
| Patch | 5.131 | 5.360 | 13.5–17.1% |
| Address + central + patch | 4.932 | 5.043 | **18.6–20.3%** |
| Same three + AVX2 | 5.249 | 5.150 | 15.2–16.9% |

The generic three-part screen is stronger than the compiler-only
ISA change. Adding AVX2 to that combination **slowed** both measured
runs; do not require it. All three generic changes individually passed
the 3% screen. None changes the actual 69,900,790 field-dispatch count
on this tape because a reused location still has to compute a fresh
slope. Every raw dynamic and reduced contact matched. The R5B off-tape
challenge also matched for all variants, including invalid and explicit
overflow outcomes. The full and scalar diagnostic accessors exercise
the field directly, not the patch-only slope; final witness identity,
iteration counters and coverage beyond the training trajectory are
the guards on patch descent here. Data:
[paired runs](../../reports/prp02/r5c-pair-arithmetic.json).

## Reproduction

Use the build and tape from [R5A](prp02-cost.md#reproduce).
The AVX2 cases require a compatible compiler and machine; portable
cases do not. Keep the detached serial matrix isolated.

```sh
set -eu
f=reports/gate1-columns; d=build/r5c; tape=build/r5/export
prepare() {
    target=$d/$1; shift
    python3 "$f/pair_detached.py" "$target" alias table select "$@"
    "$target/run" "$tape" raw > "$target/raw.out"
}
prepare base
prepare address address
prepare central central
prepare avx2 avx2
prepare addrcenter address central
prepare patch patch
prepare all address central patch
prepare packed address central patch avx2
modes="base address central avx2 addrcenter patch all packed"
python3 "$f/pair_transfer.py" "$d" $modes
python3 "$f/pair_matrix.py" measure "$d" "$tape" $modes
python3 "$f/pair_matrix.py" summary "$d" "$tape" $modes > "$d/results.json"
```
