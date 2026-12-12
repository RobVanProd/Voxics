# R7G: return the first invalid row, not the first job

[Detached reproducer](../../reports/gate1-columns/error_order.cpp) ·
[Build and guard variant](../../reports/gate1-columns/error_order.py) ·
[Receipt](../../reports/prp02/r7g-error-order.json)

R7F covered one failed component. Two give a counterexample to
the assumption that determinism across *parallel* configurations
also preserves the *serial* failure. This is a synthetic solver
contract check. No valid Gate 1 trajectory is known to trigger it.

In the smallest case, sorted pairs (0,2) and (1,3) have static
bodies 0 and 3 and dynamic bodies 2 and 1. The first pair has
singular tangent mass; the second has zero normal mass. Serial
execution therefore reports the tangent error. The component rooted
at 1 precedes that rooted at 2, however. The [R7F implementation](prp02-ownership.md)
reports the **normal** error every time at 2, 4 and 8 workers.

For the detached alternative, stop each failed component at its
first guard, storing the local ordinal and literal error code in
that component's job. After all jobs join, translate failed ordinals
through their existing index spans. Throw the earliest global row's
diagnostic before returning jobs or publishing staged motion. No
additional solve, position change or contact refresh. Direct one-worker
execution still throws on the row. This orders the two **mass**
diagnostics, not arbitrary exceptions or allocation failures. It
does not turn a failed World step into an atomic transaction.

## Controls

A fixed shuffle places 2–7 independent components and creates
1–8 rows each. Exactly one deliberately bad row per group, with
an independent oracle using the least whole bad key. In 904/1,024
cases at least one row should succeed before the failure. Of the
21,042 rows, 1,024 first errors split into 556 singular and 468
zero-normal messages. Reuse each executor for a valid comparison
34 times after failures.

| First diagnostic mismatches | 1 | 2 | 4 | 8 |
|:--|--:|--:|--:|--:|
| Detached R7F | 0 | 261 | 261 | 261 |
| Ordered guards | 0 | 0 | 0 | 0 |

Repeat all valid ownership checks (512 plans, 62,210 rows, 256
concurrent requests) unchanged. The new variant's Release, ASan +
UBSan, and separate TSan results agree. No sanitizer diagnostics
in those passes. Leak checking is excluded: the initial checked
binary reached an unsupported LeakSanitizer exit under ptrace,
so that binary was repeated with leak detection off. The two
original helper functions unused by the smaller reproducer
produce compiler warnings.

~~~sh
set -eu
f=reports/gate1-columns
d=build/r7g2
ASAN_OPTIONS=detect_leaks=0 python3 "$f/error_order.py" build "$d"
python3 "$f/error_order.py" threads "$d"
python3 "$f/error_order.py" report "$d" >"$d/check.json"
~~~

The recorded run compiled the two sanitizer sets concurrently.
After the LeakSanitizer exit the existing guards-checked binary
was repeated and the valid-checked binary built and run via the
same run() helper. Debug hashes depend on build paths. No timing
or live World claim.
