# P1e — one compact stencil per target cell

**Detached preflight only.** [Model](prp03-atlas-model.md) · [compiled bank and masked search](../../reports/prp03/performance/atlas.hpp) · [ordinary sample ablation](../../reports/prp03/performance/atlas_samples.hpp) · [raw checks](../../reports/prp03/performance/atlas-checks.json) · [trial design](../../reports/prp03/performance/atlas_clock.py)

### What changed

Instead of proving a patch need not start, compile the actual eight quantized samples and a degeneracy check into a single target-cell word. This changes the representation and order of **independent work**, not the field, sign rule, number of search moves, order of contributions, or emitted contacts. It is not an affine-field approximation.

* A 16³ table covers half-grid cells with integer coordinates −3 through 12. Shapes with any dimension over six voxels decline it. Use the exact SDF owner and halo, store the eight nodes in z/y/x evaluation order (six signed bits each, requiring −31…31), plus an eight-bit signed-derivative mask and one availability bit. Never clamp an unrepresentable node; mark the entry unavailable. Rebuild from the finished field, including after an edit. No carry-over between pair queries. Backing capacity is charged to the shape: 32,768 bytes per bank before vector headers, about 6.75 MiB for this pile. A future integration must measure setup and live memory as well as time.
* Compare all original five seeds; keep strict-less order. Up to 64 independent patches in one direction occupy a temporary queue, not a change to any contact or search cap. Compact moving searches once. Groups of eight retain independent backtrack rates, acceptance, iteration limits and fill masks. Only a safe completed lane returns a patch coordinate. Otherwise rerun from the original five starts. Emit in the original order, with the original final transform, projection, cone test, manifold reduction, and history. Probes count active-lane lookups including declined attempts; padding lanes and branch work still cost time. A trial computes its slope together with its scalar; accepted trials do not need a second dispatch. Rejected trials still pay the full dispatch cost.
* AVX-512F, VL and DQ are localized to the masked functions on this x86 GCC build. No global SIMD flag, FMA contraction or fast math. The original reciprocal multiply, integer-floor conversion back to double (including the sign of zero), ordered sums and projection clamping are retained. Unavailable address or ineligible shape takes the scalar path. A missing lane cannot provide an index to a memory gather. These are detached prototypes, **not** portability claims.
* **Central check:** for each axis, if all eight central differences have the same weak sign, mark every corner with a nonzero difference. Take the union across those axes. For an actual negative value, require at least one marked corner with each of its three factors ≥2⁻¹¹. Its contribution then has magnitude ≥2⁻³³ in integer units, and all other contributions to that component have the same weak sign. After multiplying by 0.25 the magnitude is above 2⁻³⁵ apart from binary64 rounding, far above 10⁻¹². The actual field gradient still has to clear the original degeneracy test. No response reads this certificate as a normal. Missing proof, boundary degeneracy, or unsupported arithmetic falls back.

### Coverage before timing

W uses this arrangement for patch searches. S also stages ordinary surface samples in packets of eight on the same bank and retains the original scalar physical response. A separate passive counter version of W matched W on every tick. The model correctly predicted 1,366,370 moving eligible searches in 212,918 groups, 3,938,379 iterations of those groups, and 14,420,684 active trials. Of 3,741,438 patches, 11,145 restarted on a bank miss. Central-mask failures were zero **on this tape**; dedicated adversarial tests still required before any live integration.

Both arms matched all 6,157,251 ordered dynamic raw witnesses and 245,488 dynamic + plane reduced contacts and the reference semantic counters. For each arm, both sparse independent modes matched the R7C archive (960 pair calls, 73,728 field results, 2,195 reductions, 139 capacity failures and 612 invalid outcomes per mode). W and S performed 45,606,916 field dispatches vs 56,030,176 in B, including 19,569,918 vs 23,979,446 over 36–65. These are not timings.

### Prespecified clock screen

B = A1 ordinary collision from the [previous B build](prp03-lattice-preflight.md), W and S as above. Same exclusive cloud host and tape, serial dynamic query sum only, no outer setup or plane calls, fresh processes. Six complete permutations: BWS, WSB, SBW, BSW, SWB, WBS. Against B apply the unchanged screen: median paired 36–65 ratio ≤.93, at least 5/6 wins, full sum ratio ≤1. To justify S's extra staging also require S/W ≤.98 on 36–65 with ≥4/6 wins and full ratio ≤1. Prefer S only if both tests pass, otherwise W if qualified. No live attempt without separate controls and a source freeze.

~~~sh
p=reports/prp03/performance; t="$HIST/r5/export"; b=build/ladder/base
python3 "$p/atlas_build.py" build/warp --count --tape "$t"
python3 "$p/atlas_build.py" build/warp --resume --tape "$t"
python3 "$p/atlas_samples.py" build/warp build/warp-s "$t" "$b"
python3 "$p/atlas_checks.py" build/warp build/warp-s build/warp-tests "$b"
python3 "$p/atlas_clock.py" "$b" build/warp build/warp-s build/warp-tests/atlas-checks.json \
    build/warp-time --run "$t" --publish build/warp-timing
~~~
