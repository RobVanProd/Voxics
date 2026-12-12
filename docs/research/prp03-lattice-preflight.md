# Performance: can existing samples certify the patch decision?

**Detached only; not a live gate attempt.** [A1](prp03-front-live.md) shrank the impact solver burst but left crowded collision unchanged. Reusing a temporally stale result was [wrong 40,496 times in the crowded window](prp03-work-model.md); even conservative reuse would have to track movement and cells. Instead invalidate everything at the end of the **current direction of the current pair**. No cross-step cache.

[Table](../../reports/prp03/performance/lattice.hpp) · [Generator and exact replay](../../reports/prp03/performance/lattice.py) · [Independent sparse probes](../../reports/prp03/performance/lattice_holdout.py) · [Clock plan](../../reports/prp03/performance/lattice_clock.py)

## Different premise from the R9 alias

R9 already reuses exact final contact geometry when the source position and incidence match. It still performs an independent five-way initial search on each rectangle. Every center and corner has a source lattice index in the existing surface sample set. The affine corner arithmetic and sample transform can disagree by a few bits. **Do not reuse coordinates, values or slopes as solver data.** Instead compare conservative bounds. If a winner can be certified, reproduce its exact original transform and queries before descent. If it is already clamped and both downhill directions point strictly outwards, there is no descent to start. The final point, incidence, alias, projection, recovery, raw candidate list and contact reduction all follow R9.

The trial table holds 2,048 uint32 entries (8,192 B temporary per active direction; not a process RSS bound). Use equal voxel lengths, sizes in [2⁻¹⁶,2¹⁶], dimensions ≤16, source doubled lattice ≤2,048 entries, nearest binary64 at construction and use, bounded transform magnitudes and no fast math. Rank uses 2¹⁸ bins per voxel; six bits record signs of projections on the rotated edges. An unavailable or ambiguous input falls back to the complete original search. The scratch lives for one raw query; there are no revision or worker invalidations to schedule.

### Conditions to challenge before a live attempt

* **Value stability.** Both constructions are the same affine expression over real half-grid coordinates. With each quaternion component ≤1.001, source coordinates ≤16h and translations ≤64h, the guard must ensure displacement well below 2⁻²⁰ field cells. Require the sample to be farther than 2⁻²⁰ from every cell face; otherwise decline. The stencil is immutable, its eight node values are signed in [−64,64]. Strict rank separation (eight token units, allowing truncation and flags) must dominate the resulting trilinear-value error. Degenerate and saturated sample cases are not used for ranking.
* **Stationarity.** Require both signed directions above 2⁻¹⁵h. The mixed differences of the same stencil bound derivative error. A nonzero outward derivative must also prevent any change to the zero-gradient boundary counter. No gradient is used for the response itself. Never infer a stationary point on an ambiguous face.
* **Missing samples.** Only when the sole sample group was visited can an absent token mean the sample lies outside the target's expanded AABB. A visited but invalid token is an explicit veto. Field nodes are half a voxel apart, their quantization is one quarter voxel, and the extremal box planes are integer voxel faces. Outside a plane by k half-steps, node distance is at least 2k quantization units up to the 64 cap. Trilinear interpolation of this coordinate lower bound extends to points between nodes. The trial lower bound uses min(margin/h, 5) minus 2⁻¹⁰; only margins above 2⁻¹⁰h enable it. A missing token may only **lose**, never win. Challenge representability, shape creation/edits, omitted bricks and bounds before considering integration.

## Accounting before timing

The unchanged passive search checked each predicted winner and each clamped gradient sign against the original rotation path. The detached replacement matched the complete pinned R4B raw and reduced SDF witness stream, semantic counters and all reduced plane outputs. The independent raw and suppressed checks compare C++ output bytes against the earlier R7C archives (960 extra pair calls, 2,195 reductions, 139 capacity errors and 612 invalid outcomes per arm). Probe savings are not timings.

| Detached choice | Tick 34 probes avoided | Ticks 36–65 | Full trajectory |
|---|---:|---:|---:|
| Require all five samples | 80,014 | 2,828,344 | 6,246,366 |
| Admit outside lower bound of zero | 120,940 | 5,270,306 | 12,103,134 |
| R: margin lower bound, exact winning seed evaluation | 141,716 | 5,277,136 | 11,930,640 |
| L: same rank plus strict clamp signs | 188,794 | 6,921,162 | 15,559,832 |
| B: original number of field calls | 612,764 | 23,979,446 | 56,030,176 |

L avoided 28.86% of crowded probes. Whether this beats the 8 KiB scratch, rank comparisons and three orientation dot products is unknown. No claim about live speed or correctness beyond the checked cases.

## Frozen detached timing decision

Six complete blocks in order BLR, LRB, RBL, BRL, RLB, LBR. Each position twice; each pair's order balanced. One fresh process per arm and block under a continuous cooperative exclusive lock. B = original collision, L = margin and signs, R = margin and rank only. Compare sums of dynamic pair clocks over ticks 36–65 from serial prerecorded discovery. Exclude shape/tape setup and output checks, not any individual call or outlier. Require **median paired ratio ≤0.93, at least 5/6 crowded wins and a full-trajectory ratio ≤1** for a timing lead. Prefer the smaller crowded ratio if both qualify. Additional adversarial checks and a separate source freeze still required for any live trial. No predicted parallel timings.

From this exact source freeze with GCC 14 and the [pinned R4B pair tapes](prp02-cost.md#reproduce), in fresh output paths:

~~~sh
make -j2 research-front
r=reports/prp03/performance
t="$HIST/r5/export"
python3 "$r/lattice.py" build/ladder "$t" lower rank witness base zero compact screen
python3 "$r/lattice_holdout.py" build/ladder build/ladder-cases
python3 "$r/lattice_clock.py" build/ladder build/ladder-time --run "$t" --publish build/ladder-report
~~~
