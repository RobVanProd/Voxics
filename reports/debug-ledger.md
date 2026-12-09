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

Result: FAIL after 229 completed ticks. P99 25.529996 ms, max 57.131325 ms,
0/216 sleeping, maximum independent dynamic-voxel overlap 0.112515749 m.
The run stopped explicitly at body 199's travel budget (2.008633 voxels per
substep against a limit of 2). Reset was exact, and all 229 completed ticks
replayed bit-for-bit; a complete 360-tick replay was therefore unverified.

The original floor detector conflated falling outside the finite pad with
crossing through it. Diagnostic replay established that body 199 left the pad
at tick 130. It also independently confirmed real covered-floor penetration:
body 7 penetrated 41.9955 mm at tick 21. Subsequent reports distinguish pad
escape from covered-floor intrusion and fail on either condition.

## Fix attempt 2 of 3 — prevent speculative normals from starving real supports

Evidence: `repro-floor.json` and `repro_floor.cpp` reduce the earliest failure to
one body, one floor and one tick. Of eight retained contacts, only one used the
vertical floor normal. Seven diagonal reverse-query contacts were still
21.6–72.1 mm apart and displaced the other extremal floor supports.

Store each physical boundary sample's incident exposed-face normal cone. For
positive-separation speculative contacts, require compatibility with this cone.
The explicitly named 5-degree allowance is an approximation for sampled field
normals, not a proven spatial-error bound. Keep penetrating contacts, SDF-derived
response normals, symmetric sampling, the same reducer, and the eight-contact
cap. Count rejected speculative candidates. No damping, solver-iteration
change, geometry offset or acceptance relaxation is introduced.

One-body/one-tick result: actual floor penetration 0.042059812 m -> 0.000194335 m;
raw candidates 104 -> 53; retained contacts 8 -> 4; omitted normal groups 1 -> 0.

Full fixture result: pending (`fix2`).
