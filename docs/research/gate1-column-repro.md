# Gate 1: two failures, two small replays

**Strict Gate 1 still fails.** At five seconds (tick 300), 210/216 sleep.
Only **25, 61, 97, 133, 169 and 205** remain active. Their six-high column
reproduces without the rest of the pile. The sole sampled dynamic SAT breach
of 25 mm is instead **137/173 at tick 34**, in a different column. Keeping
its neighbor matters. These are diagnostic subsets of the frozen
`infinite-plane-v2` run, not new qualification fixtures or performance data.

## Sleep: sustained motion up the column

All six interact with just the floor and each other in the reduced replay.
The following controls use the unmodified launch geometry, orientations,
materials, gravity, solver, four substeps and sleep policy.

| Selection | First persistent all-asleep tick | Peak sampled dynamic SAT |
|---|---:|---:|
| 25 alone | 86 | No dynamic pair |
| Same bottom five, omit 205 | 141 | 4.465 mm |
| All six, 25 through 205 | None through 360 | 6.690 mm |
| Six-high peer, 3 through 183 | 256 | 15.302 mm |

The lower five match exactly through tick 35 with or without 205. **All five
first differ at 36**, when the top pair first carries a positive cached normal
impulse. The stacks rooted at 25 and 3 are not identical initially, but their
first loaded links occur on the same ticks (20, 24, 28, 31, 34, 36). The first
difference in the number of dynamic pairs carrying a positive solver impulse
is tick 40: five vs three. Comparing each level's quiet/not-quiet flag from
bottom to top, the first differences are ticks **41, 53, 56, 58, 59 and 60**.
This is a comparison, not proof that the dip made the peer settle.

The failing column actually gets all six quiet first (60 vs 66), but only
205 resets its timer at 64. Another run from 116 through 132 ends at 133 with 205 again resetting
alone. The peer starts its uninterrupted quiet run at 232; at that point both
169 and 205 still violate quiet in the failing column. At 300 those two exceed
both speed limits. At 360 all six are instantaneously quiet but 205 has only
22 quiet ticks (0.3667 s) since 338, less than the required 0.4 s. See the
[archived predicate audit](cycle5-final-sleep-audit.md) for individual limits.

**Decision:** investigate coupled lateral sway before retuning floor contacts
or sleep. From tick 36 through 360 all five dynamic pairs carry positive
impulses every tick, all six links retain positive end-of-tick normal sums,
and there are no wakes. External impacts are not needed. This is not proof of
continuous contact between samples, or that the floor plays no role.

For ticks 240–360, horizontal RMS speed from bottom to top is
**3.43, 11.90, 21.37, 32.60, 46.53, 61.59 mm/s**. Horizontal motion accounts
for 99.32% of the top's summed squared speed. Predicting top velocity as one
rigid stack rotating with the bottom body gives 64.46% relative horizontal
RMS error. Starting with the same bottom velocity and summing
`mean(ω_i, ω_j) × (p_j − p_i)` across adjacent centers gives 8.00%. Neither
model is fit to the trace. This distinguishes distributed motion from a
single rigid floor rocker; it does **not** identify a defective constraint.
The useful next measurement is substep contact work and relative rotation
through the 116–133 quiet interval and its first reset, against the five-body
control. Do not force sleep or widen a tolerance.

## Overlap: preserve the neighboring column

Replay the lowest five levels of columns 23 and 29 for just 34 ticks. The
ten bodies reproduce **26.870541 mm** on 137/173 exactly. Remove column 23:
the retained five match through 30 and first change at **31**, the tick of
the 59/65 side contact in the ten-body case. At 34, the same pair 137/173 now
reaches **22.103457 mm**. The isolated column would mask the breach. Keep both
cases when tracing the contact history: the observation does not establish
that the side impulse itself was erroneous. SAT here measures occupied cubes
at sampled states, not swept geometry.

## Reproduce from the repository root

No production, CMake, benchmark or gate changes. C++20, GCC 14.2 and Python 3
standard library were used. The observer includes the fixture generator and
consumes all 216 RNG sequences even for omitted bodies. Output IDs are mapped
back to the original IDs. Run the small checks first:

```sh
cmake -S . -B build/columns -DCMAKE_BUILD_TYPE=Release
cmake --build build/columns --target voxics -j2
c++ -Iinclude -Itests -O3 -DNDEBUG -std=c++20 -Wall -Wextra -Wpedantic \
  -ffp-contract=off reports/gate1-columns/observe.cpp build/columns/libvoxics.a \
  -pthread -o build/columns/observe
python3 reports/gate1-columns/verify.py build/columns/observe
```

Exit 0 means the archived **failures** and controls were reproduced. The
six small cases check all state hashes across reset/replay and compare
whole traces between 1 and 4 workers. The verifier checks the original Cycle 5
and Cycle 6 logs, the full-run projection digests below and all 726 late
pose/timer and velocity/quiet observations against the archived compressed
trace. No new full run is required for that path.

For independent recertification only, capture one 216-body forward pass from
tick zero. No timing loop or extra replay is performed in this mode:

```sh
build/columns/observe full 4 > build/columns/full.trace
python3 reports/gate1-columns/verify.py build/columns/observe \
  --full-trace build/columns/full.trace
```

On the unchanged research engine at `cf1b7c5`, initial hash
`11370402964725632251` and all **360** world hashes, sleep counts, dynamic
impulse pair counts, wake counts, contact row counts, warm hits and sampled
SAT maxima/pairs matched the archived runs. The direct full vs reduced
comparison matched **2,160 body / 1,992 pair** rows for the failing column,
**2,160 / 1,994** for its peer and **340 / 78** for the ten-body impact.
Body rows include COM, quaternion, linear/angular velocity, mass, sleeping
flag and timer. Pair rows aggregate the final substep cache by original
IDs: count, normal scalar sum and tangent vector sum, **not** accumulated
impulse across all substeps. The reduced worlds do not have the full world's
hash. The frozen projection SHA-256 values in the verifier cover these
selected rows, not the unobserved parts of state. A future physical change
may intentionally break equivalence: compare raw traces with the original
before evaluating the unchanged full gate. Never replace the archive to
turn an observed difference into a pass.
