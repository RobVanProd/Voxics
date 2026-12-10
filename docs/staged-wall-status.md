# Staged wall checkout receipt

This fixture is an extension of the isolated static-split experiment, not a
candidate in the frozen Gate 1 benchmarks or a Gate 2 stress solver.

`make staged-wall-check` starts an ordinary native world with a static,
488-cell game wall. A separate witness body settles before the first edit
and acts as an unrelated contact-state control.

| World tick | Edit | Anchored cells | Released cells so far |
|---:|---|---:|---:|
| 40 (before edits) | none | 488 | 0 |
| 40 | side edit | 487 | 0 |
| 60 | first manual join edit | 422 | 64 |
| 140 | second manual join edit | 357 | 128 |
| 330 | end, both pieces settled | 357 | 128 |

Both 64-cell pieces enter the existing engine as dynamic bodies and fall
0.700814 m. They first settle to sleep at ticks 109 and 189 and are
stationary for the final 81 ticks. The first is already asleep when the
second is released. Their measured maximum geometric floor intrusion was
1.936945 mm. These are synthetic fixture measurements, not a real-world
material, collapse criterion, or performance figure.

Each split checks stationary original-grid placement, every packed voxel
(including its material and flags), mass conservation minus the one
erased cell, stable retained/body IDs, and the unchanged previously
settled rubble pose at the subsequent edit. Each release also has a
six-tick free-fall check. A full pre-edit rollback removes both new
bodies, reestablishes the original packed wall plus witness state, and
reproduces all 290 tick hashes and three edit-boundary hashes. The same
trace matches with one and four configured workers.

Release CMake/CTest: 29/29 passed. Reproduce raw data:

```sh
make staged-wall-check
./build/test_staged_wall wall-trace.csv wall-geometry.csv
```

The geometry CSV uses recorded original/retained local voxel coordinates,
native center and orientation in the world, current body ID, material flags,
and anchor status. The tiny test intentionally does not measure rubble
pile interaction between the two pieces or trigger structural failure:
edits are authored; detachment, free fall, contact and sleep are simulated.
No production defaults or Gate 1 thresholds changed.
