# Frozen Attempt 3: GCC array-bounds warning audit

Source reviewed: `2b21edcf97fcdddf23c7404e686efdb93a9fd7fd`.
Compiler output: `reports/cycle5-attempt3-build.log`, GCC 14.2.0.
This is a read-only control-flow audit. No production source was changed,
no warning was suppressed, and this audit did not execute an engine or test.

## Conclusion

The twelve reported warnings do not describe a reachable array overflow in
the flagged paths. The source establishes tighter range bounds than the
compiler carries into the nested lambdas and generic sorting implementation.
This conclusion follows from the bounds below. The parent subsequently ran
the targeted ASan/UBSan check of the same frozen source; its result and scope
are recorded below.

## Warning inventory

| Location in the frozen source | Diagnostics | Reported array |
|---|---:|---|
| `materialize` runtime-end `std::sort` | 4 | `ordered`, four `size_t` entries |
| Recursive subset enumeration | 7 | `work.selected`, four `size_t` entries |
| Final reference runtime-end `std::sort` | 1 | `reference`, four `size_t` entries |

The first sorting warnings name impossible large pivot indices and the
generic insertion-sort threshold index 16. The recursion warnings name
indices 4–7. The final sorting warning again names threshold index 16.

## Four-entry group and subset bounds

`HistoryGroup::count` is value-initialised to zero. Group construction tests
`group.count == 4` and throws **before** writing the next reference or slot.
Every successful insertion therefore writes index 0, 1, 2 or 3 and leaves
the count in the closed interval [1,4]. There is no other increment or
assignment to a group's count.

The eligibility pass rejects every `group.count < 4` before setting
`group.eligible`. Therefore every group reaching the materialisation,
subset-enumeration and final-reference-sort code has count exactly four.
The called projection and matching helpers modify other workspace members;
they do not change group counts or eligibility.

Consequently both flagged sort ranges are `[begin, begin+4)`, valid for their
four-entry arrays. The installed `/usr/include/c++/14/bits/stl_algo.h` defines
`_S_threshold = 16`. Both the introsort partition loop and the insertion-sort
branch that forms `first+16` explicitly require `last-first > 16`. Neither
branch is reachable when `last-first == 4`.

Subset enumeration starts at depth zero. A recursive write occurs only under
`count < group.count`, hence only at `work.selected[0]` through `[3]`. The
recursive call increases count by exactly one. At count four, the write
branch is skipped and terminal loops read indices `[0,count) == [0,4)`.
No call recurses from count four, so counts five through seven in the warning
diagnostics are unreachable.

All sort comparisons used here are lexicographic orders or a mandatory-first
partition followed by lexicographic order. The fresh geometry validation
rejects nonfinite comparison inputs. The comparator does not invalidate
`std::sort`'s strict-weak-order precondition.

## Other fixed workspace bounds

| Storage | Capacity | Reachable bound |
|---|---:|---|
| Previous contacts | 8 | Public reducer rejects `previous.count > 8` before history access. |
| Current manifold | 8 | Existing reducer appends only while count < 8; history preserves that count. |
| Global mapped hints | 8 | Every accepted mapping consumes a distinct previous row; at most eight can be accepted. |
| Candidate pool | 12 | Four reference rows plus at most eight mapped hints; duplicate removal only lowers this count. |
| Match-score edges | 64 | Nested loops have at most 8 current × 8 previous iterations; writes are at indices 0–63. |
| Selected/best/reference/ordered indices | 4 | Only complete four-row eligible groups reach selection. |
| Small polygon input | 4 | Both reference and selected polygon calls receive count four; coordinate deduplication only lowers it. |
| Small polygon hull | 8 | With n ≤ 4 unique input points, forward and reverse passes append at most 2n−1 ≤ 7 entries before removing the closing point. |
| Used-current/used-previous flags | 8 each | Every edge stores loop-generated current/previous indices below their respective counts. |

The subset loop's pool index also stays in range: while recursion is active,
`group.count-count >= 1`, so its condition
`i + (group.count-count) <= pool_count` implies `i < pool_count <= 12`.
All participating counters are at most twelve in this expression; integer
overflow is not a possible alternate path.

The four-entry reference arrays contain only indices found in the fresh
candidate vector; a failed lookup throws before storage. Mapped indices come
from loops bounded by that same vector's size. Materialised contact slots
come from the original manifold's `[0,count)` range. Thus the bounded local
arrays do not carry unchecked candidate or output indices into later access.

## Targeted sanitizer verification

After the official component suite and small-column measurement, the parent
ran the focused persistence test with AddressSanitizer and
UndefinedBehaviorSanitizer on the same frozen source. It passed with exit
code zero and no ASan/UBSan finding. The successful run uses
`ASAN_OPTIONS=detect_leaks=0`; see
`reports/cycle5-attempt3-persistence-asan-ubsan.log` and its manifest.

The first run with default leak checking ended with LeakSanitizer's explicit
environment error: it cannot operate under `ptrace`. That unsuccessful run
remains preserved in `reports/cycle5-attempt3-persistence-sanitized.log` and
its manifest. Disabling leak checking left address and undefined-behaviour
checking enabled. **This is not a memory-leak test pass.**

The sanitizer scope is the focused persistence executable, not a sanitizer
run of the full World or 216-body benchmark. The source and warning log remain
unchanged. No diagnostic execution runs concurrently with the official
216-body timing measurement.
