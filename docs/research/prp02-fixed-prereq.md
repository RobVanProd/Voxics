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

The original driver commands ran separately. The fresh-build
verification is below. Log,
time, source-commit and binary checksums describe this cloud build,
not expected bit-identical wall clocks in another build. Local source
IDs in the observer manifests can differ from the equivalent published
commit because the publisher verifies the identical tree. Tested
World and header SHA-256 are in the receipt. No full 216-body
performance or qualification inference from these controls.

## Clean-checkout replay

A second local clone at published tree
`bc9623d1fd779fad9559bfc029319881dde3c17a`, plus a fresh worktree
of the pre-native reference, ran the consolidated prerequisite driver
on this same machine. This tests source reproducibility, not hardware or
compiler portability. It is a rebuild, not just another pass over the
same logs. The replay initially needed an empty `build/` parent made by
hand. The driver now creates that parent and still refuses a stale
`build/r9`. No engine or test criterion changed.

* Same three sets of 55 CTests plus ten assessments, including the
  forced-policy challenge. CTest wall 84.44, 83.32 and 80.07 s. Same
  twelve sanitized controls in 79.35 s. The three ASan/UBSan and TSan
  observations each again matched the corresponding Release bytes.
* Both column trajectories and their direct body CSV digests, the
  rubble observations, reduced controls and measured policy activation
  totals all match. All three Make gate executables match the original
  binary SHA-256s. Second prerequisite receipt
  `e81fd9ff5759e8f9524db36b13739f815a503aa5ebb7e0b034e60e468842e125`.
  A different compiler, source root or build may not reproduce binary
  hashes. The full timing matrix was **not** repeated on this clone.

To compare another same-toolchain rebuild to the original performance
inputs, start from the repository root after the consolidated driver
has succeeded. Supply the two tested checkouts as arguments:

~~~sh
python3 - . ../voxics-pre8 <<'PY'
from hashlib import sha256
import json
from pathlib import Path
import sys

base=Path(sys.argv[1])
old=Path(sys.argv[2])
inputs=Path("reports/prp02")
def read(p):return json.loads(p.read_text())
def digest(p):return sha256(p.read_bytes()).hexdigest()
def deterministic(r):
    r["suites"].pop("digests")  # logs contain times
    for group in r["columns"].values():
        for name,data in group.items():
            data.pop("tick_csv_sha256")  # times
            if name!="old":data.pop("source")  # documentation commits
    return r
if deterministic(read(base/"build/r9/proof.json"))!=deterministic(read(inputs/"r9-prereq.json")):
    raise SystemExit("control mismatch")
binaries=dict(B=digest(old/"build/gate1_bench"),O=digest(base/"build/gate1_bench"),
              F=digest(base/"build/fixed-work/gate1_bench"))
if binaries!=read(inputs/"r9-matrix.json")["definition"]["binaries"]:
    raise SystemExit("different Make binaries")
print("controls and all three binaries match")
PY
~~~
