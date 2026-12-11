# Release integration evidence

The provisional 216-body physical floor passed with the option off and on
at both one and four workers: all 360 hashes match the frozen archive and
all runs reset/replay exactly. All have 210 sleeping bodies at both five and
six seconds, exactly the stock independent SAT (26.870541 mm) and floor peak
(6.022347 mm), and 435,155 warm matches out of 471,118 solver rows. There were
zero opt-in admissions, trial solves, or overflows in the wide corpus. The
strict historical gate remains failed.

All 48 components passed. The 20-case translation matrix has maximum rebased
component drift of 2.309e-13 over the full trace and peak overlap of 0.105701 mm.
Both large slabs still reach sleep at tick 371, with the compact control
unchanged. Impact test columns: workers, layout (0 hit, 1 miss, 2 separating
hit), epoch exit tick, first positive impulse, re-entry tick, replay-comparison
count. Zero means no such event. Each outcome is exact across workers and
includes independent reset/replay. The default and opt-in hashes are not
expected to match when an epoch actually changes the physics.

The isolated timing fixture alternates opt-out and opt-in on the identical
pre-event snapshot. The 180 measured samples per configuration give a median
of 26.3 µs off versus 36.5 µs on at one worker, and 26.8 versus 36.9 at four,
where five candidate solves lead to one admission. Setup and reset are
outside the timed step. These are local timings under shared-host contention,
not a gameplay cost guarantee or a wall-clock acceptance limit.

The wide timings in the JSON are representative single measurements per
configuration, subject to shared-host interference. They must not be treated
as a speedup or proof of an overhead ceiling. Candidate review should compare
multiple clean passes on the intended hardware before promoting the option.
