# R5N: removing copies without dropping a feature family

The [ablation](prp02-roles.md) ruled out the two obvious shortcuts.
But the R5B sample lookup can already prove that some patch results
are just a later copy of a known admitted contact. Can we avoid the
copy when the caller did not request the raw list?

## Rule

Only after equality of the source coordinates in binary64 (including
zero signs), reverse orientation and incident-normal mask, and
only for a stored sample that did not take the special exit recovery,
form the prospective patch feature ID. Require the stored witness to
have a **strictly smaller** feature ID. Then the earlier row already
in the same pool has identical geometry, and wins the reducer's
geometrical alias rule before any tie-break. All earlier occurrences
and nonidentical candidates retain their order. The classifier, area
tests, warm hints and history matching still operate on the entire
unique set. This does not delete a tolerance-based corner bin.

Raw outputs continue to include *every* candidate. The no-raw path
counts suppressed aliases as logical candidates, then adds them
to the duplicate count **inside the reducer, after validation**.
This matters for bad historical inputs: an exception before alias
detection must not pretend that it already processed a duplicate.
The public reducer still uses zero known duplicates.

[Helper](../../reports/gate1-columns/compact_alias.hpp) ·
[Controls](../../reports/gate1-columns/alias_guard.cpp) ·
[Timings](../../reports/prp02/r5n-alias.json)

## Measurements

Counts in a separate instrumented process, with no raw-output
request, are 4,254,221 materialized from 6,157,251 logical candidates.
1,903,030 writes to the raw vector avoided across 49,995 dynamic
calls, up to 54 per call. 1,630 calls move from above 64 to ≤64
entries and 20,774 from above 128 to ≤128. This does **not** imply a
proportional speedup. Search, the complete sample witness response
and all nonalias evaluations still take place. The additional
128-entry reserve control carries the same code except for reserving
64 more contacts initially per active raw vector.

Compare every raw and reduced dynamic contact, all plane outputs,
semantic counters and no-raw results. The held-out challenges
match all four builds with 139 explicit capacity errors, 612
invalid outcomes and the same signatures:

* Original: `f1697289cca35fabc109d66d1dda78e95b124d1dc1c1f7fe909f20e08495b6c3`
* No raw output requested during collision: `aff3fb1ac22bcc7699e69b66631fe4d5453c09972f0a1176266436443555f4cf`.
  Independent standalone reduction cases remain in this stream.

## Reproduce

From the [R5L](prp02-exit.md) lookup and R5A tapes, in a fresh directory:

```bash
set -eu
d=build/r5n; f=reports/gate1-columns; src=build/r5l2/lookup
mkdir -p "$d/base"
cp "$src"/{run,collision.cpp,manifold.cpp,collision.o,manifold.o,raw.out} "$d/base/"
prepare() {
    m=$1; shift
    python3 "$f/alias_variants.py" build "$d/base" "$d/$m" "$@"
    "$d/$m/run" build/r5/export raw >"$d/$m/raw.out"
}
prepare reserve reserve
prepare suppress suppress
prepare both suppress reserve
modes='base reserve suppress both'
python3 "$f/pair_transfer.py" "$d" $modes
python3 "$f/alias_variants.py" transfer "$d" $modes
c++ -O3 -ffp-contract=off -DNDEBUG -std=c++20 -Wall -Wextra -Wpedantic -Iinclude \
    "$f/alias_guard.cpp" "$d/suppress/manifold.o" -o "$d/guard"
"$d/guard"
python3 "$f/alias_variants.py" census "$d"
python3 "$f/pair_matrix.py" measure "$d" build/r5/export $modes --repeat 6
python3 "$f/pair_matrix.py" summary "$d" build/r5/export $modes --repeat 6 >"$d/results.json"
```

## Decision

Six forward/reverse single-worker runs per mode. Compare paired SDF
seconds only; analytic floor, input decoding and shape setup excluded.
Compute ratios per pair *before* taking the median, so they need not
equal the ratio of the two overall medians.

| Mode | SDF seconds (median) | Paired median ratio | Wins |
|:--|--:|--:|--:|
| R5L lookup | 3.743 | 1 | — |
| Reserve 128 only | 3.699 | .9913 | 4/6 |
| Suppress later aliases | 3.667 | .9922 | 3/6 |
| Both | 3.883 | 1.0399 | 2/6 |

**Reject all three.** None cleared both 2% and five wins. The
combined implementation lost by as much as 9.5% on one pair.
Removing roughly a third of candidate writes was real work avoided
but added a new branch and feature/validation bookkeeping. There
is no evidence here to carry that complexity into a live build.
This test never executed an altered response in World.
