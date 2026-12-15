# Gate 2 structural solver: preregistered protocol

Frozen before any solver code was written or run (2026-12-14). Every later
change to a criterion, tolerance, material or geometry below must be recorded
as a protocol amendment with its reason. A failed case is reported as failed.

## Direction

Rob, 2026-12-14: "Continue work on this ... The idea is to develop this as its
own thing and in the hopes it helps uge and uge helps it along the way." This
follows the performance analysis, which found Gate 1 timing still open, and
the proposal to verify a lever-aware structural solver against Benchmark B.
Gate 1 timing remains unqualified. This work does not relabel it.

## What is being tested

A new read-only analysis module, `voxics::structure`, over a `BrickMap`. It
does not change `World`, Gate 1, the Mill or any default behavior.

* **Nodes.** Each 6-connected component of occupied voxels inside one
  macro-block of edge 2, 4 or 8 voxels (8 is one brick) is a rigid node
  with six degrees of freedom at its mass centroid. Mass comes from the
  `BrickMap` material densities.
* **Interfaces.** All touching voxel face pairs between two nodes form one
  interface. Each face is a fibre patch with normal stiffness per unit area
  `1/(d_i/E_i + d_j/E_j)` and shear stiffness `1/(d_i/G_i + d_j/G_j)`, where
  `d` is the normal distance from each node centroid to the interface plane.
  The face integral of the relative rigid motion is evaluated exactly
  (2x2 Gauss, exact for the quadratic integrand). This is a rigid-body-spring
  network (Kawai 1978; Bolander & Saito 1998), not a continuum solve.
* **Anchors.** A node containing an explicitly listed anchor voxel is fixed.
  Interfaces to it use `d = 0` on the anchored side (rigid support at the
  interface plane).
* **Loads.** Gravity on every free node at its centroid. The gravity vector
  is a parameter.
* **Solve.** Linear static `K u = f`, sparse Cholesky in a reverse
  Cuthill-McKee order, deterministic, single thread.
* **Stresses.** Normal and tangential traction at each face corner from the
  solved relative motion. Because the blocks are rigid, the normal traction
  is exactly the Navier distribution over the actual voxel section.
* **Failure (Rankine tension cut-off with a Mohr-Coulomb shear limit).**
  At each corner point:
  tension `sigma_n / sigma_t`, compression `-sigma_n / sigma_c`, and
  shear `|tau| / (c + mu * max(0, -sigma_n))`. The interface's governing
  ratio is the maximum of these. With `mu = 0` the shear limit is the
  specification's `|V|/A > tau_s` (without torsion the tangential traction
  is uniform, `V/A`). Strengths of a mixed face are the weaker material's.
* **Progressive failure.** Sequentially linear: while any interface has a
  governing ratio above 1, break the single worst one (ties to the lowest
  interface index), drop nodes no longer connected to an anchor, and
  re-solve. Detached connected components are reported as voxel sets.
* **Telemetry.** For every node, the maximum over its interfaces of the
  axial ratio `|N/A|` over the relevant strength, the bending ratio (largest
  corner normal traction minus `N/A`, over `sigma_t`), the shear ratio and
  the governing ratio. These are the values for a stress overlay.

Known limits, stated up front: linear elastic, no buckling, no plasticity
(steel breaks at yield like a brittle material), no dynamic load, polar moment
instead of the Saint-Venant torsion constant (a stiffness, not a statics,
approximation), and failure locations quantized to block boundaries.

## Materials (frozen)

| Material | rho kg/m3 | E GPa | nu | sigma_t MPa | sigma_c MPa | c MPa | mu |
|---|---:|---:|---:|---:|---:|---:|---:|
| Concrete | 2400 | 30 | 0.2 | 3.0 | 30.0 | 3.0 | 0 |

Test-only materials vary exactly one strength to isolate one criterion; each
case names it. `g = 9.81 m/s^2`, voxel 0.1 m.

## Cases and pass criteria

`rel` is |solver - analytic| / |analytic|.

**B1 Cantilever (Benchmark B).** Concrete, section b x h = 0.4 x 0.5 m,
one anchored block at the root, free length L, block edge 8. Analytic root
moment `w L^2 / 2`, extreme fibre stress `3 rho g L^2 / h`,
`L_crit = sqrt(sigma_t h / (3 rho g)) = 4.6083 m`.
* Root moment and extreme tension, `rel <= 1e-8`, for L = 4.0, 4.5, 4.6,
  4.7, 5.0, 15.0 m.
* L <= 4.6 holds (4.6 m predicted ratio 0.99638). L >= 4.7 fails (4.7 m
  predicted 1.04017). 15 m predicted 10.5948.
* Every failing L breaks the root interface first, and the whole free beam
  detaches in one component.
* Determinate controls: the 15 m ratio is unchanged (`rel <= 1e-8`) with
  width 0.3 m, width 1.2 m (more than one block wide), half the modulus,
  and block edge 4. h = 0.3 m moves `L_crit` to 3.5696 m: 3.5 m holds,
  3.6 m fails.

**B2 Fixed-fixed beam (statically indeterminate).** Concrete, 0.4 x 0.5 m,
clear span 6.4 m between two anchored blocks. Euler-Bernoulli: end moment
`w L^2 / 12`, midspan `w L^2 / 24`.
* Both end moments equal each other (`rel <= 1e-8`).
* Relative error against `w L^2 / 12` and `w L^2 / 24` decreases strictly
  from block edge 8 to 4 to 2, and is at most 1% at edge 2.

**B3 Column compression.** Test material: concrete with sigma_c = 0.2 MPa.
Section 0.4 x 0.4 m on an anchored footing block, block edge 4. Base stress
`rho g H`, `H_crit = 8.4947 m`.
* Base axial stress `rel <= 1e-8`. Bending ratio below 1e-6 of the axial.
* H = 8.0 m holds, H = 9.0 m fails at the base interface by compression.

**B4 Shear limit (mu = 0).** Test material: concrete with sigma_t and
sigma_c at 1e12 Pa. Cantilever 0.8 m long, h = 0.8 m, b = 0.4 m, block edge
8, one block. Root shear stress `rho g L = 18.835 kPa`.
* Shear ratio `rel <= 1e-8` against `rho g L / c`.
* c = 19 kPa holds. c = 18 kPa fails by shear at the root.

**B5 Mohr-Coulomb under tilted gravity.** Test material as B4 with c =
0.5 kPa. Column 0.4 x 0.4 x 0.4 m on an anchored footing, block edge 4,
gravity tilted 10 degrees about z. The whole base stays in compression.
Analytic corner normal stress `-rho g H (cos a -/+ 3 sin a H / b)`,
uniform shear `rho g H sin a`.
* Corner shear utilization `rel <= 1e-8` against the analytic value.
* mu = 0 fails. mu = 0.6 holds (predicted about 0.52).

**F1 Two-story frame and corner undercut (Gate 2 exit criterion 2).**
Concrete, block edge 4, depth (z) 0.4 m. Columns 0.4 x 0.4 m at x = 0, 4.0
and 8.0 m (left faces). Anchored footings y 0 to 0.4 under each column.
Columns y 0.4 to 3.6, floor beam y 3.6 to 4.0, columns y 4.0 to 7.2, roof
beam y 7.2 to 7.6, both beams spanning x 0 to 8.4. The undercut removes the
left column between y 0.4 and 2.0.

Hand calculation: the intact continuous beams carry roughly `w L^2 / 12`
(about 0.5 MPa, ratio about 0.15 to 0.2). After the undercut, the left bay
(about 129 kN m in total about the middle joint, shared by two 0.4 x 0.4
beams) needs about 6 MPa at the middle joint, about twice sigma_t.
* Intact: maximum governing ratio below 1, no break.
* Undercut, before any break: middle column base compression increases.
* The first broken interface is in a left-span beam with its plane at
  x between 3.6 and 4.0 m (beside the middle joint).
* After progressive failure: the detached mass centroid is at x < 4.0 m.
  Every voxel left of x = 3.6 m above y = 2.0 m is detached (no floating
  overhang). The anchored remainder keeps at least half of the post-undercut
  mass, and every remaining interface has a ratio of at most 1.
* Two runs produce identical telemetry hashes.

## Bounded debugging

At most three distinct fix attempts for a failing case. A fix may change the
implementation, not a criterion or a frozen material. After the third failed
attempt, stop and report the case with its minimal reproduction.

## Results (appended after the first measured run; criteria above unchanged)

Candidate 1 (`6579443`): 72 of 73 criteria pass. The B1 "block edge 4"
control fails (5.70e-3 against 1e-8): a 0.5 m section split by edge-4 blocks
is two node layers, so its root stress is not determinate. No amendment has
been adopted. [Result, diagnosis and the open decision](gate2-structure-result.md)
