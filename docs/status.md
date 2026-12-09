# Voxics current status — 9 December 2026

**Gate 1 FAILED Cycle 3. All three authorized physical fixes are exhausted.**
Physics development is stopped pending direction. Gates 2 and 3 remain blocked.
The branch remains local/private; Cycle 3 was not pushed to GitHub.

Final measured engine: `9fd6f79`, branch `research/gate1-baseline`. All component
tests pass, including the original Body 26 floor-support failure, tick-37 pair,
new duplicate/normal cases, both newly captured pairs, and a four-body column.
Each required dynamic small case matches its 60 replay hashes.

The unchanged 216-body gate completes 260/360 ticks, then stops during tick 261:

```text
CCD_BUDGET_EXCEEDED: body 185 surface travel=2.003869 voxels/substep; limit=2.000000
```

Maximum independent SAT overlap is 40.640341 mm at tick 131, pair 24/60.
Maximum covered-floor intrusion is 28.851895 mm. Both exceed the unchanged 25 mm
limit. A body center escapes the finite pad at tick 148. No body is asleep at
tick 260; five-second sleeping was not reached. The benchmark's prefix P50/P99
physics times are 674.062237/929.219427 ms. Reset is exact in 0.079239 ms, with
260/260 matching completed replay hashes; the full 360-tick replay is unqualified.

Read the [complete Cycle 3 report](cycle3-status.md),
[raw gate result](../reports/cycle3-attempt3-gate1.json),
[component suite](../reports/cycle3-attempt3-suite.log), and
[attempt ledger](../reports/debug-ledger.md).

The [Cycle 2 report](cycle2-status.md) and [Cycle 1 report](status-cycle1.md)
remain historical evidence. No additional physical repair or performance
optimization follows the Cycle 3 result without new user direction.
