# Voxics current status — 9 December 2026

**Gate 1 remains unqualified. Cycle 3 attempt 1 has failed the full pile;
two physical fixes remain authorized.** Production candidate `14669aa`, tested
at `6d853fe`, passes the full component suite and both newly isolated cases.
Body 26's floor intrusion recovers from 37.147117 mm to 12.499987 mm after one
tick, with 60/60 replay hashes. The incoming tick-37 two-body case has zero
first-tick overlap and 0.584692 mm maximum SAT over 60 ticks, also 60/60 exact.

The unchanged 216-body pile completes 28 ticks and explicitly stops during
tick 29: pair 72/108 requires nine penetrating normal buckets under the
eight-contact cap. Independent overlap already reaches 32.301441 mm at tick
28 for pair 55/91, exceeding 25 mm. The floor maximum is 17.065920 mm. Sleeping
at five seconds is unmeasured; all 28 completed replay hashes match.

See [attempt-1 raw result](../reports/cycle3-attempt1-gate1.json),
[component suite](../reports/cycle3-attempt1-suite-final.log), and
[the attempt ledger](../reports/debug-ledger.md). Read-only tracing of the new
failure precedes any second physical fix.

Read the [complete Cycle 2 result and next decision](cycle2-status.md),
[raw gate result](../reports/cycle2-attempt3-gate1.json),
[attempt ledger](../reports/debug-ledger.md), and
[remaining-failure reproduction](../reports/cycle2-remaining-failure.md).
The [Cycle 1 report](status-cycle1.md) remains preserved as historical evidence.

The user authorized three physical fixes focused on contact selection, exact
floor support and retained-contact validity. Read [the Cycle 3 plan](cycle3-plan.md).
Gates 2 and 3 remain blocked. The user explicitly selected keep local/private;
do not push until Gate 1 passes.
