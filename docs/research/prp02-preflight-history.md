# R8B: reset the view, not the contact history

[Native helper](../../src/research/fixed/tick_history.hpp) ·
[Test](../../tests/test_fixed_history.cpp)

This is a header-only preflight. The World has not yet been switched,
and no changed trajectory has been stepped. A history object lives
for one outer tick. In the ordinary policy it owns the original map
copy and set; in the alternative it owns an ordered vector and reuses
the current query list. This does **not** change the persistent
snapshot representation.

* Scan sorted pair keys and the old full-key vector together. Record a
  half-open range over **all** revisions for each query. The caller's
  existing revision guards still select legal hints and matches.
  Query and hydration must share the same index and key. Finish reading
  before moving any pair list or replacing a single old slot.
* Move the sorted query list into the membership test at finish.
  A queried pair counts even if its manifold is empty. The survivor
  predicate must still check revisions, static/sleep state and absence
  from that list.
* Merge carried keys with fresh sorted rows in full-key order. Fresh
  rows beyond margin do not enter the cache; equality is in. Observe
  **all** rows in order until a failure, including noncached rows.
  Mismatched query indices, nonascending link lists, duplicate or
  descending cache features fail explicitly. A failing merge does
  not replace the prior slots; this is not transactionality for the
  observer or the rest of the World.
* Count actual simultaneous **capacity** of old and next slot arrays
  plus query storage. During lookup count old slots, prior and current
  query allocations and index spans. Take the greater of these peaks;
  this diagnostics field is zero for the ordinary policy, not a claim
  that map/set storage is free.

## Differential test

One independently computed old-style two-pass map result for each
transition. 1,024 seeds × eight changing sleep, active-pair, revision
and margin configurations; compare both policies against the oracle
before and after each transition, preserving the words of both signs
of zero and every vector component. The same cache is reused for all
eight transitions per seed. Count each transition once.

| Check | Count |
|:--|--:|
| Pair lookups / old rows examined | 223,548 / 200,098 |
| Empty ranges | 159,239 |
| Old rows dropped for revision / query | 118,793 / 153,241 |
| Rows carried from sleeping pairs | 65,419 |
| New rows exactly at margin / one ULP outside | 157,867 / 157,693 |
| Injected contract failures detected | 7 / 7 |

Release, ASan + UBSan without leak checking, and the libstdc++ debug
iterator build agreed. Stdout SHA-256 in all three:
`09a5ff48aa7dd9f670bf935c9fa771b566da326d36c4b930e7ea8a87fd02a95b`.
No physics or speed conclusion.

~~~sh
set -eu
d=build/r8/b2; mkdir -p "$d"
for m in release checked iter; do
  case $m in
    release) flags='-O3 -DNDEBUG';;
    checked) flags='-O1 -g1 -fsanitize=address,undefined -fno-sanitize-recover=all -no-pie';;
    iter) flags='-O2 -D_GLIBCXX_DEBUG';;
  esac
  c++ -std=c++20 -ffp-contract=off -Wall -Wextra -Wpedantic $flags -Iinclude \
    tests/test_fixed_history.cpp -o "$d/$m"
  ASAN_OPTIONS=detect_leaks=0 "$d/$m" >"$d/$m.out"
  sha256sum "$d/$m.out"
done
~~~
