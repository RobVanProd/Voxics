# Why body 205 loses quiet at tick 133

Read-only follow-up to [the Gate 1 column reproductions](gate1-column-repro.md)
at `011823f`. No change to solver, sleep policy, fixtures or gates. Only the
six-piece stack and the same bottom five without 205 were measured here.

**The top receives lateral motion from 169. The stack also gains numerical
energy during the reset.** They are different observations. The upper contact
transmits energy, but it does not create most of the gain. The strongest
evidence points to the last sweep leaving earlier loaded contacts separating
after later pairs update their shared bodies.

## Prediction and test

Before collecting substep data the prediction was that 205's horizontal
kinetic energy would rise mainly via tangential impulse on 169/205 while the
whole column dissipated energy from the end of tick 116 to the end of 133.
Both happened. The stronger hypothesis, passive transfer throughout, fails.

All six accumulate quiet time on 116–132. Only 205 resets at 133. Its four
post-solve speeds during 133 are 0.049533, **0.052973**, 0.056165 and
0.058807 m/s. The second substep is the first above 0.05; the engine tests
sleep only at tick end. Algebraically subtracting just that substep's
measured tangential velocity increment gives 0.049783 m/s. This is a
decomposition of one observation, **not** a rerun with friction removed.

At tick 133:

- Body 205 gains **0.171932 J** of horizontal kinetic energy: +0.155119 J
  tangential and +0.016813 J normal. Its contact-induced spin energy changes
  by +0.003652 J (+0.025132 normal, −0.021480 tangential). Its integrated
  angular path is 0.000501 rad; position corrections add 0.000019 rad of
  rotation path, without changing velocity. The five-body control's tip,
  169, instead loses 0.018651 J of horizontal kinetic energy.
- Summing both endpoints of 169/205 gives just **+0.000726 J** of midpoint
  contact work, including spin and vertical translation. The attribution
  above uses each endpoint's mean velocity across the **whole** velocity
  solve at fixed poses, not a sum of repeated warm-start impulses. The top
  has a single incident pair. The split between concurrent pairs at 169 is
  an accounting convention, not a unique time-resolved flow.

## The two-tick gain

The table counts all substeps of the named ticks, in joules. `N` and `T`
are signed end-velocity terms, not additional midpoint work. Cost is
subtracted. The measured spin remap term is below 1e-10 J in these sums.

| Bodies / ticks | N | T | Cost | Position correction | Δ mechanical energy |
|---|---:|---:|---:|---:|---:|
| Six / 116–133 | −4.695833 | +0.076912 | 0.614779 | +4.272637 | −0.961062 |
| Five / 116–133 | −12.028180 | +0.321689 | 0.600030 | 0 | −12.306521 |
| Six / 132–133 | +1.540018 | −0.076977 | 0.059229 | +0.346636 | **+1.750449** |
| Five / 132–133 | −1.358336 | +0.022604 | 0.038485 | 0 | **−1.374218** |
| Six / 133 | +0.159574 | −0.031295 | 0.024432 | +0.165213 | +0.269059 |
| Five / 133 | −0.628598 | +0.017232 | 0.027704 | 0 | −0.639070 |

For comparison with tick-end snapshots, **end 116 to end 133** excludes the
first four substeps: −2.473682 J for six, −11.941570 J for five. The six
lose energy overall despite local increases. Their 1,656 active correction
rows over 116–133 add 4.272637 J, almost entirely gravitational potential
from lifting against the floor. Internal translation corrections cancel in
mass-weighted height. Correction-induced spin change is only 3.39e-8 J;
the five-body control has no active corrections during this window.

### Where the normal residual returns

For 132–133, the four velocity sweeps in the six-body case end at
`N = 1.825861, 1.693922, 1.619594, 1.540018` J. These are successive
snapshots, **not** additive. Every loaded normal row has a zero target and
reaches it on its own last update (max error below 7.6e-17 m/s across both
cases and the full window). Holding its final normal impulse fixed, measure
its relative normal speed again after its own friction update, after the
last row of that pair, and after all later pairs. Summed contributions:

| 132–133 | Just after each normal | After own friction | At own pair end | After all pairs |
|---|---:|---:|---:|---:|
| Six | ≈0 | −0.198217 | −0.035603 | +1.540018 |
| Five | ≈0 | +0.118115 | +0.088317 | −1.358336 |

Later pairs therefore change the six-body term by **+1.575621 J** versus
−1.446653 J for five. The floor/25 and 25/61 rows account for +1.237313 J
(78.5%) of the six-body change. The sign change occurs on shared bodies
within one fixed set of contacts per substep, without any new discovery.
This does not validate the underlying geometry. The sign reverses over
longer windows.

**Next discriminating test, not a fix claim:** on these same frozen contacts,
test whether a coupled normal solve across adjacent pairs reduces the
positive final residual and the rise in 205's lateral speed. If the residual
shrinks but the speed rise and timer reset persist, that would refute the
residual as the necessary driver of this reset. Neither this window nor the
current control establishes the cause of every later oscillation or that a
change will pass Gate 1. No alternative solver was run.

## Accounting identity and reproduction

End-of-tick cache sums omit the first three substeps and individual lever
arms. The test-only trace samples pre-gravity, post-gravity, post-velocity
solve, post-integration and both position commits for each of 72 substeps
per case. For each final accumulated contact impulse, `u+` is the relative
contact-point velocity after the solve, including both angular terms at the
original anchors. With `L = R I_local Rᵀ ω`, let Δv, Δω and ΔL span the
start of the substep through velocity solve, before poses move. Then

```text
N = Σ Jnormal · u+             T = Σ Jtangent · u+
C = ½ Σ (m |Δv|² + Δω · ΔL)
ΔE = N + T − C + ΔKspin(integration remap) + ΔE(position commits)
```

This follows by expanding the kinetic-energy difference about the **end**
velocity. Gravity's impulse dotted with that velocity cancels the potential
change from the integrated translation. Position corrections are measured
separately, including the change of world inertia. The checker reconstructs
linear and angular impulses, both translation/rotation commits, velocity
phases and each body's energy, not just a whole-column sum. The largest
observed per-substep whole-column closure error was 1.33e-12 J or less.
The checker's 1e-9 roundoff guard is not a simulation threshold.

From the repository root (GCC 14.2, Python 3 standard library):

```sh
cmake -S . -B build/columns -DCMAKE_BUILD_TYPE=Release
cmake --build build/columns --target voxics -j2
python3 reports/gate1-columns/work_trace.py > build/columns/world_trace.cpp
c++ -Iinclude -Itests -Isrc -O3 -DNDEBUG -std=c++20 -ffp-contract=off \
  build/columns/world_trace.cpp reports/gate1-columns/observe.cpp \
  build/columns/libvoxics.a -pthread -o build/columns/work_observe
python3 reports/gate1-columns/work_ledger.py build/columns/work_observe
```

Append `--csv build/columns/work.csv` for a new 144-row ledger. The generator
requires the exact engine source hash and inserts reads only into a build
copy. Both instrumented 360-tick stdout streams must match the original
uninstrumented digests. Forward/reset and 1/4-worker detailed observations
also match. Neither an instrumented timing nor a fresh full benchmark is
needed. These checks reproduce a failure; **strict Gate 1 remains failed**.
