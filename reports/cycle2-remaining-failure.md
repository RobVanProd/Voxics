# Cycle 2 remaining-failure reproduction

**The third attempt failed. This package preserves the failure; it is not a new
candidate, a fourth fix, or a passing Gate 1 result.** Engine source is
`95100aeb7142123f23e12d4de225908e1a2c4587`.

One unchanged deterministic replay reconstructed the frozen 216-body fixture,
verified all **40 completed tick hashes** and all 40 independent SAT values
against [the original CSV](cycle2-attempt3-gate1.csv), and stopped at the identical
tick-41 exception. No budget, solver setting, material, acceptance threshold,
initial condition, or physics method changed. No simulation resumed after the
exception.

## Recorded failures

| Observation | Exact exported result |
|---|---:|
| Largest occupied-voxel overlap | 0.048535154477393018 m |
| Overlap tick / body pair | 37 / 156 and 192 |
| Tick-37 world hash | `3241726786892860309` |
| Occupied voxels in the two bodies | 103 / 104 |
| Worst occupied voxel coordinates | (0,4,3) / (0,0,3) |
| Fresh pair candidates / retained contacts | 109 / 8 |
| Fresh pair maximum field-normal exit constraint | 0.05273761448939396 m |
| Tick-37 global retained-feature residual | 0.020399819833844566 m |
| Largest physical floor intrusion | 0.037147117143759401 m |
| Floor-intrusion tick / body | 40 / 26 |
| Last completed world hash | `13888417760927808123` |
| Reproduced exception | Tick 41, body 28, substep 1, positional correction |

The exception is:

```text
CCD_BUDGET_EXCEEDED: actual body=28 substep=1 stage=position cumulative_surface_travel=2.03697 voxels/substep; limit=2
```

This ratio charges **the cumulative integration and positional-correction path,
including the proposed correction that triggers the guard**. Each charge adds
translation length and a radius-times-rotation-angle bound. It is not the size
of one translation or one contact row. The guard rejects the triggering motion
before applying it. Earlier operations in the incomplete tick remain applied;
the step is not transactional. Consequently the exported body-28 state is a
**partial-tick diagnostic state**, not a completed accepted frame.

## What the fresh pair inspection establishes

The [pair export](cycle2-remaining-failure-pair.json) preserves exact occupancy,
grid transforms, center-of-mass positions, linear and angular velocities before
and after the peak-overlap tick. It also records a fresh full manifold at the
final poses, independently of the solver's retained witnesses.

All eight freshly retained target anchors lie on the exact exposed voxel-union
boundary and have raw field value zero. Their field-normal exit lengths agree
with intersections of the same rays with independently enumerated exposed
rectangles, to floating-point roundoff. There are no invalid gradients,
projection failures, or omitted normal groups in this fresh pair query. Its
patch search reached its explicit iteration limit on 30 of 73 optimized patches.
That counter does not prove those patches found global minima.

The fresh pair query finds a 52.738 mm exit constraint while the completed
tick's **global retained-witness** residual was 20.400 mm. Thus the retained
witnesses do not represent the deepest constraints returned by fresh discovery
at those poses. The evidence does not trace which earlier selection, reduction,
or moving feature produced that difference.

Separately, tick 40's global retained-witness residual was 28.723 mm, already
above both the 12.5 mm solver slop and the 25 mm gate limit. The failure includes
unsatisfied retained constraints after the finite sweeps. Missed earlier
contacts could contribute to that state; repairing missing features alone has
not been shown sufficient to restore coupled convergence. A later authorized
row trace would be needed to distinguish ordering, convergence, feature coverage,
and contact-cap effects.

The 48.535 mm SAT value, the 52.738 mm ray constraint, the raw field scalar,
and the world-global retained residual are **different measures and scopes**.
They must not be presented as interchangeable distance estimates.

The [floor export](cycle2-remaining-failure-floor.json) separately preserves
body 26 and the floor. Physical floor intrusion measures occupied surface-voxel
corners below the slab top while inside its footprint. A fresh floor/body query
finds 121 candidates, retains eight, and has a deepest ray constraint of
38.018 mm. Its anchors lie on exact target boundaries to roundoff. None of these
observations constitutes a general continuous-collision proof.

## Smallest verified static case

The [standalone static reproduction](cycle2-remaining-failure-static-repro.cpp)
embeds only the two final bodies from the peak-overlap export. It performs
**zero world steps** and verifies the independent SAT overlap and fresh manifold.
Its successful exit means the archived failure was reproduced, not that the
physics gate passed. The original surrounding bodies and their forces are
absent, so this static case does not reproduce the trajectory or the tick-41
motion-budget exception.

From a checkout with the frozen engine source and GNU C++20:

```sh
make -j2 build/brickmap.o build/collision.o build/world.o
c++ -O3 -DNDEBUG -std=c++20 -ffp-contract=off -fno-fast-math \
  -Iinclude -Itests reports/cycle2-remaining-failure-static-repro.cpp \
  build/brickmap.o build/collision.o build/world.o \
  -o /tmp/voxics_cycle2_remaining_static
/tmp/voxics_cycle2_remaining_static
```

The [recorded static output](cycle2-remaining-failure-static-repro.log) and
[verification/provenance](cycle2-remaining-failure-verification.json) preserve
the one verification run and its hashes.

## Reproduce the original stopped trajectory

The [exporter source](cycle2-remaining-failure-export.cpp) contains the exact
fixture construction and checks all 40 archived hashes. This is the smallest
**verified world-level** reproduction of the motion-budget exception; no smaller
body subset has been demonstrated to reproduce that exception.

```sh
make -j2 build/brickmap.o build/collision.o build/world.o
c++ -O3 -DNDEBUG -std=c++20 -ffp-contract=off -fno-fast-math \
  -Iinclude -Itests reports/cycle2-remaining-failure-export.cpp \
  build/brickmap.o build/collision.o build/world.o \
  -o /tmp/voxics_cycle2_remaining_export
/tmp/voxics_cycle2_remaining_export \
  reports/cycle2-attempt3-gate1.csv reports/my-cycle2-failure
```

Use a new output prefix; the exporter refuses to overwrite existing reports.
It returns zero only after verifying the archived failure and writes the pair,
floor, guard, and replay reports. Its [recorded output](cycle2-remaining-failure-export.log)
and [replay verification](cycle2-remaining-failure-replay.json) are retained.
The [guard export](cycle2-remaining-failure-guard.json) includes body 28's outer-tick
starting state and the partial state at the guard.

These exact replay results apply to the recorded build and execution platform.
They do not establish bit identity across compilers or architectures. The export
is evidence preservation after the third-attempt stop, not another physics run
with altered settings.
