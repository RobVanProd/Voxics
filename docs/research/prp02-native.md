# PRP-02 R2F: a native impact preconditioner, not a World result

A [bounded C++ solver](../../reports/gate1-columns/contact_block.hpp)
accepted **all four** closing-patch turnovers and **70 of the 73**
broader recorded events. Three were larger than the predeclared budget
(33, 26 and 25 contacts). It returned an explicit capacity rejection,
not a truncated contact response. No World option has been enabled yet.

## Transfer

Same [73-input archive](prp02-transfer.md). Give the algorithm only
the free velocities after gravity, inverse masses and inertias, the
original retained contact arms, normals, velocity targets and cached
impulses. The 24-point bound allows up to 72 unknowns and 25 nodes.
Solve with at most 48 proximal stages and 16 pivoted dense Newton
linearizations each. The independent check on the *unshifted* problem
applies the result once to scratch world-space velocities. Failed
validation, lack of convergence or budget overflow writes no impulses.
A future caller must retain the **whole stock response** on rejection.

For an accepted answer, the Python harness independently applies the
native totals on the active rows, leaves disconnected components on
stock and verifies the physical residual before and after **four**
scalar-disk sweeps. The dense preconditioner is significant extra
computational work, not a faster way to claim only four scalar passes.
It never queries geometry or changes an existing row. Verify the
velocity result against independent Python/NumPy linear algebra and
rerun the short projection, including unmodified rediscovery.

| Stock event (tick.substep, pair) | Contacts | Stages / linearizations | Worst direct velocity difference¹ | Last projected SAT (mm) | Kernel warm median / maximum (ms)² |
|---|---:|---:|---:|---:|---:|
| 25.0, 4/40 | 8 | 15 / 84 | 6.67e−16 | 0.460260 | 0.311 / 0.386 |
| 25.0, 14/50 | 8 | 16 / 98 | 2.89e−15 | 0.230340 | 0.345 / 0.603 |
| 31.3, 107/143 | 16 | 19 / 141 | 8.00e−15 | 1.454222 | 2.115 / 3.001 |
| 34.2, 137/173 | 20 | 13 / 59 | 4.01e−14 | 1.161331 | 1.534 / 1.959 |

¹ Upper bounds per component, m/s or rad/s. SAT here is the maximum
over the *projected group*, not just the named pair or the full pile.
All reported depths of these four match the Python projections rounded
to six decimals of a millimeter. Across all 70, maximum solved velocity
difference 4.65e−10, **but six** projections differed at that depth
precision. Worst: 31.3, 97/133, 2.117228 vs 2.177604 mm in the last
sample despite a velocity difference below 2.4e−15. Do not infer
multi-step equality from a small solver residual. No accepted projection
crossed 25 mm. Maximum sampled depth 13.568902 mm.

² One native kernel call on this shared sandbox, excluding preparation,
validation in Python, four subsequent sweeps and discovery. First call
per full turnover: 0.948 / 1.989 / 1.989 ms median/P99/max across four;
20 further calls each: 1.013 / 3.001 / 3.001 ms across 80. A broader
non-target call reached **9.904 ms**. These timings do not qualify the
4.5 ms maximum whole-step target. The most expensive *work count* in
the broader set was 394 linearizations. Avoid doing this in every
component or waking any settled body to run it.

Across accepted cases the independently reconstructed normal / tangent
residual remained below 1.5e−13 / 4.5e−13 m/s before and after polishing.
Cone/tangency error below 5.7e−14 N·s; positive terminal friction work
per contact below 7.5e−11 J. Maximum total terminal component work
−0.27267 J or less, whole projected velocity ledger D ≤−2.681 J.
These are not guarantees about positional lift, sleep, or long-run
behavior. All 21 calls per case returned identical impulses and work
counts. Sanitized and release numerical outputs were identical. The
harness also checks 7 analytical responses (stick, slide, approach
with gap, separated, opening, frictionless and equal masses) and
6 atomic rejections, including corrupted inertia and nonfinite input.

## Reproduction

After [the transfer matrix](prp02-transfer.md#reproduction), including
its pinned table and executable. GCC 14.2, Python 3.12, NumPy 2.3.5.

```sh
d=build/peak; f=reports/gate1-columns
c++ -Iinclude -Wall -Wextra -Wpedantic -std=c++20 -O3 -DNDEBUG \
  -ffp-contract=off "$f/native_block.cpp" -o "$d/native"
c++ -Iinclude -Wall -Wextra -Wpedantic -std=c++20 -O1 -g \
  -ffp-contract=off -fno-omit-frame-pointer -fsanitize=address,undefined \
  "$f/native_block.cpp" -o "$d/native_check"
"$d/native" controls
OPENBLAS_NUM_THREADS=1 ASAN_OPTIONS=detect_leaks=0 python3 "$f/native_block.py" \
  "$d" "$d/native" --checked "$d/native_check" --audit "$d/native2.json" \
  --repeat 21 --timings "$d/native2_timings.json" > "$d/native2_result.json"
sha256sum "$d"/native2*.json
```

[Deterministic summary](../../reports/prp02/native.json)
`ebfe7466c6ba70ecb68c18a899c2ac96d038a45c3a5142b9e3bac8e26d730ea7`;
per-case table
`09e2cbe4a169b978f649237a09cd4e13d05acad7ea85a603a8d4278b3d71d9b7`.
Timing receipt (not expected to repeat):
`6de9690e96f01eaa44df3c723822d2a597c8ae8649a33dec36ecf2d54b6e6c5b`.
