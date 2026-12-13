"""Build a small demonstration of replacement and additive OBJ artwork."""
import math
from pathlib import Path
import sys


def sample():
    lines = ['# Voxics Yard 04 / Blue Line / assembled meters, Y up, vertex sRGB']
    indices = {}

    def part(piece, detail=True):
        lines.append(f'o Y04_{piece}_' + ('Detail' if detail else 'RoofUnit'))

    def material(name):
        lines.append('usemtl '+name)

    def face(rgb, *points):
        ids = []
        for p in points:
            coords = tuple(round(x, 5) for x in p)
            key = (rgb, coords)
            if key not in indices:
                indices[key] = len(indices)+1
                tint = [round(((rgb >> shift) & 255)/255, 5) for shift in (16, 8, 0)]
                lines.append('v '+' '.join(f'{x:g}' for x in [*coords, *tint]))
            ids.append(str(indices[key]))
        lines.append('f '+' '.join(ids))

    def box(rgb, x, y, z, w, h, d):
        points = [(x+i*w*.5, y+j*h*.5, z+k*d*.5)
                  for k in (-1, 1) for j in (-1, 1) for i in (-1, 1)]
        for order in ('0231', '4576', '0462', '1375', '0154', '2673'):
            face(rgb, *(points[int(i)] for i in order))

    dark, blue, sea, brass, white = 0x12314a, 0x126c9a, 0x27b6b0, 0xffb434, 0xeef4ed
    material('Cladding')
    # Recessed blue panels, teal blades and a single gold reveal over each
    # loading bay. Each section belongs to a different physical part.
    for floor, row in enumerate([[36, 44, 51, 58], [96, 104, 111, 118],
                                 [156, 164, 171, 178], [222, 231, 240, 249]]):
        for i, piece in enumerate(row):
            part(piece)
            x = 4*i-6
            y = (floor+1)*3.4-.675
            box(dark, x, y, 3.723, 3.978, .644, .058)
            box(blue, x, y+.035, 3.766, 3.904, .494, .055)
            box(sea if floor else brass, x, y-.24, 3.837, 3.945, .062, .23)
            for k in range(4):
                c = x+1.55-.255*k
                face(white if k == 0 else sea, (c-.1, y-.132, 3.807), (c+.04, y-.132, 3.807),
                     (c+.24, y+.169, 3.807), (c+.10, y+.169, 3.807))

    # Each half of the stripe follows a separate side panel.
    for floor, pair in enumerate([[29, 59], [89, 119], [149, 179], [214, 250]]):
        for side, piece in zip((-1, 1), pair):
            part(piece)
            y, z = (floor+.5)*3.4, .55*side
            box(dark, 8.166, y, z, .078, 3.36, 1.094)
            box(blue, 8.217, y, z, .035, 3.31, 1.007)
            box(sea, 8.249, y, z+.447*side, .055, 3.32, .065)
            box(brass, 8.25, y-1.565, z, .04, .091, .982)
            if floor == 2:
                glyph = ('111101101101111' if side == 1 else '101101111001001')
                for i, bit in enumerate(glyph):
                    if bit == '1':
                        box(white, 8.252, y+(2-i//3)*.326, z+(1-i%3)*.215, .04, .328, .217)
            else:
                for k in range(4):
                    box(sea if k == 0 else dark, 8.249, y+k*.24-.46, z, .048, .085, .684)

    # The roof is painted on eight intact decks. Their fragments have no
    # override meshes in this file. The game partitions the paint along
    # each physical seam, including the step in the middle of the fracture.
    def panel(rgb, x, z, w, h, y=13.621):
        dx, dz = w*.5, h*.5
        face(rgb, (x-dx, y, z-dz), (x-dx, y, z+dz),
             (x+dx, y, z+dz), (x+dx, y, z-dz))

    for z, row in ((-1.8, (183, 192, 201, 210)), (1.8, (219, 228, 237, 246))):
        for i, piece in enumerate(row):
            x = 4*i-6
            part(piece)
            material('Cladding')
            panel(dark, x, z, 3.96, 3.56, 13.61)
            panel(blue, x, z, 3.87, 3.47, 13.615)
            panel(brass if z > 0 else sea, x, z+math.copysign(1.57, z), 3.90, .105)
            if i in (0, 3) and z > 0:
                # Directional chevrons on the outer strips.
                for j in range(3):
                    for side in (-1, 1):
                        q = z + (j-1)*.8
                        edge = x+side*1.16
                        points = [(x, 13.63, q-.36), (edge, 13.63, q+.07),
                                  (edge, 13.63, q+.38), (x, 13.63, q-.05)]
                        if side == 1:
                            points.reverse()
                        face(white if not j else sea, *points)
            elif i in (0, 3):
                for digit, glyph in enumerate(('111101101101111', '101101111001001')):
                    center = x+(digit-.5)*1.55
                    for k, bit in enumerate(glyph):
                        if bit == '1':
                            panel(white, center+(k%3-1)*.415, z+(k//3-2)*.43, .414, .429)
            else:
                for side in (-1, 1):
                    panel(white, x+side*1.60, z, .10, 2.58)


    # Complete replacement meshes with slanted blades over circular intake
    # grilles. The radius and height are cosmetic and do not change inertia.
    for piece, x in ((233, -2.25), (242, 1.75)):
        part(piece, detail=False)
        material('Cladding')
        box(blue, x, 14.09, 1.6, 2.30, .98, 1.8)
        box(white, x, 14.59, 1.6, 2.38, .10, 1.91)
        box(brass, x, 14.42, 2.518, 2.285, .062, .045)
        material('Vent')
        box(dark, x, 14.06, 2.543, 2.09, .55, .082)
        material('Cladding')
        for off in (-.535, .535):
            def p(i, rad, y):
                a = i*math.tau/20
                return (x+off+math.sin(a)*rad, y, 1.6+math.cos(a)*rad)
            for i in range(20):
                face(blue, p(i,.49,14.64), p(i+1,.49,14.64), p(i+1,.49,14.83), p(i,.49,14.83))
                face(sea, p(i,.49,14.83), p(i+1,.49,14.83), p(i+1,.42,14.83), p(i,.42,14.83))
                face(dark, p(i,.43,14.77), p(i+1,.43,14.77), p(i,0.,14.77))
                if i % 2 == 0:
                    face(white, p(i,.402,14.79), p(i+1,.402,14.805), p(i+1,.08,14.79))
    return '\n'.join(lines)+'\n'


if __name__ == '__main__':
    path = Path(sys.argv[1]) if len(sys.argv)>1 else Path('Yard-Blue.obj')
    path.write_text(sample(), encoding='ascii')
