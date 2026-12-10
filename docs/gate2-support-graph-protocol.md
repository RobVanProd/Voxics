# Frozen oracle: alternate supports in a toy voxel graph

This is a bounded abstract puzzle rule, not real structural analysis.
Per-component positions never deform in this test. The controller solves
a dimensionless scalar weighted graph equilibrium for virtual node values,
not physical displacement, bending, or a material law. Ordinary World
stepping remains untouched; the mode is opt-in.

Freeze these expectations before running the new module:

- The primary source has **8 rooted cells, two marked connector cells,
  and 12 occupied cargo cells**. Temporarily excluding both connectors
  identifies exactly two voxel islands: one explicitly rooted and one
  with normalized mass 12. The connectors become independent parallel
  graph links. Their stiffnesses are **1 and 2**; native gravity is a
  normalized magnitude of **1**. The connectors' own mass does not
  contribute to applied graph load.
- With both paths present, solve the independent scalar equation
  `(1 + 2) u = 12`. The cargo node value is **4**; its path loads are
  **4 and 8**. Capacities **5 and 9** both hold before an edit. The sum
  of the rooted reactions is **12**.
- At native boundary **20**, apply one generic authored voxel edit to
  connector A. That edit must return no detached pieces: the 12 cargo
  cells remain held by B. The exact same load now satisfies `2u = 12`,
  so the surviving path reads **12**, with a node value **6**. Only
  this authored edit removes A. The optional controller must infer
  B's overload itself and open it before the next stock World step.
- A matched stronger-B case (capacity **13**, all else identical) sees
  the same redistribution to **12** but holds. A matched no-edit case
  remains at **4 and 8** through all ticks. No fallback timers, geometry-
  specific trigger, scripted failure of B, or path-by-count load rule.
- At a qualifying failure the original grounded body and all 8 packed
  rooted cells remain fixed, the two consumed connector cells are absent,
  and one native rigid body contains the intact 12-cell cargo. Starting
  center Y is **0.95** in engine coordinates, followed by actual stock
  gravity at −1. For the first six ticks the no-contact semi-implicit
  formula is `y = 0.95 - h² n(n+1)/2` with h the native substep duration
  and n the number of elapsed substeps after detachment. The cargo settles
  on the stock floor with under 25 mm sampled intrusion, and its last
  60 of 220 native ticks are exact stable sleep.
- An independent **series** sanity fixture has two unit-load free nodes,
  linked by stiffness 3; only the upper node attaches to ground, by
  stiffness 2. The upper node value is **1** and the lower one **4/3**;
  link loads are **2** at ground and **1** between the free nodes. This
  is not the same topology as the two parallel paths.
- All cases retain finite, balanced solved and native states. Reset
  restores the starting geometry as well as loads and events. Exact
  replay at one and four configured workers includes the authored cut,
  inferred opening, pose stream and all graph readings.
- An unmarked rigid bypass, adjacent/overconnected marked sockets,
  invalid weights, and unsupported gravity must not result in a
  fabricated load or advance the native World. This benchmark is not
  general structural stress, mixed-mode failure, field performance,
  a practical physical schema, or full Gate 2 qualification.
