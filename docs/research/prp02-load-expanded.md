# R6K • Would every discarded point have fixed the transfer failures?

**No.** Grant every closed witness in the same discovery, without
contact caps, in an offline upper-bound problem. This rescues
**two of the 30** [gravity support exclusions](prp02-load-cones.md)
and **none** of the 124 one-step arrest exclusions. It doesn't make
the side connections dispensable: all 69 earlier gravity exclusions
in the no-side control remain excluded with every available closed
vertical-stack and floor point. No solver receives the augmented set.

| Test | Extra seed 4 | Extra seed 7 | Control 1 |
| --- | ---: | ---: | ---: |
| Active phases | 56 | 56 | 20 |
| Gravity feasible, reduced → raw | 55 → 56 | 39 → 40 | 8 → 8 |
| Same, without side links | 55 → 55 | 0 → 0 | 8 → 8 |
| Current-velocity one-step arrest | 0 → 0 | 0 → 0 | 8 → 8 |

The exceptions are 4 at 160.0 and 7 at 248.2. Both gain a gravity
solution only when lateral contacts are allowed. In contrast, the late
motion of 7 at 343 and 360 is still beyond static support **on these
closed samples** even with the cap removed. No conclusion about all
possible geometric contacts, future frames or optimum trajectories
follows. Unsupported phases can occur on a normal path to rest, as
in control 1. A promise that keeping more samples will solve the
sleep problem is not supported by these data.

## Reconciliation and checks

* [Serial capture](../../reports/gate1-columns/load_raw.py) makes a
  copy before the plane reducer and uses the existing raw-output
  option on dynamic pairs, with unchanged eligibility and travel.
  Compare all 360 physical records of each trajectory byte for byte
  with the [4-worker capture](prp02-load-cones.md), omitting only
  job telemetry. Confirm every closed retained point in the tracked
  groups by exact endpoints, feature, signed distance, normal and
  both rotated COM arms: 8,417/8,417 present.
* [Expansion check](../../reports/gate1-columns/load_expand.py)
  finds 178,367 closed points, 125,353 after exact geometry aliases
  are collapsed. Cones at identical points are closed under addition;
  aliases cannot create an independent degree of freedom in this
  bound. The original weak inequalities and friction disks remain.
  A deliberately deleted point fails identity. A two-foot reaction
  becomes possible when an omitted opposite foot is restored, not
  with both feet on the same side.
* [Receipt](../../reports/prp02/r6k-expanded.json) uses `=` when an
  original R6J constructive witness already suffices by inclusion.
  Re-solve every remaining problem, directly checking every certificate
  as in R6J. Worst new primal error is 1.71e−13, smallest checked
  separating slack above 1.07e−4. No optimizer status used alone.

Reproduce beside `build/r6j` on the R4B Make objects, with the same
Python environment:

```sh
f=reports/gate1-columns
python3 "$f/load_raw.py" build/r6k
OPENBLAS_NUM_THREADS=1 python3 "$f/load_expand.py" build/r6k >build/r6k/expand.json
cmp build/r6k/expand.json reports/prp02/r6k-expanded.json
```
