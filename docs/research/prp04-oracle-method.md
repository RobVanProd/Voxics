# W3 detached oracle: audit and reproduction

[Design](prp04-oracle-screen.md) · [Builds, challenge outputs and pinned inputs](../../reports/prp04/work/program-ready.json) · [Accounting](../../reports/prp04/work/program-account.json) · [Source-only schedule format](../../reports/prp04/work/program.hpp)

## Why an 84% drop in probes is not an 84% drop in work

The baseline visits samples and runs an iterative search on exposed surface patches before testing the result for contact. Each search can involve many field probes. The oracle knows which inputs will reach the projected margin and the exact *source coordinates* for those inputs. It has no idea how to produce this information cheaply: it was recorded from the current answer, not predicted from the preceding state. The oracle **still evaluates** the field at the supplied source point, checks the projection and source normals, handles recovery, computes a new target point, builds the actual contact vector and reduces it with history.

| Window | A2 probes | X probes | Fewer | A2 source inputs | Beyond cutoff | Virtual copies | Direct X dispatches |
|---|---:|---:|---:|---:|---:|---:|---:|
| 34 | 512,431 | 79,079 | 84.57% | 88,466 | 13,471 | 21,478 | 53,517 |
| 36–65 | 19,569,918 | 3,237,252 | 83.46% | 3,331,165 | 535,469 | 816,844 | 1,978,852 |
| 1–360 | 45,606,916 | 7,432,470 | 83.70% | 7,768,315 | 1,240,811 | 1,903,030 | 4,624,474 |

The last three columns sum to the original source inputs. At 36–65, only 16.07% of all source inputs are outside the projected cutoff. Even granting free duplicate membership, **59.40%** still need a direct check under this schedule. Among original regular samples 82.83% reach that check. Of optimized patches, 85.10% either reach the check or make a known copy. The expensive-looking search is far from the only cost. Reducing probes and eliminating contact decisions are different goals.

## What the oracle knows

The schedule contains one entry per dynamic pair in original order. The magic and plan count take 16 bytes. Each plan has three 64-bit counts, one list for each direction in source order, then virtual copy instructions:

* 40 bytes per direct source entry: three binary64 material coordinates, the source feature ID and a packed mask/corner word. The direction is implicit in the list. This includes 342,787 actual speculative-normal and 27,466 actual penetrating-normal rejections. They are **not** injected as counters.
* 16 bytes per known alias: original insertion index, earlier source index and new name. The old feature has the smaller ID and therefore necessarily wins the exact-geometry tie. The real ordered vector is reconstructed when requested. No copy is mistaken for a new unique contact. The reducer still resolves any other duplicate geometry.
* No target-local coordinates, normals, distances, final retained selections or solver responses. The recorded source positions and masks, list membership and copy instructions are privileged future information. This is **not** a live algorithm.

An [independent Python stream parser](../../reports/prp04/work/program_validate.py) checks all alias references, bit identities, raw order as a subsequence of direct source requests, count closure against rejection diagnostics per pair and exact byte consumption. The [cross-check with W0](../../reports/prp04/work/program_account.py) verifies all four original independent profiles. The W0 diagnostic label `rejects` includes *successful* compatible exit recoveries; it is not the number of non-emissions. Subtracting 639 such additional events reconciles the full-run totals.

The generated schedule takes **216,683,544 bytes** on disk, SHA-256 `9c78746bdc446acaf1ccd43d4f4a2eb6ec6f57f875f4d88d447f3e5a18debcc6`. Payload and vector capacity in the preloaded reader are 219,195,704 accounted bytes, excluding allocator overhead; building the recorder's expandable vectors accounted for 304,101,784 bytes. This is storage for the **entire tape** to isolate query cost, not a claim about a live cache. X does not get that data or its generation for free in any practical design.

## Checks

The recorder and X each passed the raw witness tape including the built-in deliberate one-bit and one-ULP negatives, reduced order and the physical counters. A separate X replay without raw copies matched those reductions and every changed work count. Across the full run, the recorder visited 3,741,438 optimized patches; X visited zero searches. All 6,157,251 raw dynamic witnesses, 199,787 retained dynamic rows, 45,701 retained plane rows and both analytic and field semantics agree. The 324,364 plane candidates are counts, not raw witness exports. The [W1 challenges](prp04-receiver-result.md) were also rerun against A2, recorder and X after suppressing only the two search-work words in all three binary exports. Raw requested/suppressed, miss, eligibility transition, directed rounding, class ordering, tie, overflow, history and adverse fixtures match A2 on the pinned release toolchain. Programs for these challenges are generated afresh for each challenge; this does **not** measure transfer to a new input without an oracle.

## How to reproduce

The archived time and counter streams can be checked without native binaries or tapes. The native repeat needs the same GCC target/build identity, a separate fresh build directory, no competing timing work, and the [pinned historical tapes](prp02-cost.md#reproduce) in `TAPE`. Pin the A control as in W1. No script changes engine sources. The local variants and the large schedules stay under ignored build directories.

~~~sh
p=reports/prp04/work
python3 "$p/program_account.py" | cmp - "$p/program-account.json"
python3 "$p/program_score.py"
python3 "$p/program_crosscheck.py" | cmp - "$p/program-crosscheck.json"
python3 "$p/program_controls.py"
python3 "$p/program_checked_receipt.py"
python3 "$p/program_profile.py" verify "$p"

make -j3 research-atlas
python3 "$p/receiver.py" build/w1 A
python3 "$p/receiver_checks.py" build/w1 "$TAPE" A
python3 "$p/program.py" build/w3
python3 "$p/program_check.py" proof build/w3 "$TAPE"
python3 "$p/program_check.py" fixtures build/w3 build/w3-fix
python3 "$p/program_validate.py" build/w3 "$TAPE" > build/w3-independent.json
python3 "$p/program_clock.py" freeze build/w3 build/w1/A build/w3-fix build/w3-independent.json build/new-ready.json
python3 "$p/program_clock.py" measure build/w3 build/w1/A "$TAPE" build/new-ready.json build/new-clock
mkdir -p build/new-summary
python3 "$p/program_score.py" --raw build/new-clock --receipt build/new-ready.json --dst build/new-summary
python3 "$p/program_sanity.py" build/w3 build/w3-checked
python3 "$p/program_sanity.py" build/w3 build/w3-checked --test "$TAPE"
python3 "$p/program_profile.py" build build/new-profile --src build/w3
python3 "$p/program_profile.py" run build/new-profile --src build/w3 --tape "$TAPE"
python3 "$p/program_profile.py" verify build/new-profile
~~~
