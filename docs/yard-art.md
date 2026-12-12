# Working with the Yard 04 meshes

## Make a cut and keep the result

Open the single-file web build. Drag to orbit, scroll or pinch to zoom,
then click a surface to cut it. Striped plates select the joint behind
the panel. The four named buttons each start over with one edit. Replay
uses your sequence of cuts and the ticks at which you made them. A new
cut during replay replaces the rest of the sequence.

Press Space to freeze the game, then press period to advance a tick.
Press **G** or the download icon. **Current model** saves the pieces
visible at this instant. **Animated collapse** saves the first 60 seconds
of simulation since reset, starting from the intact building. The
recording follows simulated time, including ticks processed between two
draws. Changing playback speed or camera angle leaves those keys alone.
The file is generated locally. No account, network requests, or upload
are involved.

The GLB contains the building, its material tiles, per-vertex colors and
moving parts. Dust, sound, decorative flying chips, the UI and the port
are separate from the structural mesh. The game computes new motion from
its physical state on each playthrough. A GLB plays one recorded result.

## Generate the models from native code

A C++20 toolchain and GNU Make suffice. This path has no window, browser,
Blender or glTF library dependencies.

```sh
make -j2 yard-glb
./build/yard_export build/Yard-04.glb pier --poses build/poses.csv
./build/yard_export build/Harbor.glb harbor
```

`yard-glb` writes the intact and animated models in `build/`. The exporter
also accepts `bay`, `trim` and `corner` for the other edits. The native clip
has one second at rest and nine seconds after the input. Tick 0 is the
initial pose, tick 60 is the last intact sample and tick 61 shows the first
result. There are 601 samples including both endpoints. Kept or sleeping
poses use sparse keys. The optional CSV contains one row per visible piece
per tick and includes the rigid grid transform, infill and sleep state.

## Replace the visible art

In Blender, open the supplied `Yard-04.blend` or set the frame rate to 60
**before** importing a GLB. Scrub the timeline. Select a piece in one of the
four Level collections. Edit its mesh in Edit Mode, or assign replacement
mesh data to that same object. Retain its origin, object transform, parent
relationships and animation. Keep the separate infill child for glass and
shutters. Replace the intact part and its fracture descendants independently.
A descendant may have zero scale at the start. Find a frame when its parent
has broken to inspect it.

The mesh origin is the corner of each part's voxel grid. Vertices are in
meters, with right-handed glTF axes and +Y up. Blender maps a glTF position
`(x, y, z)` to `(x, -z, y)`. Per-node custom properties survive a Blender
import. A static or animated export includes only parts visible at least
once during that recording.

| glTF node property | Use |
|---|---|
| `piece` | Stable integer ID in this building kit |
| `parentPiece` / `childPieces` | Fracture family, with -1 for an original part |
| `floor` / `bay` / `kind` | One-based floor, cell node ID and member type |
| `gridOrigin` | Origin of the grid in the intact, assembled frame, in meters |
| `localCOM` | Mass center relative to that grid origin, in meters |
| `cellSize` / `voxels` | Physical cell width in meters and occupied count |
| `owner` / `role` | Infill child and its owning piece |

Each structural node has independent translation, quaternion and visibility.
Rotation keys use XYZW order with a consistent hemisphere. Visibility uses
stepped scale changes, including the replacement of a broken member with
its children. A graphics engine can use an explicit visibility bit instead
of drawing a mesh at scale zero. Fracture ancestry is metadata. Parenting
the two fragments to the disappearing original would hide both fragments.

### Live attachment in an engine

See [skin.hpp](../include/voxics/lab/collapse/skin.hpp) for the two
transforms computed from the **same** current body. For mesh vertices that
are already local to a grid, use `skinPose(sim, id).grid`. For vertices
authored in the assembled, world-space building, use `.from_rest`. In both
cases, hide the object when `visible()` is false. A rotation about an
off-center mass center needs the translation offset in this function.

```cpp
auto pose = voxics::lab::collapse::skinPose(sim, id);
if (pose.visible()) {
    auto worldA = pose.grid.apply(gridLocalVertex);
    auto worldB = pose.from_rest.apply(assembledVertex);
    // worldA and worldB agree for the same vertex in the two spaces.
}
```

Collision uses occupied runs, full mass and inertia from the part's
BrickMap. Decorative railings, windows and aggregate may extend past the
physical proxy. Editing art alone leaves loads, strength and collisions
unchanged. A new structural design needs a new physical kit.

## Build and verify the Blender scene

The following commands target Blender 4.3 and the native pier recording.
The setup script adds separate collections, a camera move, timeline markers,
a procedural quay and basin, daylight, mist and embedded textures.
The verification script imports the result and checks every visible part and
every glass transition against the original CSV.

```sh
blender -b --factory-startup --python-exit-code 1 --python scripts/blender_yard.py -- \
    build/Yard-04.glb build/Harbor.glb build/Yard-04.blend
blender -b --factory-startup --python-exit-code 1 --python tests/blender_yard_check.py -- \
    build/Yard-04.blend build/poses.csv
```

The Blender timeline is 60 Hz. Its offline Cycles render time is independent
of the live game's frame budget.

## Build and test the web player

With Emscripten activated, Python 3 and Node available, run

```sh
make web
make yard-parity
python3 tests/test_yard_web.py --out build/web-test --shots
```

The last command also needs Playwright for Python and Chromium. Use
`--chromium /path/to/chromium` for a system installation. The ordinary test
loads the self-contained HTML content directly in an isolated page,
drives the actual UI, rejects network requests and checks the downloaded
models. Use `--renderer gpu` for a shorter WebGL 2 smoke test. The optional
`--runs 3` records the time between canvas updates during full playthroughs.

The browser selects WebGL 2 when available. It falls back to software
drawing in another worker on a software-only display. Quality adjusts
during motion. The simulation keeps every owed fixed tick while a slow
display can skip intermediate views. The counter reports updated views,
which can differ from the display's refresh rate. Hidden tabs and open
dialogs pause the clock. Use `?render=cpu` or `?render=gpu&quality=full`
on a served copy to inspect the render paths directly.
