# Run the native batch checkpoint

This is a headless replay of existing abstract voxel game fixtures.
It produces deterministic JSONL, not gameplay footage, a timing
benchmark or a general scene format.

Build the same replay binary once:

    cmake -S . -B build/checkpoint -DCMAKE_BUILD_TYPE=Release -DVOXICS_LAB_REPLAY=ON -DVOXICS_LAB_GATE2_TOY=ON
    cmake --build build/checkpoint --target voxics_replay --parallel 2

Start with a complete settling and rollback proof:

    build/checkpoint/voxics_replay --batch-checkpoint settled reuse --threads 4 > settled.jsonl

Compare the actual serial full-field path and optional retained reuse
without rebuilding:

    build/checkpoint/voxics_replay --batch-checkpoint settled serial --threads 1 > serial.jsonl
    cmp serial.jsonl settled.jsonl

The same comparison works within each case below. A tape intentionally
omits policy, worker count, timings and addresses so it compares directly.
The program also restores the native boundary and compares a second run
with reversed source order before emitting the transcript.

| Case | Stock outcome | What to look for |
| --- | --- | --- |
| **settled** | Exit 0 | Two compact sources release IDs 4 and 5 on the one shared advancement from tick 20 to 21; source 3 holds. Plane discovery reports contact at tick 101. Both bodies sleep starting at 134 and remain at the same poses through 260. |
| **both** | Exit 3 with a complete tape | Larger compatible fields exercise actual reuse; same IDs, contacts, and exact replays. The slabs record 428 collision ticks but did not both reach persistent sleep by 600. |
| **mixed** | Exit 3 with a complete tape | One incompatible old field safely rebuilds while the other may reuse. The same unresolved large-fixture settling limit is exposed. |
| **late-reject** | Exit 0 | Compact control intentionally trips a stock error after both cuts are staged; hash, shapes and tick stay unchanged. Reset and successful retry reproduce the settled case. |

Run the actual larger comparison, keeping its useful transcript even
when the engine has not qualified settling:

    build/checkpoint/voxics_replay --batch-checkpoint both serial --threads 1 > large-serial.jsonl
    build/checkpoint/voxics_replay --batch-checkpoint both reuse --threads 4 > large-reuse.jsonl
    cmp large-serial.jsonl large-reuse.jsonl

To run the same large fixtures with the opt-in settling fix:

    build/checkpoint/voxics_replay --batch-checkpoint both reuse --threads 4 --research-floor-support > large-settling.jsonl
    build/checkpoint/voxics_replay --batch-checkpoint mixed reuse --threads 4 --research-floor-support > mixed-settling.jsonl

Both opt-in cases exit 0, record two floor-support admissions at tick 174, and hold
both slabs asleep at unchanged poses from tick 371 through 600. The
30-frame confirmation appears at tick 400. For an exact replay comparison,
keep the case and floor-support selection the same; serial/reuse, one/four
workers and reversed source order must not change the tape. Keep the flag
off for the original exit-3 baseline. The compact controls remain exact
with or without the flag. All 48 research tests passed in the Release
build. All four stock tapes and exit codes also matched the previous
binary byte for byte with the same options.

Exit 3 means **contact replay verified, persistent sleep not observed**,
not a successful settle and not a rollback error. Do not ignore it in
scripts that require settling. Exit 2 means invalid checkpoint syntax.
Exit 4 means an unexpected replay or output failure. Replay verification
finishes before any tape is written. A deliberate rejection followed by a verified recovery
is encoded in the successful **late-reject** transcript.

## Read the tape

- **authored_edit** and **snapshot**: real native A cuts with before/after
  hashes, followed by the actual post-capture hash. Capturing the snapshot
  may clear dirty metadata, so it need not keep the pre-capture hash.
- **support**: shared pre-step load, opened connector, released native IDs,
  and result map hash. The third source's opening is null and list is empty.
- **collision**: actual stock narrowphase/manifold row counts, including
  analytical-plane rows. These may include speculative contact rows and
  are not fabricated impact timestamps, per-contact IDs or impulse magnitudes.
- **floor_support_admission**: emitted only on ticks with an actual
  admission; the stock JSONL is unchanged.
- **frame**, **settled**, **end**: native body poses, voxel hashes and
  sleeping state. The settled record requires 30 consecutive sleeping
  fixed frames at the same resting poses; it provides the first sleep tick.
- **verification**: restored pre-step hash and the identical final hash and
  tape after opposite request ordering.

The diagnostic [published two-source measurement](batch-retained-reuse-result.md)
still holds for shared advancement and field reuse. The longer replay exposes
another limit rather than changing any gravity, collision or sleep settings:
the larger fixtures made floor contact, but did not reach joint sleep by
tick 260, 360 or 600 on the sandbox. The compact settles with the same stock
physics. The [native sleep diagnosis](slab-sleep-diagnosis.md) reproduced the
offset toy's real angular motion on one plane and rejected a ranking-only
candidate. That diagnosis made no runtime change. The later [opt-in settling
integration](plane-support-epoch-integration.md) is what the new flag exposes.

Legacy **voxics_replay** file inputs, help and cached/single-source modes
are unchanged. The checkpoint is only built with both research options.
Run the [local research correctness command](research-correctness.md)
to verify it. [Hosted research correctness](../.github/workflows/research-correctness.yml)
is a separate check; the [strict Gate 1 verification](../.github/workflows/gate1.yml)
still fails its historical gate and is not softened by this checkpoint.
Voxics is not a playable or production build.
