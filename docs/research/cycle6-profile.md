# Cycle 6 preflight: measured cached-narrowphase costs

## Result

The frozen Cycle 5 engine spends its narrowphase time mainly in **patch search
(50.50%)**, **surface-sample processing (31.61%)**, and **manifold reduction
(15.68%)**. These are three disjoint coarse regions. Within the first two,
process-CPU samples attribute about **47.49% of narrowphase samples to SDF field
evaluation** and another **23.33% to inside-projection/exit work excluding those
field evaluations**. Cache hydration is only 0.58% by the coarse wall timer.

These measurements support reducing repeated field work and ordered projection
search before treating transforms, warm-cache matching or plane collision as
the main cost. No optimization, physical variant or production edit was tested
in this preflight.

Measured engine: `2b21edcf97fcdddf23c7404e686efdb93a9fd7fd`. The unchanged
`infinite-plane-v2` fixture has 216 bodies, seed 1448040521, 360 fixed ticks, four
substeps, four velocity sweeps and two position sweeps. Root and the other
agents held compilation/benchmark activity during these sequential runs.

## Fresh uninstrumented baseline

| Measurement | Value |
|---|---:|
| Physics median / P99 / maximum | **43.466228 / 197.885571 / 236.734792 ms** |
| Total forward physics | 23,276.101466 ms |
| Total forward narrowphase | 22,509.923348 ms |
| Narrowphase share | **96.708306%** |
| Actual summed geometry dispatches | **129,980** |
| SDF pair calls / infinite-plane calls | **108,202 / 21,778** |
| Narrowphase time per actual dispatch | **173.179900 microseconds** |

The last metric divides measured baseline narrowphase wall time by the actual
summed geometry-dispatch count from the equivalent observed run. It includes
narrowphase bookkeeping as well as collision calls. It is not the mean cost of
an SDF-only pair. The existing `candidate_pairs` CSV field is a per-tick maximum,
so summing that field would give the wrong per-pair denominator.

The fresh baseline still has 26.870541 mm maximum SAT, 6.022347 mm floor intrusion,
210/216 asleep at both five and six seconds, 92.366456% actual warm matches,
exact reset and 360/360 replay. It returns exit code 1 because the original
strict gate remains failed. The user's new Cycle 6 provisional floor is a
separate acceptance contract; this observer does not rewrite the old gate.

Primary evidence:
[baseline JSON](../../reports/cycle6-profile-baseline.json),
[CSV](../../reports/cycle6-profile-baseline.csv), and
[run/equivalence manifest](../../reports/cycle6-profile-manifest.json).

## Coarse wall-clock regions

These timers run once per World step, discovery, pair call or complete source
walk, **not once per SDF query**. The times below come from the instrumented
run and include instrumentation overhead.

| Region | Calls | Inclusive measured ms | Share of instrumented narrowphase |
|---|---:|---:|---:|
| Complete narrowphase | 1,440 | 23,317.755264 | 100% |
| Patch walk, including its queries and emission | 213,484 | **11,774.484050** | **50.495787%** |
| Surface walk, including its queries and emission | 213,484 | **7,369.708081** | **31.605564%** |
| Manifold reduction, including history selection | 128,520 | **3,655.991576** | **15.679003%** |
| SDF pair function | 108,202 | 22,700.208315 | 97.351602% |
| Infinite-plane collision, including reduction | 21,778 | 300.685574 | 1.289513% |
| All geometry dispatches | 129,980 | 23,021.449003 | 98.729268% |
| Cache hydration and constraint construction | 1,440 | 134.479489 | 0.576726% |
| Finite-plane eligibility probe | 108,202 | 3.889760 | 0.016682% |

**Do not add nested rows.** Complete narrowphase includes pair discovery,
wake processing and hydration. SDF-pair timing includes both source walks and
its reduction. Plane timing includes its reduction. The patch walk, surface
walk and reducer rows are mutually disjoint and may be compared as the three
largest top-level work regions. Each walk runs once per source direction; its
call count is not a vertex or patch count. Some pair calls return before either
walk, which explains why walk calls are fewer than twice all SDF calls.

An instrumented SDF pair averages 209.794720 microseconds; an infinite-plane call
averages 13.806850 microseconds. These are observed-run costs and must not be
presented as uninstrumented baseline timings.

## CPU sampling within those regions

Linux `ITIMER_PROF` samples process CPU time, including user and system time,
and delivers `SIGPROF`; timer resolution and pending-signal coalescence limit
sampling accuracy. See the primary [Linux man-pages documentation](https://man7.org/linux/man-pages/man2/setitimer.2.html).

The observer requests a 1 ms interval. It actually receives **6,356 samples**
over **25,506.955 ms** of forward process CPU time, or about **4.013 ms per
delivered sample**. Of those, 6,013 fall inside `World::step`, 5,824 inside
narrowphase, and 343 outside the World step in independent observations or
benchmark output. Setup, reset and replay are not sampled.

Lightweight nested scope labels distinguish field interpolation, certified
inside projection, first-exit tracing, surface samples, patch optimization,
plane collision and reduction. The signal handler only updates integer sample
counters. No per-query clock call, stack unwinding or log output occurs.

| Mutually exclusive sampled work | Samples | Share of narrowphase samples |
|---|---:|---:|
| SDF field evaluation, all callers | **2,766** | **47.493132%** |
| Inside projection and first-exit tracing, excluding field evaluation | **1,359** | **23.334478%** |
| Manifold reduction | **922** | **15.831044%** |
| Patch search/emission excluding field/projection | 390 | 6.696429% |
| Surface walk/emission excluding field/projection | 256 | 4.395604% |
| Remaining narrowphase | 131 | 2.249313% |

For context, 1,484 field samples occur in patch search outside projection and
243 in surface emission outside projection. Inside projection including all
its field evaluations and first-exit tracing accounts for 2,398 samples. That
last figure overlaps the first two rows and must not be added to them.

These are measured sample counts, not exact instruction-level accounting.
Periodic sampling can correlate with repeated work; delivery resolution,
coalescence, scope-label overhead and shared-host scheduling introduce bias.
No category milliseconds are extrapolated from these percentages, and no
statistical confidence interval is claimed. The coarse wall regions provide
an independent attribution at a lower resolution.

## Instrumentation cost and equivalence

Instrumented forward physics totals **24,130.624348 ms**, versus the adjacent
uninstrumented baseline's **23,276.101466 ms**, a measured difference of
**+3.671246%**. Its median/P99/maximum is 51.248452/193.854477/232.173215 ms.
This one sequential comparison includes both observer overhead and shared-host
variation; it does not isolate the observer's causal overhead. The older Cycle
5 timing record also differs from the fresh baseline, so candidate comparisons
should retain their run and hardware context.

Both fresh runs certify:

- **360/360 official Cycle 5 forward state hashes match.**
- **Every non-timing CSV field matches all 360 official rows.** Only physics,
  broadphase, narrowphase, solver and independent-oracle cost columns are excluded.
- Exact reset and **360/360 replay hashes** hold.
- Production source hashes are unchanged throughout profiling.
- The baseline executable SHA-256 matches the archived Cycle 5 measured binary.

The instrumented code lives only in an isolated frozen export under ignored
build storage. Its complete modifications are generated by the archived
[observer script](../../reports/cycle6-profile-run.py), with original and
instrumented source hashes in the manifest. Its scope is observation only.

## Implications for the first performance candidate

1. Preserve raw field arithmetic, zero-surface certificates, ordered error and
   tie handling, and contact identities when eliminating redundant computation.
   The profile makes field/projection work the highest-return first target.
2. Existing surface groups already reject source brick bounds against the
   transformed target bounds. The benchmark chunks are only 5×5×5 voxels and
   each fits one 8³ occupancy brick, so whole-brick rejection alone may have
   little selectivity here. Finer occupied-summary culling needs a conservative
   certificate around the contact margin and the SDF's interpolation support.
3. Reduction is a meaningful 15–16% cost, but cache hydration and analytical
   floor work are much smaller. Any later reduction change must preserve the
   mandatory deepest rows, four/eight caps, support quality and deterministic
   history policy already qualified in Cycle 5.
4. Parallel profiling should use summed dispatch counts and deterministic
   result slots. A per-tick maximum pair count is insufficient to compare work.

No general speedup is promised by this read-only profile. Root owns the
three-candidate implementation budget and all acceptance decisions.

## Reproduction and files

The generator refuses to overwrite existing evidence. To rerun it, use a fresh
checkout/build of the frozen engine plus the archived generator, or choose new
export/output names. It compiles the observer with the original release flags,
runs the exact baseline and observed fixture sequentially, and checks the
complete physical/counter trajectory before writing a success manifest.

Derived attribution can be regenerated without executing physics:

```sh
python3 reports/cycle6-profile-analyze.py
```

- [Derived summary](../../reports/cycle6-profile-summary.json)
- [Raw coarse timers and sample masks](../../reports/cycle6-profile-instrumented-profile.json)
- [Observer source generator](../../reports/cycle6-profile-run.py)
- [Derived-analysis script](../../reports/cycle6-profile-analyze.py)
- [Build log](../../reports/cycle6-profile-build.log)
- [Source/binary/equivalence manifest](../../reports/cycle6-profile-manifest.json)

The original phase-2 Doc 03 requirement is complete rest within five seconds;
its >95% sleeping clause belongs to a later eight-second post-blast criterion.
The current explicit user authorization defines a new Cycle 6 provisional floor
and takes precedence without rewriting that historical specification.
