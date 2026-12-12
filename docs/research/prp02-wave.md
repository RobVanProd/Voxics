# R5S: model useful lanes before choosing an instruction set

R5J's four-corner vector path was not a convincing improvement
at eight workers. That packet only evaluates the four initial
corners. Can we instead put independent **patches** side by side,
and keep the lanes busy for the expensive adaptive steps?

[Counter](../../reports/gate1-columns/wave_census.hpp)
· [Builder/checker](../../reports/gate1-columns/wave_profile.py)
· [Clock records and histograms](../../reports/prp02/r5s-wave.json)

## Probe and mask census

Start with the generic R5L lookup. Record every trial count and
accepted step in each of eight iterations, without modifying its
order or outcome. Group contiguous patches within a single
direction of a body pair. No inter-pair mixing or packing across
the two directions. Include partially filled last groups. For
lockstep, each batch runs as many backtracks as its slowest lane
**in that iteration**, then one derivative computation if any lane
accepted. The regrouping model compacts at every step and backtrack,
including before the accepted derivative; its costs for rebuilding
lane state and restoring the original contact order are *zero*
in the model, not in an implementation. Count scalar and full
probes as one lane each regardless of arithmetic cost. Modelled
utilization is not a time forecast.

There were 103,032 directional evaluations with at most 44 searched
patches and 74 in-box ordinary samples each. Of 3,741,438 searched
patches, **2,373,692 needed no line trial**, yet 1,214,504 accepted
all eight moves. This bimodality explains the poor lockstep model.
All 56,030,176 probes reconcile by stage, including 2,807,996
projection probes. Raw and selected contacts, ordering and counter
totals matched. Removing a single modelled lane from a batch count
failed the checker as required.

| Stage | Used probes | Lock 4 | Lock 8 | Regroup 4 | Regroup 8 |
|:--|--:|--:|--:|--:|--:|
| Fixed samples | 4,026,877 | 96.5% | 92.1% | 96.5% | 92.1% |
| Five starts + one slope | 22,448,628 | 96.6% | 91.9% | 96.6% | 91.9% |
| Trial points | 14,443,260 | 39.1% | 26.0% | 68.2% | 45.6% |
| Accepted slopes | 10,465,007 | 46.5% | 35.9% | 89.7% | 79.2% |
| Remaining final evaluations | 1,838,408 | 47.5% | 45.1% | 92.4% | 83.5% |

Final lockstep conservatively reserves every lane of the initial
group, including aliases. The search (start plus trials plus
accepted slopes) occupies 57.3% at width four, 43.3% at eight;
ideal stage repacking gives 84.5% and 68.3%. Descent alone is
41.9%/29.4% and 75.9%/55.4% respectively. Although the initial
corner stage has high nominal occupancy, prior evidence does not
justify choosing that stage alone.

### A proposed shortcut fails its own guard

704,274 ordinary and 536,537 nonalias final inputs were nonnegative
and beyond the distance margin. But comparing only the unnormalized
positive field scalar with the margin would also discard **12,885
ordinary and 12,075 final queries** still within the normalized
distance test. Some can fail a later condition; this does not count
changed final solver rows. Never substitute that scalar test.
6,730,455 line trials and 10,611,863 initial evaluations fell in
axial-affine cells. Mathematical affinity is not bitwise permission
to replace the eight ordered contributions with one subtraction.

## Reproduction

With the [R5L lookup](prp02-exit.md) binary and R5A tapes:

```bash
set -eu
f=reports/gate1-columns; d=build/r5s
python3 "$f/wave_profile.py" build "$d"
for m in census sections inside; do
    "$d/$m/run" build/r5/export raw >"$d/$m/raw.out"
done
python3 "$f/wave_profile.py" check "$d"
python3 "$f/wave_profile.py" measure "$d"
python3 "$f/wave_profile.py" summary "$d" >"$d/results.json"
```

## Section timings and decision

Recorded dynamic SDF seconds across two serial forward/reverse
passes. Analytic planes, reconstruction, input/output and comparisons
excluded. Exit time is nested in ordinary and patch work. Instrumented
versus uninstrumented differences also include code-layout effects.

| Timers | Total | Ordinary | Patches | Reduction | Of which exits |
|:--|--:|--:|--:|--:|--:|
| Only outer | 3.777 / 3.805 | | | | |
| Sections | 4.000 / 3.984 | 1.186 / 1.192 | 1.950 / 1.947 | .827 / .812 | |
| Sections + exits | 3.958 / 3.863 | 1.213 / 1.177 | 1.918 / 1.872 | .796 / .783 | .629 / .618 |

Both fixed sample and patch stages justify a targeted test. Before
charging a per-iteration regrouping overhead, try putting one
sample's **value and derivatives** into the four lanes. This keeps
the per-patch branch sequence intact, with no inter-lane divergence.
An accepted search slope only uses three of those four outputs; its
value has already been computed. Only a real elapsed-time, exact
multi-worker comparison can justify an extra ISA requirement.
