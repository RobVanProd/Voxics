# Detached impact frontier — candidate A1 preflight, not a live tick

[Work model](prp03-work-model.md) · [Frontier](../../src/research/fixed/impact_front.hpp) · [Generator](../../reports/prp03/performance/front.py) · [Seed checks](../../reports/prp03/performance/front_bench.cpp) · [Matrix checks](../../reports/prp03/performance/front_matrix.inc) · [First screen](../../reports/prp03/performance/front-screen.csv) · [Recheck](../../reports/prp03/performance/front-recheck.csv)

Keep the exact six- through 72-axis projected Newton problem (the test also covers three axes). A dynamic endpoint's first and last incident contact define a conservative interval. Form each point's argument using its intervals in the original order. Wait until a solve is actually needed before expanding the generalized derivative. Inactive projections are diagonal, sticking ones can copy the corresponding influence rows, sliding tangents retain all coupled terms. Bound the pivot search by the cumulative maximum reachable row. Track each row's right edge through partial pivot swaps and fill. Restore the original arithmetic for a signed-zero RHS tail. No dropped constraint, solver iteration, active-set rule, sigma, velocity, threshold or tolerance change.

**Numerical envelope.** The fast path needs nearest binary64, finite validated input, friction ≤8 and absolute scaled influence ≤2¹²⁸. Otherwise retain R9. Static inverse mass and inverse inertia are both zero. Away from shared dynamic endpoints the influence is +0; adding zero products to a sum initialized with +0 cannot create a negative zero in nearest IEEE arithmetic. The omitted Jacobian entries are also +0, and updates only subtract finite multiples of those zeros. The bounded derivative and at most 72 partial-pivot columns keep even a pessimistic 3× growth per column far below binary64 overflow on this path. A provisional solution still has to pass the original unshifted certification. This is an implementation argument plus finite differential evidence, not a proof for arbitrary toolchains.

### Isolated results

Time both functions on all five recovered turnover jobs, traversing them in the same order, 12 consecutive evaluations/job, one warm pair excluded (round −1), 12 AB/BA/BA/AB paired repetitions. `ns` is batch elapsed; rows for the two tick-25 jobs appear in original component order. Each arm's tick-34 number sums the two batch times then divides by 12. Median of arm totals and median of within-pair ratios:

| Screen, UTC, 2026-12-12 | R9 ms | Frontier ms | Ratio | Wins | Median ratio across all five jobs |
|---|---:|---:|---:|---:|---:|
| 12:56:43–44 | 3.001 | 1.472 | 0.492 | 12/12 | 0.548 |
| 12:58:33–34 | 3.125 | 1.295 | 0.416 | 12/12 | 0.471 |

Same VM and cooperative exclusive lock as [P0](prp03-performance-baseline.md), single calling thread and no whole-engine work. First executable SHA-256 `627eab6bcee716a6967b723c87d0c3bcfea6b4bf8b2b6cf2ddb0a13c6b3b53b7`, 1.48 wall / 1.48 CPU seconds. After expanding the challenge harness (same kernels), recheck SHA-256 `330ab6b42a386371c9e9e3fe4db7ee95f9d6787849231f17c85b28a7c650da3b`, 1.48 wall / 1.46 CPU seconds. Variation by binary layout and host is a reason to measure through the real observer. These numbers are not the solver time, collision time, or whole tick.

### Differential checks

The archived five seeds matched the recorded accepted words. The expanded executable compared 645 calls, including 600 perturbed/permuted jobs, invalid and capacity cases, extreme velocities and directed rounding fallback: 570 accepted, 5 capacity, 65 invalid, 5 exhausted, no mismatched outputs (including sentinels, signed zeros, residuals and counters). All 10,000 artificial projected matrices agreed on acceptance (8,909 accepted, 1,091 rejected); every accepted upper factor and solution word agreed. ASan + UBSan with 165 calls plus 10,000 matrices clean. LeakSanitizer could not run under the sandbox tracing environment; reran with leak checking off, no leak claim.

```sh
make -j2 research-fixed
v="$HIST/build/r5p/export/velocity.bin" # [P0c] R4B tape
d=build/detached-front; r=reports/prp03/performance
python3 "$r/front.py" "$d" "$v"
"$d/bench" "$v" check 600
flock /tmp/voxics-prp03-cpu.lock "$d/bench" "$v" time 12 > "$d/timed.csv"
g++ -O1 -g1 -DVOXICS_PRP02_FIXED_WORK=1 -std=c++20 -Iinclude -Itests -I"$d" \
  -Ireports/gate1-columns -I"$r" -ffp-contract=off -pthread -fsanitize=address,undefined \
  -fno-sanitize-recover=all -fno-omit-frame-pointer -no-pie "$r/front_bench.cpp" src/brickmap.cpp -o "$d/safe"
ASAN_OPTIONS=detect_leaks=0 "$d/safe" "$v" check 120
```

### Freeze before live A1

Eight pairs of clean, fresh eight-worker processes: RF, FR, FR, RF, FR, RF, RF, FR; R = unchanged measured R9, F = impact frontier on that physical policy. No outlier exclusions. Score an isolated solver improvement only with median paired solver ratio ≤0.80 at tick 34 and at least 6/8 wins; separately require median caller ratio <1 and 6/8 wins there to claim caller improvement. Require both crowded mean caller and crowded excess ratios ≤0.95 with 6/8 wins to call the improvement sustained. This initializer does not run in that window; do not expect sustained success unless another mechanism is present. Recheck state, reset, all logical counters, ordered outputs, 1/2/4 workers, stock, no-sleep, additional seeds and repeated-impact controls. Reject any change to physics. Qualification still requires **every** full tick <4.5 ms. No integration or live attempt in this preflight.
