# PRP-02 R3F–H: a useful support response with a real boundary

**Changing the search variables worked better than changing the number of
iterations.** On the six-body problem inputs at 132–133, solving for
body motion to *construct contact impulses* turned +1.750 J into −0.554 J
including floor work. The three recorded tip-speed crossings disappeared.
None of the 252 original inputs gained velocity-stage energy with this
seed. Widening to 871 earlier inputs found a limit: a fast impact still
exceeded the conservative discovery envelope, so reject applying this
unconditionally to closed contacts. **These are projections of frozen
states, not a 216-body run or a fix for sleep.**

## R3F: guard the old method

[Unrestricted updates](prp02-bending.md) could jump between active sets.
Keep the shifted impulse equations and require a norm-decreasing line
search (16 linearizations, at most 12 halvings each, shifted residual
below 1e−9 N·s). On 132–134 all three variants fell back to stock on
**every** six-body substep. On 116–136 the predicted shift converged
on 22/84 of those states. Safe fallback is not a useful correction.

## R3G: a different problem only for the warm start

Use body motion v as an **auxiliary variable**. Let M be full dynamic
mass and inertia, u the velocity after gravity, J the retained contact
Jacobian, x the actual cached impulses. Each contact has a scalar η:
the lesser of the native normal and isotropic tangent step divided by
a dimensionless shift σ. For k layers, use σ=1/k⁴ or the [two-direction
bending estimate](prp02-bending.md). Minimize

```
  ½ (v − u)ᵀ M (v − u) + Σ_i ‖P_K(x_i − η_i J_i v)‖² / (2η_i)
  K = { (n,t) : n ≥ 0, ‖t‖ ≤ μn }
  λ_i = P_K(x_i − η_i J_i v)
  gradient = M(v − u) − Jᵀλ
```

P_K is Euclidean projection onto the **joint** cone. Its generalized
derivative D is positive semidefinite; the primal Newton matrix
M + Σ ηᵢ Jᵢᵀ Dᵢ Jᵢ is positive definite. The six uses 36 linear
unknowns rather than 72 impulse components with a redundant nullspace.
The search starts at the zero vector but no engine velocity is ever
set to that vector or to the minimizer. The only returned data are
admissible **impulses**. The checker kicks each body through the
recorded arms exactly once and runs the **four stock sweeps**, not
regularized contacts. Those impulses, velocities and the ordinary
position updates are measured afresh against the original substep.

A critical distinction: Euclidean cone projection can produce normal
separation while carrying load in a slide. It is an *associated*
friction model, not the required unilateral contact law. The analytical
unit-mass sliding control demonstrates that difference. We use it only
as a preconditioner. A third variant starts at the convex solution,
then seeks the corresponding shifted nonassociated response before
the stock sweeps. Validate interior, polar and slide projections,
orthogonal residual, centered normal load, the different slide laws,
finite-difference derivatives and assembly against the dual matrix.
Stop after 16 steps with up to 12 halvings per solve. Require generalized
impulse residuals below 1e−9 per coordinate or take the entire stock
warm cache. These tolerances do not alter any physics limit.

### The original 252 detached inputs

A = absolute normal residual work, D = energy change before remapping
and position correction, whole = including those stages (J).

| Six / 132–133 | A | D | Whole | Tip ≥0.05 m/s | A at 134 |
|---|---:|---:|---:|---:|---:|
| Stock | 2.877 | +1.404 | +1.750 | 3 | 1.321 |
| 1/k⁴ seed | 0.635 | −0.881 | **−0.554** | 0 | 0.387 |
| Bending seed | 0.804 | −0.983 | −0.653 | 0 | 0.478 |
| Bending + unilateral | 0.794 | −0.991 | −0.662 | 0 | 0.476 |

All three met the [R3C filters](prp02-log.md#r3c-is-velocity-bias-better-addressed-by-order-or-by-load-redistribution).
Both single-stage searches converged on 252/252. The second solve stalled
on peer 136.1 and **reverted to stock**. The simpler 1/k⁴ version needed
5.88 linearizations on average in the six, 5.61 in the five and 6.55 in
the peer. No timing claim. Its sum of positive D was zero in each group.

| 116–136, 1/k⁴ | Σ A stock → test | Whole stock → test | Σ positive whole, stock → test | Tip excursions |
|---|---:|---:|---:|---:|
| Six | 25.24 → 5.31 | −0.024 → −2.420 | 7.923 → 1.528 | 15 → 10 |
| Five | 21.34 → 5.03 | −12.790 → −6.354 | 0.572 → 0 | 4 → 3 |
| Peer six | 40.18 → 7.14 | −9.839 → −9.939 | 7.122 → 0.066 | 54 → 28 |

The six still gains whole-step energy on some inputs and has one new
such gain. Floor work remained +4.709 J. Different inputs start from
different stock states; never add these figures as a trajectory.
At 134 two tip crossings remain. A closing patch is not a sleep proof.

## R3H: challenge outside that window

Test every earlier archived closed tree with four rows per interface,
34–115. These stock states were already used for coverage counts, not
for selecting the preferred 1/k⁴ variant. No row removed. Velocity and
pose reproduction, unaltered stock fallbacks and retained-row checks
as in [R3A](prp02-rest.md). Stop-on-first-failure initially found a motion
warning. The complete audit now records *every* warning and keeps it
in the failure verdict. No acceptance check was weakened.

| 1/k⁴ vs stock | Accepted / eligible | A (J) | Σ positive D (J) | New tip crossings | Envelope warnings stock → test |
|---|---:|---:|---:|---:|---:|
| Six | 311 / 315 | 1320 → 262 | 84.51 → 31.56 | 0 | 1 → 0 |
| Five | 296 / 299 | 1063 → 199 | 28.01 → 0.19 | 0 | 1 → 0 |
| Peer six | 249 / 257 | 1346 → 270 | 68.66 → 52.89 | **2** | 2 → 1 |

**All three variants fail the stricter R3H screen.** The remaining
warning, peer at 37.2, is a pre-existing high-speed impact. Peak travel
relative to its allocated discovery margin is 1.546 stock, 1.448 with
1/k⁴, 1.445 bending, 1.439 unilateral. This allocation is distinct
from the hard two-voxel motion guard, which never tripped here. The
[baseline](../cycle5-status.md) has 791 of these diagnostics in the
full pile. None of these short projections crossed 25 mm. The two
peer tip excursions at 63.0 and 66.2 were new in all variants.
Real forward runs and independent coverage checks are necessary.

**Decision:** still investigate the simple seed for slowly loaded
supports, not as an all-contact impact response. Keep the earlier
[turnover response](prp02-native.md) separate. Check exposure and
unseen columns before changing World.

## Reproduction

After [R3A](prp02-rest.md#reproduce), same build and Python:

```sh
d=build/prp-sleep; f=reports/gate1-columns; export OPENBLAS_NUM_THREADS=1
python3 "$f/trusted_seed.py" "$d" "$d/pose" --audit "$d/trusted.json" > "$d/trusted_result.json"
python3 "$f/primal_seed.py" "$d" "$d/pose" --audit "$d/primal.json" > "$d/primal_result.json"
python3 "$f/primal_window.py" "$d" "$d/pose" --audit "$d/early.json" > "$d/early_result.json"
sha256sum "$d"/{trusted,primal,early}_result.json
```

Each summary contains its table digest:
[dual guard](../../reports/prp02/trusted.json)
`7ae501015e936c74da00856f13b9c06a94ac75718d05643b79f9ea9875c24b3f`;
[primal](../../reports/prp02/primal.json)
`3fa707c1350c89c3692dd9d201c672b878b179ab73aeb4de89f4ba1d6bd4f254`;
[earlier](../../reports/prp02/early.json)
`0adad0536280cb8796c8e293a402890c28555f320960e4a0b8fd3080154f53ed`.
