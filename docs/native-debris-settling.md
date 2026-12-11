# Native fracture debris interrupts an active settling slab

This is a regression for the opt-in research engine. It adds a fixture and a
test, not a physics change. The strict Gate 1 result and default configuration
are unchanged.

Both static sources and the plane are authored before ticking. A single native
cut frees the lower twelve-voxel slab at the start. At boundary 35 the toy
support graph evaluates the upper source: eight units of gravity load exceed
the link capacity of seven. The normal atomic split releases an eight-voxel
fragment. Its initial horizontal velocity is zero; the fixture does not insert
a projectile, prescribe its trajectory, or apply any extra impulse. The
gravity-only fragment reaches the slab after its settling epoch has begun.
The support graph evaluation boundary is authored; the link failure, contact
and subsequent motion are not prescribed. This is a small synthetic fixture,
not full structural failure or gameplay.

| Case | Released | Slab enters settling | Slab exits / first dynamic impulse | Re-entry | Both asleep from |
|---|---:|---:|---:|---:|---:|
| Glancing hit | 36 | 154 | 188 / 188 | 262 | 350 |
| Source offset 0.32 m | 36 | 154 | none | none | 351 |
| Exact-capacity link holds | none | 154 | none | none | 351 (slab only) |

All values are 60 Hz world ticks. Floor support exits when the competing pair
is discovered, before the native solver applies its positive impulse on that
same tick. The target is still awake before impact and shows a measured
velocity response at impact versus the miss. The offset miss and the held
link leave the slab's entire physical and epoch history exactly equal. The
test checks at least 30 consecutive unchanged sleeping poses and compares
all 420 full-world hashes for each case across baseline reset and one/four
workers. This neither benchmarks frame time nor proves behavior at pile scale.

```sh
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release \
  -DVOXICS_LAB_GATE2_TOY=ON -DVOXICS_LAB_REPLAY=ON
cmake --build build -j4
ctest --test-dir build --output-on-failure -R floor_support_native_debris
build/test_floor_support_native_debris
```
