# R9.1 | qualification preconditions

The fixed-work policy passed the preconditions for a **measurement**,
not a Gate 1 promotion. This is the [frozen third revision](prp02-fixed-work.md)
(publication `6aa202c8777f2fedb564a7b5d3f332d547d679c2`, tree
`06dd54159b7c5a9223cb1388a609adfa504103cf`).
[Checksummed receipt](../../reports/prp02/r9-prereq.json).
The new code in this checkpoint is test-only.

## Controls

* **Ordinary, fixed and forced fixed**: 55 Release CTests and ten
  assessment-contract checks per suite. CTest wall times 80.66,
  79.69 and 81.41 seconds respectively (concurrent, not benchmarks).
  `make test` and the separate execution-policy check returned zero;
  four good and 52 wrong-policy or malformed observer cases.
* **Coverage is not activation.** In a disposable source copy we forced
  the R4B physics flags on legacy World tests, with no input, tolerance
  or assertion changes. The explicit paired contact-block test retains
  its own flags. The adapter aborts if the wrong build is linked.
  156,743 World calls were recorded, including 48,992 floor-opt-in
  and 762 no-sleep. Four accepted impact trials, 32 seeded rows,
  **no slow-load trials** in these legacy counters. The legacy suite
  alone cannot establish slow-load correctness. The long column and
  six-piece controls cover that path.
* **Six-cube prerequisite:** every body-output byte, non-memory
  non-timing tick value and all 360 state hashes match the R7H
  baseline for each physical config. All six persist asleep from
  tick 112 in stock and 98 in R4B. Peak SAT 7.340305 mm, floor
  4.421018 mm, warm 7,337/7,998 and 6,054/6,654 respectively.
  Exact reset and all 360 replay matches. The fixed policy reported
  13,888 history bytes and 0 or 3,648 velocity bytes (internal
  capacity counters, not a total footprint).
* **Reduced controls:** both builds reproduce the archived R4B
  state projections, first activation, physical observations and
  solver totals on all six cases with one and four workers. The
  no-neighbor and short support controls preserve the expected
  absence of intervention.
* **Repeated rubble:** direct stock and R4B replays with original
  checks, two builds, three layouts, one/four workers, reset,
  1,000 ticks each. All four collections match their corresponding
  archived raw trace digests. On the second hit the lower and upper
  pieces moved 55.4 and 564.4 mm and rested again from tick 744.
  Both missing trajectories left earlier rubble unmoved. No contact
  seed activated; this is a real transfer control, not evidence
  that the block solver drove that movement.
* **Safety:** twelve focused fixed ASan/UBSan CTests passed in 77.42 s,
  including floor translations, slabs, native debris, overflow, and
  repeat hits. Additionally, the four-worker R4B peak, stack and
  peer runs under ASan/UBSan and, separately, TSan matched all
  Release trace bytes and produced no sanitizer diagnostic (43.75 s
  total including compilation). This does not prove absence of races
  or exercise every input. GCC's inlined sort warning also appeared
  with the bounded small floor trials; the original storage, checked
  access, and trial cardinality are unchanged. No warning suppression
  and no claim that a clean sanitizer run proves a compile-time bound.

## Reproduce

From a clean branch tree with GCC 14.2, Python and CMake/CTest 4.5.1,
use another clean checkout at the earlier published commit, no
pre-existing build directory in either. The driver builds fresh
libraries and uses the repository's ordinary Make targets,
correctness script and column runners. It only reads the R4B
[prerequisite receipt](../../reports/prp02/r4b-prereq.json) for
the cross-generation oracle, not for the new measurements.

~~~sh
git worktree add --detach ../voxics-pre8 530ae797759b47872b5cb9b6b9953b3d67354b69
bash reports/gate1-columns/fixed_prereq.sh ../voxics-pre8
python3 reports/gate1-columns/fixed_prereq.py report build/r9
~~~

The driver is the consolidated replay of commands used separately;
the verification command was rerun on the saved artifacts. Log,
time, source-commit and binary checksums describe this cloud build,
not expected bit-identical wall clocks in another build. Local source
IDs in the observer manifests can differ from the equivalent published
commit because the publisher verifies the identical tree. Tested
World and header SHA-256 are in the receipt. No full 216-body
performance or qualification inference from these controls.
