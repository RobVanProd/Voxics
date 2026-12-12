# R6F • Change the rubble, not the rules

**Five of eight new piles passed both physical checks with R4B, versus
none with stock.** Two piles still miss sleep and a third misses overlap.
That rejects clean generalization. No time result is counted as a pass,
and these are **additional controls**, not replacements for the mandatory
[fixed-seed gate](prp02-r4b.md).

The [preregistration](prp02-log.md) fixes all eight seeds, workload,
repeat rule and interpretation before the run. These are deterministic
variations of the same 216-piece fixture family, not eight different
buildings or evidence of a population guarantee. Each replay runs 360
ticks with four substeps. Below: stock → R4B, eight workers. Full rest
is the first tick all 216 slept, retained through tick 360. The last
column counts accepted R4B impact / load jobs, not individual contacts.

| i | Seed | Asleep 300 | Asleep 360 | Full rest R4B | Peak SAT mm | Jobs |
|---:|---:|---:|---:|---:|---:|---:|
| 0 | 3878260103 | 156 → 216 | 168 → 216 | 225 | 21.149235 → 21.149235 | 3 / 6275 |
| 1 | 2715700530 | 186 → 216 | 192 → 216 | 195 | **25.217914 → 25.217914** | 6 / 6054 |
| 2 | 2926710795 | 180 → 216 | 180 → 216 | 197 | 23.531043 → 23.531043 | 9 / 5664 |
| 3 | 4175334140 | 162 → 216 | 186 → 216 | 199 | 22.252652 → 22.252652 | 7 / 5939 |
| 4 | 3099365970 | 180 → 198 | 192 → 192 | — | 22.153856 → 18.047710 | 7 / 6129 |
| 5 | 2069160437 | 156 → 216 | 174 → 216 | 170 | 24.988676 → 24.988676 | 13 / 5662 |
| 6 | 3023252430 | 192 → 216 | 216 → 216 | 202 | 19.463954 → 19.463954 | 6 / 5911 |
| 7 | 3198647345 | 180 → 198 | 180 → 198 | — | 21.227070 → 20.145602 | 10 / 5108 |

The sleep deadline is tick 300. Stock case 6 eventually sleeps but misses
it. R4B improves that endpoint in every pair, clearing the sleep test in
six. Peak SAT improves in two and ties to the precision shown in six;
**the count that meets the 25 mm limit is unchanged at seven**. At i=1
both variants reach the same excessive overlap on 113/149 at tick 34.
At i=5 the margin is just 0.0113 mm. Neither outcome is rounded into
or out of acceptance. In i=4, six sleepers wake at tick 343, separate
from the 18 still awake at tick 300.

All 16 runs completed without a reset or replay difference, nonfinite
state, tunneling flag, geometry-budget, correction-cap or motion-limit
failure. Independent floor peaks were at most 8.109 mm and solver
depths at most 15.562 mm. The highest actual substep motion was
0.373411 voxels (cap 2). Forecast **exceedances** were not zero; see
[per-case receipt](../../reports/prp02/r6f-transfer.json). R4B accepted
61/65 impact and 46,742/46,896 load trials. There were 156 exhausted,
two capacity and no invalid attempts; a fallback is not a successful
block solve. Those counts alone cannot identify which contact caused
each failure.

The prescribed worst-overlap repeat selected i=1. Four vs eight workers
matched all 361 initial-plus-step hashes **within** each configuration,
and the raw physics summaries matched on the checked fields. Flipping
one bit at each of those positions, independently, was rejected in all
722 sequence controls. These are simple comparator controls, not a proof
against hash collisions. No cross-configuration hash equality required.

## Reproduce

Use the R4B release Make build as in [R4B](prp02-r4b.md), checkout with
an empty output directory, and run from root. No engine source change
since the freeze. The program invokes `scripts/run_gate.py` separately
for every run. Ordinary nonqualification returns 1 here. The checker
does not equate that code with either physical failure or success.

```sh
f=reports/gate1-columns/transfer_seeds.py
python3 "$f" run build/r6f
python3 "$f" repeat build/r6f
python3 "$f" check build/r6f >build/r6f/results.json
sha256sum build/r6f/results.json
```

Receipt SHA-256 `06063dee949c313daf275ebc1fec7c7b92b80455b103804fcdea5b865fe15196` on these inputs; timestamps and timings in
source records will vary on a fresh run. The [checker](../../reports/gate1-columns/transfer_seeds.py)
rederives endpoint maxima and sleep counts, checks guard flags and
enforces the repeated trajectory. Next, trace i=1 against just-below i=5
and the original positive; separately explain the late motion in i=4,7.
