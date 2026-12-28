"""Pedals and their plugs, rack units, pickups and the rooms (pedalboard, bench, rack), without knobs and letters."""

from scene import *


def coat(n, col, hammer=0, **k):
    # paint baked onto the housing under a clear lacquer: smooth with a trace of orange peel, or hammered
    m = mat(n, col, 0, 0.45, **{**dict(Coat_Weight=0.8, Coat_Roughness=0.09), **k})
    nt = m.node_tree
    if hammer:
        c = nt.nodes.new('ShaderNodeNewGeometry')
        v = nt.nodes.new('ShaderNodeTexVoronoi')
        v.inputs['Scale'].default_value = 17
        v.feature = 'SMOOTH_F1'
        nt.links.new(c.outputs['Position'], v.inputs['Vector'])
        bump(m, v.outputs['Distance'], hammer, 0.03)
        nt.links.new(B(m).inputs['Normal'].links[0].from_socket, B(m).inputs['Coat Normal'])
    else:
        bump(m, noise(m, 34, 2).outputs[0], 0.10, 0.006)
        nt.links.new(B(m).inputs['Normal'].links[0].from_socket, B(m).inputs['Coat Normal'])
    return m


black = mat('blk', (0.012, 0.012, 0.014), 0, 0.5)
rub = pebble('rubber', (0.014, 0.014, 0.015), 0.75, 0.35, 40, 0.01)


def body(w, h, m, r=0.16, bev=0.09, top=None):
    shape([rrpts(w, h, r, 10)], 0.55, 0.62, m, bev, 'b', 6)  # housing, front at -.07
    for s, z in ((-1, -0.03), (1, 0.55)):    # sockets: in and out, as in PagePedals.cpp
        o = cyl(s * (w / 2 + 0.03), 0.10, z, 0.10, 0.08, CHROME, 0.01, 6)
        o.rotation_euler = (0, math.pi / 2, 0)


def inlay(x0, x1, z0, z1, m, r=0.06):
    plate(x0, x1, z0, z1, -0.055, 0.03, m, 0.006, r)


SZ = dict(
    wah=(2.75, 2.5),
    comp=(2.3, 2.5),
    boost=(2.0, 2.5),
    fuzz=(2.4, 2.5),
    ts=(2.3, 2.5),
    golden=(2.6, 2.5),
    vibe=(2.2, 2.5),
    echo=(2.4, 2.5),
    treble=(2.0, 2.5),
    radio=(2.4, 2.5),
    breaker=(2.3, 2.5),
    octave=(2.2, 2.5),
)
W = H_ = 0
if WHAT in SZ:
    w, h = SZ[WHAT]
    W, H_ = w + 0.5, h + 0.4
    if WHAT == 'wah':
        g = coat('g', (0.030, 0.031, 0.034), 0.35)
        body(w, h, g)
        fr = brushed('cr', (0.55, 0.56, 0.58), 0.25, 0.1)
        plate(-1.27, 0.13, -1.13, 1.13, -0.03, 0.10, fr, 0.02, 0.10)
        plate(-1.20, 0.06, -1.06, 1.06, -0.10, 0.16, rub, 0.05, 0.09)
        for i in range(11):
            plate(-1.10, -0.04, -0.95 + i * 0.175, -0.95 + i * 0.175 + 0.075, -0.25, 0.045, rub, 0.018, 0.02)
    elif WHAT == 'comp':
        body(w, h, coat('c', (0.020, 0.075, 0.26)))
        inlay(-1.0, 1.0, -0.44, 0.18, brushed('s', (0.40, 0.42, 0.45), 0.3, 0.15))
    elif WHAT == 'boost':
        body(w, h, coat('c', (0.62, 0.56, 0.42)))
        frame(-0.92, 0.92, -1.17, 1.17, -0.905, 0.905, -1.155, 1.155, -0.055, 0.02, mat('line', (0.20, 0.15, 0.08), 0, 0.5), 0.0, 0.09, 0.075)
    elif WHAT == 'fuzz':
        body(w, h, coat('c', (0.36, 0.016, 0.012), 0.45), 0.30)
        cyl(0, -0.075, 0.20, 0.99, 0.05, mat('blk3', (0.015, 0.014, 0.014), 0, 0.35, Coat_Weight=0.4), 0.015, 160)
        bpy.ops.mesh.primitive_torus_add(
            major_radius=1.0, minor_radius=0.025, major_segments=160, location=(0, -0.08, 0.20), rotation=(math.pi / 2, 0, 0)
        )
        fin(bpy.context.object, CHROME)
    elif WHAT == 'ts':
        body(w, h, coat('c', (0.025, 0.205, 0.070)))
        # the lower part is a plate of its own that one steps on
        plate(-1.05, 1.05, -1.15, -0.52, -0.05, 0.06, coat('c2', (0.013, 0.120, 0.042)), 0.016, 0.07)
        for sx in (-1, 1):
            screw(sx * 0.93, -0.84, -0.105, 0.045, CHROME, 40 - 60 * sx)
    elif WHAT == 'golden':
        body(
            w,
            h,
            coat('c', (0.52, 0.33, 0.085), 0, Metallic=0.0) if 0 else brushed('c', (0.60, 0.39, 0.12), 0.40, 0.10, 0.9),
            0.12,
        )
        # a ring, half of it filled: the clean and the driven signal, blended
        ink = mat('rg', (0.20, 0.11, 0.03), 1, 0.3)
        arc = lambda r, a, b, n: [(-0.80 + r * math.cos(math.radians(a + (b - a) * k / n)), -0.735 + r * math.sin(math.radians(a + (b - a) * k / n))) for k in range(n + 1)]
        shape([arc(0.285, 0, 360, 120)[:-1], arc(0.232, 0, 360, 120)[:-1]], -0.06, 0.05, ink, 0.010, 'ring')
        shape([arc(0.185, -90, 90, 60)], -0.06, 0.05, ink, 0.010, 'half')
    elif WHAT == 'vibe':
        body(w, h, coat('c', (0.115, 0.028, 0.23)))
        # two waves that swing against each other, pressed into the housing
        for k, (ph, col) in enumerate(((0.0, (0.30, 0.14, 0.50)), (math.pi, (0.045, 0.010, 0.10)))):
            up = [(x, -0.86 + 0.13 * math.sin(2 * math.pi * x / 1.45 + ph)) for x in [-0.98 + 1.96 * i / 80 for i in range(81)]]
            shape([[(x, z + 0.016) for x, z in up] + [(x, z - 0.016) for x, z in up[::-1]]], -0.066, 0.012, mat('wv%d' % k, col, 0, 0.35, Coat_Weight=0.5), 0.0)
    elif WHAT == 'echo':
        body(w, h, coat('c', (0.010, 0.165, 0.170)))
        inlay(-1.05, 1.05, -0.44, 0.18, mat('dk', (0.006, 0.03, 0.032), 0, 0.35))
    elif WHAT == 'treble':
        # a hammered box with an ivory front plate
        body(w, h, coat('c', (0.56, 0.115, 0.010), 0.30), 0.12)
        plate(-0.86, 0.86, -0.32, 1.11, -0.055, 0.04, mat('iv', (0.66, 0.58, 0.40), 0, 0.33, Coat_Weight=0.6, Coat_Roughness=0.10), 0.014, 0.06)
        for sx in (-1, 1):
            for z in (-0.23, 1.02):
                screw(sx * 0.77, z, -0.085, 0.036, CHROME, 55 * sx + 40 * z)
    elif WHAT == 'radio':
        # the front of a receiver: brushed plate with a dial that is lit from behind, waves below
        body(w, h, coat('c', (0.013, 0.014, 0.017)), 0.12)
        plate(-1.09, 1.09, -0.47, 1.14, -0.055, 0.04, brushed('al', (0.50, 0.51, 0.53), 0.28, 0.12), 0.012, 0.05)
        frame(-0.94, 0.94, -0.155, 0.145, -0.905, 0.905, -0.12, 0.11, -0.095, 0.035, CHROME, 0.008, 0.05, 0.03)
        plate(-0.91, 0.91, -0.125, 0.115, -0.088, 0.02, mat('dial', (0.020, 0.012, 0.006), 0, 0.25), 0.0, 0.03)
        for k, q in enumerate((0.42, 0.58, 0.74, 0.90)):
            for sx in (-1, 1):
                arc = [math.radians(-34 + 68 * i / 40) for i in range(41)]
                P = [(sx * (q + 0.016) * math.cos(a), -0.86 + (q + 0.016) * 0.62 * math.sin(a)) for a in arc]
                Q = [(sx * (q - 0.016) * math.cos(a), -0.86 + (q - 0.016) * 0.62 * math.sin(a)) for a in arc]
                shape([P + Q[::-1]], -0.066, 0.012, mat('wv%d%d' % (k, sx), (0.17 - 0.03 * k,) * 3, 0.3, 0.35), 0.0)
    elif WHAT == 'breaker':
        # wine red with a band of brushed brass, folded over its edges like the cuff of a coat
        body(w, h, coat('c', (0.135, 0.008, 0.032)))
        plate(-1.135, 1.135, -0.36, 0.11, -0.052, 0.04, brushed('br', (0.62, 0.42, 0.17), 0.30, 0.13), 0.010, 0.02)
        for z in (-0.40, 0.15):
            plate(-1.135, 1.135, z - 0.012, z + 0.012, -0.055, 0.03, mat('br2', (0.55, 0.36, 0.13), 1, 0.25), 0.004, 0.01)
    elif WHAT == 'octave':
        # hammered silver with eight steps up, the last one in orange
        body(w, h, coat('c', (0.36, 0.375, 0.40), 0.40, Metallic=0.35), 0.12)
        plate(-0.94, 0.94, -0.44, 0.16, -0.055, 0.04, mat('blk3', (0.015, 0.014, 0.016), 0, 0.35, Coat_Weight=0.4), 0.012, 0.05)
        for k in range(8):
            x0 = -0.94 + k * 0.0925
            up = 0.05 + 0.045 * k
            m = mat('st%d' % k, (0.80, 0.33, 0.02) if k == 7 else (0.050, 0.052, 0.058), 0, 0.35, Coat_Weight=0.5)
            plate(x0, x0 + 0.070, -1.10, -1.10 + up, -0.062, 0.03, m, 0.005, 0.010)
    catcher()
    studio(0.95)
    gloss(1.7 if WHAT not in ('wah', 'fuzz') else 0.8)
    render(W, H_, True)
elif WHAT[:5] == 'plug_':
    # plugs of the cables: flat ones with the cable below (out) or above (in), straight ones that point to the right or left
    ni = mat('nick', (0.62, 0.61, 0.58), 1, 0.20)
    shell = mat('shell', (0.045, 0.047, 0.052), 0.9, 0.36)
    rb = mat('rb', (0.010, 0.010, 0.011), 0, 0.6)
    k = WHAT[5:]
    if k in ('out', 'in'):
        sx, sz = (1, 1) if k == 'out' else (-1, -1)
        W, H_ = 0.44, 0.60
        box(-sx * 0.13, 0.0, 0, 0.10, 0.09, 0.085, ni, 0.03)
        shape([rrpts(0.18, 0.25, 0.030, 8)], 0.10, 0.20, shell, 0.022, 'h', 5)
        shape([rrpts(0.130, 0.195, 0.018, 8)], -0.095, 0.014, ni, 0.004, 'c', 3)
        screw(0, 0, -0.112, 0.030, ni, 35)
        for i in range(3):
            box(0, 0.0, -sz * (0.138 + 0.026 * i), 0.090 - 0.010 * i, 0.09 - 0.010 * i, 0.018, rb, 0.007)
        box(0, 0.0, -sz * 0.165, 0.058, 0.058, 0.09, rb, 0.02)
    else:
        s_ = 1 if k == 'right' else -1
        W, H_ = 0.90, 0.44
        revolve([(0, 0.40), (0.045, 0.40), (0.045, 0.27), (0.085, 0.265), (0.105, 0.25), (0.105, 0.19)], ni, 'x', 64)
        revolve([(0.105, 0.19), (0.098, 0.18), (0.098, 0.10), (0.105, 0.09), (0.105, -0.13), (0.085, -0.17), (0.075, -0.18)], shell, 'x', 64)
        revolve([(0.105, 0.075), (0.110, 0.07), (0.110, 0.055), (0.105, 0.05)], ni, 'x', 64)
        revolve([(0.070, -0.16), (0.066, -0.22), (0.056, -0.32), (0.042, -0.40), (0, -0.40)], rb, 'x', 64)
        if s_ < 0:
            for o in list(S.collection.objects):
                o.scale.x = -1
    catcher(0.30)
    studio(0.95)
    render(W, H_, True)
elif WHAT == 'board':
    wd = woven('wood', 5.0, 0.45, 0.15, 0.02, Coat_Weight=0.25, Coat_Roughness=0.25)
    al = mat('rail', (0.060, 0.063, 0.070), 0.7, 0.42)
    car = pebble('velcro', (0.020, 0.020, 0.022), 0.9, 0.7, 60, 0.02)
    box(0, 2.2, 0, 30, 0.1, 20, mat('floor', (0.018, 0.017, 0.018), 0, 0.7))
    for z in (2.0, 1.0, -0.0, -1.0, -2.0):
        box(0, 0.75, z * 1.02, 11.4, 0.25, 0.72, al, 0.05)
        box(0, 0.61, z * 1.02, 11.3, 0.06, 0.60, car, 0.02)
    for s in (-1, 1):
        box(s * 5.78, 0.5, 0, 0.34, 0.9, 5.8, wd, 0.07)
    box(0, 0.5, 2.80, 11.4, 0.9, 0.22, wd, 0.07)
    box(0, 0.5, -2.80, 11.4, 0.9, 0.22, wd, 0.07)
    studio(0.85)
    render(12, 5.7)
elif WHAT == 'shelf':
    # where the pedals stand that are not on the board, their names on its edge
    box(0, 0.7, 0, 14, 0.1, 3, pebble('back', (0.020, 0.020, 0.023), 0.85, 0.5, 60, 0.02))
    wd = woven('wood', 5.0, 0.45, 0.15, 0.02, Coat_Weight=0.25, Coat_Roughness=0.25)
    box(0, 0.2, -0.325, 14, 0.9, 0.185, wd, 0.02)
    studio(1.5)
    render(12, 0.83)
elif WHAT in ('rackbg', 'eq', 'dbl', 'dly', 'rev'):
    HT = dict(rackbg=5.7, eq=1.66, dbl=0.94, dly=1.40, rev=1.40)[WHAT]
    if WHAT == 'rackbg':
        box(0, 1.4, 0, 14, 0.1, 8, mat('bk', (0.006, 0.006, 0.007), 0, 0.7))
        wd = woven('wood', 5.0, 0.45, 0.15, 0.02, Coat_Weight=0.25, Coat_Roughness=0.25)
        for s in (-1, 1):
            box(s * 5.80, 0.1, 0, 0.40, 1.2, 8, wd, 0.06)
            box(s * 5.42, 0.32, 0, 0.42, 0.2, 8, mat('rl', (0.10, 0.105, 0.115), 1, 0.35), 0.02)
            for i in range(24):
                cyl(s * 5.42, 0.215, -2.8 + i * 0.245, 0.05, 0.02, DARK)
        studio(0.7)
        render(12, 5.7)
    else:
        m = dict(
            eq=lambda: coat('p', (0.028, 0.050, 0.105)),
            dbl=lambda: brushed('p', (0.050, 0.052, 0.058), 0.40, 0.16),
            dly=lambda: brushed('p', (0.40, 0.41, 0.43), 0.36, 0.2),
            rev=lambda: woven('wood', 6.0, 0.4, 0.1, 0.02, Coat_Weight=0.6, Coat_Roughness=0.12),
        )[WHAT]()
        plate(-5.62, 5.62, -HT / 2 + 0.02, HT / 2 - 0.02, 0.05, 0.14, m, 0.025, 0.05)
        for s in (-1, 1):
            for z in (([-1, 1]) if HT > 1 else [0]):
                cyl(s * 5.42, -0.10, z * (HT / 2 - 0.24), 0.095, 0.05, mat('sc', (0.35, 0.36, 0.38), 1, 0.3), 0.02)
                box(s * 5.42, -0.128, z * (HT / 2 - 0.24), 0.13, 0.006, 0.022, DARK).rotation_euler = (0, 0.6 * z + 0.4, 0)
        al = mat('hd', (0.55, 0.56, 0.58), 1, 0.25)
        if WHAT == 'rev':
            plate(
                -5.1,
                5.1,
                -HT / 2 + 0.13,
                HT / 2 - 0.13,
                -0.085,
                0.03,
                mat('ivory', (0.030, 0.028, 0.027), 0, 0.38, Coat_Weight=0.3),
                0.008,
                0.06,
            )
            frame(
                -5.12,
                5.12,
                -HT / 2 + 0.11,
                HT / 2 - 0.11,
                -5.09,
                5.09,
                -HT / 2 + 0.14,
                HT / 2 - 0.14,
                -0.09,
                0.035,
                GOLD,
                0.006,
                0.07,
                0.06,
            )
        catcher(0.3)
        studio(0.85)
        render(11.4, HT + 0.06, True)
elif WHAT == 'bench':
    wd = woven('wood', 5.6, 0.42, 0.2, 0.03, Coat_Weight=0.35, Coat_Roughness=0.22)
    box(0, 0.6, 0, 14, 0.1, 8, wd)
    st = brushed('pl', (0.055, 0.062, 0.080), 0.38, 0.16, 0.85)
    al = mat('ed', (0.40, 0.42, 0.45), 1, 0.3)

    def unit(x0, x1, z0, z1, m, r=0.12):
        shape([rrpts(x1 - x0, z1 - z0, r, 8, (x0 + x1) / 2, (z0 + z1) / 2)], 0.55, 0.50, m, 0.05, 'u', 5)
        for x in (x0 + 0.17, x1 - 0.17):
            for z in (z0 + 0.17, z1 - 0.17):
                screw(x, z, 0.055, 0.06, al, 37 * x + z * 20)

    unit(-5.76, -0.10, 0.08, 2.68, st)
    unit(0.10, 5.76, 0.08, 2.68, st)
    unit(1.50, 5.76, -2.68, -0.12, st)
    # a piece of a guitar: figured maple, stained blue, with a cream binding
    mp = mat('maple', (0.02, 0.09, 0.30), 0, 0.3, Coat_Weight=1.0, Coat_Roughness=0.03)
    nt = mp.node_tree
    g = nt.nodes.new('ShaderNodeNewGeometry')

    def streaks(sx, sz, scale, detail, twist):
        # noise that is stretched: flames across the grain, pores along it
        q = nt.nodes.new('ShaderNodeMapping')
        q.inputs['Scale'].default_value = (sx, 0, sz)
        q.inputs['Rotation'].default_value = (0, 0.12, 0)
        n = nt.nodes.new('ShaderNodeTexNoise')
        n.inputs['Scale'].default_value = scale
        n.inputs['Detail'].default_value = detail
        n.inputs['Distortion'].default_value = twist
        nt.links.new(g.outputs['Position'], q.inputs[0])
        nt.links.new(q.outputs[0], n.inputs[0])
        return n.outputs[0]

    def mixed(a, b, k):
        x = nt.nodes.new('ShaderNodeMix')
        x.inputs[0].default_value = k
        nt.links.new(a, x.inputs[2])
        nt.links.new(b, x.inputs[3])
        return x.outputs[0]

    fig = mixed(mixed(streaks(2.5, 0.42, 2.0, 2, 0.6), streaks(7.0, 0.9, 1.6, 2, 0.3), 0.18), streaks(0.7, 46, 1.4, 4, 0), 0.05)
    r = nt.nodes.new('ShaderNodeValToRGB')
    for e, (p, c) in zip([r.color_ramp.elements[0], r.color_ramp.elements.new(0.52), r.color_ramp.elements[-1]],
                         ((0.34, (0.002, 0.012, 0.050, 1)), (0.50, (0.008, 0.055, 0.200, 1)), (0.68, (0.036, 0.19, 0.50, 1)))):
        e.position, e.color = p, c
    nt.links.new(fig, r.inputs[0])
    nt.links.new(r.outputs[0], B(mp).inputs['Base Color'])
    shape(
        [rrpts(7.06, 2.56, 0.30, 12, -2.23, -1.40)],
        0.55,
        0.52,
        mat('bind', (0.62, 0.53, 0.36), 0, 0.35, Coat_Weight=0.5),
        0.05,
        'g',
        5,
    )
    shape([rrpts(6.96, 2.46, 0.26, 12, -2.23, -1.40)], 0.03, 0.06, mp, 0.02, 'g2', 4)
    studio(0.62)
    gloss(0.25, 24, 0.6, -1.0, 3.0)
    render(12, 5.7)
elif WHAT in ('single', 'hum'):
    W, H_ = 2.9, 1.2
    cr = mat('cr', (0.62, 0.54, 0.38), 0, 0.32, Coat_Weight=0.7, Coat_Roughness=0.08)
    ni = mat('ni', (0.66, 0.645, 0.60), 1, 0.13)
    if WHAT == 'single':
        shape([rrpts(2.55, 0.62, 0.31, 24)], 0.02, 0.24, cr, 0.075, 's', 8)
        mag = mat('mag', (0.36, 0.36, 0.37), 1, 0.30)
        for i in range(6):
            up = (0.045, 0.060, 0.070, 0.050, 0.060, 0.040)[i]    # the magnets stand at different heights
            cyl(-0.875 + i * 0.35, -0.222, 0, 0.082, 0.006, DARK)
            cyl(-0.875 + i * 0.35, -0.22 - up / 2, 0, 0.072, up, mag, 0.014, 64, 3)
    else:
        shape([rrpts(2.62, 1.0, 0.07, 8), rrpts(2.24, 0.74, 0.05, 8)], 0.02, 0.14, cr, 0.045, 'r', 6)
        shape([rrpts(2.20, 0.70, 0.09, 12)], 0.02, 0.26, ni, 0.070, 'h', 8)
        for i in range(6):
            x = -0.875 + i * 0.35
            cyl(x, -0.242, -0.18, 0.080, 0.006, mat('gr', (0.20, 0.19, 0.18), 1, 0.4))
            cyl(x, -0.256, -0.18, 0.066, 0.034, ni, 0.012)
            box(x, -0.274, -0.18, 0.12, 0.006, 0.018, DARK).rotation_euler = (0, 0.5 * i, 0)
        for s in (-1, 1):
            for z in (-1, 1):
                screw(s * 1.21, z * 0.41, -0.12, 0.04, ni, 50 * s + 30 * z)
    catcher(0.02)
    studio(0.9)
    gloss(1.1, 14, 0.12, -0.02, 3.0)
    render(W, H_, True)
