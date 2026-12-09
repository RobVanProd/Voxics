# Voxics engineering

Read `docs/gate1-plan.md`, `docs/status.md` when present, and the research notes
before changing the core. The supplied specifications are in `docs/specs/`.

The user's mandate requires strict gate order: Gate 1 brickmap/collision/rubble,
then Gate 2 structural equilibrium/failure, then Gate 3 interactive rendering.
Do not advance on an unqualified gate or replace measured physics with scripted
collapse, AABB response, magic damping, or forced sleeping.

Run `make -j2`, `make test`, and the affected benchmark after significant changes.
`python3 scripts/run_gate.py --label NAME` records source and binary hashes plus
raw evidence. Diagnostic smaller scenes cannot qualify the 216-body gate.

Keep exact replay, full inertia, material properties, contact limits, numerical
errors and unsupported operations visible. Use independent analytical tests
where available. Do not change acceptance thresholds to hide a regression.

The active engineering session permits a baseline followed by three distinct
gate-fix attempts. Record each in `reports/debug-ledger.md`. If the third fix
still fails, preserve the implementation and evidence and ask the user for
direction before continuing gate development.

Work on the research branch until its status is clear. Commit and push authorized
completed work and evidence; report the exact branch/commit and remaining gates.
