"""Set up the game meshes for editing and rendering in Blender 4.3.

blender -b --factory-startup --python-exit-code 1 --python scripts/blender_yard.py -- \
    build/Yard-04.glb build/Harbor.glb build/Yard-04.blend
"""
import math
import sys
from pathlib import Path

import bpy
from mathutils import Vector

model, harbor, destination = [Path(s).resolve() for s in sys.argv[sys.argv.index('--')+1:]]
bpy.ops.wm.read_factory_settings(use_empty=True)
scene = bpy.context.scene
scene.name = 'VOXICS  /  Yard 04'
scene.render.fps, scene.render.fps_base = 60, 1.
bpy.ops.import_scene.gltf(filepath=str(model), import_shading='NORMALS')
pieces = list(scene.objects)
scene.frame_start = 1
scene.frame_end = max(1, round(max((a.frame_range[1] for a in bpy.data.actions), default=1)))
bpy.ops.import_scene.gltf(filepath=str(harbor), import_shading='NORMALS')


def group(name):
    collection = bpy.data.collections.new(name)
    scene.collection.children.link(collection)
    return collection


def move(obj, collection):
    for old in list(obj.users_collection):
        old.objects.unlink(obj)
    collection.objects.link(obj)


levels = [group(f'0{i}  /  Level {i}') for i in range(1, 5)]
site, rig = group('05  /  Surroundings'), group('06  /  Shot and lighting')
for obj in pieces:
    owner = obj.parent if 'owner' in obj else obj
    move(obj, levels[owner['floor']-1])
move(bpy.data.objects['Harbor'], site)
for mat in bpy.data.materials:
    # Keep the embedded tiles and per-vertex albedo intact.
    if not mat.use_nodes:
        continue
    bsdf = next((node for node in mat.node_tree.nodes if node.type == 'BSDF_PRINCIPLED'), None)
    if not bsdf:
        continue
    if 'Glass' in mat.name:
        bsdf.inputs['Metallic'].default_value = .62
        bsdf.inputs['Roughness'].default_value = .135
    if any(key in mat.name for key in ('Concrete', 'Aggregate', 'Deck')):
        bevel = mat.node_tree.nodes.new('ShaderNodeBevel')
        bevel.location = (bsdf.location.x - 260, bsdf.location.y - 500)
        bevel.inputs['Radius'].default_value = .009
        bevel.samples = 2
        mat.node_tree.links.new(bevel.outputs[0], bsdf.inputs['Normal'])


def textured(name, base, roughness, scale, relief):
    mat = bpy.data.materials.new(name)
    mat.use_nodes = True
    n, link = mat.node_tree.nodes, mat.node_tree.links.new
    shader = n.get('Principled BSDF')
    shader.inputs['Roughness'].default_value = roughness
    coords = n.new('ShaderNodeTexCoord')
    coords.location = (-940, 60)
    tex = n.new('ShaderNodeTexNoise')
    tex.location = (-720, 60)
    tex.inputs['Scale'].default_value = scale
    tex.inputs['Detail'].default_value = 5.
    tex.inputs['Roughness'].default_value = .65
    link(coords.outputs['Object'], tex.inputs['Vector'])
    ramp = n.new('ShaderNodeValToRGB')
    ramp.location = (-430, 100)
    ramp.color_ramp.elements[0].position = .2
    ramp.color_ramp.elements[0].color = tuple(c*.54 for c in base)+(1.,)
    ramp.color_ramp.elements[1].position = .82
    ramp.color_ramp.elements[1].color = tuple(c*1.45 for c in base)+(1.,)
    link(tex.outputs['Fac'], ramp.inputs['Fac'])
    link(ramp.outputs['Color'], shader.inputs['Base Color'])
    bump = n.new('ShaderNodeBump')
    bump.location = (-370, -200)
    bump.inputs['Strength'].default_value = .47
    bump.inputs['Distance'].default_value = relief
    link(tex.outputs['Fac'], bump.inputs['Height'])
    link(bump.outputs['Normal'], shader.inputs['Normal'])
    return mat


def surface(name, quads, mat):
    points, faces = [], []
    for x0, x1, y0, y1, z in quads:
        i = len(points)
        points.extend([(x0,y0,z), (x1,y0,z), (x1,y1,z), (x0,y1,z)])
        faces.append((i,i+1,i+2,i+3))
    mesh = bpy.data.meshes.new(name)
    mesh.from_pydata(points, [], faces)
    obj = bpy.data.objects.new(name, mesh)
    site.objects.link(obj)
    mesh.materials.append(mat)
    return obj


surface('Quay foundation', [(-39,39,-36,18.2,-.013)], textured('Joints', (.065,.066,.059), .88, 15, .012))
tiles = []
for x in range(-8, 8):
    for y in range(-8, 4):
        tiles.append((4.875*x+.009,4.875*(x+1)-.009,max(-36,4.875*y)+.009,min(18.2,4.875*(y+1))-.009,0))
surface('Concrete apron', tiles, textured('Apron', (.264,.25,.226), .71, 1.48, .022))
surface('Basin', [(-900,900,-900,900,-.46)], textured('Water', (.019,.114,.161), .258, 1.8, .123))

world = bpy.data.worlds.new('Marine daylight')
scene.world = world
world.use_nodes = True
sky = world.node_tree.nodes.new('ShaderNodeTexSky')
sky.sky_type = 'NISHITA'
sky.sun_elevation = math.radians(32)
sky.sun_rotation = math.radians(235)
sky.sun_disc = False
sky.air_density, sky.dust_density = 1.05, 1.85
sky.location = (-450, 120)
bg = world.node_tree.nodes.get('Background')
bg.inputs['Strength'].default_value = .25
world.node_tree.links.new(sky.outputs['Color'], bg.inputs['Color'])
lamp = bpy.data.lights.new('Low sun', 'SUN')
lamp.energy, lamp.angle = 4.3, math.radians(2.8)
lamp.color = (1.,.861,.692)
sun = bpy.data.objects.new('Low sun', lamp)
sun.location = (-19,-18,26)
sun.rotation_euler = (-sun.location).to_track_quat('-Z','Y').to_euler()
rig.objects.link(sun)

# The camera moves independently of the 60 Hz body tracks.
camera = bpy.data.cameras.new('Yard camera')
camera.sensor_fit = 'VERTICAL'
camera.sensor_height, camera.lens = 24., 38.
camera.clip_start, camera.clip_end = .15, 1400.
cam = bpy.data.objects.new('Yard camera', camera)
rig.objects.link(cam)
scene.camera = cam


def shot(tick, yaw, pitch, distance, focus):
    direction = Vector((math.sin(yaw)*math.cos(pitch), -math.cos(yaw)*math.cos(pitch), math.sin(pitch)))
    cam.location = direction*distance+Vector((0,0,focus))
    cam.rotation_euler = (-direction).to_track_quat('-Z','Y').to_euler()
    for prop in ('location','rotation_euler'):
        cam.keyframe_insert(data_path=prop, frame=tick)


shot(1, .663, .174, 38.3, 6.65)
shot(108, .614, .178, 37.7, 6.45)
shot(225, .52, .301, 35.8, 2.7)
shot(415, .42, .42, 32.8, 1.66)
shot(600, .34, .467, 31.8, 1.45)
for tick, title in ((1,'Intact'), (61,'First cut'), (151,'Debris contact'), (527,'At rest')):
    scene.timeline_markers.new(title, frame=tick)

scene.view_layers[0].use_pass_mist = True
world.mist_settings.start = 42.
world.mist_settings.depth = 108.
world.mist_settings.falloff = 'LINEAR'
scene.use_nodes = True
nodes = scene.node_tree.nodes
link = scene.node_tree.links.new
nodes.clear()
image = nodes.new('CompositorNodeRLayers')
mist = nodes.new('CompositorNodeMath')
mist.operation = 'MULTIPLY'
mist.inputs[1].default_value = .86
mix = nodes.new('CompositorNodeMixRGB')
mix.inputs[2].default_value = (.68,.88,1.1,1)
result = nodes.new('CompositorNodeComposite')
for node, x in ((image,-540),(mist,-260),(mix,0),(result,250)):
    node.location = (x,0)
link(image.outputs['Mist'],mist.inputs[0])
link(mist.outputs[0],mix.inputs[0])
link(image.outputs['Image'],mix.inputs[1])
link(mix.outputs[0],result.inputs[0])

scene.render.engine = 'CYCLES'
scene.cycles.samples = 48
scene.cycles.max_bounces = 4
scene.cycles.diffuse_bounces = 2
scene.cycles.glossy_bounces = 2
scene.cycles.use_denoising = False
scene.render.resolution_x, scene.render.resolution_y = 1920,1080
scene.render.resolution_percentage = 100
scene.render.image_settings.file_format = 'PNG'
scene.render.filepath = '//renders/yard-'
scene.view_settings.view_transform = 'AgX'
scene.view_settings.look = 'AgX - Medium High Contrast'
scene.sync_mode = 'FRAME_DROP'
scene.frame_set(1)
bpy.ops.object.select_all(action='DESELECT')
for area in bpy.context.screen.areas:
    if area.type == 'VIEW_3D':
        space = area.spaces.active
        space.region_3d.view_perspective = 'CAMERA'
        space.region_3d.view_camera_zoom = 12
        space.overlay.show_overlays = False
        space.shading.color_type = 'VERTEX'
        space.shading.light = 'STUDIO'
        space.shading.show_cavity = True
        space.shading.cavity_type = 'WORLD'
        space.shading.show_shadows = True

notes = bpy.data.texts.new('Read me')
notes.write('''VOXICS    /    YARD 04

60 Hz simulation baked to individual rigid object tracks. Frames 1–600.
Use the floor collections to find a part. Each mesh is local to its
voxel grid origin. Replace the mesh data while retaining its object and
animation. Fracture descendants are independent nodes. Visibility uses
stepped scale keys. The separate infill object is a child of its panel.

To play with edited art, edit vertices in Edit Mode, return to Object
Mode and select the part objects. From the Scripting workspace run
"Export selected to Yard.py". This manual exporter writes an OBJ next
to the saved .blend using the original grid origins, at any frame.
Drag that OBJ onto the browser game or use G and Load OBJ.
Select a parent alone to let the game split its artwork at fracture.
Export child bodies too if you prefer hand-built broken surfaces.
Press Z to look down at the roof. G saves a new animated GLB.

The game records gravity, collisions, joint failures and sleeping.
This Blender project adds a camera, an apron, water and lighting.
Run the game for new cuts, procedural dust, sound and scoring.
''')
exporter = bpy.data.texts.new('Export selected to Yard.py')
exporter.write(Path(__file__).with_name('blender_export_art.py').read_text(encoding='utf-8'))
for screen in bpy.data.screens:
    for area in screen.areas:
        if area.type == 'TEXT_EDITOR':
            area.spaces.active.text = exporter
            area.spaces.active.show_line_numbers = True
exporter.cursor_set(0, character=0)
bpy.ops.file.pack_all()
bpy.ops.wm.save_as_mainfile(filepath=str(destination), compress=True)
