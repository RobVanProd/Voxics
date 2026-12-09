# Gate 1 debugging ledger

## Research and component baseline

Three research agents studied brick storage/mass/reset, SDF collision/manifolds,
and rigid-body solver/islands before implementation. All five component suites
passed before the first complete fixture attempt. Primary references and limits
are in `docs/research/`.

## Initial run — setup rejected

Source: `11629c7`. Evidence: `baseline.log`, `baseline.manifest.json`, `baseline.csv`.
The independent occupied-voxel SAT check found overlapping bodies in the initial
fixture, so the benchmark rejected setup before any physics tick. There are no
pile timing, sleep, penetration or replay acceptance measurements for this run.

Root cause: the authored lattice translated each body's original grid origin and
then rotated it. Opposite yaw angles shifted neighboring geometric centers toward
one another despite adequate nominal center spacing.

## Fix attempt 1 of 3 — correct the initial fixture rotations

Rotate each 5^3 grid about its geometric center, then place that center on the
same 0.70 m horizontal / 0.75 m vertical lattice. Keep all 216 irregular chunks,
all shapes, rotations, random seed, height levels, material parameters, fixed
steps and acceptance thresholds unchanged. The independent initial-overlap
check remains mandatory. A rejected setup also now prints the offending body
IDs and measured overlap.

This is counted conservatively against the user's three-fix limit even though
the first run never reached physics. The next complete run is `fix1`.

Result: pending.
