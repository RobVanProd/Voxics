# PRP-02 R2E: all 73 frozen cold impacts, not just the peak

**The joint response cleared the sampled 25 mm check in all 73
projections** and kept the worst at 13.568902 mm. The three independent
full-turnover controls all ended lower. But the broader result is not
a universal improvement: 28 of the 73 ended with **more** overlap, by as
much as 3.342572 mm. These are isolated responses to recorded inputs,
not a full trajectory with the change enabled.

## What transferred

The [stock census](prp02-turnover.md) identified these cases without
reading future motion. Start with the same retained rows and solve
the component's velocity reaction as in the [R2D scalar-disk seed
test](prp02-impact-block.md), not just the four new points. Then use
the unchanged discovery and solver through the recorded tick end, or
the next tick end if the input was the last substep. Distances are the
maximum independent occupied overlap in the **projected bodies**,
not the whole 216-body world.

| Group | Events | Within 25 mm at end, stock → test | Worst end, stock → test (mm) | Increased |
|---|---:|---:|---:|---:|
| Previously loaded and all four closing | 4 | 3 → 4 | 26.870541 → 1.454222 | 0 |
| Previously loaded and only some closing | 14 | 14 → 14 | 10.226330 → 13.568902 | 6 |
| No previous positive load | 55 | 55 → 55 | 20.903544 → 9.666718 | 22 |
| **All** | **73** | **72 → 73** | **26.870541 → 13.568902** | **28** |

The four full turnover cases (tick.substep, then original IDs):

| Input | Stock end (mm) | Test end (mm) | Worst individual test sample (mm) |
|---|---:|---:|---:|
| 25.0, 4/40 | 0.831419 | 0.460260 | 0.467493 |
| 25.0, 14/50 | 1.018483 | 0.230340 | 0.231887 |
| 31.3, 107/143 | 2.520874 | 1.454222 | **5.041346** |
| 34.2, 137/173 | 26.870541 | 1.161331 | 2.230673 |

The third case transiently gets worse at the next substep despite the
better end. The last row's maximum is over the **five** bodies connected
from 34.2 through 34.3. Earlier R2D included an additional disjoint
neighboring column whose own maximum remained 7.845609 mm. Neither
number is a claim for an unobserved remainder of the pile.

## Controls and limits

* Capture a **new stock 216-body replay** with 12 ticks of extra taps.
  The entire original stdout must match the independently checked
  [census](prp02-turnover.md) byte-for-byte. Within each captured tick,
  Q must equal the next input; final Q must equal the recorded end pose.
* For verification choose the union of retained-constraint components
  over the **stock** observation horizon, excluding any path through
  the shared static plane. The tested reaction sees only the actual first
  substep component and its present inputs. Projected disjoint bodies
  keep their ordinary solve. Reconstruct the fixture's geometry in
  original order, including all skipped RNG draws. No changed body
  can interact with objects **outside** this projection; that requires
  a subsequent live test.
* On **all 73**, independently reconstruct the native four sweeps in
  Python, matching every velocity and impulse bit-for-bit, then require
  the ordinary C++ response, both position sweeps, cache and later
  recalculated discovery poses, velocities, feature IDs, gaps, normal
  and tangent impulses and local anchors to match the full recording
  exactly. The original four trigger points have zero warm reaction;
  no old nonzero impulse is suppressed. A cross-tick continuation uses
  the **final** reprojected gaps for cache admission. All timings, tick
  counters, sleep and hashes of modified continuations are out of scope.
* No large observer dump is committed. All 73 proximal solves converged
  (up to 39 outer stages, each with separate Newton work; 19 in the four
  above). No computed reaction was dropped. After four scalar-disk
  sweeps, largest component normal / tangent residuals were below
  1.5e−13 / 4.5e−13 m/s, cone error below 5.7e−14 N·s. No positive
  scene velocity-stage defect. The latter excludes subsequent positional
  work. No new >25 mm sample in the observation windows. The original
  static, tunneling, timing and sleep acceptance tests are still required.

**Decision:** the evidence supports a bounded, opt-in *component*
preconditioner for rapid loss of prior support across a whole closing
patch, not a blanket new solver. A native implementation must count its
work, verify the actual impulses independently, preserve the four solver
sweeps and retain the unchanged path when it cannot certify a solution.
Test the unmodified and candidate **entire** histories from tick zero,
including any new failures and resource cost.

## Reproduction

After [R2D](prp02-impact-block.md#reproduction) and [R2E census](prp02-turnover.md#checks):

```sh
d=build/peak; f=reports/gate1-columns; mkdir -p "$d/transfer"
python3 "$f/transfer_clone.py" trace > "$d/transfer/trace.cpp"
python3 "$f/transfer_clone.py" driver > "$d/transfer/driver.cpp"
c++ -I. -Iinclude -Itests -Isrc -O3 -DNDEBUG -std=c++20 -ffp-contract=off \
  "$d/transfer/trace.cpp" "$f/observe.cpp" "$d/libvoxics.a" -pthread -o "$d/transfer/tracer"
"$d/transfer/tracer" full 4 > "$d/transfer/full.trace" 2> "$d/transfer/full.taps"
cmp "$d/full.trace" "$d/transfer/full.trace"
c++ -I. -Iinclude -Itests -Isrc -I"$d/reaction" -I"$f" -O3 -DNDEBUG -std=c++20 \
  -ffp-contract=off "$d/forward_world.cpp" "$d/transfer/driver.cpp" \
  "$d/libvoxics.a" -pthread -o "$d/transfer/driver"
OPENBLAS_NUM_THREADS=1 python3 "$f/transfer_blocks.py" "$d" \
  --audit "$d/transfer/table.json" > "$d/transfer/summary.json"
sha256sum "$d/transfer/full.taps" "$d/transfer/table.json" "$d/transfer/summary.json"
```

The [summary](../../reports/prp02/transfer.json) SHA-256 is
`7817491a07df2f19fede140952b35e130d78f0c065f9eccd8545f832a078ba8e`.
It includes the raw tap hash, detailed table hash, original event IDs,
actual projected bodies and all individual sampled depths.
