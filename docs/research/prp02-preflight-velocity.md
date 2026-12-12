# R8C: reuse the geometry, not the relative velocity

[Native sweep](../../src/research/fixed/velocity.hpp) ·
[Dispatch](../../src/research/contact_dispatch.hpp) ·
[Harness](../../reports/gate1-columns/preflight_velocity.py) ·
[Receipt](../../reports/prp02/r8c-velocity.json)

**Detached comparison.** The new implementation does not run a World
step here. The reference solver, endpoint operations and initializer
come from a separate checkout of the R4B source, not the rewritten
initializer. Calls start from a captured input or a generated plan.
Outputs never become the next sample's inputs.

## Why order should survive

The warm start and each of the four sweeps keep the original row order
within a component. Disconnected dynamic components share only read-only
static endpoints. A multiworker task reads the initial motion during its
proposal and updates a private subset of staged velocities. One worker
uses the existing direct endpoints. No operation changes the poses or
inertias during this interval, so reuse the lever arms, normal mass,
tangent frame and friction matrix computed on first use. Recompute the
relative velocity after each normal impulse and the friction bound from
the new normal impulse. Position correction is a separate, later phase.

The ordinary initializer still builds jobs only for eligible groups.
The fixed multithreaded path makes a job even for groups that need no
proposal, since these need sweeps too. Count these batches separately
from physical counters when comparing implementations. Select the
earliest **row** in case of multiple invalid effective masses. No
guarantee of whole-step rollback is implied by the error-order test.

## Results

* 512 ownership plans, 62,210 rows, 1,556 load and 273 impact proposals
  accepted. The comparator rejected 2,048 deliberate mutations.
  Repeated at 1/2/4/8 workers, including shared-executor checks.
* 1,024 malformed plans, zero disagreements at each count. This includes
  904 late invalid masses and 556 first errors in the tangent guard;
  all four counts also passed the 34 executor-reuse checks apiece.
* Original tape, 1,440 substeps and 231,400 rows **per path and worker
  count**. Both the ordinary dispatch + old sweeps and the fixed path
  matched all recorded seed and solved reactions, endpoint velocities
  and physical counters. All 1,452 one-bit corruptions to reference
  words were detected in each comparison. This also checks a lower
  bound on live coefficient and motion array capacity, not allocator
  or stack usage.
* GCC 14 Release, AddressSanitizer + UBSan (leak checking off) and
  ThreadSanitizer agreed. The receipt hashes program stdout separately
  from local executable hashes, which can include source paths.

## Reproduce

In a separate checkout of `530ae797759b47872b5cb9b6b9953b3d67354b69`
run [the tape recovery script](../../reports/gate1-columns/recover_join.sh).
Set P to the absolute path of that checkout. In this revision:

~~~sh
set -eu
d=build/r8/c1
f=reports/gate1-columns/preflight_velocity.py
python3 "$f" prepare "$d" --previous "$P"
for m in release checked threads; do
  ASAN_OPTIONS=detect_leaks=0 python3 "$f" "$m" "$d" --tape "$P/build/r5p/export/velocity.bin"
done
python3 "$f" report "$d"
~~~

The recorded run used copies under build/r8/previous and build/r5p/export,
with three modes built concurrently. No elapsed physics or end-to-end
performance claim follows from this check.
