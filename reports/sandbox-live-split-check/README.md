# Live static split: verified sandbox checkpoint

Source: [live-split implementation](https://github.com/RobVanProd/Voxics/commit/d4263ec00ed2ce21fa34e2936849ac69f256b695).
The manifest records the exact source tree, the equivalent local source commit
used for measurement, and binary SHA-256. The Gate 1 executable does not link
the experimental split path.

```sh
make -j2
make test support-check connectivity-check fragment-check live-split-check
python3 -m unittest discover -s tests -p 'test_cycle6_assessment.py'
python3 scripts/run_gate.py --label repeat-live-split-t8 --threads 8
```

- Base 24 Make tests, all four laboratory targets, and all 10 assessment tests passed.
- The live split test applies two alternate single-voxel edits at tick 40 in
  an already-running world. The side edit leaves 161 attached cells. The
  bridge edit leaves 97 attached cells on the original body ID and spawns a
  falling 64-cell chunk that lands and stays asleep. The unrelated witness
  stays asleep, while a separate test verifies the old support neighbor wakes.
- The rejected source operations leave the world hash unchanged. Reset to the
  warmed original state is exact; both edits replay 180/180 ticks bit-for-bit
  and agree across one and four total threads.
- Full unchanged 216-body fixture: initial hash and all 360 hashes match the
  archived [Cycle 6 eight-thread run](../cycle6-attempt2-t8.csv); all 360
  within-run replay hashes and reset also match. Maximum independent overlap
  is 26.87 mm, 210/216 sleep at five seconds, and the cloud run measured
  15.62 / 56.68 / 95.51 ms median / p99 / max physics time. **Strict Gate 1
  remains failed.** No improvement is inferred from shared-host timing.

This proves a bounded between-step static edit, not a general fracture or
stress model, renderer, or shipping latency claim. The copy-based transaction
is not yet suitable for a frame budget.
