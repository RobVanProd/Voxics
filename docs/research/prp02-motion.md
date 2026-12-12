# Did the extra forecast overruns conceal missed collisions? (R4E)

**No missed pair found in this window.** The [full run](prp02-r4a.md)
had six more body/substep travel-forecast overruns, but that net change
hides 25 candidate-only and 19 stock-only events, with 772 in common.
The hard two-voxel motion bound is a different guard. All events and
both official penetration peaks occurred within the first **40 ticks**.
This diagnostic covers that interval only, not later stacks or other
scenes. The [rubble transfer regression](prp02-controls.md) still rules
out adopting R4A.

| Quantity | Stock | R4A |
| --- | ---: | ---: |
| Forecast overruns | 791 | 797 |
| Events touching a new sampled overlap in that substep | 149 | 155 |
| Dynamic peak after integration (mm) | 26.954088 | 23.588408 |
| Dynamic peak after first position sweep (mm) | 26.909487 | 22.753445 |
| Dynamic peak after second sweep (mm) | 26.870541 | 22.723048 |
| Dynamic peak range between phases (mm, rounded) | 26.954088–26.979679 | 23.588408–23.636551 |
| Queried dynamic intervals witnessed over 25 mm | 5 | 0 |
| Unqueried intervals with possible overlap | 0 / 11,216,835 | 0 / 11,216,754 |
| Floor peak range (mm, rounded) | 9.384008–9.428454 | 9.384008–9.428454 |

After each integration and both sequential position passes, every
sampled positive overlap touching an overrun body had at least one
retained row for that body pair. A row does **not** establish coverage
of every individual cube witness. Both runs have the same exception
elsewhere: bodies 10/46 at 24.0 were queried without a retained row.
They overlap 0.356323 mm after integration and both position passes.
Neither body overran its forecast. The highest R4A sample is at 35.0,
pair 120/156, immediately after integration, above the official
tick-end maximum of 22.510046 mm but still under 25 mm.

## Independent checks and assumptions

An instrumented copy of the hash-checked World exports poses, travel
budgets, queried pairs and retained row counts. It performs no new
collision queries. A separate process rebuilds the seed's 23,368
occupied cubes and evaluates 640 snapshots per mode. It reuses the
15-axis SAT math but enumerates pairs via world-space cube centers and
outward-rounded bounding spheres instead of the official inverse-grid
lookup. Floor overlap is computed from the projected half-width of
each occupied cube. All 40 state hashes and dynamic tick-end maxima
match the uninstrumented four-worker gate exactly; floor agrees within
1e-12 m and every per-tick forecast count agrees.

There are 11,249,280 pair intervals per mode, including the floor:
three pose transitions per substep. Interpolate each body's center
linearly and orientation along the short arc, including each discrete
position correction as a separate path. The latter is a stress test,
**not** a claim of physical motion during the correction.

For any occupied cube pair freeze a separating or minimum-escape axis
at each endpoint. With signed projected overlap ceilings a,b, relative
translation plus both angular travels V bounds the total change of
support along each fixed axis (body radius conservatively encloses
the full grid about its mass center). The minimum translation depth
at fraction f is bounded above, when positive, by both a+fV and
b+(1−f)V, hence by (a+b+V)/2. Take endpoint maxima over cube pairs;
the maximizing pair need not be the same at both endpoints. A negative
box or sphere separation can certify disjoint samples cheaply. Add
1e-10 m numerical padding, clamp the final depth ceiling to zero and
bisect near the maximum or an unresolved threshold crossing. The
global peak bracket target is 0.05 mm; unqueried pairs must show
zero. No interval exhausted its 15-level or 1,024-midpoint guard.
A synthetic crossing of two disjoint-endpoint cubes peaks at 37.5%
of the path; a 3 mm lateral miss stays clear. A deliberately empty
budget must report unresolved. These are engineering bounds, not
outward-rounded interval arithmetic or a general CCD solver.

## Reproduction

Use this source snapshot and the [fresh R4A matrix](prp02-r4a.md#reproduction)
with stock and block 4-worker CSV/JSON files under build/prp02-r4a.
Use a new motion directory:

```sh
make -j2
python3 reports/gate1-columns/motion_capture.py build/r4-motion
python3 reports/gate1-columns/motion_audit.py build/r4-motion build/prp02-r4a \
    | cmp - reports/prp02/r4a-motion.json
```

The [receipt](../../reports/prp02/r4a-motion.json) records all per-mode
trace and sweep digests, counters, brackets and unsupported samples.
The observer never contributes to the measured engine time.
