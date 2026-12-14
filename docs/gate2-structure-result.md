# Gate 2 structural solver: candidate 1 result

**72 of 73 frozen criteria pass; one fails. Gate 2 structure is not qualified
under the preregistered protocol.** The failure is the B1 "block edge 4"
control. The diagnosis below points to an error in the preregistered
prediction, not in the solver. That diagnosis is post hoc, so this run stays
a failure. Rob decides whether a corrected criterion may be adopted, and how.

| Item | Value |
|---|---|
| Protocol | `docs/gate2-structure-protocol.md`, frozen at `d4519c2` before any solver code |
| Candidate | `6579443`, committed before its first measured execution |
| Host | 4 vCPU Xeon 2.3 GHz, GCC 13.3, `-O3 -ffp-contract=off`, single thread |
| Run | `make structure-check` (exits 1), raw output in `reports/gate2/structure-candidate1.txt` |
| Fix attempts used | 0 of 3. No change to the implementation would be a legitimate fix (see below). |

## What passed

* **B1 cantilever (Benchmark B), edge 8.** Root moment and extreme fibre
  stress match the analytic values to 1.5e-14 to 5e-12 relative, for L = 4.0,
  4.5, 4.6, 4.7, 5.0 and 15.0 m.
  * Measured ratios: 4.6 m gives 0.996382 and holds; 4.7 m gives 1.040174 and
    fails; 15 m gives 10.594800.
  * Every failing length breaks the root first, and the whole free beam (940,
    1000 or 3000 voxels) detaches as one piece.
  * Width 0.3 m, width 1.2 m (two nodes across), and E/2 leave the 15 m ratio
    unchanged to 1.2e-11 or better.
  * With h = 0.3 m, 3.5 m holds at 0.961380 and 3.6 m fails at 1.017101.
* **B2 fixed-fixed beam.** End moments are symmetric to 4e-14.
  * Error against wL²/12 falls from 1.5625% (edge 8) to 0.3906% (edge 4) to
    0.0977% (edge 2).
  * Midspan error falls from 3.1250% to 0.7812% to 0.1953%.
  * These errors equal `e²/L²` and `2e²/L²` to every printed digit (e is the
    block edge length). That is the closed-form error of a trapezoidal
    quadrature of the rotation compatibility ∫M/EI = 0, which is what lumped
    interface flexibility amounts to. For example, the edge 8 end moment is
    `w(L² − e²)/12 = 15821.568 N m`, as measured. This independent derivation
    of the discretisation error was not preregistered; the convergence
    criteria were.
* **B3 column.** Base stress matches ρgH to 8e-15. Bending is 6e-16 of the
  axial ratio. 8.0 m holds at 0.941760. 9.0 m breaks at the base by
  compression at 1.059480.
* **B4 shear (μ = 0).** The shear ratio matches ρgL/c to 2e-15. c = 19 kPa
  holds at 0.991326. c = 18 kPa breaks at the root by shear at 1.046400.
* **B5 Mohr-Coulomb, gravity tilted 10°.** The base stays in compression
  (least compressed corner −4368.48 Pa, as analytic). Corner utilisation
  matches to 9e-15: 3.270698 at μ = 0, which fails, and 0.523968 at μ = 0.6,
  which holds.
* **F1 frame.**
  * The intact frame holds at a maximum ratio of 0.127.
  * The undercut raises the middle column base compression from 56.2 kN to
    120.4 kN.
  * First break: the floor beam at plane x = 4.0, in tension at 1.2696.
    Second break: the roof beam at x = 4.0, at 4.0307.
  * One 2048-voxel, 4915 kg piece detaches, with its centroid at x = 1.325 m.
    All 1920 voxels left of 3.6 m and above 2.0 m are in it.
  * The remainder keeps 64.0% of the mass, at a maximum ratio of 0.114.
  * Two runs give the same hash, `256da89f6e19ddaa`.
  * The protocol's hand calculation overestimated the first break: "about
    6 MPa, about twice sigma_t", against a measured 3.81 MPa (ratio 1.27). The
    left bay acts as a Vierendeel panel: the roof beam, the upper left column
    and the floor beam share the moment through chord axial forces. The
    frozen criteria did not depend on that magnitude.
* **Numerics.** The equilibrium residual is at most 1.8e-9 of the load across
  all cases.
  * The largest case, B2 at edge 2, has 1152 DOFs and 48,420 envelope
    entries, and solves in 1.1 ms.
  * F1 builds in 0.6 ms and solves in 0.3 to 0.6 ms, over 3 rounds.

## What failed

B1 control "block edge 4" at L = 15 m: the extreme root tension ratio is
**10.534444** against 10.594800, relative difference **5.70e-3**, criterion
≤ 1e-8. The root moment in the same run is exact to 2.6e-10.

## Diagnosis (post hoc, `reports/gate2/split_section.cpp`)

The protocol listed edge 4 as a *determinate* control. That classification is
wrong for this beam. With h = 0.5 m (5 voxels), edge-4 blocks split each
section into two node layers, 4 and 1 voxels deep, joined by finite shear
springs. The root resultant stays determinate. The stress distribution inside
a multi-node section does not, and the "exact Navier" claim holds only where
one node pair spans the section.

The hypothesis would be falsified by (a) an aligned one-node section that
deviates, or (b) a split section that does not move toward Navier as the
inter-layer shear stiffness rises. Measured at 15 m
(`reports/gate2/split-section-diagnostic.txt`):

| Edge, depth | Layers | Root rel. error | Interior (3.2 m, 7.2 m) |
|---|---:|---:|---|
| 8, 0.5 m | 1 | 5.0e-12 | 5.4e-12, 6.2e-12 |
| 4, 0.4 m | 1 | 4.1e-11 | 4.8e-11, 6.2e-11 |
| 8, 0.8 m | 1 | 4.5e-13 | 4.1e-13, 4.1e-15 |
| 4, 0.5 m, ν 0.2 (the failure) | 2 | 5.7e-3 | 1.8e-4, 4.1e-4 |
| 4, 0.5 m, ν −0.9 (G ×12) | 2 | 4.3e-4 | 1.0e-5, 2.4e-5 |
| 4, 0.5 m, ν −0.99 (G ×120) | 2 | 3.3e-5 | 9.3e-7, 2.1e-6 |
| 2, 0.5 m | 3 | 1.1e-2 | 1.8e-4, 4.1e-4 |
| 4, 0.8 m | 2 | 2.1e-2 | 6.9e-4, 1.6e-3 |
| 2, 0.4 m | 2 | 1.1e-2 | 1.7e-4, 3.9e-4 |

Both falsifiers came back negative.

* **Aligned sections are exact at every edge.** One-node sections match
  Navier to 1e-10 or better.
* **The split-section error falls monotonically as inter-layer shear
  stiffens.** The error is concentrated at the clamped root, which is an end
  effect.
* **The interior residual is a constant additive offset, not a scaling
  error.** It is the same 1.17e-3 in ratio at 3.2 m and 7.2 m.
* **Finer splits do not converge to Navier at the root.** Edge 2 overshoots
  by 1.1%. This matches the stress concentration expected at a perfectly
  clamped re-entrant corner in a continuum.

So for multi-layer sections the root fibre stress depends on the
discretisation by up to about 2% in these configurations, and on interior
sections by about 0.2% or less. This is a property of the model, not a
coding error. A solver change cannot legitimately make edge 4 reproduce a
determinate value that the split model does not have.

## Not changed

The frozen test still asserts the original criterion and still fails. It is
kept out of `make test` so that the existing component suite stays a usable
regression check, and `make structure-check` reports the failure. No
criterion, material, tolerance or geometry was changed.

## Decision options (as written before the decision)

A corrected control would require every determinate-stress control to keep
the section inside one node layer, for example edge 4 with h = 0.4 m. It
would state the split-section root deviation as a measured model property
with a bound (for example ≤ 3% at the clamp and ≤ 0.2% on interior sections)
instead of claiming exactness. That criterion would be written after seeing
the result, so passing it would be weak evidence. Options:
(1) adopt it as a labelled post-hoc amendment and freeze a new case set
before any further solver change; or (2) leave Gate 2 structure failed on
this control and move on to the stress overlay and the destruction loop.

## Decision (2026-12-14)

**Gate 2 stays failed on this case set.** Option 1 is rejected, so the
criterion is not amended after the fact. Rob delegated the research
decisions ("Act more autonomously … I trust your judgement on the data").
The coordinating session recommended this, and it follows the
pre-registration rule.

**Any retest is Gate 2b**, a new case set, written, derived and frozen
before running. It would claim:
* exactness on sections inside one node layer;
* a stated bound at the clamp on split sections.

That bound must be derived before running, not taken from this run's
5.7e-3. Until such a derivation exists, Gate 2b is not started.

**Next.** The stress overlay and wiring the solver into the destruction
loop. Both build on a solver whose determinate cases all pass. Neither
claims that Gate 2 is qualified.

## Known limits (unchanged from the protocol)

* Linear elastic, with no buckling and no plasticity.
* Sequentially linear brittle failure, with no dynamic load.
* Polar moment instead of the Saint-Venant torsion constant.
* Failure planes quantised to block boundaries.
* Strengths are corner-point values, so the root of a multi-layer section
  carries the end effect described above.
* Read-only: the module does not yet drive `World` or the Mill.
