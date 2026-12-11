# Gate 1: reacting to final slip passes the frozen-row test

**Offline pass, not a live sleep fix.** Solving normal reaction and
tangential slip together removes the measured energy gain at the six-body
timer reset. It also brings body 205 below 0.05 m/s on all four stock
inputs at tick 133. Merely clipping the old tangent impulses to new
normal loads [did neither](gate1-coupled-normals.md).

| Column / ticks | Absolute normal residual work A, stock → coupled (J) | Signed D, stock → coupled (J) | Tip speed on last input, stock → coupled (m/s) |
|---|---:|---:|---:|
| Six / 132–133 | 2.876922 → 1.64e−13 | +1.403812 → −0.377468 | 0.058807 → 0.042918 |
| Six / held-out 136 | 1.229047 → 1.40e−13 | −0.028068 → −0.168661 | 0.058980 → 0.048896 |
| Five / 132–133 | 2.081679 → 1.51e−12 | −1.374218 → −0.315185 | 0.024986 → 0.013977 |
| Five / held-out 136 | 0.165343 → 1.20e−12 | −0.075989 → −0.027700 | 0.010442 → 0.003921 |

At 132–133, normal work on the six is effectively zero with **both**
coupled calculations. With stale directions the terminal tangential term
is +0.729377 J. Recomputing reactions against the resulting slip changes
it to −0.001221 J; the quadratic cost is 0.376247 J. The negative D is
therefore not evidence of a large new friction loss. The control loses
**less** energy than stock. None of the 168 newly solved inputs gains
energy; all 168 stale-direction controls fail the terminal slip check
despite passing normal and cone checks.

**Important limit:** at 133 the four coupled speeds are 0.037255,
0.039287, 0.041091 and 0.042918 m/s. But 205 is **still over** on all
four independent inputs at 135 and the first two at 136 (0.051432 and
0.050838). The last two at 136 give 0.049964 and 0.048896. There are
no new tip breaches. These samples start from different stock states,
not the preceding answer. Even a single tick of changed velocities can
alter both subsequent contacts and the other sleep conditions.

## Test fixed before recording 136

At `8e3355c`, keep 116–135 as context and hold out tick 136. Compare
132–133 and 136 **separately** on the six and its exact bottom five.
Require ≥90% less A and no increase in either the sum of positive D or
the positive part of total D in each window. Require all four speeds of
205 below the original limit at 133 and no new tip violations in either
window. This does **not** require every pre-existing violation on other
ticks to vanish. Require the stale-direction control to fail the slip test.

For every substep, retain the real post-gravity velocities, 1/240 s step,
contact set, directions, arms, full world inertia, masses, zero targets
and μ = 0.7. First reproduce all four native sweeps exactly. Build the
response W = J P Jᵀ for all three axes of every contact, with generalized
inverse mass P. Stock impulses seed the root search; do not apply them
again. With accumulated impulses x = (λ,t), let (g,u) be the final normal
velocity minus target and the two tangent velocities from W x + offset.
The simultaneous equations at each row are:

```text
λ = max(0, λ − ρn g)
t = project_disk(t − ρt u, radius = μ λ)
```

Here ρn is the reciprocal diagonal normal response, ρt the reciprocal
largest eigenvalue of the local 2×2 tangent response. One scalar for the
disk preserves isotropic friction. Thus loaded rows meet the target,
unloaded rows may separate but not close, and sliding friction opposes
**final** slip. A zero slip permits an interior sticking impulse.

For redundant contact patches use proximal Newton on the fixed-point
residual F, solving F(y) + σ(y − x) = 0 for a search step. Start σ at 1,
double on failed steps and multiply by 0.3 on success (floor 1e−12).
The shift acts on the change **between search iterates**, never on W,
geometry, or the final contact law. Require the **unshifted** residual
below 1e−11 N·s. The diagnostic permits 256 attempts of up to 16 Newton
updates; the largest observed count was 122 attempts. It is a reference
calculation, not a performance candidate or a uniqueness guarantee.

Apply each answer once to fresh bodies and verify velocities in world
coordinates. Require nonnegative λ, loaded |g| and unloaded closing below
1e−8 m/s, tangent disk residual divided by ρt below 1e−8 m/s, cone and
tangency errors below 1e−9 N·s. Observed maxima were 1.87e−13 m/s,
3.93e−13 m/s and 3.56e−15 N·s respectively. Require every row's t · u
and every substep D nonpositive to 1e−9 J. As in the [work
definition](gate1-frozen-sweeps.md), A = Σ|λg| and D = Σ(λg + t · u)
minus the quadratic velocity increment cost. The independent kinetic
plus implied translation potential check closes within 1.7e−16 J
(required <1e−9 J). No rotation remap or position correction is reused.

## Minimal live falsification, not performed

In an isolated research harness, reproduce the **entire native state at
end of 132** for each column, including contact caches, support links
and quiet timers. Fork stock and test from those states. Substitute only
the velocity calculation on actual new rows for 133–141, carrying each
answer into integration, position correction, the cache and the next
discovery. Use no future frozen rows. The six-body tip enters with
0.283333 s quiet; the control tip has 0.266667 s and stock five sleep
at 141. Reject if another predicate breaks the six's quiet run, the five
are delayed, a guard fails or the impulse/energy checks fail. Check all
sleep predicates, independent SAT, reset and 1/4-worker replay. This
short test could falsify the proposed mechanism, not qualify the
216-body gate. The separate SAT breach remains open.

## Reproduce

Use the [stock capture commands](gate1-coupled-normals.md#reproduce)
in a fresh directory (`d=build/slip`), changing only `--through 135` to
`--through 136`. Replace the final calculator command with:

```sh
OPENBLAS_NUM_THREADS=1 python3 reports/gate1-columns/test_coupled_slip.py -v
OPENBLAS_NUM_THREADS=1 python3 reports/gate1-columns/coupled_slip.py "$d"
```

GCC 14.2, Python 3.12 and NumPy 2.3.5 (OpenBLAS 0.3.30). Optionally append
`--csv build/slip/detail.csv` for a new 504-row table. Expect
`"meets_prediction": true` and empty `failed_physical` arrays. Verified
924 stock body velocity pairs and 3,696 impulse rows bit-for-bit, original
360-frame traces, reset halves, 1/4 workers and the prior row projection.
The 4-worker ASan/UBSan stock observer matched byte-for-byte (leak
detection disabled). Four analytical tests include duplicated rows, normal
feedback from friction, and neighboring stick and slide. No product
engine or gate criteria changed. Strict Gate 1 still fails.
