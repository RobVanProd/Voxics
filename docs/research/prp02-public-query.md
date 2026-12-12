# R7E: an interior certificate belongs to the pair query

**A passing component suite would have missed a contract change.**
The [R5L](prp02-exit.md) pair shortcuts give the same SDF geometry
but alter the public query's work counts. The counts are honest
for the algorithm used; silently changing tools that rely on the
standalone query accounting is unnecessary.

[Challenge](../../reports/gate1-columns/query_image.cpp) ·
[Guard and checker](../../reports/gate1-columns/public_query.py) ·
[Report](../../reports/prp02/r7e-public-query.json)

For each build compare 393,216 calls twice, in input order, on
a solid, a concave shape with holes and a sparse shape with a
long gap. Eight sizes from 2⁻²⁰ to 2¹⁸ m; 4,096 points per shape
and size, including adjacent doubles around half-grid edges, near
cutoffs, signed zeros and excursions. Build in round-to-nearest
then check the same points under four standard rounding modes.
This exercises the observed host build, not a promise of reproducible
trajectories in nonstandard floating-point environments.

| Public query | Changed physical records | Changed work records | Projection count became zero |
|:--|--:|--:|--:|
| Unrestricted lookup vs R4B | 0 | 27,081 | 459 |
| Pair-only lookup vs R4B | 0 | 0 | 0 |

The unrestricted counter differences by query rounding mode were
12,301 nearest, 3,074 down, 7,157 up and 4,549 toward zero.
Every build rejected 288 nonfinite calls and passed the unmodified
collision, SDF boundary and Cycle 6 query components. Check all
17 words, including seven counters, against the original byte
stream. A low-bit perturbation rotating across those 17 words
must flag every record.

## Choice

In a temporary detached build, add a **private** template to the
shape class. Only internal contact queries opt into the short cell
certificate, single-plane tile lookup and axial verification.
The public path still performs the original probes and makes no
counter adjustments to imitate them. Recompile each dependent
translation unit with the new class definition. This restores
the entire public output digest. Original R5L raw and reduced
witnesses, per-tick work, and both held-out sparse challenges
with/without raw collection still match. No World was stepped
and these are not timing measurements.

~~~sh
set -eu
# Start from the R4B objects, R5A tapes and R5L controls via
# reports/gate1-columns/recover_join.sh in a clean checkout.
d=build/r7e2; f=reports/gate1-columns/public_query.py
python3 "$f" build "$d"
python3 "$f" report "$d" > "$d/result.json"
~~~

The compiler still reports the prior GCC inlined fixed-size sort
warning in the unmodified floor-trial code. The declaration is
local to the detached variant, not installed in this checkpoint.
