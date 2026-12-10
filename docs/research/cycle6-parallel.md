# Cycle 6: deterministic pair parallelism and regression contract

This is a read-only audit of measured Cycle 5 engine
`2b21edcf97fcdddf23c7404e686efdb93a9fd7fd`, archived by checkpoint
`88acb26afc6ffe3b39745894c3c186e9fce307fe`. No production source, physical
configuration or benchmark trajectory was changed or executed for this audit.
The user's new Cycle 6 authorization permits at most three performance
candidates, including deterministic pair parallelism and a two-substep test.

## 1. The revised acceptance floor is explicit

The new user-directed Cycle 6 floor is maximum independent SAT <=27 mm,
at least 97% sleeping at five seconds, exact reset, and 360/360 identical
replay hashes. For the unchanged 216-body fixture, 97% requires **at least
210 bodies**, since 209/216 is below 97%. Use tick 300 for the five-second
observation and still report the tick-360 population.

The older strict gate remains a separate reported result. In
[Doc 03](../specs/03-rendering-roadmap.txt), Phase 2 requests complete rest
within five seconds; its >95% criterion belongs to Benchmark A, eight seconds
after the final blast. Thus the new performance-cycle floor is authorized by
the user's latest instruction, rather than a reinterpretation of that old
text. Do not silently replace the old `pass` field with the provisional result.

The user requests floor-intrusion reporting and says correctness must not
degrade, but supplies no new floor-intrusion number. A conservative additional
regression check is the archived maximum plus arithmetic comparison tolerance:

| Quantity | Frozen value / proposed check |
|---|---:|
| Maximum floor intrusion from the full-precision CSV | 0.006022347430933501 m |
| Proposed no-degradation ceiling, with 1e-12 m comparison allowance | 0.006022347431933501 m |
| Existing strict floor ceiling, reported separately | 0.025 m |
| Actual motion guard | Two voxels per substep, unchanged |
| Geometry work | One discovery per configured substep; zero solver/final refreshes |

The 1e-12 m allowance is a comparison tolerance, not extra physical solver slop.
This proposed floor check is stricter than the user's explicit SAT/sleep floor;
label it as such. Keep finite-state, geometry-cap, actual-motion and snapshot
checks active, and preserve the discovery-envelope diagnostics.

The existing hash includes `substeps`. Two-substep trajectories must reset and
replay exactly **within the two-substep configuration**, and must match across
thread counts within that configuration. They are not expected to match the
four-substep trajectory or its initial hash. In contrast, conservative
single-thread culling and pure pair parallelism at four substeps should aim
to reproduce all 360 Cycle 5 hashes exactly.

## 2. Safe parallel boundary in the current code

[`World::step`](../../src/world.cpp) already has a useful separation:

1. Process events, update any edited shapes, then build and sort broadphase
   pairs by `(bodyA, bodyB)`.
2. Build the conservative query graph and remove wholly inactive components.
3. Discover one manifold per selected pair without changing body state.
4. Build contact-based wake closure, wake affected bodies, hydrate the cache,
   create constraints, and sort by `ContactKey`.
5. Run velocity and position solvers, cache retention and sleep decisions.

Only step 3 should become parallel in this candidate. The rest can retain its
exact serial order. Pair discovery reads current body poses, immutable shapes,
travel margins and the immediately preceding `solved_impulses` map. Every pair
already has independent `NarrowphaseStats`, `ManifoldHistory`, candidate vectors
and manifold storage. Preserve the exact arithmetic inside each pair.

Create a result vector with its **size set before launch**, one slot for each
sorted pair. Each task owns just its slot: manifold, statistics and exception.
Workers must not call `push_back` on a common vector, resize it, insert into
`queried_pairs`, update shared metrics, mutate cache rows, or join union-find
nodes. On completion, scan slots in the original pair order; add statistics,
validate contacts, insert queried pairs and build wake closure there. This
preserves current tie ordering and final error selection without a new
completion-order sort. The existing final `ContactKey` sort remains required.

The C++ draft permits writes to separate elements of a pre-sized container,
except packed `vector<bool>` elements. Existing wake/query bit vectors and
union-find parent compression must therefore remain in the serial phase.
Read-only `std::map::lower_bound`/iteration is suitable only while the map has
no concurrent writer. [C++ container data-race rules][cpp-containers]

### Preserve the support-query closure

Do not add an unconditional early skip for sleeping–sleeping or sleeping–floor
pairs. The current query graph deliberately includes sleeping supports within
an awake component: a later discovered impact may wake the sleeper. Its floor
pair must already exist before the velocity solve. Skipping by the two current
sleep flags would restore the missing-support wake defect addressed in Cycle 4.
Wholly inactive query components already skip geometry. Any stronger pruning
requires a separate proof and regression; it is not necessary for pair
parallelism.

## 3. Read-safety audit

[`CollisionShape`](../../include/voxics/collision.hpp) has no mutable members.
`querySdf`, field evaluation, projection, shape bounds, surface arrays and
projection certificate arrays read immutable storage. Construction and
`rebuild` populate those arrays before stepping. Both plane paths and manifold
reduction use local temporary storage; no mutable function-static workspace
appears in the current implementations.

[`BrickMap`](../../include/voxics/brickmap.hpp) does have a lazy mutable
`surfaceVoxels()` cache. Current narrowphase uses copied shape storage and only
reads map voxel size/revision, so it does not invoke that cache. Keep shape
rebuild, voxel edits, body insertion, event processing and baseline mutation
outside the worker phase. The public World API should continue to require
exclusive access while `step` executes. A `const` pointer is not enough if
another caller concurrently changes the underlying object.

Projection statistics stored in the shape describe construction. Runtime
query counters are returned through pair-local `SdfQuery`/`NarrowphaseStats`;
they must stay local. Any profiling addition must also respect this separation.
Immutable input and minimal shared writable state follow the C++ Core
Guidelines' concurrency guidance. [C++ Core Guidelines CP.2/CP.3][cpp-guidelines]

## 4. Executor lifetime, copy semantics and failures

Use a persistent executor for the World rather than creating threads at every
substep. Define `narrowphase_threads = N` to mean **N total execution threads**:
the calling thread plus N−1 background workers. Default N=1 keeps the current
direct serial path. Empty work should avoid dispatch entirely.

Two valid work allocations are fixed strides or an atomic next-index queue.
The latter can balance uneven pair costs without changing physics, because
the index selects a unique result slot rather than the order of contacts in a
shared output. No floating-point reduction may depend on completion order.
Measure the chosen scheduler; do not promise speedup from thread count alone.

The current World is copyable, and
[`test_world.cpp`](../../tests/test_world.cpp) explicitly copies a warm World.
Embedding a mutex/thread vector directly or deleting copy operations would
break that contract. Suitable designs are:

- A copyable execution-only pool handle with a mutex serializing whole dispatch
  calls from copied Worlds. Physical state stays per World. Sharing the pool
  must never share contacts or pending job state without synchronization.
- Explicit World copy operations that clone all current physical/baseline
  state and create independent executor state. This is more code and must
  retain the existing warm-copy regression.

Workers must finish before task inputs or output slots go out of scope,
including exception paths. Catch exceptions inside each task, store them in
the pair's slot, finish the dispatch, then rethrow the first failure in sorted
pair order. The resulting error must name the same pair as serial discovery.
Thread creation failure must surface explicitly; never silently report N
threads when fewer were created.

A persistent pool needs a work-generation predicate, a completion predicate
and a stop path which wakes blocked workers before joining them. Do not rely
on a stop request alone to wake a plain condition-variable wait. `jthread`
provides automatic stop/join lifetime behavior, but the pool must still design
its waiting predicate correctly. [C++ jthread specification][cpp-jthread]

Preserve `-ffp-contract=off` and the existing non-fast-math build. Keep the
default floating-point environment consistent between the caller and workers;
changing arithmetic order, fused operations or rounding modes is a separate
source of divergence from task scheduling. Catto's determinism account explains
why race-free completion-order contact insertion still changes an iterative
solver, and why deterministic merge order needs direct tests. [Box2D][box2d]

Add thread support consistently: `-pthread` for Make compile/link steps and
`find_package(Threads REQUIRED)` plus `Threads::Threads` for CMake. A job pool
must not leave one supported build path without its thread dependency.

## 5. Hash, reset and memory boundaries

Worker count, thread IDs, queue position, condition variables and executor
allocation addresses are execution policy, not physical state. Exclude them
from `stateHash`; otherwise cross-thread equality fails by definition. Record
the requested and actual thread count in run metadata instead. Preserve every
existing physical/configuration/cache field in the hash.

Reset must occur with no jobs in flight. Executor allocation can persist
across reset; contact/cache/history data may not persist outside existing
World baseline rules. A reset must not leave a task callback referring to a
previous step's stack variables. Re-run the existing warm-copy, cut/edit,
snapshot and sleeping-support regressions on the threaded path.

Parallel work increases concurrent scratch storage. Report pre-sized result
slot capacity, pool-owned arrays and per-worker temporary capacities. The
current history-workspace metric is a maximum for one serial pair; it cannot
stand in for all concurrent workers. A sum of per-worker maxima is a defensible
conservative capacity bound if labelled as such. Thread stacks, allocator
bookkeeping and OS allocations remain outside the engine's explicit capacity
accounting and require separate process RSS. Do not silently retain old memory
numbers after adding workers.

## 6. Tests and measurements that establish the claim

For the parallel candidate, run the unchanged 216-body/360-tick fixture in
separate, non-overlapping timing executions with **1, 2 and 4 total threads**.
Every run must pass the explicit Cycle 6 floor and its own exact reset/replay.
Compare all 360 forward state hashes and physical CSV fields across thread
counts. Reject even one mismatch; matching only the final pose is insufficient.
For four substeps, also compare against the preceding single-thread candidate.

Targeted regressions should cover an incoming body waking sleeping support,
empty work, warm snapshot copy/reset, queued edits, and canonical failure
selection. A focused ThreadSanitizer run is useful if supported, but its
instrumented cost is not a performance measurement and any environment failure
must be reported. No additional broad physics tuning belongs in these tests.

Do not divide narrowphase time by the existing `candidate_pairs` CSV column.
That field is **maximum simultaneous pairs per tick**, not the sum of executed
queries over substeps. Add actual geometry-dispatch counts, split into SDF and
analytical-plane pairs. Report:

- Serial baseline wall narrowphase time / actual calls.
- Parallel batch wall time / actual calls, explicitly a throughput measure.
- Sum of pair task durations / calls if per-query CPU cost is needed, measured
  separately from uninstrumented headline timing.
- Median/P99/maximum full physics time, narrowphase share, total thread count,
  and the full SAT/floor/sleep/reset/replay checks for each configuration.

The accessible process affinity observed during this audit is CPUs 0–8, and
`nproc` reports 9. The CPU model string naming an 80-core EPYC is not evidence
that 80 cores are available to the sandbox. Record actual affinity and avoid
concurrent benchmark jobs. No timing forecast follows from this inventory.

If the third candidate tests two substeps, keep the two-substep policy explicit
and compare its 1/2/4-thread hashes separately. Retain the qualified four-substep
configuration if two substeps violate the floor; the faster failing experiment
must not replace the passing default. No correctness threshold should change
after observing that result.

## Sources

[box2d]: https://box2d.org/posts/2024/08/determinism/
[cpp-containers]: https://eel.is/c++draft/container.requirements.dataraces
[cpp-jthread]: https://eel.is/c++draft/thread.jthread.class
[cpp-guidelines]: https://isocpp.github.io/CppCoreGuidelines/CppCoreGuidelines#Rconc-data

The source references support concurrency and determinism principles. The
proposed Voxics work split, pool ownership, counters and tests above are this
audit's engineering recommendations based on the frozen code, not claims that
the external engines implement Voxics' solver or guarantee its results.
