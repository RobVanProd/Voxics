# PRP-02 R3I: test slow supports away from the original stack

**Worth a live test, not a sleep result.** The new warm-start calculation
reduced absolute normal residual work by 79% on the other 34 columns. It
also made some projections worse: six new end-of-tick tip-speed excursions
and slightly more worst-case penetration. No measured guard was crossed
by a newly altered response. Each input comes from the unchanged stock
trajectory. No alternative result feeds the next substep.

## Admission and solver

Keep a whole dynamic contact component, including all its contacts with
the floor. Do not merge components through static bodies. A chain starts
on one fixed plane and visits 2 to 6 moving bodies. Every link has exactly
four closed, zero-target rows, with a positive warm normal load somewhere
in that patch. Each body's incoming kinetic energy (including rotation,
before gravity) must not exceed its potential drop through one solver
slop, i.e. m × 9.81 × 0.0015 J. This is a **work selector**, not a new
sleep threshold. Inputs outside it keep all their stock impulses.

[Native code](../../reports/gate1-columns/support_block.hpp) uses world
vectors, a 6-DOF block chain and lower-band Cholesky. [Independent
Python](../../reports/gate1-columns/primal_seed.py) uses a local tangent
frame per row and dense full matrices. Both minimize the [1/k⁴ auxiliary
problem](prp02-primal.md). It is only a seed. There is still **one**
application followed by the four unmodified sequential sweeps. A failure
leaves the caller's whole output span unchanged. No timer, physical
target, angular speed or damping term is touched.

Check 7 analytical cases (including frictional slide, frictionless motion,
a noncentral load and swapped endpoints), 6 invalid/capacity cases with
sentinels, 5 admission controls, and bit-identical impulse text across
repetitions and Release vs ASan/UBSan. Each frozen substep also replays
the stock impulses and body velocities byte for byte, reconstructs both
stock pose projections and validates bounded occupied-voxel overlap.
The solver certificate is a **generalized impulse residual**, not proof
of zero physical relative speed. Reconstruct the result again from the
candidate impulses using full mass, inverse response, Jacobian and
independent projection. No extrapolation.

## Results

The earlier isolated set includes the 252 original inputs and 871 earlier
closed states. Of 1,123, 48 lacked prior patch load, 200 were too fast,
869 seeds succeeded, and six exhausted the bounded search. Among eligible
states, A fell 134.39 → 26.74 J (six), 105.77 → 21.17 J (five), and
141.28 → 29.73 J (peer). The two new peer linear-speed crossings observed
in [R3H](prp02-primal.md) remain, as do 3 and 9 new angular-speed
crossings in the six and five. All 12 of these latter tips were already
moving faster than 0.05 m/s.

**Separate full-fixture observation.** Compute the mask from the pinned
[R3B census](prp02-balance.md), then capture every selected state in a
fresh unmodified response run with identical 360-tick stock trace. It
contains 12,563 six-body chains and one three-body chain. All 36 roots
contribute. Groups 3 and 25 were previously studied in isolation;
the other 34 were not used for solver selection. These are different
columns in the same seed, not a different seed or an independent game.

| Detached starts | Inputs | Accepted | Σ A stock → test (J) | Σ positive D (J) | Σ positive whole (J) |
|---|---:|---:|---:|---:|---:|
| Prior roots | 1,974 | 1,965 | 764.13 → 170.44 | 109.88 → 5.23 | 179.01 → 25.76 |
| Other roots | 10,590 | 10,533 | 4,476.70 → 932.57 | 486.65 → 26.52 | 793.82 → 247.68 |
| All | 12,564 | 12,498 | 5,240.83 → 1,103.01 | 596.52 → 31.76 | 972.83 → 273.44 |

A = absolute normal residual work, D = velocity stage energy change,
whole includes remapping and both position corrections. These sums are
over **different starting states**, not energy along a trajectory.
All 37 shape groups met the pre-registered screen (A down at least 25%,
no rise in positive D, no new travel or geometric breach). Not every
sample improved. The one three-body case at 29.2 went from 4.378 →
5.046 mm SAT and 2.651 → 3.416 mm floor, below 25 mm; travel divided by
discovery envelope improved from 1.059 to 0.650. This checks the isolated
component only, not overlap with nearby nonmembers.

On the 12,457 mutual successes, maximum coordinate difference was
1.14e−9 N·s; the maximum reconstructed impulse error among **all** native
successes was 1.40e−6 N·s. C++ fell back on 66, Python on 68. They
disagree on convergence for 80 near-budget cases; only the native result
is used for reported motion. No substitution. Newton steps averaged
7.20 on accepted cases (max 16, max 56 line trials). On the shared host
the measured detached repeated accepted call cost was 54.9 µs median,
146.2 µs p99 and **26.11 ms max** (second and third repeats, one thread,
combined solve and eligibility). With up to 30 components in one substep
this is consequential. No engine timing inference follows from these calls.

Post-hoc tip audit: count |v| ≥ 0.05 m/s **or** |ω| ≥ 0.05 rad/s
just after the velocity solve. Total 6,050 → 4,915 with 27 new crossings.
On the 3,146 final-substep projections, 1,513 → 1,228, with six new
crossings (two on 25). These are not measurements of the sleep timer,
position correction speed, or persistent quiet. In particular, the
six-body problem still has 155 such final-substep crossings. Only a
trajectory can test whether this turns into convergence or a new cycle.

## Reproduce

Use the stock World at this checkpoint. First reproduce the [R3B
census](prp02-balance.md#reproduce) and [R3A pose driver and isolated
captures](prp02-rest.md#reproduce). GCC 14.2.0, same Python environment.
LeakSanitizer does not operate under ptrace here; only ASan/UBSan checked.

```sh
f=reports/gate1-columns; d=build/prp-sleep
export OPENBLAS_NUM_THREADS=1 ASAN_OPTIONS=detect_leaks=0
flags="-std=c++20 -Iinclude -Wall -Wextra -Werror -pedantic -ffp-contract=off"
g++ $flags -O3 "$f/support_native.cpp" -o "$d/load"
g++ $flags -O1 -g -fsanitize=address,undefined -fno-sanitize-recover=all \
  -fno-omit-frame-pointer -no-pie "$f/support_native.cpp" -o "$d/load-san"
"$d/load" controls && "$d/load-san" controls
python3 "$f/slow_native.py" "$d" "$d/load" "$d/pose" --sanitized "$d/load-san" \
  --repeats 5 --times "$d/load-times.json" --audit "$d/load-table.json" > "$d/load-result.json"
python3 "$f/slow_probe.py" --mask "$d" > "$d/slow.mask"
python3 "$f/slow_probe.py" > "$d/slow.cpp"
c++ -Iinclude -Itests -Isrc -O3 -DNDEBUG -std=c++20 -ffp-contract=off \
  "$d/slow.cpp" "$f/observe.cpp" build/peak/libvoxics.a -pthread -o "$d/slow"
"$d/slow" full 4 < "$d/slow.mask" > "$d/slow.trace" 2> "$d/slow.taps"
cmp build/peak/full.trace "$d/slow.trace"
python3 "$f/slow_holdout.py" "$d" "$d/load" "$d/pose" --sanitized "$d/load-san" \
  --repeats 3 --times "$d/slow-times.json" --audit "$d/slow-table.json" > "$d/slow-result.json"
python3 "$f/slow_risks.py" "$d/slow-table.json" "$d/slow-result.json" > "$d/slow-risks.json"
sha256sum "$d"/{load-result,slow-result,slow-risks}.json
```

Receipts include full table and individual packet, impulse and pose
digests. [Isolated](../../reports/prp02/load-result.json)
`ca7abb2acdd959cbd86457a3cb45a90f41d9854011c90cead14edb012f312148`;
[all roots](../../reports/prp02/slow-result.json)
`30aa234b526621a61d35c56c5cf8f4018be94cbacb7d48ed0cfe667ac9035600`;
[tip audit](../../reports/prp02/slow-risks.json)
`59309486320751b71d3ac5010009c12da04ddc38bd2df1d622b7c675c182c116`.
