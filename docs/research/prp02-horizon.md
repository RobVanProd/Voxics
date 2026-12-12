# R4B: leave short supports to the ordinary solver

**The repeat-hit regression is gone in this candidate.** The original
lower and upper pieces moved 55.404 and 564.359 mm after the second
hit at tick 655 and resettled at 744. They needed to move more than
25 mm apiece. R4A moved the lower one just 17.398 mm. R4B and stock
match **every logged body pose, velocity, sleep state and timer** over
the full 1,000-tick one-worker hit-hit trial. The release, hit-miss,
miss-miss, reset and four-worker controls pass (12 complete runs per
mode). All published scalar outputs from this fixture are byte-identical;
cross-mode state hashes intentionally include different option bits.

## One change from R4A

`--research-load-horizon` turns on [R4A](prp02-live.md) but seeds a
slow support only when its patch count exceeds the number of ordered
velocity sweeps. A length-L chain requires at least L sweeps to convey
a new change end-to-end **and back** in the fixed order. Each adjacent
patch transition crosses a sweep boundary on one leg or the other.
This is an information bound for new changes, not a guarantee of
convergence. Prior warm starts still apply. The original topology,
load, energy and workspace checks remain in force; the separate
cold-patch turnover is unchanged.

Use `WorldConfig::research_contact_blocks=true` **and**
`research_load_horizon=true` for this revision, not the second flag
alone. Both default off. No iteration, sense of contact, speed threshold,
fixture or pass limit changed. A synthetic dispatch test covers lengths
two through six with independent turnover, checks untouched short-chain
impulses, and rejects an orphaned option.

The [R4A transfer census](prp02-controls.md) predicted this recovery
before the run. In the new probe a detached, discarded R4A evaluator on
stock still accepts 219 short support jobs in the first two-hit trial,
117 on miss-miss and 219 on hit-miss. The live R4B evaluator accepts
none here. This deliberate nonintervention is the intended outcome
for short links. It is not evidence of better short-stack physics.

## Other veto checks

* Both ordinary and separately instrumented opt-in Release suites passed:
  54 CTests and 10 assessment contracts each. The latter exposes 38
  legacy tests, 156,743 completed World steps, 48,992 with the slab
  option and 762 without sleeping. Only the airborne building case
  accepts blocks in this group (four turnover jobs). No support solve
  fired in this particular legacy corpus. The paired dispatcher test
  still controls its own configuration.
* Long-chain support **did** run in the dedicated controls. The problem
  six-body stack settled at 112, the peer at 90 and the shorter five
  at 148. Base and isolated miss stayed unchanged aside from configuration
  hashes. The two-column overlap through 34 fell 26.871 → 21.613 mm;
  it took two impact jobs. Across all six scenes state and solve-work
  checks agree between one and four workers.
* Regular six-cube prerequisite: sustained sleep at 98 vs stock 112;
  7.340 mm peak SAT, 4.421 mm floor and 6,054 warm correspondences
  in 6,654 rows (90.983%, original requirement >90%). Reset and all
  360 replay hashes agree within each configuration.

This [receipt](../../reports/prp02/r4b-prereq.json) is not the full pile
or a latency result. Timings from concurrent prerequisite runs must not
be used as performance data. The next check is whether removing the
short jobs derails the 216-piece solution.

## Reproduce

Use a clean checkout, GCC 14.2, Release, CMake/CTest 4.5.1, new output
paths. CPU timing and the commit, paths embedded in manifests, compiler
output and transcript digests can change; compare physical fields.

```sh
set -e
f=reports/gate1-columns
d=build/r4b
mkdir -p "$d/column"
make -j2
make test
bash scripts/run_research_correctness.sh "$d/research" >"$d/research.log" 2>&1
python3 "$f/control_corpus.py" "$d/control" --run --horizon >"$d/control.json"
python3 "$f/rubble_probe.py" "$d/rubble" --run "$d/research" --horizon >"$d/rubble.json"
c++ -std=c++20 -DNDEBUG -O3 -ffp-contract=off -Wall -Wextra -Wpedantic -Iinclude -Itests \
  "$f/observe.cpp" build/{brickmap,collision,manifold,plane,world,narrowphase_executor}.o \
  -pthread -o "$d/observe"
python3 "$f/live_reduced.py" "$d/reduced" --run "$d/observe" --horizon >"$d/reduced.json"
python3 scripts/run_cycle5_column.py --label prp02-r4b-column-stock
mv reports/prp02-r4b-column-stock* "$d/column/"
python3 scripts/run_cycle5_column.py --label prp02-r4b-column-block --research-load-horizon
mv reports/prp02-r4b-column-block* "$d/column/"
python3 "$f/horizon_checks.py" "$d"
```
