# Why the Mill's support solve is cheap, and what that costs

Written for the UGE exchange (Rob, 2026-12-14). UGE measured that its
structural re-solves cost 26.8 ms of waiting at tick 1035, and up to 40.5 ms
for one solve. It asked four questions:
* what the Mill's support solve runs over, and how large it is;
* whether it is incremental and how it stays deterministic;
* which thread it runs on and when its result is committed;
* what carries over to a spring network with about 4,700 breaks per event.

Each item is marked as one of:
* **code**: read from source at `ac21781`;
* **measured**: from a run on this host;
* **inferred**: neither of the above.

Host: 4 vCPU Xeon at 2.3 GHz, GCC 13.3.

**Run setup.**
* **Take.** The demonstration, 2,700 ticks, headless `Player`, with
  1 and 2 physics workers.
* **Timers.** They sit in a patched copy of `src/lab/mill/support.cpp`
  ([`support_probe.patch`](../../reports/mill-support/support_probe.patch)),
  linked in place of `build/mill/support.o`.
  * The engine source is unchanged.
  * Every run, at both worker counts, ends on the default trajectory's
    final hash `5355057393628312585` (measured).
* **Reproducing.** Build steps are in
  [`support_driver.cpp`](../../reports/mill-support/support_driver.cpp).
* **Raw rows** (one per step that walked, rebuilt, solved or broke a
  joint):
  * [`take-w2.txt`](../../reports/mill-support/take-w2.txt)
  * [`take-w2-run2.txt`](../../reports/mill-support/take-w2-run2.txt)
  * [`take-w1.txt`](../../reports/mill-support/take-w1.txt)
  * the `*-coldshadow.txt` files

## Short answer

The Mill's solve is cheap for three reasons:
1. It is small: about 1,300–1,550 unknowns.
2. It is scalar: one vertical unknown per patch.
3. It runs at most once per tick, and only after a structural change.

Its failure law also limits how many links can break in one solve.

Warm starting helps less than expected, and only for small changes.

The cheapness is bought partly with physics the core does not accept. The
scalar model puts lever arms in through a heuristic pass afterwards; they
are not solved.

A real 3-D lever-aware solve over a similar number of nodes costs roughly
100–200× more with our direct solver. The figures are in the section "The 3-D
comparison: the cheapness is partly the model" below.

## 1. What it solves over, and how large (code; counts measured)

**Unknowns.**
* The unknowns are *patches*. Each is a face-connected piece of one
  wall/deck/roof segment. Wall segments are about 1.2 m × 0.8 m.
* At the start, 348,751 cells form 1,625 patches.
  * 71 are grounded (fixed).
  * The other 1,554 are free, with one scalar unknown each.
* The 1,554 is the patch count earlier notes give. It counts only free
  patches.
* That is 224 cells per patch on average.

**Joints and the system.**
* A *joint* is the whole contact between two patches.
* There are 4,225 intact joints, which aggregate 70,049 cell-to-cell faces
  (16.6 faces per joint). Each joint carries:
  * one summed stiffness;
  * up and down capacities;
  * one damage value.
* 4,161 joints enter the solve; 64 join two grounded patches.
* Each patch carries its own weight as the load.
* The system is a weighted graph Laplacian with grounded rows removed, so it
  is symmetric positive definite.

**Solver.**
* Jacobi-preconditioned conjugate gradient in double precision.
* It stops when the squared preconditioned residual falls below 1e-12 of
  the load's.
* Iteration cap n+20; convergence failure throws.
* Over the take: 325 solves, 0–234 iterations, median 113 (measured).
  Three solves needed no iteration, because the warm start already met the
  tolerance.

**Time per solve (measured, single thread).**
* Median 1.01–1.09 ms over five runs.
* P99 1.60–2.03 ms.
* Maximum 1.78–2.92 ms.
* An earlier run gave a median of 0.87 ms.
* CG is 70–86% of the solve in 248 of 325 solves. The lever pass
  (`bending`) usually takes 0.1–0.3 ms, at most 0.86 ms.

**Largest change in the take (measured, `take-w2.txt`).**
* The release of 92,746 cells at tick 1616 retired 523 patches at once.
* Ticks 1612–1615 before it:
  * a solve every tick;
  * 1,317–1,321 free patches and 2,758–2,834 springs;
  * 186–234 iterations, 1.51–1.78 ms.
* The release tick 1616:

  | Step | Size | Time |
  |---|---|---|
  | Release decision (walk of the patch graph from the ground) | 1 group | 0.08 ms |
  | Topology update | 523 dirty patches | 0.019 ms |
  | Solve, after the release, in parallel with the release's `separate` | 794 free patches, 1,761 springs, 160 iterations | 0.80 ms |

* The largest topology update anywhere was 0.6–0.9 ms: tick 1201, where a
  cut split 162 patches.

## 2. Incremental? Deterministic?

**Topology update: incremental and local (code).**
* Only patches that lost cells are re-flooded and re-stitched (`rebuild`,
  `split`, `stitch`).
* Patch IDs are never reused.
* A piece split from a patch inherits its parent's joint damage and broken
  flags.
* A whole released patch hands over its cell list without a re-flood.

**Solve: global, not local (code).**
* Every solve covers all free patches.
* It is warm-started from the previous displacement, kept on the stable
  patch ID.

**What warm starting buys (measured).**
* A private cold-start CG, run on the same system and never written back,
  shows:
  * median 147 iterations cold against 113 warm;
  * a median per-solve warm/cold ratio of 0.80, and a worst of 1.05.
* At the tick-1616 release, warm start took 160 iterations against 153
  cold. It does not help after a large change.

**Determinism.**
* Every loop runs serially, in patch-ID and joint-creation order (code).
* No floating-point reduction crosses threads, and the tolerance is fixed
  (code).
* The same final hash results at 1 and 2 workers, with and without the
  timers and the cold shadow (measured).

**When it runs.**
* Only when `rebalance` is set (code). That happens on:
  * a joint break;
  * a cut;
  * a release;
  * an initial build.
* All of a tick's cuts, breaks and releases are batched into one
  `rebuild` and at most one solve (code).
* Measured: 325 solves in 325 distinct ticks out of 2,700. No tick solved
  twice.

## 3. Thread, and commit timing

**The solve is single-threaded, but scheduled beside other work (code).**
* Normally `Engine::refresh` hands it to `Products::finish` as the
  independent lane-0 task, while the other lanes rebuild tile and body
  skins.
* For the last large group of a release (at least 4,096 cells, with more
  than one worker), `connected` runs it in parallel with that release's
  `separate`.
* With nothing else pending, it runs inline.

**Which thread (measured).** The executing thread varies. At 2 workers,
318–322 of 325 solves ran on the main thread, depending on the run. The hash
does not vary.

**Commit timing (code).**
1. The solve's tensions are installed in the same tick.
2. `Support::advance` integrates damage at the end of that tick:
   `damage += dt * 6 * (tension - 1)`.
3. A joint that reaches damage 1 breaks at tick N.
4. The connectivity walk, the release and the next solve all happen in
   tick N+1.

That is a fixed one-tick lag, decided by tick number. No solve spans a tick
boundary.

**Failure is rate-limited by the physics, not by scheduling.**
* A joint at twice its strength needs 10 ticks (167 ms) to fail (code).
* Measured over the take: 985 joint breaks spread across 315 ticks, at most
  63 in one tick (1615, just before the big release).
* So no Mill solve ever starts from thousands of simultaneous breaks. A
  cascade spreads over ticks, with one ~1–2 ms solve per tick.

## The 3-D comparison: the cheapness is partly the model

**The Mill's model (code).**
* Its unknown is a vertical "sag" per patch. The comment on
  `Support::balance` says sag never animates the building.
* Bending is not solved. `bending()` pushes first moments down the sag
  order. It scales link tension by `sqrt(1 + b^2)`, with empirical
  part-dependent factors 1.38, 0.40, 0.18, 0.35 and 1.25.
* That is why the 2026-12-14 review called the Mill not spec-conformant.

**The Gate 2 solver.**
* It is a 6-DOF rigid-body-spring network with exact interface integrals
  and an RCM envelope Cholesky.
* It passes 72 of 73 frozen analytic criteria.
* The test below is a hollow three-storey box (0.1 m voxels, 0.8 m walls
  and slabs, ground slab anchored), first linear solve only, best of 3.
  Source: [`rbsm_scale.cpp`](../../reports/mill-support/rbsm_scale.cpp),
  output: [`rbsm-scale.txt`](../../reports/mill-support/rbsm-scale.txt).

Measured cost:

| block edge | nodes | free DOF | build ms | solve ms |
|---:|---:|---:|---:|---:|
| 8 | 324 | 1,728 | 14.4 | 8.0 |
| 8 | 972 | 4,968 | 47.4 | 70.8 |
| 8 | 1,908 | 9,504 | 96.0 | 236.9 |
| 8 | 3,132 | 15,336 | 170.4 | 615.8 |
| 4 | 2,592 | 14,688 | 29.6 | 844.4 |
| 4 | 7,776 | 43,200 | 101.6 | 11,160.8 |

* All of these solves have a relative residual of 2e-11 or less.
* At Mill-like node counts (about 1,900), one lever-aware direct solve
  costs about 237 ms, against the Mill's ~1 ms scalar CG. About 100 ms of
  interface integration comes on top.
* Direct factorisation cost grows faster than the node count: from 1,908
  to 3,132 nodes, solve time rises 2.6×.

**What this does not settle (inferred).**
* An iterative, warm-started 6-DOF block-PCG would be far cheaper than this
  direct factorisation.
* How much cheaper is unmeasured. No such solver exists in Voxics.

## 4. What might carry over to ~4,700 broken springs per event (inferred)

1. **One solve per tick, after all cuts.**
   * The Mill batches every structural change of a tick into one rebuild
     and one solve.
   * At UGE's tick 1035 the waits are 16.1 and 10.7 ms. If those are two
     solves launched by two cuts, batching would remove one of them.
   * It only pays if cuts inside a tick do not need each other's result.
2. **Aggregate the unknowns.**
   * Mill joints average 16.6 cell faces; patches average 224 cells.
   * If UGE's springs are cell-level, the same structure at patch level has
     one to two orders of magnitude fewer unknowns and springs.
   * That ratio comes from the Mill's segmentation and would not transfer
     exactly.
   * The cost: failure is decided per joint, not per cell face. That is
     coarser cracks unless the cell-level geometry is kept separately for
     the cut.
3. **Rate-limited failure caps the breaks per solve.**
   * This is a physics change, not scheduling. It delays collapse onset by
     a stress-dependent time: 167 ms at twice the strength, about 1.7 s at
     1.1×.
   * It differs from what UGE tested and rejected. UGE spread the release
     of already-decided pieces, which left material hanging.
   * The Mill releases everything unsupported in the tick after the break.
     Only the *breaking* is spread.
4. **Fixed-lag consumption instead of a wait.**
   * A solve launched at tick N could be consumed at a fixed tick N+k,
     always waiting there if it is unfinished.
   * That is deterministic whatever the solve time. It costs k ticks of
     extra failure latency.
   * The Mill does not need this, because its solves fit in the tick.
5. **What will not carry over as-is.** The scalar model. If UGE's solve is
   a 3-D network, the Mill's 1 ms is not a target it can reach by
   scheduling alone.

## Open questions for UGE

* What does the 40.5 ms solve run over? Specifically:
  * the unknown count and DOF per node (1, 3 or 6);
  * the spring count;
  * the solver type (direct, CG, relaxation);
  * the iteration count, and whether it is warm-started.
* Are the 16.1 and 10.7 ms waits at tick 1035 two separate solves, or one
  solve waited on twice?
* Are the 4,709 broken springs cell-face springs? Do they break in one pass
  of one solve, or through re-solves inside the same launch?
