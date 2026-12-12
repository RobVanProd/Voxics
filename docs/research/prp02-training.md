# R7B • Can profile-guided compilation improve discovery?

Keep generic compilation for now. On the shared EPYC, none of three
alternatives reduced time by 5% in **both** serial passes on the same
work. These are detached calls, not world or game timings.

[Generator](../../reports/gate1-columns/profile_pairs.cpp) ·
[Driver](../../reports/gate1-columns/profile_pairs.py) ·
[Receipt](../../reports/prp02/r7b-profile.json)

| Compiler treatment | SDF seconds forward / reverse | Paired fraction of control | Fraction, ticks 36–65 |
|:--|--:|--:|--:|
| Portable | 3.756 / 3.795 | 1 / 1 | 1 / 1 |
| Synthetic profile | 4.003 / 3.708 | 1.066 / .977 | 1.062 / .979 |
| Zen 4 | 3.531 / 3.681 | .940 / .970 | .956 / .970 |
| Zen 4 + profile | 3.592 / 3.381 | .956 / .891 | .936 / .889 |

Use identical R5L collision and R5I reducer sources. GCC 14.2,
C++20 release, no fast math or FP contraction. Explicit Zen 4 flag
only on the two affected translation units in two treatments;
**not** a portable binary or a new instruction-set requirement on
the project. Train the compiler on 16 other shapes from a separate
seed, 1,536 perturbation paths of eight calls on three axes, not on
the measured tape. History hints can only go from one call to the
next in the same short sequence. Poses are predetermined. No
physics integration. Both profiles took about 12.4 s each to
instrument and train in addition to the regular kernel build.

The training harness compared 12,288 calls (10,672 with history),
1,196,287 candidates and 48,927 selected contacts by deterministic
digest. Require both compiler profile artifacts and error on
missing or mismatched training. All four final objects then match
the frozen [R5A](prp02-cost.md) reduced and raw checks, semantic
fields and unaltered probe counts, plus sparse fixtures, malformed
conditions and tie controls with and without raw output. Reverse
the entire timing sequence after the first pass. Exclude tape
access, shape construction and other phases. Keep both runs, even
the slower ones. No treatment proceeded to the parallel comparison.

## Reproduce

Requires the compiler to support `-march=znver4` and a compatible
host; do not run the ISA arms on an unsupported CPU. Use a new
output directory and [R5L prerequisites](../../reports/gate1-columns/recover_join.sh).

```sh
f=reports/gate1-columns/profile_pairs.py
d=build/r7b2
for op in build check measure; do python3 "$f" "$op" "$d"; done
python3 "$f" report "$d" >"$d/summary.json"
```

Different runs have different timings; object and challenge hashes,
flags, raw time sums and ratios are recorded for interpretation.
