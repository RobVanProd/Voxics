# Working with the Yard 04 meshes

## Make a cut and keep the result

Open the single-file web build. Drag to orbit, scroll or pinch to zoom,
then click a surface to cut it. Striped plates select the joint behind
the panel. The four named buttons each start over with one edit. Replay
uses your sequence of cuts and the ticks at which you made them. A new
cut during replay replaces the rest of the sequence.

Press **Z** for an overhead view and **F** for the starting angle.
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

## Save and edit a cut plan

Press **K** after a cut. The browser downloads a small text file.
The desktop game writes a numbered `.yard` file beside the executable.
If necessary, move the game to a writable folder. Drop a plan back onto
either player, or choose **G → Load plan** in the browser. Loading a valid
plan starts over with the current mesh skin and camera. Press **T** to
replay it. A manual cut during playback replaces the remaining inputs.

Each row has a tick and a piece ID. One tick is 1/60 second. Tick zero
is the instant before the first update. Pause and point at a piece for
its ID. A striped plate shows the joint it controls. Press period for
a single step. The [90-tick example](../examples/yard/Interval-90.yard)
is equivalent to

```text
VOXICS-Y04 1
# tick   piece
0        153
90       45
```

Change 90 to 180 for the [second run](../examples/yard/Interval-180.yard).
The game reads only commands. Gravity, damage, impacts and fracture are
computed again. If a part has already broken, or a fragment has yet to
appear, the game reports a missed cut. It keeps the original piece IDs.
Use increasing whole ticks, one cut per tick, and up to 2,048 cuts in
64 KiB. Text after a `#` is ignored. A malformed plan leaves your run alone.

## Generate the models from native code

A C++20 toolchain and GNU Make suffice. This path has no window, browser,
Blender or glTF library dependencies.

```sh
make -j2 yard-glb
./build/yard_export build/Yard-04.glb pier --poses build/poses.csv
./build/yard_export build/Harbor.glb harbor
python3 scripts/yard_blue.py build/Yard-Blue.obj
./build/yard_export build/Take.glb examples/yard/Interval-90.yard \
    --frames 780 --skin build/Yard-Blue.obj
```

`yard-glb` writes the intact and animated models in `build/`. The exporter
also accepts `bay`, `trim` and `corner` for the other edits. The native preset clip
has one second at rest and nine seconds after the input. Tick 0 is the
initial pose, tick 60 is the last intact sample and tick 61 shows the first
result. There are 601 samples including both endpoints. Kept or sleeping
poses use sparse keys. The optional CSV contains one row per visible piece
per tick and includes the rigid grid transform, infill and sleep state.
For a `.yard` plan, the input ticks are used exactly as written. The
default length is 600 ticks. Set `--frames` up to 3,600 for longer takes.
The same file can be played with `make play ARGS="--plan examples/yard/Interval-90.yard"`.
On Windows, run `YardExport.exe` in place of `./build/yard_export`.

## Replace the visible art

In Blender, open the supplied `Yard-04.blend` or set the frame rate to 60
**before** importing a GLB. Scrub the timeline. Select a piece in one of the
four Level collections. Edit its mesh in Edit Mode, or assign replacement
mesh data to that same object. Retain its origin, object transform, parent
relationships and animation. Keep the separate infill child for glass and
shutters. For a **baked Blender shot**, the intact part and its fracture
descendants have independent meshes. A descendant may have zero scale at
the start. Find a frame when its parent has broken to inspect it. For the
**live game**, you can supply just the parent.

### Put your changes back into the game

1. Open **Yard-04.blend**. Start with one visible piece. In Edit Mode,
   move some vertices or add geometry. Use vertex paint to change its tint.
   For a separate accent, duplicate the object, add `_Detail` to its name
   and replace the duplicate's vertices in Edit Mode. Keep its properties.
2. Return to **Object Mode** and select the pieces to export. In the
   **Scripting** workspace, run **Export selected to Yard.py** in the text
   editor. It writes a new `-art.obj` next to your saved Blender file.
   It uses evaluated local vertices and the original grid offset, so
   scrubbing to a later frame does not bake the fall into the mesh.
3. Drop the OBJ on the browser or SDL game. In the browser you can also use
   **G → Load OBJ**. Try a cut, pause, then swap models and replay. The new
   mesh is pickable and follows the existing simulation. **G → Restore**
   or **O** on desktop returns to the original art. Each successful import
   starts from the stock meshes. Put all the changes you want in one file.

For a ready-made example choose **G → Try blue cladding**. It adds front
panels, side signs and roof graphics, and replaces two rooftop units with
fan housings. Press **Z**, then **1** to watch the paint follow the roof
fragments. The browser also exports the custom artwork with the GLB.
To reproduce the example on desktop or export just pieces 51 and 233
from Blender, run

```sh
python3 scripts/yard_blue.py build/Yard-Blue.obj
make play ARGS="--skin build/Yard-Blue.obj"
blender -b build/Yard-04.blend --python-exit-code 1 \
    --python scripts/blender_export_art.py -- build/custom.obj 51 233
make play ARGS="--skin build/custom.obj"
```

### How artwork breaks

On import, the game clips the parent mesh to each deck or pier fragment
along the same stepped seam as the voxel runs. Texture coordinates carry
through the split. A pier loses its crushed band. Details outside the
proxy survive on their side of the seam. Solid replacements get exposed
core faces sized to the physical proxy. An unusual silhouette or a hollow
part may need a hand-authored interior.

For full control, include a replacement for one or both children in the
same OBJ. An explicit child body supersedes inherited body art. The same
rule applies independently to infill. A child detail adds to the result.
If you want automatic splitting, select only the parent when exporting
that family. An OBJ containing every original child overrides the automatic
split. A recording with the new art in the browser bakes the fragments
back into a GLB, ready to bring into Blender.

### Writing your own OBJ

Use right-handed assembled positions in meters, +Y up. At least one object
or group needs a matching `Y04_` ID. The first vertex index is 1. Each
triangle must wind counterclockwise as seen from outside. This small
example adds one colored triangle in front of a fascia.

```obj
o Y04_51_Detail
usemtl Paint
v 1.3 2.58 3.84 1 0.55 0.1
v 2.1 2.58 3.84 1 0.55 0.1
v 1.7 2.88 3.84 1 0.55 0.1
f 1 2 3
```

| OBJ convention | Effect |
|---|---|
| `o Y04_51` or `o Y04_51_Body` | Replace the solid mesh on piece 51 |
| `o Y04_51_Detail` | Add to the existing solid mesh |
| `o Y04_51_Infill` | Replace the shutter or glass that disappears on impact |
| `o Y04_51_Infill_Detail` | Add geometry to that infill |
| `usemtl` | Choose Paint, Concrete, Cladding, Glass, Vent, Joint, Deck, Siding or Aggregate |
| `v x y z r g b` | Optional sRGB channels from 0 to 1, averaged over each triangle |
| `vt u v` | Optional coordinates into the built-in tile for that finish |
| `f` | Triangles or convex quads, including negative indices and v/vt/vn syntax |

The Joint finish on a front panel picks its enclosed pier. Keep the
striped plate when replacing the panel to preserve that shortcut.
Triangles have flat normals. The game ignores external MTL files and
image paths. Use up to 16 MiB, 65,536 triangles, 200,000 positions and
200,000 UVs per import, within ±128 m per axis and ±256 UV tiles. The
automatic split can generate up to 131,072 additional clipped triangles.
An import that exceeds these limits leaves the current skin intact.
Performance depends on the mesh. This is a rendering and picking layer.
A fixture that needs different loads, collision or fracture shapes also
needs physical pieces in the kit.

### Mesh coordinates and metadata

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
make -j2 build/collapse_bench
python3 tests/test_yard_art.py --blend build/Yard-04.blend
```

The Blender timeline is 60 Hz. Its offline Cycles render time is independent
of the live game's frame budget.

## Record game footage

On Linux, install FFmpeg with ffprobe, libx264 and drawtext. Run

```sh
make -j2 build/collapse_bench
python3 scripts/capture_yard.py build/Yard-04.mp4 --reel
python3 scripts/capture_yard.py build/My-cut.mp4 --scenario corner --skin build/custom.obj
python3 scripts/capture_yard.py build/Timed.mp4 --plan examples/yard/Interval-180.yard \
    --frames 780 --left --skin build/Yard-Blue.obj
```

The first command after the build records all four presets with key labels
and a brief highlight on the target. It uses the sample blue meshes for the
last cut. The single-shot command uses a clean view. Choose a new output
filename for each take. The game sends raw frames through a pipe to avoid
storing them uncompressed. It generates 800 mono audio samples for each
complete simulation snapshot. Each output frame is exactly one tick apart.
Use `--width 3840` to supersample before downscaling to 1080p.

Offline recording waits for every image, even if encoding takes longer
than 1/60 second. For live window timings, build `build/voxics_collapse`
and run `python3 scripts/bench_yard.py build/timings --window --motion pointer`.
Add `--width 1920 --height 1080` for full HD, `--skin FILE.obj` for your own
geometry or `--paced` to check real-time submissions.
Use `--motion orbit --left --plan examples/yard/Interval-90.yard --frames 780`
to measure the first timing example. The benchmark rejects incomplete or
missed plans and records the file hash.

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
