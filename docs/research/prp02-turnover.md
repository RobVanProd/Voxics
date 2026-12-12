# PRP-02 R2E: how often does a column lose its load history?

**Four** events in the unchanged 216-body replay meet every condition
below. Three are outside the known pair and thus useful challenges.
No body ID, tick, logged end reaction or later shape is an input. This is
a read-only census, **not** evidence that changing the solve four times
will fix the trajectory. Earlier changes can alter subsequent events.

| Successive filter at discovery | Pair/substep occurrences |
|---|---:|
| Dynamic pair in the active solver | 97,239 |
| Exactly four current points, all positive gap | 447 |
| All four within the original 5 mm margin | 241 |
| All four hydrated normal impulses zero | 136 |
| At least one would cross its gap in a free step | 73 |
| The previous cache for this pair carried positive impulse | 18 |
| **All four** would cross their gap | **4** |

For each retained point, the last comparison uses
`−normal_relative_speed − gap/(1/240 s) > 0` after gravity, before
any warm reaction. Gravity is common to the two dynamic bodies. A cold
point can have a geometric match to a **zero** previous impulse. The
criterion is loss of carried normal **load**, not necessarily a lost
feature ID. Only current retained samples are examined. Positive
sampled gaps are **not** a certificate of physical separation.

| Tick.substep | Pair | Prior total N·s | Minimum excess m/s | Active component bodies / rows |
|---|---|---:|---:|---:|
| 25.0 | 4 / 40 | 333.744 | 0.275 | 2 / 8 |
| 25.0 | 14 / 50 | 35.484 | 0.029 | 2 / 8 |
| 31.3 | 107 / 143 | 64.133 | 0.326 | 4 / 16 |
| 34.2 | 137 / 173 | 387.138 | 0.513 | 5 / 20 |

Components use **all** retained dynamic links, not just those four
points. Each includes its floor constraints; the shared static floor
does not join independent islands. The broader 73-event set involves
up to eight bodies and 33 rows, up to 18 events in one tick. Of the
18 previous-load events, the largest has six bodies and 24 rows; the
busiest tick has nine. The four above peak at two in one tick. This
limits **observed** exposure only, not worst-case load or time.

## Checks

Two read-only sums inside the ordinary stock run, no new contact query,
no solver writes. Unchanged initial state, all 360 stock hashes, SAT
maxima/pairs, sleeps, warm hits and activity counters match the
[archived 216-body runs](gate1-column-repro.md). Six compact cases
pass their reset and 1/4-worker comparisons. The observer's printed
`strict_gate: FAIL` is correct: 210 sleepers and 26.870541 mm remain
the stock result.

```sh
# After the R0 Release library build. Use fresh output paths.
d=build/peak; f=reports/gate1-columns
python3 "$f/turnover_probe.py" > "$d/turnover_world.cpp"
c++ -I. -Iinclude -Itests -Isrc -O3 -DNDEBUG -std=c++20 -ffp-contract=off \
  "$d/turnover_world.cpp" "$f/observe.cpp" "$d/libvoxics.a" -pthread -o "$d/turnover"
"$d/turnover" full 4 > "$d/full.trace" 2> "$d/full.events"
python3 "$f/verify.py" "$d/turnover" --full-trace "$d/full.trace" \
  > "$d/full.check" 2> "$d/full.validator"
python3 "$f/turnover_census.py" "$d" > "$d/census.json"
sha256sum "$d"/full.{trace,events,check} "$d/census.json"
```

[Summary, event records and input hashes](../../reports/prp02/census.json):
`2ae3f7713bd104d2eb1ea96288fb92a68b4d0f7d6245d2042cb4e7c9589950b2`.
Additional stock verifier output:
`9eea937ce33f295bfc8b8fb24bf92cadf524a0f18889e72a3011f1104c6bf870`.
Build and observation wall times do not measure engine timing.

**Next:** challenge the [coupled response](prp02-impact-block.md) on
the independent 25.0 and 31.3 cases, plus partial-turnover and newly
cold controls. Check an actual new discovery rather than only a velocity
objective. Do not discard an inconvenient case or infer the strict gate
from these local tests.
