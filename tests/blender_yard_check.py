"""Optional Blender 4.3 integration test. Compare imported animation to raw native poses."""
import bpy
import csv
import itertools
import math
import os
import sys

model, poses = sys.argv[sys.argv.index('--') + 1:]
if model.endswith('.blend'):
    bpy.ops.wm.open_mainfile(filepath=os.path.abspath(model))
else:
    bpy.ops.wm.read_factory_settings(use_empty=True)
    bpy.context.scene.render.fps = 60
    bpy.context.scene.render.fps_base = 1.
    bpy.ops.import_scene.gltf(filepath=os.path.abspath(model))
scene = bpy.context.scene
parts = {x['piece']: x for x in scene.objects if 'piece' in x}
glass = {x['owner']: x for x in scene.objects if 'owner' in x}
assert len(parts) >= 124 and len(glass) == 48
error_v = error_q = 0.
frames = checks = 0
with open(poses, encoding='ascii') as file:
    for tick, batch in itertools.groupby(csv.DictReader(file), lambda r: int(r['tick'])):
        scene.frame_set(tick)
        frames += 1
        records = {int(r['id']): r for r in batch}
        shown = {i for i, x in parts.items() if x.scale.x > .5}
        assert records.keys() == shown, (tick, shown ^ records.keys())
        for i, row in records.items():
            obj = parts[i]
            if i in glass:
                assert (glass[i].scale.x > .5) == bool(int(row['infill'])), (tick, i, 'infill')
            assert obj['parentPiece'] not in shown, (tick, i, 'two generations')
            x, y, z = [float(row['grid_' + k]) for k in 'xyz']
            error_v = max(error_v, math.dist(obj.location, (x, -z, y)))
            x, y, z, w = [float(row['q' + k]) for k in 'xyzw']
            q = obj.rotation_quaternion
            error_q = max(error_q, min(math.dist(q, (w, x, -z, y)), math.dist(q, (-w, -x, z, -y))))
            checks += 1
assert error_v < 1.e-4 and error_q < 1.e-4, (error_v, error_q)
print(f'PASS {frames} frames, {checks} visible poses, max position {error_v:.8g} m, quaternion {error_q:.8g}')
