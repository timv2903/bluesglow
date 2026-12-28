"""Cabinets (with _b: without cloth), the speaker cut open and the microphones."""

from scene import *

bare = WHAT.endswith('_b')
K = WHAT[:-2] if bare else WHAT


def pulp(name, col, rough=0.85, **k):
    # paper: fibres, a little uneven in colour
    m = mat(name, col, 0, rough, **k)
    nt = m.node_tree
    n = noise(m, 9, 8)
    x = nt.nodes.new('ShaderNodeMix')
    x.data_type = 'RGBA'
    x.inputs[6].default_value = (*[c * 0.55 for c in col], 1)
    x.inputs[7].default_value = (*[c * 1.45 for c in col], 1)
    nt.links.new(n.outputs[0], x.inputs[0])
    nt.links.new(x.outputs[2], B(m).inputs['Base Color'])
    bump(m, noise(m, 70, 3).outputs[0], 0.35, 0.006)
    return m


paper = pulp('paper', (0.062, 0.055, 0.048))
felt = pulp('felt', (0.080, 0.070, 0.058), 0.95, Sheen_Weight=0.3)
doped = mat('doped', (0.020, 0.018, 0.017), 0, 0.42, Coat_Weight=0.25)


def speaker(x, z, r, y=0.0, metal=False):
    at = (x, 0, z)
    steel = mat('bask', (0.10, 0.10, 0.11), 0.8, 0.36)
    revolve([(r * 0.965, y - 0.005), (r * 0.985, y - 0.035), (r * 1.045, y - 0.035), (r * 1.06, y - 0.01), (r * 1.06, y + 0.05), (r * 0.96, y + 0.05)],
            steel, loc=at, closed=True)
    # gasket on the rim, then the surround: two folds of the cone, painted so that they stay soft
    revolve([(r * 0.93, y + 0.03), (r * 0.935, y - 0.018), (r * 0.965, y - 0.018), (r * 0.97, y + 0.03)], pulp('cork%d' % int(100 * x), (0.030, 0.026, 0.022), 0.9), loc=at)
    fold = [i / 24 for i in range(25)]
    revolve([(r * (0.80 + 0.135 * t), y + 0.022 - 0.034 * abs(math.sin(2 * math.pi * t))) for t in fold], doped, loc=at)
    # the cone gets steeper towards the coil; ribs pressed into the paper keep it stiff
    cone = []
    for i in range(121):
        t = i / 120
        q = r * (0.80 - 0.55 * t)
        rib = 0 if metal else sum(0.010 * math.exp(-(((t - c) / 0.016) ** 2)) for c in (0.10, 0.22, 0.34, 0.46))
        cone.append((q, y + 0.022 + r * 0.40 * t**1.22 - rib))
    revolve(cone, paper, loc=at)
    dome = [math.radians(90 * i / 24) for i in range(25)]
    if metal:    # a big coil with a dome of aluminium in front of it
        alu = mat('dome', (0.74, 0.75, 0.77), 1, 0.27)
        revolve([(r * 0.345, y + r * 0.300), (r * 0.330, y + r * 0.290)] + [(r * 0.322 * math.sin(a), y + r * 0.290 - r * 0.120 * math.cos(a)) for a in dome[::-1]], alu, loc=at)
    else:
        revolve([(r * 0.285, y + r * 0.355), (r * 0.268, y + r * 0.350)] + [(r * 0.262 * math.sin(a), y + r * 0.350 - r * 0.115 * math.cos(a)) for a in dome[::-1]], felt, loc=at)
    for i in range(8):
        a = math.radians(22.5 + 45 * i)
        px, pz = x + r * 1.012 * math.cos(a), z + r * 1.012 * math.sin(a)
        cyl(px, y - 0.042, pz, 0.034, 0.014, CHROME, 0.004, 28)
        cyl(px, y - 0.055, pz, 0.022, 0.018, mat('bolt', (0.10, 0.10, 0.11), 0.9, 0.35), 0.005, 6)


# w, h, speakers (x, z, r), look
D = dict(
    c112=(3.9, 3.5, [(0, 0, 1.25)], 'black'),
    c212=(4.7, 2.9, [(-1.10, 0, 1.0), (1.10, 0, 1.0)], 'black'),
    c410=(4.1, 4.1, [(sx * 0.93, sz * 0.93 - 0.02, 0.80) for sx in (-1, 1) for sz in (-1, 1)], 'tweed'),
    c112c=(3.7, 3.5, [(0, 0, 1.22)], 'gold'),
    c212o=(4.7, 2.9, [(-1.10, 0, 1.0), (1.10, 0, 1.0)], 'carbon'),
    c412=(4.3, 4.2, [(sx * 0.98, sz * 0.96, 0.84) for sx in (-1, 1) for sz in (-1, 1)], 'brit'),
    c115=(4.2, 4.0, [(0, 0, 1.56)], 'aged'),
    cir=(3.9, 3.5, [(0, 0, 1.25)], 'grey'),
)
if K in D:
    w, h, sp, look = D[K]
    F = 0.24
    if look == 'black':
        c = leather('tolex', 'tolex', (0.016, 0.016, 0.018), 1.7, 0.40)
        cl = mat('cloth', (0.3, 0.3, 0.3), 0, 0.7)
        cl.node_tree.links.new(tex(cl, 'silver.png', 0.80, None, True).outputs[0], B(cl).inputs['Base Color'])
        bump(cl, tex(cl, 'silver_h.png', 0.80).outputs[0], 0.6, 0.02)
        pp = mat('pp', (0.62, 0.64, 0.66), 0.2, 0.5)
    if look == 'aged':
        c = leather('tolex', 'tolex', (0.019, 0.018, 0.017), 1.7, 0.44)
        cl = mat('cloth', (0.3, 0.3, 0.3), 0, 0.75)
        cl.node_tree.links.new(tex(cl, 'aged.png', 0.80, None, True).outputs[0], B(cl).inputs['Base Color'])
        bump(cl, tex(cl, 'silver_h.png', 0.80).outputs[0], 0.6, 0.02)
        pp = mat('pp', (0.66, 0.64, 0.58), 1, 0.34)
    if look == 'tweed':
        c = woven('tweed', 1.2, 0.42, 0.8, 0.02, Coat_Weight=0.35, Coat_Roughness=0.35)
        cl = woven('ox', 0.95, 0.75)
        pp = c
    if look == 'gold':
        c = suede('sued', (0.20, 0.078, 0.016), (0.47, 0.21, 0.055))
        cl = woven('diamond', 1.0, 0.8, h=1.4)
        pp = mat('al', (0.70, 0.66, 0.58), 1, 0.25)
    if look == 'carbon':
        c = woven('carbon', 1.5, 0.30, 0.30, 0.012, Coat_Weight=0.55, Coat_Roughness=0.18)
        cl = woven('cane', 0.8, 0.55)
        pp = mat('silver', (0.66, 0.68, 0.71), 0.6, 0.3)
    if look == 'brit':
        c = leather('levant', 'levant', (0.016, 0.0145, 0.013), 2.0, 0.36, 0.9, 0.028)
        cl = woven('dash', 1.3, 0.85)
        pp = mat('pipw', (0.78, 0.66, 0.42), 0, 0.5)
    if look == 'grey':
        c = suede('gr', (0.05, 0.053, 0.06), (0.11, 0.115, 0.125))
        cl = woven('grey', 0.8, 0.8)
        pp = mat('al', (0.55, 0.57, 0.60), 1, 0.3)
    ix, iz = w / 2 - F, h / 2 - F
    frame(-w / 2, w / 2, -h / 2, h / 2, -ix, ix, -iz, iz, 0.55, 0.90, c, 0.07, 0.13, 0.05)
    if look != 'tweed':
        frame(
            -ix - 0.01,
            ix + 0.01,
            -iz - 0.01,
            iz + 0.01,
            -ix + 0.035,
            ix - 0.035,
            -iz + 0.035,
            iz - 0.035,
            -0.12,
            0.10,
            pp,
            0.014,
            0.04,
            0.03,
        )
    if bare:
        import mathutils

        sh = [rrpts(2 * ix + 0.1, 2 * iz + 0.1, 0.03, 4)] + [
            [(x + r * 0.98 * math.cos(2 * math.pi * k / 96), z + r * 0.98 * math.sin(2 * math.pi * k / 96)) for k in range(96)]
            for x, z, r in sp
        ]
        shape(sh, 0.10, 0.10, mat('baffle', (0.012, 0.012, 0.013), 0, 0.6), 0.004, 'bf')
        box(0, 0.95, 0, 2 * ix, 0.1, 2 * iz, DARK)
        for x, z, r in sp:
            speaker(x, z, r, -0.02, K == 'c115')
    else:
        box(0, 0.02, 0, 2 * ix + 0.02, 0.06, 2 * iz + 0.02, cl)
    if look in ('gold', 'grey', 'brit', 'carbon', 'aged'):
        cm = mat('bkm', (0.03, 0.032, 0.036), 1, 0.28) if look == 'carbon' else CHROME
        for sx in (-1, 1):
            for sz in (-1, 1):
                if look == 'brit':
                    continue
                s = 0.42
                ex, ez = w / 2 + 0.02, h / 2 + 0.02
                r = 0.13
                P = (
                    [(sx * (ex - s), sz * ez)]
                    + [
                        (
                            sx * (ex - r + r * math.sin(math.radians(90 * k / 8))),
                            sz * (ez - r + r * math.cos(math.radians(90 * k / 8))),
                        )
                        for k in range(9)
                    ]
                    + [(sx * ex, sz * (ez - s))]
                    + [
                        (
                            sx * (ex - 0.24 - (s - 0.24) * (1 - math.cos(math.radians(9 * k)))),
                            sz * (ez - s + (s - 0.24) * math.sin(math.radians(9 * k))),
                        )
                        for k in range(11)
                    ]
                )
                shape([P], -0.33, 0.05, cm, 0.016, 'co')
    catcher(0.55)
    studio(0.95)
    if bare:    # light that falls into the cones
        area(-1.0, -7, 3.5, 4, 2, 170, (1, 0.94, 0.86), (math.radians(64), 0, math.radians(-8)), False)
    render(5.0, 4.5, True)
elif K == 'section':
    # a 12 inch speaker cut open, seen from the side, sound to the right. Cone edge at x = 0
    R = 1.02
    cut = mat('cut', (0.55, 0.40, 0.20), 0, 0.5)
    cone = pulp('cone', (0.115, 0.100, 0.082))
    bk = mat('bask', (0.26, 0.27, 0.29), 0.9, 0.35)
    mg = mat('magn', (0.03, 0.03, 0.034), 0.2, 0.5)
    ir = mat('iron', (0.42, 0.43, 0.45), 1, 0.3)
    cu = mat('cu', (0.62, 0.27, 0.10), 1, 0.3)

    def ring(P, m):
        revolve(P, m, 'x', 96, 0, 180, closed=True)
        shape([[(t, r) for r, t in P]], 0.004, 0.008, m, 0)
        shape([[(t, -r) for r, t in P][::-1]], 0.004, 0.008, m, 0)

    prof = lambda t: (R * (0.86 - 0.62 * t), -0.02 - 0.44 * t**1.2)
    a = [prof(i / 16) for i in range(17)]
    ring([(r + 0.012, x + 0.012) for r, x in a] + [(r - 0.012, x - 0.018) for r, x in a[::-1]], cone)
    s = [(R * (0.86 + 0.10 * t), -0.02 + 0.035 * math.sin(2 * math.pi * t)) for t in [i / 12 for i in range(13)]]
    ring([(r, x + 0.010) for r, x in s] + [(r, x - 0.012) for r, x in s[::-1]], cone)
    ring(
        [
            (R * 1.04, 0.02),
            (R * 1.04, -0.05),
            (R * 0.97, -0.05),
            (R * 0.60, -0.52),
            (R * 0.55, -0.56),
            (R * 0.52, -0.56),
            (R * 0.52, -0.60),
            (R * 0.60, -0.60),
            (R * 1.0, -0.10),
            (R * 1.09, -0.10),
            (R * 1.09, 0.02),
        ],
        bk,
    )
    cp = [(0.27 * math.sin(math.radians(90 * i / 12)), -0.36 + 0.12 * math.cos(math.radians(90 * i / 12))) for i in range(13)]
    ring([(r, x + 0.010) for r, x in cp] + [(r, x - 0.012) for r, x in cp[::-1]], cone)
    ring([(0.255, -0.40), (0.255, -0.74), (0.24, -0.74), (0.24, -0.40)], cu)
    ring([(0.27, -0.60), (0.60, -0.60), (0.60, -0.67), (0.27, -0.67)], ir)
    ring([(0.34, -0.67), (0.72, -0.67), (0.72, -0.92), (0.34, -0.92)], mg)
    ring([(0.0, -0.62), (0.225, -0.62), (0.225, -0.92), (0.60, -0.92), (0.60, -1.0), (0.0, -1.0)], ir)
    ring([(0.25, -0.50), (0.42, -0.485), (0.55, -0.50), (0.55, -0.515), (0.42, -0.50), (0.25, -0.515)], cut)
    bd = mat('board', (0.36, 0.22, 0.11), 0, 0.6)
    for s in (-1, 1):
        box(0.075, 0.35, s * 1.45, 0.10, 0.7, 0.86, bd, 0.01)
    studio(0.95)
    render(1.5, 3.0, True, cx=-0.55)
elif K in ('dyn', 'rib', 'con'):
    bk = mat('bk', (0.025, 0.026, 0.029), 0.5, 0.38, Coat_Weight=0.2)
    si = mat('si', (0.50, 0.51, 0.53), 1, 0.28)
    mesh = mat('mesh', (0.4, 0.4, 0.42), 1, 0.30)

    def woven_wire(m, along, r, pitch=0.034):
        # wires that cross diagonally around the axis ('X' or 'Z') of a basket with the radius r, dark between them
        nt = m.node_tree
        p = nt.nodes.new('ShaderNodeSeparateXYZ')
        nt.links.new(nt.nodes.new('ShaderNodeNewGeometry').outputs['Position'], p.inputs[0])

        def calc(op, a, b=None, c=None):
            n = nt.nodes.new('ShaderNodeMath')
            n.operation = op
            for i, v in enumerate((a, b, c)):
                if v is None:
                    continue
                if isinstance(v, (int, float)):
                    n.inputs[i].default_value = v
                else:
                    nt.links.new(v, n.inputs[i])
            return n.outputs[0]

        round_ = calc('MULTIPLY', calc('ARCTAN2', p.outputs['Z' if along == 'X' else 'X'], p.outputs['Y']), r)
        turns = [calc('ABSOLUTE', calc('SINE', calc('MULTIPLY', calc(op, p.outputs[along], round_), math.pi / pitch / 1.414))) for op in ('ADD', 'SUBTRACT')]
        gap = calc('MINIMUM', *turns)    # 0 on a wire, 1 in the middle of a hole
        ramp = nt.nodes.new('ShaderNodeValToRGB')
        ramp.color_ramp.elements[0].position, ramp.color_ramp.elements[0].color = 0.30, (0.42, 0.425, 0.44, 1)
        ramp.color_ramp.elements[1].position, ramp.color_ramp.elements[1].color = 0.62, (0.018, 0.018, 0.020, 1)
        nt.links.new(gap, ramp.inputs[0])
        nt.links.new(ramp.outputs[0], B(m).inputs['Base Color'])
        bump(m, calc('SUBTRACT', 1.0, gap), 0.7, 0.012)

    woven_wire(mesh, 'X' if K == 'dyn' else 'Z', 0.17 if K == 'dyn' else 0.215)
    if K == 'dyn':  # lies, points to the left; front at x = 0
        revolve([(0, 0.0), (0.13, 0.004), (0.165, 0.03), (0.17, 0.10), (0.17, 0.13)], mesh, 'x')
        revolve([(0.17, 0.13), (0.185, 0.14), (0.185, 0.22), (0.17, 0.23)], si, 'x')
        revolve([(0.17, 0.23), (0.165, 0.34), (0.125, 0.62), (0.115, 1.25), (0.10, 1.50), (0.095, 1.52), (0, 1.52)], bk, 'x')
        revolve([(0.075, 1.52), (0.075, 1.66), (0, 1.66)], si, 'x')
        W, Hh, cx, cz = 2.0, 0.7, 0.9, 0
    elif K == 'rib':  # stands, the ribbon looks to the left; middle of the ribbon at the origin
        revolve([(0, 0.36), (0.09, 0.355), (0.125, 0.32), (0.13, -0.28), (0.13, -0.30)], bk, 'z')
        revolve([(0.13, -0.30), (0.142, -0.31), (0.142, -0.38), (0.12, -0.40), (0.12, -1.10), (0.10, -1.16), (0, -1.16)], bk, 'z')
        revolve([(0.133, 0.27), (0.140, 0.265), (0.140, 0.245), (0.133, 0.24)], si, 'z')
        revolve([(0.133, -0.24), (0.140, -0.245), (0.140, -0.265), (0.133, -0.27)], si, 'z')
        for i in range(9):
            box(-0.06, -0.112, 0.20 - i * 0.05, 0.09, 0.03, 0.018, DARK)
        for i in range(9):
            box(0.06, -0.112, 0.20 - i * 0.05, 0.09, 0.03, 0.018, DARK)
        revolve([(0.06, -1.16), (0.06, -1.28), (0, -1.28)], si, 'z')
        W, Hh, cx, cz = 0.7, 2.0, 0, -0.45
    else:
        revolve([(0, 0.40), (0.12, 0.385), (0.20, 0.31), (0.215, 0.22), (0.215, -0.24)], mesh, 'z')
        revolve([(0.217, -0.24), (0.23, -0.25), (0.23, -0.30), (0.215, -0.31), (0.21, -1.02), (0.16, -1.13), (0, -1.13)], si, 'z')
        revolve([(0.219, 0.02), (0.226, 0.015), (0.226, -0.015), (0.219, -0.02)], si, 'z')
        revolve([(0.07, -1.13), (0.07, -1.27), (0, -1.27)], si, 'z')
        cyl(0, -0.215, -0.62, 0.03, 0.03, bk, 0.006)
        W, Hh, cx, cz = 0.8, 2.0, 0, -0.43
    studio(0.95)
    render(W, Hh, True, cx=cx, cz=cz)
elif K[:4] == 'tank':
    # tank of the spring reverb, open: number of springs, then l(ong) or s(hort)
    count, W = int(K[4]), 3.2 if K[5] == 'l' else 2.2
    Hh = 0.84
    steel = brushed('steel', (0.36, 0.365, 0.38), 0.34, 0.16)
    wire = mat('wire', (0.66, 0.66, 0.68), 1, 0.22)
    winding = mat('winding', (0.42, 0.17, 0.06), 0.9, 0.36)
    iron = mat('iron', (0.16, 0.16, 0.17), 0.9, 0.42)
    board = mat('board', (0.17, 0.085, 0.030), 0, 0.5)
    frame(-W / 2, W / 2, -Hh / 2, Hh / 2, -W / 2 + 0.075, W / 2 - 0.075, -Hh / 2 + 0.075, Hh / 2 - 0.075, 0.30, 0.34, steel, 0.018, 0.05, 0.03)
    box(0, 0.32, 0, W - 0.06, 0.03, Hh - 0.06, brushed('floor', (0.075, 0.077, 0.084), 0.45, 0.14))
    for sx in (-1, 1):
        x = sx * (W / 2 - 0.20)
        box(x, 0.24, 0, 0.17, 0.05, Hh - 0.20, board, 0.008)
        box(x - sx * 0.015, 0.16, 0, 0.085, 0.14, Hh - 0.24, iron, 0.012)
        for k in range(6):    # iron core made of sheets
            box(x - sx * 0.015, 0.088, (k - 2.5) * 0.09, 0.080, 0.004, 0.004, DARK)
        coil = cyl(0, 0, 0, 0.082, Hh - 0.40, winding, 0.012, 48)
        coil.rotation_euler = (0, 0, 0)
        coil.location = (x + sx * 0.020, 0.13, 0)
        for z in (-1, 1):
            cyl(sx * (W / 2 - 0.115), 0.20, z * (Hh / 2 - 0.14), 0.026, 0.05, CHROME, 0.008, 24)

    def spring(x0, x1, z, turns, a, left):
        n = 16 * turns
        P = []
        for i in range(n + 1):
            t = i / n
            q = a * min(1, 10 * t, 10 * (1 - t))    # closes at both ends
            f = 2 * math.pi * turns * t * (1 if left else -1)
            P.append((x0 + (x1 - x0) * t, 0.10 + q * math.cos(f), z + q * math.sin(f)))
        c = bpy.data.curves.new('spring', 'CURVE')
        c.dimensions = '3D'
        c.bevel_depth = 0.0070
        c.bevel_resolution = 3
        sp = c.splines.new('POLY')
        sp.points.add(len(P) - 1)
        for p, q in zip(sp.points, P):
            p.co = (*q, 1)
        o = bpy.data.objects.new('spring', c)
        S.collection.objects.link(o)
        c.materials.append(wire)

    end = W / 2 - 0.27
    for k in range(count):
        z = (k - (count - 1) / 2) * (0.24 if count == 2 else 0.18)
        a = 0.050 - 0.004 * k
        n = round((end - 0.05) / (0.034 + 0.003 * k))
        spring(-end, -0.05, z, n, a, k % 2 == 0)
        spring(0.05, end, z, n, a, k % 2 == 1)
        box(0, 0.10, z, 0.13, 0.012, 0.012, wire, 0.004)    # hooked together in the middle
    studio(0.95)
    render(W + 0.04, Hh + 0.04, True)
