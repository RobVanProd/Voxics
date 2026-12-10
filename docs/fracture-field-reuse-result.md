# Same-tick fracture cost and optional exact halo reuse

The native support-batch transaction was timed on the
[frozen three-source toy puzzle](fracture-profile-protocol.md), from
the same already-authored native boundary each time. Capacity changes
alone made no source, one source, or two sources release in one native
step. This is a repeatable headless microbenchmark on one pinned cloud
CPU and one physics worker, not rendering, production frame rates, or
the old strict timing gate.

## What took the time

These are the **pre-change** phase-probe medians on the actual native
operations. Times in µs. Collision-shape rebuild is inclusive of its
field work and projection prep; those rows must not be added to it.

| Phase | No release | One release | Two releases |
|---|---:|---:|---:|
| Total timed boundary | 36.7 | 30,099 | 60,261 |
| Preflight + graph/decisions | 29.0 | 26.0 | 28.9 |
| Outer World copy | 2.0 | 1.6 | 1.8 |
| Inner native split copies | 0 | 6.0 | 13.6 |
| Collision-shape rebuild | 0 | 30,010 | 60,122 |
| Field/tree node fill | 0 | 27,273 | 54,395 |
| Projection prep | 0 | 2,713 | 5,492 |
| Stock dynamics step | 4.9 | 14.9 | 17.8 |

The large cost is constructing the collision representation, not
choosing the structure's decisions, copying the World, or running
the next stock step. The uninstrumented pre-change medians were
28.77 and 57.55 ms for one/two releases, with the exact same hashes
as the phase-probed runs.

## The one change

An SDF brick stores 12³ nodes, including a two-node halo around its
8³ core. Adjacent bricks duplicate some signed integer field bytes.
The opt-in builder can copy a node from an already completed face
neighbor instead of recomputing its distance, occupancy sign,
rounding and clamp. The coordinate identity is exact: moving to the
predecessor brick subtracts eight from the origin and adding eight
to its local axis produces exactly the same global integer node.
If that predecessor does not exist or is not complete, the node
is computed by the same formula as before.

No nodes, halos, field bounds, distance rules, projection certificates,
collision tolerances, native cuts, or World copies were removed. Both
paths build the original byte layout. The reference builder still
serves ordinary World operations and both existing direct and cached
toy structural callers by default. The optional mode is explicit:

```cpp
auto step = voxics::lab::stepToySupportBatch(
    world, sources, voxics::CollisionFieldBuild::ReuseCompletedHalos);
```

## Paired result

Twenty-four paired runs per mode, balanced mode order and alternating
policy, with warmups. Timings below are from the **uninstrumented**
paired binary; actual distance calls were counted in a separate
scratch-only phase build. The planned release counts, native substeps and hashes agree.
The no-release control evaluates **zero** field nodes in both modes;
variation there is not an acceleration claim.

| Native releases | Reference median / P95 | Optional median / P95 | Paired median reduction | Distance calculations |
|---|---:|---:|---:|---:|
| None | 0.028 / 0.066 ms | 0.018 / 0.063 ms | No field work in either mode | 0 → 0 |
| One | 30.25 / 32.21 ms | 14.42 / 17.61 ms | **51.5%** | **311,040 → 126,720** |
| Two | 60.88 / 93.23 ms | 29.18 / 33.39 ms | **52.0%** | **622,080 → 253,440** |

The stored node counts **remain** 311,040 or 622,080. Only redundant
distance evaluations were removed (59.3% in these fixtures).
In the phase build, the two-release field-fill median went from
56.96 to 23.96 ms; projection prep stayed about 5.61 ms. Remaining
cold field construction still dominates this profile, and the upper
tails on the shared host are not timing guarantees.

## Correctness and reproduction

Tests compare every signed byte (halo and core), occupancy data,
surface data and projection certificate on retained and released
native shapes, plus sparse/edited/empty shapes. The 240-step native
batch tape, reset/reversed input order and 1-vs-4 workers agree in both
modes. Both modes reject the same early and late failures without
leaving partially staged edits. Prior direct/cached/legacy replay
and four staggered-module native CSVs are byte-identical.

On Linux with CMake, a C++20 compiler and `taskset`, from the repo:

```sh
bash reports/fracture-profile/run.sh
bash scripts/run_research_correctness.sh
```

The first script uses a scratch build for ordinary and instrumented
copies, then checks native hashes, phase counts and paired timings.
Its optional arguments are an output directory and allowed CPU
number; neither clock instrumentation nor the profile runs in the
default build or CI.
