# P1c — fewer probes, no earned live attempt

[Architecture and frozen decision](prp03-lattice-preflight.md) · [every ns clock](../../reports/prp03/performance/lattice-times.csv) · [per-tick choices and work](../../reports/prp03/performance/lattice-decisions.csv) · [build and time receipts](../../reports/prp03/performance/lattice-timing.json) · [probes and independent controls](../../reports/prp03/performance/lattice-census.json)

**Reject these two implementations at the detached screen.** They preserved the recorded outputs, but the time saved in one place did not reliably pay for building and consulting the rank table. Keep A1 as-is. This was not a World step, a live gate attempt or a claim about frame time.

### Exclusive serial query clocks

Each number is the sum of elapsed dynamic SDF query times in one window, median of six new processes, ms. Paired ratios are computed *before* the median; the plane queries, decoding, setup, and correctness checks are outside these clocks. The crowded column covers 30 ticks, **not** one tick. Six balanced orderings under one continuous cooperative exclusive lock, same cloud host, UTC 13:26:32–13:30:01, 208.38 child CPU seconds including setup and checks. No outlier removal.

| Arm | Tick 34 | 36–65 | 1–360 | Crowded paired ratio | Wins | Full ratio |
|:--|--:|--:|--:|--:|--:|--:|
| B original | 38.187 | 1,707.595 | 3,839.731 | 1 | — | 1 |
| L bounded rank and signs | 34.951 | 1,582.767 | 3,670.357 | .9491 | 5/6 | .9477 |
| R bounded rank only | 35.442 | 1,565.042 | 3,705.950 | .9153 | 4/6 | .9589 |

L missed the ≤.93 paired ratio. R missed the ≥5/6 win count. Both full ratios were under one. The more aggressive L removes **28.86%** of crowded probes but adds a sign certificate to each eligible sample; even a correct decision about the patch start leaves final emission, descent for moving points, the original surface sample pass and the manifold. Probe count is a weak proxy for time.

### Independent accounting check

The original search, instrumented passively, agreed with each prediction on the archived tape. The full L work reduction equals four skipped scalars for each of 2,980,537 decisions plus one scalar and one full probe for each of 1,818,842 clamped corners. Probes, including those in projection, fell by 15,559,832. The raw and reduced dynamic witnesses, reduced plane results and semantic counters checked exactly. Additional contacts-requested and suppressed cases matched the independent R7C reference, including exceptional outcomes.

One useful checker failure: applying L's count to R left 2,123 unexplained starts (one on tick 34 and 576 in the crowded window). The six sign bits sit below the rank. A difference of exactly eight rank bins may fail L's separation check when the lower value carries more sign bits; R has no such bits. A separate passive search with the rank-only representation now independently predicts R's 2,982,660 decisions and all tick probe counts. No release implementation, clock data, timing threshold or attempt budget was changed.

In the decisions file, the unsuffixed hit histogram, all, corners, decisions and stopped refer only to physically present, eligible samples with **no** outside placeholders. Bounded and clamped are L's passive counts, rank_wins is R's passive count, and scalar/full are actual probes for each indicated mode. The extra census metadata for bounded searches counts assigned placeholders as nonzero entries, not as sampled field data.

### Reproduce

Run [the frozen experiment](prp03-lattice-preflight.md#frozen-detached-timing-decision) at its source revision. Use the current detached scripts against those unchanged engine sources to add the passive rank-only witness; this does not retime the experiment. Binary identities, balanced order, raw checks and per-tick predictions are revalidated before reporting.

~~~sh
r=reports/prp03/performance
python3 "$r/lattice.py" build/ladder "$HIST/r5/export" rankproof
python3 "$r/lattice_verify.py" build/ladder build/ladder-cases build/ladder-time build/audit-out
cmp build/audit-out/lattice-decisions.csv "$r/lattice-decisions.csv"
~~~

Next: test a materially different way to share geometric work. Do not lower the bar for L or R, change arithmetic to favor the timer, or use the physics track's new motion as a speedup.
