# P1f — a smaller collision dispatch passes the detached screen

[Preflight, thresholds and commands](prp03-atlas-preflight.md) · [individual clocks](../../reports/prp03/performance/atlas-times.csv) · [work](../../reports/prp03/performance/atlas-work.csv) · [builds, ordered trials, raw hashes and scores](../../reports/prp03/performance/atlas-timing.json)

**Result:** advance S alone to an opt-in, separately frozen live trial. This does **not** establish a live speedup. It measures serial sums of dynamic query clocks, not parallel latency. No world advanced, no solver or plane timing is included, and the construction and memory cost of the banks is outside these clocks.

The 18 fresh processes ran on the same cloud host, affinity 0–8, under the exclusive benchmark lock, 2026-12-12 13:45:04–13:48:29 UTC (203.74 child user + system CPU seconds). Each of six blocks permuted B (unmodified A1 collision), W (stencil on projected searches) and S (also ordinary surface samples). Independent medians in ms:

|Serial tape slice|B|W|S|Paired W/B|Paired S/B|Paired S/W|
|---|---:|---:|---:|---:|---:|---:|
|34|40.110|33.437|28.938|.841 (5/6)|.717 (6/6)|.865 (5/6)|
|36–65 sum|1,721.335|1,425.511|1,340.449|.835 (6/6)|.774 (6/6)|.950 (5/6)|
|1–360 sum|3,901.345|3,236.168|3,071.110|.828 (5/6)|.772 (6/6)|.954 (5/6)|

Ratios are medians of within-block ratios, not ratios of column medians; parentheses count wins. Both clear B; the extra ordinary-sample stage clears its W ablation. No outlier exclusion: the worst S/B crowded ratio is .916, the worst W/B full ratio is 1.044. The [previous screen](prp03-lattice-screen.md) did not qualify.

### Challenge the accelerated results before use

A [separate endpoint comparison](../../reports/prp03/performance/atlas_challenge.cpp) uses the full scalar field as oracle, compares exact representations (including signed zeros) and tests mixed bins, degenerate central derivatives, nonrepresentable values, boundaries, six pitches, rebuilds, disabled and oversized shapes. [Release](../../reports/prp03/performance/atlas-challenge.json) and [ASan + UBSan](../../reports/prp03/performance/atlas-challenge-asan.json) agree:

* 149,760 ordinary samples: 63,190 accepted, 86,570 declined. No mismatches on accepted samples.
* 149,760 patch searches: 49,053 accepted (42,546 normal terminals and 6,507 at the iteration limit), 100,707 required fallback. No endpoint or limit mismatch on accepted searches.
* 66 pattern changes; 12,480 samples each for the central-zero, flat and saturation cases. These adversarial decline rates are not estimates for rubble. The three named scratch types occupy 6,208, 7,744 and 832 bytes. Stack frames and heap use are different measures.

~~~sh
p=reports/prp03/performance
python3 "$p/atlas_challenge.py" build/warp-s build/warp-challenge
python3 "$p/atlas_challenge.py" build/warp-s build/warp-challenge-san --asan
~~~

An integrated test still needs the original ordered output, worker, reset and holdout checks; no threshold or impulse change is authorized. In particular, matching R9 must not be described as making its failing layouts pass.
