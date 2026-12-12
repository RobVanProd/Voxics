# R7F: can two islands share a floor and an executor safely?

[Challenge](../../reports/gate1-columns/ownership.cpp) ·
[Build](../../reports/gate1-columns/ownership.py) ·
[Receipt](../../reports/prp02/r7f-ownership.json)

**The detached hybrid matches the serial reference on this corpus.**
Shuffle the IDs of 38 endpoints. Four chains of lengths 2/4/5/6
share one static anchor. Add a closing patch with varied history,
sometimes an oversize connected group, two ordinary islands with
independent inertia and orientation, another static anchor and a
sleeping bystander. Vary friction, contact count, step and sweeps
only in these algebra tests. They are not different gate parameters.
Rows are synthetic solver inputs, not actual discovered contacts.

Use [native R4B](prp02-r4b.md) initialization, map and original serial
velocity sweeps as the reference. Compare [R5F hybrid](prp02-fusion.md)
with ordered history at 1/2/4/8 requested workers, twice each. Require
bitwise identity of the seeded and final reactions (including slip
mode), all six velocity words per endpoint and all 13 physical solver
counters. Mutate one bit apiece in velocity, seed, final and counts
on each generated plan. Reject invalid normal and singular friction
mass systems, then run another valid job on the same executor. Finally
submit 128 distinct checks each from two clients sharing one pool.

* 512 shuffled plans, 62,210 rows, 1,556 accepted load and 273
  accepted impact proposals, 28,868 seeded rows, 68 capacity
  refusals. These are per-input reference counts, not multiplied by
  every replay.
* 4,096 hybrid comparisons plus 256 extra shared-pool cases. All
  2,048 mutation checks and 16 mass-guard probes passed, as did
  recovery and empty input.
* Same counts and no reported failure in Release, ASan + UBSan
  (leak detection disabled), and a separate ThreadSanitizer run.
  This is not proof of race freedom. It does not check the full
  World, concurrent edits to the same World or multiple simultaneous
  invalid components. The shared pool can serialize submissions.

~~~sh
set -eu
f=reports/gate1-columns/ownership.py; d=build/r7f
ASAN_OPTIONS=detect_leaks=0 python3 "$f" build "$d"
python3 "$f" threads "$d"
python3 "$f" report "$d" > "$d/ownership.json"
~~~

Use the original R4B World source before the final freeze. The
ThreadSanitizer command is separate so a runtime that does not
support it does not hide the other results. The full report
requires all three matching receipts.
