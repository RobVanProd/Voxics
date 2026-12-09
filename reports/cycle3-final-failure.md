# Final Cycle 3: world context, captured failures, and reproduction limits

## Result and evidence scope

Physics remains frozen at `9fd6f79`. All three authorized fixes are exhausted.
This work changes only diagnostic copies and report files. No engine repair,
threshold change, test change, or additional full-pile trial was performed.

The production benchmark completed 260 ticks and its independent replay matched
all 260 completed hashes. It then rejected tick 261 with the predicted-motion
guard for body 185. The separate instrumented replay started once and lost its
execution session after an external interruption. It persisted 248 complete
validated body-history rows; each row is written only after exact checks against
the production CSV for state hash, independent SAT maximum, lowest surface
height, and escaped-center count. Its last progress message is tick 240. The
complete tick 130–131 contact trace survived. There is no logged diagnostic
physics exception. The instrumented run was **not restarted**.

The scopes must remain separate:

| Evidence | Verified scope |
|---|---|
| Original production benchmark and reset replay | 260 completed ticks, exact repeated production guard |
| Isolated instrumented replay | 248 persisted validated ticks; complete target trace at 130–131 |
| Two/four-body cold continuation | Four small cases, six forward ticks and six matching replay hashes |
| Captured static pair | Exact tick-131 SAT and fresh-contact failure, with no World step |
| Body-185 cold continuation from captured tick 248 | 12 completed ticks, exact guard at equivalent tick 261, 12 matching replay hashes and repeated guard |

The interrupted raw files remain unchanged, including the truncated final JSON
records. [Recovered complete records](cycle3-final-failure-recovered.json) are a
separate artifact. [Verification metadata](cycle3-final-failure-verification.json)
records the partial scope explicitly. Instrumented timings are not benchmark
results.

## Pair 24/60: represented penetration remains after coupled corrections

The final captured tick-131 pose reproduces **40.64034094060309 mm** independent
voxel SAT overlap. A new full narrowphase query on that same pose reports
**36.96048727526141 mm** penetration. The final refreshed admitted-witness pool
contains a deeper **37.10077825868713 mm** contact. This is not a case where the
retained pool reports a small residual while all the real overlap is absent.

The contact trace identifies a within-sweep selection problem: a source witness
already in the pool is omitted from the eight active rows when it is not yet the
deepest choice, then becomes deep after floor and upper-neighbor corrections.
The final reporting refresh selects it, after the last correction sweep has
finished. The peer contact analysis contains the per-row sequence and verifies
the reduction invariants. The complete raw evidence is
[cycle3-final-contact-raw.jsonl](cycle3-final-contact-raw.jsonl).

The saved tick-129 and tick-130 final links include:

`floor–24`, `24–60`, `60–96`, and **`60–102`**.

The attempted four-body subset contains the floor and bodies 24, 60, and 96.
It drops body 102 and starts without the original warm impulse cache. Those are
material differences, not a verified equivalent reproduction of the whole
coupled pile.

### Cold dynamic cases do not reproduce the worst failure

All distances below are millimeters. “Final” means the equivalent tick-131
endpoint; the input from tick 129 runs two ticks, and input from tick 130 runs one.

| Public cold fixture | Initial SAT | Final SAT | Final fresh depth | Final covered-floor intrusion |
|---|---:|---:|---:|---:|
| Pair 24/60 from tick 129 | 29.282189 | 14.088830 | 12.491138 | No floor |
| Floor/24/60/96 from tick 129 | 29.282189 | 18.128245 | 15.392980 | 16.960694 |
| Pair 24/60 from tick 130 | 24.229580 | 14.012885 | 12.469278 | No floor |
| Floor/24/60/96 from tick 130 | 24.229580 | 24.887153 | 21.829116 | 18.749327 |

The tick-129 inputs already exceed the 25 mm SAT tolerance before a step. Every
completed small-case step is at or below 25 mm. The tick-130 pair and column
start within tolerance and stay within tolerance over their one tested tick.
All four baseline resets and completed-state replays are exact; fresh-query
exceptions would be reported as failures, and none occurred.

Therefore **no minimal cold two/four-body dynamic reproduction of the full
tick-131 40.640341 mm peak has been verified**. The static pose is an exact
geometric reproduction; it is not evidence that an isolated cold pair will
create that pose under the solver. The separate effects of warm starting and
the omitted body-102 load remain unresolved. No additional subset search was
run after that limit became clear.

Inputs are in [the public fixture header](cycle3-final-failure-fixture.hpp), and
all measurements are in [the small-repro results](cycle3-final-failure-small-repros.json).

## Body 185: off-pad freefall reaches the predicted travel limit

The finite floor spans world x and z coordinates −1.6 through 5.6 m. The captured
body-185 history distinguishes leaving this finite pad from passing through it:

| Event | Completed tick | Observation |
|---|---:|---|
| First exposed corner outside the footprint | 146 | Center z = −1.240483 m |
| Center first outside the footprint | 156 | Center z = −1.638918 m |
| Entire projected local-floor AABB outside | 164 | Center z = −1.962485 m |
| Last observed non-gravity linear-velocity change | 173 | Subsequent linear changes equal gravity within floating-point error |
| Last final contact link | 175 | Neighbor 149 |
| No final contact links and gravity-only linear motion | 176–248 | 73 captured frames |

“Entire projected AABB outside” is the sufficient disjoint-AABB test used by the
diagnostic; it does not claim an exact projected polygon test. The largest
linear-velocity residual from gravity alone over ticks 176–248 is
`9.159339953157541e-16 m/s`. Angular velocity changes because the production
integrator preserves world angular momentum while the rotated inertia changes;
the continuation uses the recorded map, orientation, and angular velocity.

The last fully captured state, tick 248, has no neighbors and lies well outside
the floor. A single public-API body initialized from that state completes twelve
more ticks. Its equivalent tick-260 state has:

- Center `(1.342052969696229, -19.45335013606478, -6.793672069659223)` m.
- Linear velocity `(-0.8108544015808041, -20.627218584508178, -3.077954467790658)` m/s.
- Linear speed `20.87135441459023 m/s`, matching the archived production final maximum at its stored precision.
- Angular speed `7.014622129586692 rad/s`.

Its next call rejects before discovery at **substep 0** with:

```text
CCD_BUDGET_EXCEEDED: body 0 surface travel=2.003869 voxels/substep; limit=2.000000
```

The body ID is zero because this fixture contains only the exported body. The
whole-tick state hash is unchanged by rejection. All twelve completed hashes
and the repeated guard match after reset.

The predicted motion bound is `(linear speed + radius × angular speed + g × dt)
× dt`, with `dt = 1/120 s`, voxel edge `0.1 m`, and radius
`0.44098270218260704 m`. Its components at rejection are:

| Component | Voxels per substep |
|---|---:|
| Linear translation bound | 1.7392795345491856 |
| Angular surface-motion bound | 0.2577772517912544 |
| Gravity allowance | 0.0068125 |
| Total | **2.00386928634044** |

This reproduces the numeric guard through ordinary off-pad freefall. It is a
**predicted motion-budget rejection**, not evidence of an excessive actual
position-correction charge at tick 261. The original full-world rejecting
substep was not captured because the instrumented process ended early; substep
0 and unchanged state are directly verified for this single-body continuation.
The production run independently verifies its own final guard and 260-state
replay. The continuation is a further causal check, not a replacement claim of
260 instrumented world hashes.

## Covered-floor peak attribution remains unavailable

The production summary measures **28.8518951987 mm** maximum intrusion for
corners inside the finite footprint and reports no below-bottom floor tunneling.
The instrumented progress log reaches the same rounded maximum by tick 180.
The exact body/tick/witness metadata remained in process memory and was lost
with the interrupted process. Those fields are explicitly null in the report;
no body or tick is inferred from the global lowest-y CSV column, which also
contains corners outside the pad.

## Reproduction commands and provenance

Run from the repository root. These commands build and run the small diagnostic
against the unchanged frozen physics; they do not modify source or thresholds:

```bash
g++ -O3 -DNDEBUG -std=c++20 -ffp-contract=off -Wall -Wextra -Wpedantic \
  -Iinclude -Itests -Ireports \
  src/brickmap.cpp src/collision.cpp src/manifold.cpp src/plane.cpp src/world.cpp \
  reports/cycle3-final-failure-public-repro.cpp \
  -o /tmp/voxics-cycle3-final-public-repro
/tmp/voxics-cycle3-final-public-repro
```

The executable writes `reports/cycle3-final-failure-small-repros.json` and exits
successfully only when its deterministic reset/replays and exact single-body
guard checks pass. Its success message refers to diagnostic execution, not to
Gate 1 acceptance. The static pair deliberately remains outside tolerance.

[The provenance manifest](cycle3-final-failure-provenance.json) records frozen,
instrumented, and production source hashes; both executable hashes; compiler
and complete compile/run commands; artifact hashes; the one interrupted full
run; and the one completed small-repro invocation. The full driver and isolated
instrumentation script remain available for review, but were not rerun after
the session loss. No diagnostic timing is used to revise the production
benchmark. Gate 1 remains failed, and no fourth physics fix is authorized.
