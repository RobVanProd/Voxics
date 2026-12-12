# R6H • The pieces that stay awake are touching across columns

Both [R6F](prp02-transfer-seeds.md) sleep misses have **one connected
group of 18 moving bodies** at tick 300. R4B's load calculation works
on an unbranched, closed, supported chain with at most 24 contact
rows. The newly observed groups are joined **sideways**, often by
points carrying a real reaction. They skip that calculation and use
the ordinary response; they do not consist of three independent
applications that fail to converge.

That is a coverage finding, **not** proof the motion is fake or that
the seed should be applied. In particular, i=7 body 187 moves almost
40 cm in two seconds and is still moving at 0.639 m/s. It should
**not** be put to sleep. The next physical question is whether earlier
motion is sustained by the approximation, lack of static support
or an actual instability.

## How often is the new solve even available?

One exposure is one awake body in one substep. If 18 bodies are
connected by more than 24 rows, all 18 exposures are classified as
over the row budget. That is an **eligibility** exclusion, not a
capacity exception or an attempted solve. The topology can also
be wrong. The final quiet test instead uses the end-of-tick links.

| R4B seed index, ticks | Over 24 rows / exposures | Load seed accepted | Side pairs with positive response / present | Ticks with ≥1 quiet veto |
|---|---:|---:|---:|---:|
| 4, 241–300 | 4,038 / 4,320 | 282 | 278 / 433 | 42/60 |
| 4, 301–360 | 4,752 / 4,752 | 0 | 449 / 552 | 24/60 |
| 7, 241–300 | 4,152 / 4,152 | 0 | 432 / 540 | 60/60 |
| 7, 301–360 | 4,320 / 4,320 | 0 | 457 / 624 | 60/60 |
| 1, 241–360 | 0 / 0 | 0 | 0 / 0 | 0/120 |

Side pairs connect different initial columns, counted once per
substep. i=1 is a **sleep** control, not a physical pass: it missed
[overlap](prp02-transfer-coverage.md) but was asleep from tick 195.
In 141–240 its accepted load-seed body/substeps number 2,766 and
it has no cross-column patch. A component larger than six bodies
is not evidence that the static floor joins disconnected groups.

At 241–300, i=4 has 134 failed quiet body/ticks: 101 linear-speed,
40 angular-speed and 16 angular-correction vetoes, overlapping. No
penetration, envelope or support vetoes there. i=7 has 594 failed
body/ticks, including 233 end-depth and 234 discovery-depth vetoes.
The last second is worse in i=7: 954 failed body/ticks and peak speed
0.797 m/s, **above** stock's 0.141 m/s for the same seed and window.
That adverse result matters despite more pieces sleeping. i=4 goes
the other way: 0.077 vs 1.215 m/s. The magnitude and identity of the
moving pieces differ. These comparisons cannot assign fault to a
particular impulse.

## What wakes the next six?

* i=4: at 343.0 a retained row between 207 and 213 with **+5.397 mm**
  gap connects a moving group to column 33. All six of that column
  wake. Immediate normal impulse **zero**. The same pair first returns
  a positive normal sum at 348.0 (10.045 N·s). This wake is **after**
  the sleep deadline, not why 18 bodies missed it. Tick 360 has 24
  still awake; the minimum quiet time in that group is 0.05 s.
* i=7: at 248.0 pair 145/151 wakes column 1 at **+5.604 mm** and zero
  immediate normal impulse. Positive normal sum first appears at
  251.2 (8.189 N·s). The system admits contacts over a predicted
  travel envelope, not just the 5 mm cache margin.

Suppressing a wake because its **first** impulse is zero would not
be a safe conclusion. There is no modification of sleep, wake,
thresholds, solver, geometry, or the reference.

## Reproduce and challenge

Use the [R6F](prp02-transfer-seeds.md) raw gate captures under
`build/r6f` and the same Make objects. The [tap](../../reports/gate1-columns/transfer_rest.py)
inserts logging in generated copies only. Four-worker full runs match
their respective uninstrumented eight-worker references at initial
hash and all 360 tick-end hashes plus counts, SAT depths and pairs.
The [check](../../reports/gate1-columns/transfer_groups.py) reconstructs
disjoint components from ordered patches separately from terminal
links, validates every trial and acceptance total, recomputes each
quiet vote, timer and sleep transition for ticks 141–360, and requires
wakes to connect to an awake body. No timing inference.

```sh
d=build/r6h; f=reports/gate1-columns
python3 "$f/transfer_rest.py" "$d"
python3 "$f/transfer_groups.py" "$d" >"$d/summary.json"
sha256sum "$d/summary.json"
```

[Receipt](../../reports/prp02/r6h-groups.json)
`3c414ea3faa43b1bff879de6aeac6f6ad73177816f5d3f520fd91869dbda8563`.
