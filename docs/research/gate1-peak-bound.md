# Gate 1: the penetrating rows cannot protect the incoming patch

**Negative for simultaneous velocity coverage.** In the frozen tick 34,
substep 3 records for 137/173, even an optimistic reaction space cannot
bring all five [incoming contacts](gate1-peak-attribution.md) up to the
stock speculative speed target. This is **not** proof that every possible
response would break 25 mm. The five-body control misses the velocity
objective too, yet its measured overlap is only 22.103457 mm.

The question was fixed before solving: do all omitted positive-gap rows
incident to the eventual winning voxel pair end with normal velocity
at least `−gap/h`, where `h = 1/240 s`? Negative is closing. These are
observation points, **not** new constraints applied in the engine.
Each is necessary for this particular coverage objective, not necessary
or sufficient for the independent SAT gate.

## A row that cannot be rescued by the interface

| Frozen input | Feature | Required m/s | Stock m/s | Best with other impulses fixed | Upper bound with neighboring impulses free, discovery allocations respected |
|---|---:|---:|---:|---:|---:|
| Ten | 9223372036854776784 | −0.183243 | −5.979107 | −5.713651 | −2.097593 |
| Five | 9223372036854776544 | −1.026720 | −6.448440 | −5.533466 | −1.983614 |

Allow any nonnegative normal impulse and any tangent in its Coulomb disk
(μ = 0.7) at **every** penetrating geometry simultaneously: 19 in the
ten-body case and 10 in the five. This is a mathematical superset of
every priority-compatible four-row choice, not an enlarged manifold in
a simulation. All are in the same bucket. They already exceed eight total
slots, so none of the incoming positive gaps is directly eligible.
Discard ordering, warm-start, iteration, complementarity, slip-direction
and energy restrictions for this first bound.

With other impulses fixed, a unit normal reaction at *any* of those
geometries, even with the most helpful tangent, changes the example
speed by at most −0.00077289 and −0.00336999 m/s per N·s respectively.
The relaxed best is therefore exactly **zero impulse on that interface**.
That is an objective bound, not a feasible contact response or a proposed
trajectory. The result holds for one of five rows in the ten-body case,
three of five in the control. A null optimum in the receipt means this
single-row sign argument gave no bound. It does not mean success.

## Even allowing the support below to react

Retain the *locations* of all four 101/137 rows and free their impulses
in the same disk. No other recorded interface directly touches either
body. The rest of the pile need not satisfy a solver, motion or force
balance to supply those impulses. Two separate necessary-condition checks:

* **Discovery allocations respected:** all five targets are impossible
  individually in both cases. The most favorable of the five upper bounds
  is −1.139721 m/s (ten) or −1.773411 (five). This uses the *existing*
  travel allocations for the two endpoints at 34.3. They fit stock here,
  but they are diagnostic envelopes, **not** engine hard clamps.
* **No net kinetic energy added by the velocity solve:** remove those
  envelope assumptions entirely. Even granting the pair the whole compact
  World's after-gravity kinetic energy, the example rows would require
  at least **4618.74 J vs 4408.60 J** available (ten), **3717.64 J vs
  2302.61 J** (five). This independently excludes at least one necessary
  target in each replay. Non-injection is explicit, not a new gate. Stock
  ends at 2916.166 and 1779.761 J respectively. No potential or correction
  work is confused with this frozen velocity solve.

If both assumptions are abandoned together, this second argument makes
no claim. Neither argument rules out some reduction in penetration.

## Auditable certificate

Let `u = (vA,wA,vB,wB)`, `g` be the corresponding after-gravity velocity,
and `u = g + Σ Aᵢ pᵢ` the response to pair/contact impulses using the
original world inverse inertias, masses, arms and opposite signs. For any
covector y, set `a = Aᵢᵀ y`. The upper change in `y·u` per normal N·s is

```text
γᵢ(y) = a·nᵢ + μ |a − nᵢ (a·nᵢ)/(nᵢ·nᵢ)|
```

The first test uses the observed normal velocity Jacobian j for y.
For the second, a single separating covector works on both inputs:

```text
q = ( .7591, −.9564, .4629, .0591, −.0131, −.1197,
     −.2984, 1.1258,−.3004,−.1893, −.0213,  .2925 )
```

The largest γᵢ(q), including the support below, is −0.000098670 (ten)
and −0.000097007 (five). Thus `q·u ≤ q·g` whatever the impulse magnitudes.
Write `z = j − q`. The two independent upper bounds on `j·u` are

```text
q·g + Σ bodies (budget/h) max(|zᵥ|, |zω|/radius)
q·g + sqrt(2 E_free zᵀ M⁻¹ z)
```

The first follows from `|v|+radius |ω| ≤ budget/h`; the second is
Cauchy–Schwarz in the kinetic metric M. Invert the latter inequality
for the necessary energy. A numerical search for a common separator
suggested q; it did not certify optimality. **Only these inequalities
are used.** The script verifies the printed decimals as rationals on
recorded doubles, rounds square roots up and grants an additional 1e−10
outward margin on the impulse coefficients and velocity budgets. It
checks the exact recorded arms, stock impulse response and independently
inverts the symmetric inertia for the energy bound.

## Prespecified neighboring holdout

The same-height 131/167 pair in the ten-body 34.3 recording was reserved
before inspecting its incoming geometry, with no substitution if the
event was absent. Its winning cells stay fixed. Seven incident geometries
already penetrate and one survives selection. **No omitted positive gap
on the winning cells**: this is a non-triggering control, not a third
positive validation. Both positive gaps elsewhere finish above target;
the common separator fails here (maximum γ = +0.0197253). Measured SAT
goes 13.161153 → 13.191480 → 7.845609 mm at discovery, integration and
the end of both sweeps.

For all three inputs the independent stock velocity-to-pose map reproduces
integrated occupied SAT within 1e−12 m. There is no nonstock feasible
witness to integrate; mapping the zero-impulse extremum as if it were
one would be misleading. **Stop this lane.** Do not spend an engine
attempt on impulse redistribution alone for the coverage objective.
Strict Gate 1 remains failed.

## Reproduce

Run the [original build](gate1-peak-attribution.md#reproduce-from-the-repository-root)
with the current external geometry observer, then:

```sh
OPENBLAS_NUM_THREADS=1 python3 reports/gate1-columns/peak_bound.py build/peak/probe build/peak/geometry
```

Exit 0 certifies the negative result. The only stepping is the existing
two 34-tick stock reproductions with reset and 1/4-worker hashes. The
neighbor option reads its saved poses and exports the RNG-reconstructed
shapes outside stepping. No 216-body rerun, contact change or solver
modification. GCC 14.2 Release and ASan/UBSan (leak detection disabled)
produced identical JSON, SHA-256
`e4155567c3a08a586ad5dbc6d1fc328fd2465522604581d180a6580aca909417`.
The original peak attribution summary and detail hashes also matched.
