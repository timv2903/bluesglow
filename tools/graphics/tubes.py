"""The tubes:  power (straight bottle), kt66 (bottle with a waist), el34 (slim), rectifier, preamp (small, two systems).  With _glow only the blue light, which the
plugin adds as bright as the current is.
"""

from scene import *

glow = WHAT.endswith('_glow')
K = WHAT[:-5] if glow else WHAT

BOTTLE = dict(
    power=[(0.31, -0.80), (0.345, -0.72), (0.345, 0.62), (0.32, 0.78), (0.21, 0.90), (0.07, 0.95), (0, 0.955)],
    kt66=[(0.25, -0.80), (0.29, -0.62), (0.40, -0.40), (0.425, -0.12), (0.395, 0.14), (0.30, 0.38), (0.265, 0.52), (0.255, 0.74),
          (0.19, 0.88), (0.06, 0.95), (0, 0.955)],
    el34=[(0.255, -0.80), (0.282, -0.72), (0.285, 0.66), (0.268, 0.80), (0.185, 0.905), (0.06, 0.95), (0, 0.955)],
    rectifier=[(0.27, -0.80), (0.30, -0.70), (0.30, 0.60), (0.275, 0.76), (0.18, 0.88), (0.05, 0.92), (0, 0.925)],
    preamp=[(0.24, -0.90), (0.335, -0.86), (0.355, -0.78), (0.355, 0.56), (0.335, 0.70), (0.24, 0.80), (0.10, 0.845), (0.045, 0.87),
            (0.032, 0.95), (0, 0.975)],
)[K]


def smooth(P, n=3):
    for _ in range(n):
        P = (
            [P[0]]
            + [
                q
                for a, b in zip(P, P[1:])
                for q in (
                    (a[0] * 0.75 + b[0] * 0.25, a[1] * 0.75 + b[1] * 0.25),
                    (a[0] * 0.25 + b[0] * 0.75, a[1] * 0.25 + b[1] * 0.75),
                )
            ]
            + [P[-1]]
        )
    return P


P = smooth(BOTTLE)


def radius(z):
    # of the bottle at this height
    return max(r for r, q in P if abs(q - z) < 0.06)


def nodes(name):
    m = bpy.data.materials.new(name)
    m.use_nodes = True
    nt = m.node_tree
    nt.nodes.clear()
    return m, nt, nt.nodes.new('ShaderNodeOutputMaterial')


def add(nt, kind, *links, **values):
    # one node; links: (output, name of the input), values: names with _ for a blank
    n = nt.nodes.new('ShaderNode' + kind)
    for k, v in values.items():
        if k in ('operation', 'interpolation_type'):
            setattr(n, k, v)
        else:
            i = n.inputs[int(k[1:])] if k[0] == 'i' and k[1:].isdigit() else n.inputs[k.replace('_', ' ')]
            i.default_value = v
    for out, name in links:
        nt.links.new(out, n.inputs[name])
    return n


def ramp(nt, fac, *stops):
    n = nt.nodes.new('ShaderNodeValToRGB')
    e = n.color_ramp.elements
    while len(e) < len(stops):
        e.new(0.5)
    for q, (p, col) in zip(e, stops):
        q.position, q.color = p, (*col, 1) if len(col) == 3 else col
    nt.links.new(fac, n.inputs[0])
    return n


def height(nt):
    g = add(nt, 'NewGeometry')
    return g, add(nt, 'SeparateXYZ', (g.outputs['Position'], 0)).outputs['Z']


def bottle():
    # thin glass: clear in the middle, reflecting towards the edge
    m, nt, out = nodes('glass')
    f = add(nt, 'LayerWeight', Blend=0.33)
    k = ramp(nt, f.outputs['Facing'], (0.0, (0.035,) * 3), (0.62, (0.075,) * 3), (0.90, (0.26,) * 3), (1.0, (0.62,) * 3))
    clear = add(nt, 'BsdfTransparent', Color=(0.95, 0.965, 0.97, 1))
    shine = add(nt, 'BsdfGlossy', Roughness=0.05, Color=(1, 1, 1, 1))
    rim = add(nt, 'Emission', Color=(0.42, 0.52, 0.66, 1), Strength=0.30)    # the room at the edge
    both = add(nt, 'AddShader', (shine.outputs[0], 0), (rim.outputs[0], 1))
    x = add(nt, 'MixShader', (k.outputs[0], 0), (clear.outputs[0], 1), (both.outputs[0], 2))
    back = add(nt, 'MixShader', (add(nt, 'NewGeometry').outputs['Backfacing'], 0), (x.outputs[0], 1), (add(nt, 'BsdfTransparent').outputs[0], 2))
    nt.links.new(back.outputs[0], out.inputs[0])
    revolve(P, m, 'z', 128)


def getter(top, edge):
    # the mirror inside the top: silver, brown and uneven where it ends
    m, nt, out = nodes('getter')
    g, z = height(nt)
    n = add(nt, 'TexNoise', (g.outputs['Position'], 'Vector'), Scale=4.0, Detail=6)
    a = add(nt, 'Math', (n.outputs[0], 0), operation='MULTIPLY', i1=0.34)
    b = add(nt, 'Math', (z, 0), (a.outputs[0], 1), operation='ADD')
    c = add(nt, 'MapRange', (b.outputs[0], 0), i1=edge + 0.17, i2=edge + 0.34)
    metal = add(nt, 'BsdfPrincipled', Metallic=1.0, Roughness=0.30)
    nt.links.new(ramp(nt, c.outputs[0], (0.0, (0.16, 0.075, 0.03)), (0.40, (0.30, 0.25, 0.21)), (1.0, (0.62, 0.64, 0.67))).outputs[0],
                 metal.inputs['Base Color'])
    clear = add(nt, 'BsdfTransparent')
    k = ramp(nt, c.outputs[0], (0.0, (0,) * 3), (0.60, (0.80,) * 3), (1.0, (0.97,) * 3))
    x = add(nt, 'MixShader', (k.outputs[0], 0), (clear.outputs[0], 1), (metal.outputs[0], 2))
    nt.links.new(x.outputs[0], out.inputs[0])
    revolve([(r * 0.975, z) for r, z in P if z > edge - 0.02], m, 'z', 128)


hold = []


def part(o):
    hold.append(o)
    return o


def prism(Q, z0, z1, m, bev=0.0):
    # an outline in the x-y plane, z0 to z1 high
    me = bpy.data.meshes.new('p')
    o = bpy.data.objects.new('p', me)
    S.collection.objects.link(o)
    bm = bmesh.new()
    f = bm.faces.new([bm.verts.new((a, b, z0)) for a, b in Q])
    r = bmesh.ops.extrude_face_region(bm, geom=[f])
    bmesh.ops.translate(bm, vec=(0, 0, z1 - z0), verts=[v for v in r['geom'] if isinstance(v, bmesh.types.BMVert)])
    bmesh.ops.recalc_face_normals(bm, faces=bm.faces)
    bm.to_mesh(me)
    bm.free()
    return part(fin(o, m, bev, 3))


def upright(x, y, z0, z1, r, m):
    o = cyl(0, 0, 0, r, z1 - z0, m, 0, 20)
    o.rotation_euler = (0, 0, 0)
    o.location = (x, y, (z0 + z1) / 2)
    return part(o)


tin = mat('anode', (0.050, 0.050, 0.054), 0.55, 0.46)
nt = tin.node_tree
bump(tin, noise(tin, 60, 3).outputs[0], 0.12, 0.006)
grey = mat('grey', (0.17, 0.17, 0.175), 0.85, 0.42)
mica = mat('mica', (0.60, 0.55, 0.45), 0, 0.35, Alpha=0.82)
rod = mat('rod', (0.55, 0.55, 0.52), 1, 0.3)
copper = mat('copper', (0.60, 0.29, 0.14), 1, 0.32)
base = mat('base', (0.014, 0.010, 0.009), 0, 0.30, Coat_Weight=0.5, Coat_Roughness=0.15)
hot = mat('hot', (0, 0, 0), 0, 0.6, Emission_Color=(1, 0.15, 0.006), Emission_Strength=0.95)


def disc(z, r, teeth=22):
    # a mica plate with teeth that hold it in the glass
    Q = []
    for k in range(teeth * 4):
        a = 2 * math.pi * k / (teeth * 4)
        q = r * (1.0 if k % 4 < 2 else 0.93)
        Q.append((q * math.cos(a), q * math.sin(a)))
    prism(Q, z - 0.008, z + 0.008, mica)


def beam_anode(w, z0, z1):
    # box of dark sheet metal with two wings, ribs and three windows, behind them the cathode
    d, b = 0.135, w * 0.60
    arc = [(b + (w - b) * math.sin(math.radians(a)), -d * math.cos(math.radians(a))) for a in range(0, 91, 9)]
    for s in (-1, 1):
        Q = [(s * x, y) for x, y in arc]
        prism(Q + [(s * (w - 0.012), 0.10), (s * b, 0.10)], z0, z1, tin, 0.0)
        prism([(s * w, -0.016), (s * (w + 0.055), -0.016), (s * (w + 0.055), 0.0), (s * w, 0.0)], z0 + 0.02, z1 - 0.02, tin, 0.004)
        for t in (0.2, 0.5, 0.8):    # notches of the wings
            part(box(s * (w + 0.030), -0.020, z0 + (z1 - z0) * t, 0.022, 0.010, 0.10, DARK))
        prism([(s * b, -d - 0.014), (s * (b - 0.026), -d - 0.014), (s * (b - 0.026), -d + 0.01), (s * b, -d + 0.01)], z0, z1, tin, 0.005)
    mid, h = (z0 + z1) / 2, z1 - z0
    hole = [rrpts(0.072, h * 0.15, 0.034, 6, 0, mid + t * h) for t in (-0.29, 0.0, 0.29)]
    part(shape([rrpts(2 * b, h, 0.004, 2, 0, mid)] + hole, -d + 0.012, 0.012, tin, 0.0))
    part(box(0, 0.09, mid, 2 * b, 0.02, h, DARK))
    upright(0, 0, z0 - 0.055, z1 + 0.055, 0.030, hot)
    for s in (-1, 1):
        upright(s * 0.036, -0.055, z0 - 0.05, z1 + 0.12, 0.0065, copper)


def foot(r):
    # base with a groove, eight pins and the guide
    revolve([(r * 0.86, -0.775), (r + 0.030, -0.785), (r + 0.045, -0.805), (r + 0.045, -0.98), (r + 0.030, -0.99), (r + 0.030, -1.005),
             (r + 0.045, -1.015), (r + 0.045, -1.050), (r + 0.020, -1.075), (0, -1.075)], base, 'z', 128)
    for k in range(8):
        a = math.radians(22.5 + 45 * k)
        o = cyl(0, 0, 0, 0.026, 0.13, rod, 0.010, 24)
        o.rotation_euler = (0, 0, 0)
        o.location = (0.215 * math.cos(a), 0.215 * math.sin(a), -1.13)
    revolve([(0.070, -1.07), (0.070, -1.17), (0.055, -1.195), (0, -1.195)], base, 'z', 48)


def press(w=0.13):
    # the glass that carries the wires
    m = mat('press', (0.32, 0.36, 0.37), 0, 0.15, Alpha=0.45, Specular_IOR_Level=0.8)
    part(box(0, 0, -0.70, 2 * w, 0.10, 0.14, m, 0.03))
    for k in range(5):
        x = (k - 2) * w * 0.42
        upright(x, -0.02, -0.78, -0.54, 0.008, rod if k % 2 else copper)


if K == 'rectifier':
    z0, z1 = -0.44, 0.40
    for s in (-1, 1):
        x = s * 0.118
        w, d = 0.088, 0.075
        Q = [(x + w * max(-1, min(1, 1.12 * math.cos(math.radians(a)))), d * max(-1, min(1, 1.12 * math.sin(math.radians(a))))) for a in range(0, 360, 10)]
        prism(Q, z0, z1, grey, 0.0)
        for q in (-0.034, 0.034):
            part(box(x + q, -d - 0.004, (z0 + z1) / 2, 0.012, 0.012, z1 - z0 - 0.05, grey, 0.004))
        for t in (0.25, 0.75):
            part(box(x, -d - 0.004, z0 + (z1 - z0) * t, 2 * w - 0.03, 0.010, 0.012, grey, 0.003))
        upright(x, 0, z0 - 0.055, z1 + 0.055, 0.026, hot)
    edge = 0.60
elif K == 'preamp':    # two systems side by side, each a grey box with ribs and a seam
    z0, z1 = -0.50, 0.34
    for s in (-1, 1):
        x, w, d = s * 0.142, 0.112, 0.085
        prism([(x - w, -0.045), (x - w * 0.62, -d), (x + w * 0.62, -d), (x + w, -0.045), (x + w, 0.05), (x + w * 0.62, 0.09), (x - w * 0.62, 0.09), (x - w, 0.05)],
              z0, z1, grey, 0.006)
        for t in (0.14, 0.38, 0.62, 0.86):
            part(box(x, -d - 0.003, z0 + (z1 - z0) * t, 2 * w * 0.62, 0.010, 0.020, grey, 0.004))
        part(box(x + s * (w + 0.014), 0.0, (z0 + z1) / 2, 0.028, 0.014, z1 - z0 - 0.03, grey, 0.004))
        upright(x, 0, z0 - 0.07, z1 + 0.07, 0.024, hot)
        for q in (-0.055, 0.055):
            upright(x + q, -0.012, z0 - 0.06, z1 + 0.10, 0.0065, copper)
    edge = 0.50
else:
    w, z0, z1 = dict(power=(0.175, -0.45, 0.46), kt66=(0.172, -0.44, 0.30), el34=(0.148, -0.47, 0.52))[K]
    if K == 'el34':    # paler sheet metal
        tin = grey
    beam_anode(w, z0, z1)
    edge = 0.60
for z in (z0 - 0.035, z1 + 0.035):
    disc(z, radius(z) * 0.955)
for s in (-1, 1) if K != 'preamp' else ():    # holders beside the anode, and the radiators of the grid above it
    upright(s * 0.225 if K != 'rectifier' else 0, 0.03, z0 - 0.12, z1 + 0.10, 0.011, rod)
    if K != 'rectifier':
        part(box(s * 0.055, -0.05, z1 + 0.105, 0.075, 0.012, 0.075, tin, 0.006))
if K != 'preamp':
    press()
else:    # wires to the pins, and the ring that carried the getter
    for k in range(9):
        a = math.radians(108 + 36 * k)
        x, y = 0.20 * math.cos(a), 0.20 * math.sin(a)
        upright(x, y, -0.86, -0.56, 0.009, rod)
        upright(x, y, -1.10, -0.86, 0.019, rod)
    revolve([(0.050, 0.500), (0.060, 0.500), (0.060, 0.515), (0.050, 0.515)], rod, 'z', 48, closed=True)
    upright(0.0, 0.02, z1 + 0.03, 0.47, 0.007, rod)
r0 = P[0][0]
if not glow:
    bottle()
    getter(0.95, edge)
    if K != 'preamp':
        foot(r0)
    else:    # the bottom is of thick glass
        revolve([(0.33, -0.845), (0.30, -0.895), (0.22, -0.915), (0, -0.915)], mat('button', (0.30, 0.34, 0.36), 0, 0.12, Alpha=0.55, Specular_IOR_Level=0.8), 'z', 96)
    # two tall lights that the glass shows as streaks
    area(-4.6, -0.6, 0.3, 0.9, 5.0, 75, (1, 0.93, 0.84), (math.radians(90), 0, math.radians(-83)))
    area(4.6, 0.3, 0.3, 0.6, 5.0, 60, (0.62, 0.78, 1), (math.radians(90), 0, math.radians(94)))
    studio(0.75)
    S.cycles.max_bounces = 16
    S.cycles.transparent_max_bounces = 24
    render(1.1, 2.3, True, cz=-0.10)
else:
    # electrons that miss the anode light up the glass: soft clouds beside it, nothing in front of it
    for o in hold:
        o.is_holdout = True
    m, nt, out = nodes('light')
    g, z = height(nt)
    n = add(nt, 'TexNoise', (g.outputs['Position'], 'Vector'), Scale=2.6, Detail=2)
    c = ramp(nt, n.outputs[0], (0.30, (0.006, 0.02, 0.16)), (0.50, (0.03, 0.10, 0.62)), (0.72, (0.09, 0.24, 1.0)))
    d = add(nt, 'Math', (add(nt, 'Math', (z, 0), operation='SUBTRACT', i1=(z0 + z1) / 2).outputs[0], 0), operation='ABSOLUTE')
    k = add(nt, 'MapRange', (d.outputs[0], 0), interpolation_type='SMOOTHERSTEP', i1=0.64, i2=0.16, i3=0.0, i4=1.5)
    f = add(nt, 'LayerWeight', Blend=0.5)    # softer towards the edge of the bottle
    q = add(nt, 'MapRange', (f.outputs['Facing'], 0), interpolation_type='SMOOTHERSTEP', i1=1.0, i2=0.35, i3=0.12, i4=1.0)
    e = add(nt, 'Emission', (c.outputs[0], 0), (add(nt, 'Math', (k.outputs[0], 0), (q.outputs[0], 1), operation='MULTIPLY').outputs[0], 1))
    nt.links.new(e.outputs[0], out.inputs[0])
    revolve([(r * 0.95, z) for r, z in P if -0.68 < z < 0.66], m, 'z', 96, 15, 165)
    w = bpy.data.worlds.new('w')
    S.world = w
    w.use_nodes = True
    w.node_tree.nodes['Background'].inputs[0].default_value = (0, 0, 0, 1)
    render(1.1, 2.3, cz=-0.10, exposure=0, look='None', view='Standard')
