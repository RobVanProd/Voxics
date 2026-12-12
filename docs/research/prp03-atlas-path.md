# PRP-03 Performance: how much work is left after A2?

[Primary live timings](prp03-atlas-live.md) · [Receipts](../../reports/prp03/performance/a2-jobs.json) · [Job totals for all 1,440 ticks](../../reports/prp03/performance/a2-job-totals.csv) · [Every callback at 34 and 83, plus all impacts](../../reports/prp03/performance/a2-critical-jobs.csv) · [Computed screens](../../reports/prp03/performance/a2-charge.json)

**Keep the final live attempt in reserve.** At ticks 36–65, dynamic field-pair callbacks consumed 96.76% of measured collision callback CPU and 87.03% of all measured callback CPU. Even giving the scheduler ideal conditions and cutting that field-pair charge in half leaves 6 of 120 crowded observations late in this model. There is no evidence yet for a third exact architecture that removes enough of that work. A faster queue or another small arithmetic change is not the experiment to spend the last attempt on.

## Four new diagnostics, not a replacement for the timed runs

On 2026-12-12 14:09:03–14:09:47 UTC, four A2 probes used the same Dot Cloud host, affinity 0–8 and eight workers as the primary runs, under the cooperative exclusive lock. 71.42 s child user + system in total, including setup, file I/O and replay. Source and original object hashes checked against the G receipt. No change to the engine candidate: a temporary copy added thread CPU and monotonic elapsed readings around every collision and velocity callback. Every diagnostic matched all 360 expected non-clock rows and its own reset/replay. No Physics work, device runs or human intervention.

The CPU column sums charges across lanes, so it can exceed elapsed time. It does **not** include time outside callbacks; in particular the velocity column is not the solver's entire clock. Here are means per observed tick. All three idealizations give the caller, broad phase, job launch, merge, integration, position solve, checks and all work outside these two sets of callbacks for free. None is a measured frame time.

| Window | Ticks | Collision CPU ms | Velocity CPU ms | Indivisible jobs ms | Fully divisible ms | Divisible with credit ms | Still ≥4.5 ms with credit |
|---|---:|---:|---:|---:|---:|---:|---:|
| 34 | 4 | 35.559 | 3.761 | 6.362 | 4.915 | 4.805 | 4 |
| 36–65 | 120 | 52.392 | 5.857 | 7.442 | 7.281 | 7.153 | 120 |
| 83 | 4 | 39.290 | 4.560 | 6.090 | 5.481 | 5.389 | 4 |
| 1–360 | 1,440 | 10.158 | 1.101 | 1.513 | 1.407 | 1.381 | 225 |

* **Indivisible:** for each substep and batch, take the larger of the single longest callback CPU charge and the sum divided by eight, rounded up to ns. Sum over four substeps and two batches. At 34 the same two 20-row impacts, 59 then 85 linearizations, were the most expensive and last to finish in each of their distinct substeps in all four runs. The impact CPU sum averaged 1.798 ms. There were no such impacts on 36–65.
* **Fully divisible:** pool the charges over the whole tick, divide by eight and round up. This deliberately ignores the dependencies above. **With credit:** first subtract an additional 1 µs of CPU per callback to test sensitivity to clock-reading cost. For 36–65 the four process means were 7.138, 7.136, 7.007 and 7.330 ms. Pooled median 7.155, p95 8.005, p99 8.485 and maximum 8.703 ms.
* These screens hold the measured job costs fixed. The clock credit is hypothetical, not a calibrated overhead bound. Reading clocks, scheduling, code layout, CPU frequency and memory locality can change costs. No lower-bound claim for uninstrumented A2, a different algorithm, dedicated hardware or a different worker count.

## Which work would a new architecture need to remove?

Still allowing that credit, suppose an exact implementation could avoid a percentage of the **original measured dynamic field-pair CPU cost**, not a percentage of probes. No charge for its replacement logic or storage. On the crowded window:

| Field charge made free | 0% | 20% | 40% | 50% | 60% |
|---|---:|---:|---:|---:|---:|
| Late ticks of 120 | 120 | 120 | 81 | 6 | 0 |

With everything else in this optimistic model held fixed, the per-tick break-even fraction is `max(0, collisionCPU + velocityCPU - callbackCredit - 8 × 4.5ms) / fieldCPU`. Crowded median 42.52%, maximum 53.00%. Even 60% passing this screen would be far from a guarantee in a full world. The [previous reuse census](prp03-work-model.md) found no exact repeated pose pairs in this window, and stale corner reuse is unsound. Require a detached, order-exact replay showing a much larger saving in actual pair cost including invalidation and fallback, plus a credible budget for the rest of the tick, before another live attempt. Counting eliminated probes alone is not enough.

## The 91.995 ms observation is still unexplained

The original A2 block 6, tick 83 remains in the [primary results](prp03-atlas-live.md#keep-the-worst-call-in-view). It recorded a 74.680 ms solver with the same 71 load solves, 195 linearizations and zero turnover impacts as the other 11 A2 runs. That excludes an additional recorded impact solve or a rise in recorded linearization count. It does **not** identify the reason for the elapsed delay.

At 83 the new diagnostic callers took 8.654, 12.959, 8.289 and 9.212 ms; no reproduction. Maximum single velocity callback elapsed minus thread CPU there was 0.008 ms, maximum collision gap 0.036 ms. Those gaps describe only these four later probes. They do not observe time between jobs, distinguish all kinds of stalls, or measure the earlier outlier. In particular, there is no basis to subtract the outlier or classify it as a preemption.

## Reproduce

Use the frozen G tree and build from the [live receipts](prp03-atlas-live.md#source-clock-and-processing-identity) with the current report tools. The raw archives store integer ns for times; `F/P` mean dynamic field and plane, `I/L/S` mean impact, load and ordinary velocity jobs. Job `begin` and `end` are relative to the batch start; `prepare` is a duration. The CPU field is from `CLOCK_THREAD_CPUTIME_ID` inside the elapsed interval.

~~~sh
p=reports/prp03/performance
python3 "$p/atlas_charge.py" | cmp - "$p/a2-charge.json"  # offline from archived rows
d=build/a2-jobs
a=build/a2-charged
python3 "$p/jobs.py" "$d" --root "$G" --atlas --build
flock /tmp/voxics-prp03-cpu.lock python3 "$p/jobs.py" "$d" --atlas --run 0 1 2 3
mkdir -p "$a"
python3 "$p/job_report.py" "$d" --archive "$a" --prefix a2
python3 "$p/atlas_charge.py" "$a" > "$a/a2-charge.json"
~~~
