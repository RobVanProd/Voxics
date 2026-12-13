"""Export selected Yard meshes in assembled coordinates. Run from Blender.

Select parts in Object Mode and run this text from the Scripting workspace.
The script writes a new OBJ next to the .blend. No timeline or scene edits.

Headless example
    blender -b build/Yard-04.blend --python-exit-code 1 \
        --python scripts/blender_export_art.py -- build/custom.obj 51 233
"""
import math
from pathlib import Path
import sys

import bpy


def color(c):
    # Linear Blender material and vertex colors to sRGB vertex triples.
    def srgb(x):
        x = min(1., max(0., x))
        return x * 12.92 if x <= .0031308 else 1.055*x**(1/2.4)-.055
    return tuple(round(srgb(x), 5) for x in c[:3])


def finish(material):
    if material is None:
        return 'Paint', (.72, .72, .72)
    name = material.name.split('/')[-1].split('.')[0].strip().replace(' ', '_')
    tint = material.diffuse_color
    if material.use_nodes:
        bsdf = next((n for n in material.node_tree.nodes if n.type == 'BSDF_PRINCIPLED'), None)
        if bsdf and not bsdf.inputs['Base Color'].is_linked:
            tint = bsdf.inputs['Base Color'].default_value
    return name, color(tint)


def export(path, selection):
    objects = [o for o in selection if o.type == 'MESH' and ('piece' in o or 'owner' in o)]
    if not objects:
        raise ValueError('Select at least one building part or infill object in Object Mode.')
    graph = bpy.context.evaluated_depsgraph_get()
    lines = ['# Voxics. Original building frame, meters, Y up, sRGB tints.']
    index = 0
    uv_indices = {}
    faces = 0
    for obj in sorted(objects, key=lambda o: o.name):
        infill = 'owner' in obj
        owner = obj.parent if infill else obj
        origin = owner['gridOrigin']
        name = f'Y04_{owner["piece"]}' + ('_Infill' if infill else '_Body')
        if '_Detail' in obj.name:
            name += '_Detail'
        lines.append('o ' + name)
        # Original grid-local geometry survives even when this animated
        # object has zero scale or is in the middle of a fall. Object
        # transforms from the simulation must never be baked into the OBJ.
        mesh = obj.evaluated_get(graph).data
        if mesh is None:
            raise ValueError(f'{obj.name} has no evaluated mesh.')
        mesh.calc_loop_triangles()
        colors = mesh.color_attributes.active_color
        uv = mesh.uv_layers.active
        materials = [finish(m) for m in mesh.materials] or [finish(None)]
        seen = {}
        active = None
        for tri in mesh.loop_triangles:
            mat, default = materials[min(tri.material_index, len(materials)-1)]
            if mat != active:
                lines.append('usemtl ' + mat)
                active = mat
            indices = []
            for vi, loop in zip(tri.vertices, tri.loops):
                tint = default
                if colors and colors.domain in {'POINT', 'CORNER'}:
                    tint = color(colors.data[loop if colors.domain == 'CORNER' else vi].color)
                key = vi, tint
                if key not in seen:
                    x, y, z = mesh.vertices[vi].co
                    v = (origin[0]+x, origin[1]+z, origin[2]-y, *tint)
                    if not all(math.isfinite(x) for x in v):
                        raise ValueError(f'Non-finite coordinate or color in {obj.name}.')
                    lines.append('v '+' '.join(f'{x:.9g}' for x in v))
                    index += 1
                    seen[key] = str(index)
                corner = seen[key]
                if uv:
                    coords = tuple(round(value, 7) for value in uv.data[loop].uv)
                    if coords not in uv_indices:
                        uv_indices[coords] = str(len(uv_indices)+1)
                        lines.append('vt '+' '.join(f'{x:.9g}' for x in coords))
                    corner += '/'+uv_indices[coords]
                indices.append(corner)
            lines.append('f '+' '.join(indices))
            faces += 1
    data = ('\n'.join(lines)+'\n').encode('utf-8')
    if faces == 0 or faces > 65536 or index > 200000 or len(data) > 16*1024*1024:
        raise ValueError('Use 1 to 65536 triangles, up to 200000 vertices and 16 MiB per file.')
    path.write_bytes(data)
    print(f'Wrote {len(objects)} meshes, {faces} triangles to {path}')


def main():
    if bpy.app.background:
        path, *ids = sys.argv[sys.argv.index('--')+1:]
        requested = {int(x) for x in ids}
        objects = [o for o in bpy.context.scene.objects
                   if not requested or o.get('piece', o.get('owner')) in requested]
        export(Path(path).resolve(), objects)
        return
    if not bpy.data.filepath or bpy.context.mode != 'OBJECT':
        raise ValueError('Save your .blend and return to Object Mode before exporting.')
    base = Path(bpy.data.filepath)
    dest = base.with_name(base.stem+'-art.obj')
    n = 1
    while dest.exists():
        n += 1
        dest = base.with_name(f'{base.stem}-art-{n}.obj')
    export(dest, bpy.context.selected_objects)

    def draw(menu, context):
        menu.layout.label(text='Load this file in the game with G or drag it onto the yard.')
        menu.layout.label(text=str(dest))

    bpy.context.window_manager.popup_menu(draw, title='Saved Yard artwork', icon='CHECKMARK')


if __name__ == '__main__':
    main()
