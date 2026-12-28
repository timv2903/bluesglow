"""Knobs, switches, the fader and the logo, each with its own shadow.

The light always comes from the same side, so a knob that turns cannot simply be a turned picture. Knobs with a grip are a
sheet of 8 steps over one tooth, the pointer knobs a sheet of 31 angles. Every step is rendered on its own in the middle of
the light, never beside the others. The pointer knobs have no shadow in the picture: the plugin draws it from a second one
(knob-pointer-shadow), as it has to turn without a step and still fall to the same side.
"""

import os
import tempfile

from PIL import Image, ImageFilter

from scene import *

bake = mat('bake', (0.008, 0.008, 0.010), 0, 0.28, Coat_Weight=0.6, Coat_Roughness=0.12)
brown = mat('brown', (0.040, 0.014, 0.007), 0, 0.25, Coat_Weight=0.6, Coat_Roughness=0.12)
cream = mat('cream', (0.72, 0.62, 0.42), 0, 0.35, Coat_Weight=0.3)
satin = mat('satin', (0.36, 0.37, 0.39), 1, 0.34, Anisotropic=0.6)
line = mat('line', (0.85, 0.80, 0.68), 0, 0.5)
rub = mat('rub', (0.012, 0.012, 0.014), 0, 0.5)


def grip(x, z, r, y0, d, m, n=20, cut=0.012, tp=0.94, turn=0.0):
    # turn: 0 .. 1 of the way to the next tooth, clockwise
    bpy.ops.mesh.primitive_cylinder_add(
        radius=r, depth=d, vertices=8 * n, location=(x, y0 - d / 2, z), rotation=(math.pi / 2, 0, 0)
    )
    o = bpy.context.object
    for v in o.data.vertices:
        an = math.atan2(v.co.y, v.co.x)
        q = (r - cut * (0.5 + 0.5 * math.cos(n * an + 2 * math.pi * turn))) / r * (tp if v.co.z > 0 else 1)
        v.co.x *= q
        v.co.y *= q
    return fin(o, m, 0.014, 3)


def chick(x, z, a, m):
    cyl(x, -0.035, z, 0.235, 0.07, m, 0.02)
    P = []
    for k in range(17):
        t = math.radians(180 + 180 * k / 16)
        P.append((0.165 * math.cos(t), -0.13 + 0.165 * math.sin(t)))
    P += [(0.158, 0.02), (0.118, 0.16), (0.050, 0.355), (-0.050, 0.355), (-0.118, 0.16), (-0.158, 0.02)]
    c, s = math.cos(a), math.sin(a)
    rot = lambda p: (p[0] * c + p[1] * s, -p[0] * s + p[1] * c)
    o = shape([[rot(p) for p in P]], -0.06, 0.24, m, 0.050, 'c', 6)
    o.location.x = x
    o.location.z = z
    l = shape([[rot(p) for p in ((-0.014, 0.03), (0.014, 0.03), (0.012, 0.325), (-0.012, 0.325))]], -0.296, 0.008, line, 0.0, 'l')
    l.location.x = x
    l.location.z = z


def sheet(count, columns, build):
    # build(i) puts up step i, the light stays as it is
    cells = []
    with tempfile.TemporaryDirectory() as folder:
        for i in range(count):
            before = set(bpy.data.objects)
            build(i)
            step = os.path.join(folder, f'{i}.png')
            render(1, 1, True, out=step)
            cells.append(Image.open(step).convert('RGBA'))
            for o in set(bpy.data.objects) - before:
                bpy.data.objects.remove(o)
    n = cells[0].width
    out = Image.new('RGBA', (columns * n, -(-count // columns) * n))
    for i, c in enumerate(cells):
        out.paste(c, (i % columns * n, i // columns * n))
    out.save(OUT)


def skirt(t):
    cyl(0, -0.06, 0, 0.355, 0.12, bake, 0.012, 128, 3, 0.262)
    grip(0, 0, 0.196, -0.15, 0.30, bake, turn=t)
    cyl(0, -0.455, 0, 0.128, 0.03, ALU, 0.01)


def aluminium(t):
    cyl(0, -0.04, 0, 0.315, 0.08, satin, 0.012, 128, 3, 0.245)
    grip(0, 0, 0.175, -0.08, 0.33, bake, 18, 0.012, 0.95, t)
    cyl(0, -0.415, 0, 0.118, 0.03, ALU, 0.01)


def cap(t):
    cyl(0, -0.03, 0, 0.30, 0.06, bake, 0.015)
    grip(0, 0, 0.275, -0.05, 0.26, bake, 36, 0.008, 0.96, t)
    cyl(0, -0.315, 0, 0.222, 0.02, satin, 0.012)


def studioknob(t):
    cyl(0, -0.03, 0, 0.33, 0.06, bake, 0.015)
    grip(0, 0, 0.284, -0.05, 0.26, rub, 28, 0.010, 0.95, t)
    cyl(0, -0.315, 0, 0.231, 0.02, satin, 0.012)


def pedal(m):
    def build(t):
        cyl(0, -0.02, 0, 0.30, 0.04, m, 0.01)
        grip(0, 0, 0.27, -0.03, 0.30, m, 14, 0.020, 0.90, t)

    return build


# number of teeth: as in plugin/ui/Controls.cpp
TURNING = dict(skirt=skirt, aluk=aluminium, cap=cap, studio=studioknob, pedal=pedal(bake), pedalc=pedal(cream))


if WHAT in TURNING:
    catcher(0, 0.4)
    studio(0.9)
    sheet(8, 8, lambda i: TURNING[WHAT](i / 8))
    sys.exit()
if WHAT in ('chickenb', 'chickenk'):
    studio(0.9)
    sheet(31, 8, lambda i: chick(0, 0, math.radians(-150 + 10 * i), brown if WHAT == 'chickenb' else bake))
    sys.exit()
if WHAT == 'chickens':
    # the shadow of a pointer knob that looks up: close to the panel and sharp, further away and soft
    chick(0, 0, 0, bake)
    render(1, 1, True, out=OUT)
    a = Image.open(OUT).getchannel('A')
    out = Image.new('RGBA', (2 * a.width, a.width))
    for i, blur in enumerate((0.018, 0.050)):
        cell = Image.new('RGBA', a.size)
        cell.putalpha(a.filter(ImageFilter.GaussianBlur(blur * a.width)))
        out.paste(cell, (i * a.width, 0))
    out.save(OUT)
    sys.exit()

W, Hh = 1, 1
if WHAT == 'pedalw':
    cyl(0, -0.02, 0, 0.29, 0.04, mat('bk2', (0.02, 0.02, 0.022), 0, 0.35), 0.01)
    cyl(0, -0.17, 0, 0.25, 0.28, mat('sat2', (0.42, 0.43, 0.45), 1, 0.3, Anisotropic=0.7), 0.03, 96, 4, 0.235)
elif WHAT in ('up', 'down'):
    cyl(0, -0.03, 0, 0.13, 0.06, CHROME, 0.015, 6)
    cyl(0, -0.075, 0, 0.088, 0.05, CHROME, 0.015)
    s = 1 if WHAT == 'up' else -1
    bpy.ops.mesh.primitive_cone_add(
        radius1=0.034,
        radius2=0.060,
        depth=0.40,
        vertices=48,
        location=(0, -0.26, s * 0.115),
        rotation=(math.radians(90 - s * 32), 0, 0),
    )
    fin(bpy.context.object, CHROME)
    ball(0, -0.43, s * 0.222, 0.060, CHROME)
elif WHAT == 'foot':
    W = Hh = 1
    cyl(0, -0.03, 0, 0.36, 0.06, CHROME, 0.015, 6)
    cyl(0, -0.08, 0, 0.285, 0.10, CHROME, 0.03)
    cyl(0, -0.17, 0, 0.225, 0.14, CHROME, 0.05, 96, 5)
elif WHAT == 'fader':
    W, Hh = 0.6, 0.6
    box(0, -0.10, 0, 0.50, 0.20, 0.26, satin, 0.03)
    box(0, -0.205, 0, 0.46, 0.012, 0.030, mat('fl', (0.95, 0.45, 0.05), 0, 0.4))
    for k in (-0.085, -0.055, 0.055, 0.085):
        box(0, -0.20, k, 0.44, 0.012, 0.012, DARK)
elif WHAT == 'logo':
    W, Hh = 4.4, 1.2
    logo = json.load(open(os.path.join(HERE, 'logo.json')))
    xs = [a for q in logo for a, _ in q[0]]
    k = 4.0 / (max(xs) - min(xs))
    for q in logo:
        rings = [[((a - (max(xs) + min(xs)) / 2) * k, (b - 0.263) * k) for a, b in r] for r in q]
        shape(rings, -0.03, 0.12, mat('brass', (0.66, 0.42, 0.155), 1, 0.24), 0.022, 'logo', 4)
catcher(0, 0.4)
studio(0.9)
render(W, Hh, True)
