# Cycle 6 candidate 2 review

Reviewed source freeze: `7c0a60e4c18e8c38d25c75f6fac8beb8d9594dfd`.
Two independent read-only reviews covered concurrency and reporting before
any executable ran. This review is source evidence; measured tests and full-pile
hash comparisons are recorded separately.

## Concurrency

Workers read immutable collision shapes, body poses, travel allowances and the
unchanged prior impulse map. Presized ordinary vector elements hold each pair's
manifold, statistics and exception. The atomic counter chooses an input index;
it does not determine contact order or any floating-point reduction order.

The dispatch mutex protects the complete callback lifetime across copied Worlds.
A state mutex publishes each job and accounts for completion. A parallel dispatch
drains every task, then selects the earliest indexed exception. Pair-local query,
statistics and contact validation occur inside tasks so a later thrown query
cannot mask an earlier invalid-stat result. The one-thread path remains direct
and stops at its first failure. Partial pool construction and normal destruction
wake and join workers; there is no silent thread-count fallback.

The merge runs in sorted pair order. Query sets, statistics, wake union/find,
cache hydration, final contact sorting and the solver remain serial. Existing
query-active closure preserves sleeping supports that a later impact may wake.
Thread count is an execution policy, excluded from physical state hashes. World
copies share the dispatch-serialized pool and immutable shapes, with independent
physical state; reset cannot retain a live callback because dispatch is synchronous.

## Reporting

The CLI and runner default to one total thread and four substeps; the supported
thread range is 1–64 including the caller. Both Make and CMake declare the thread
dependency. Before freeze, review caught and fixed aggregate thread reporting for
an abort before the first completed tick: it now initializes from configuration.

Summed per-task elapsed time is explicitly distinct from batch wall time and CPU
time. Pair counts sum actual calls over substeps. Owned executor and output-slot
capacities are counted. The history workspace number is an observed per-pair
maximum times possible concurrency, a capacity bound rather than a sampled
simultaneous allocation. OS stacks, allocator/control-block overhead and other
untracked collision temporaries remain outside those named capacities; process
peak RSS is reported separately.

## Focused regression coverage

The new component checks 1/2/4-thread indexed work; zero, single and many tasks;
forced reverse error arrival; error draining and reuse; shared-pool contention;
unsupported counts; and the actual World pair validator. It compares 1-vs-4-thread
physical hashes and query counters, warm World copies stepped concurrently through
queued impulse/cut events, 80-tick reset replay, empty Worlds and impact on a
sleeping support without waking an unrelated island. Full 216-body 1/2/4/8-thread
runs remain the acceptance evidence for this candidate.
