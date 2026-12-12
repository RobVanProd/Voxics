# PRP-02 R3C–E: the difficult motion bends through the stack

**A two-direction approximation captures 97.8% of the remaining kinetic
energy on the problem window.** All three columns have a similar slow
mode. This explains why modeling a column as a series of point masses is
a poor preconditioner. It is not evidence that the motion is all spurious
or that it should be removed. None of the direct warm starts below is
safe to promote. The most aggressive one can make the gain much worse.

These are detached [R3A](prp02-rest.md) stock inputs 116–136 (252
substeps), not trajectories. Reconstruct all stock velocities, impulses
and poses exactly. For each alternative independently apply one warm
start and the usual four velocity sweeps followed by integration and
the same two position sweeps. No new geometry, feedback, damping, mass
or time-step change. All seeds obey the friction disks; **that
is insufficient to guarantee a good velocity response**.

## What failed

A = Σ|normal impulse × normal speed| at the end of the velocity step,
D = [mechanical ledger before spin remapping and correction](gate1-column-work.md).
All entries in J. A133 covers both 132 and 133; A134 is separate.
The two rightmost counts are new tip-speed crossings of 0.05 m/s across
the complete 84-input window for the six and five respectively.

| Preconditioning or order | A133 | D133 | A134 | New six / five |
|---|---:|---:|---:|---:|
| Stock | 2.877 | +1.404 | 1.321 | 0 / 0 |
| Reverse last two sweeps | 2.174 | +1.435 | 0.915 | 0 / 0 |
| Alternate sweep direction | 2.302 | +1.479 | 0.997 | 0 / 0 |
| Scale all previous impulses as a unit | 2.296 | +0.093 | 1.325 | 1 / 1 |
| Scale each interface independently | 2.252 | −0.075 | 1.323 | 1 / 1 |
| One force per interface | 2.237 | −0.126 | 1.318 | 1 / 1 |
| Regularized, equality then clip | 2.534 | +0.792 | 1.284 | 0 / 0 |
| Regularized, one Newton linearization | 2.391 | +0.712 | 1.285 | 0 / 0 |
| Regularized, four linearizations | 2.364 | +0.708 | 1.284 | 0 / 0 |
| Four linearizations, 1/n⁴ | 1.458 | −0.466 | 1.035 | 0 / 1 |
| Four linearizations, bending estimate | **32.613** | **+20.727** | 0.310 | 3 / 0 |
| Log-spaced continuation (four total) | 8.157 | +4.835 | 5.314 | 0 / 0 |

[Predeclared filters](prp02-log.md#r3c-is-velocity-bias-better-addressed-by-order-or-by-load-redistribution)
require ≥25% less A on both six-body windows (≤2.158 and ≤0.991 J),
no higher positive D sum on either window, nonpositive D133 and no new
tip crossings on either column. The five's extra 1/n⁴ breach is at
117.0. The six-body peer also accumulates +11.56 J in positive D with
1/n⁴, vs stock +5.93 J. Even the otherwise promising 1/n⁴ comparison
cannot be accepted. All direct maximum geometric samples remain under
25 mm; these are not forecasts for subsequent contacts.

## R3C: force without independent moment response

Use the post-gravity velocities and full world inertias. In global and
per-interface modes minimize total *post-warm* kinetic energy over
nonnegative multipliers on the prior reaction vectors. Check the
nonnegative quadratic's stationarity and complementary bounds directly.
The translation variant solves the three-axis response with one net
impulse per interface distributed by cached normal pressure, then clips
to the original local disks. On the six this last variant drove the
sum of positive D to zero across the entire window, but the full
problem-window gain remained +0.238 J after corrections. The held
moment distribution and new speed failures warrant testing other modes.

## R3D: permit independent contact moments

Let W = J M⁻¹ Jᵀ, R be the [normal and tangential step
sizes](prp02-native.md), g the free relative velocities, P the unilateral
normal then isotropic friction-disk projection. The search starts from
old impulses x and linearizes

```
F(y) = y − P((I − R W)y − R g) + σ(y − x).
```

Use σ = 1/n² with n dynamic layers. Equality-only removes P inside the
equation. The others take one or four successive linearizations of
this same shifted problem. Project the resulting y to the original
disks to form the warm seed. This does **not** change the equations in
the four following sweeps or claim F is solved. Even when average A
drops 25.24 → 16.75 J on the six, the two critical windows still fail.

## R3E: an independently predicted slow scale

A post-hoc eigenvalue check of R3D showed that the smallest positive
normalized modes were much softer than 1/n². Before the broader test we
specified a *velocity trial space* (not an imposed velocity): tilt the
child relative to its parent about each horizontal axis by the square
of the number of layers it carries, matching point speed at the two
actual arm centroids. This approximates bending under distributed load.
For trial columns Y, compare

```
predicted σ = tr((J Y)ᵀ R (J Y)) / tr(Yᵀ M Y)
actual low scale = smallest positive eigenvalue of √R W √R
kinetic fraction = (Yᵀ M v)ᵀ (Yᵀ M Y)⁻¹ (Yᵀ M v) / (vᵀ M v)
```

where v is the *post-sweep R3D response* with four linearizations.
Total energy fraction is the ratio of summed projected and full kinetic
energy, not a mean of ratios. The two mode tests are independent of
the subsequent impulse proposal.

| Column / window | Prediction ÷ actual low scale, min–max | Kinetic fraction |
|---|---:|---:|
| Six / 132–133 | 1.715–1.726 | 97.84% |
| Six / 134 | 1.725–1.726 | 98.79% |
| Six / 116–136 | 1.386–1.726 | 97.74% |
| Five / 116–136 | 1.338–1.602 | 97.46% |
| Peer six / 116–136 | 1.456–2.541 | 97.47% |

All 252 predictions within 3×. The slow direction prediction transfers;
the **solver does not**. At 133.0 the estimate with four unrestricted
linearizations left a projected residual near **2.92 m/s** before PGS,
and D after PGS rose from +0.155 to **+10.225 J**. The response can jump
between active sets. A continuation moving from the coarser scale to
the predicted one with only one linearization per stage also fails.
Do not mistake an accurate spectral scale for a converged contact solve.

## Reproduction

After [R3A](prp02-rest.md#reproduce):

```sh
d=build/prp-sleep; f=reports/gate1-columns; export OPENBLAS_NUM_THREADS=1
python3 "$f/coarse_load.py" "$d" "$d/pose" --audit "$d/coarse.json" > "$d/coarse_result.json"
python3 "$f/moment_seed.py" "$d" "$d/pose" --audit "$d/moment.json" > "$d/moment_result.json"
python3 "$f/bending_modes.py" "$d" "$d/pose" --audit "$d/bending.json" > "$d/bending_result.json"
sha256sum "$d"/{coarse,moment,bending}_result.json
```

Summary SHA-256s (each also contains the full table digest):
[coarse](../../reports/prp02/coarse.json)
`fa48767f2aea7ea8043b2e9898a855742efcd81626d70c46341b69a1c5b68443`;
[moment](../../reports/prp02/moment.json)
`23f80bc1925cfaa37ec197778016b730c811c17f15ab83bc2c587fcf5a163c9b`;
[bending](../../reports/prp02/bending.json)
`ccc346f0adff8c814104c377799c4ca8e4c43ff75475aa76ca0dd8d678777501`.
