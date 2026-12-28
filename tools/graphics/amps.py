"""The eight amps, without knobs, levers, letters and logo: the plugin draws these on top.

Each leans on what is typical for its kind (covering, cloth, colours, arrangement), with details of its own.
"""

from scene import *

L = -5.8
R_ = 5.8
# height of the row of knobs, places of the toggle switches and of the lamp: as in plugin/ui/Devices.hpp,
# where x = 600 + 100 x and y = 285 - 100 z
LAYOUT = {
    'blackface': dict(ky=1.52, toggles=[-4.98], lamp=5.05),
    'tweed': dict(ky=1.52, toggles=[-4.94], lamp=4.94),
    'gold': dict(ky=1.52, toggles=[-4.98], lamp=5.05),
    'brit': dict(ky=0.28, toggles=[-4.86], lamp=4.86),
    'steel': dict(ky=1.52, toggles=[-5.02], lamp=5.12),
    'carbon': dict(ky=1.52, toggles=[-5.0, -4.44, -3.9], lamp=5.1),
    'texas': dict(ky=1.52, toggles=[-4.98], lamp=5.05),
    'stack': dict(ky=0.28, toggles=[-4.86], lamp=4.92),
}


NICK = pebble('nick', (0.30, 0.31, 0.33), 0.33, 0.12, 9, 0.02, Metallic=1.0)


def corner(sx, z, sz, m, s=0.62, x=5.8, y=-0.36):
    # metal cap on a corner of the housing
    r = 0.16
    ex = x + 0.025
    ez = z + sz * 0.025
    P = (
        [(sx * (ex - s), ez)]
        + [
            (sx * (ex - r + r * math.sin(math.radians(90 * k / 8))), ez - sz * (r - r * math.cos(math.radians(90 * k / 8))))
            for k in range(9)
        ]
        + [(sx * ex, ez - sz * s)]
        + [
            (
                sx * (ex - 0.30 - (s - 0.30) * (1 - math.cos(math.radians(90 * k / 10)))),
                ez - sz * (s - (s - 0.30) * math.sin(math.radians(90 * k / 10))),
            )
            for k in range(11)
        ]
    )
    shape([P], y + 0.05, 0.09, m, 0.022, 'corner')
    screw(sx * (ex - 0.15), ez - sz * 0.46, y - 0.035, 0.045, m, 40)
    screw(sx * (ex - 0.46), ez - sz * 0.15, y - 0.035, 0.045, m, 110)


def lampring(x, z, m=CHROME):
    cyl(x, -0.08, z, 0.20, 0.08, m, 0.03)
    cyl(x, -0.125, z, 0.155, 0.02, DARK)


def nut(x, z, m=CHROME):
    cyl(x, -0.07, z, 0.13, 0.06, m, 0.015, 6)
    cyl(x, -0.105, z, 0.088, 0.03, m, 0.012)


def combo(cover, panel, trim, cloth, PT, PB, GT, ribbon=0.0, bot=-6.2):
    # housing with the panel from PB to PT and the cloth below GT
    F = 0.30
    ix = 5.8 - F
    frame(L, R_, bot, 2.62, -ix, ix, bot + F, PT, 1.6, 1.9, cover, 0.10, 0.14, 0.05)
    box(0, 0.45, (PB + GT) / 2, 2 * ix + 0.1, 1.4, PB - GT, cover, 0.045)
    box(0, 0.9, -1.3, 11.2, 0.1, 7.4, DARK)
    plate(-ix + 0.02, ix - 0.02, PB + 0.01, PT - 0.01, 0.12, 0.16, panel, 0.012, 0.02)
    box(0, 0.12, (GT + bot + F) / 2, 2 * ix, 0.05, GT - bot - F, cloth)
    return ix


d = LAYOUT[WHAT]
KY = d['ky']
if WHAT == 'blackface':
    c = leather('tolex', 'tolex', (0.016, 0.016, 0.018), 2.0, 0.40)
    p = mat('panel', (0.006, 0.0065, 0.009), 0, 0.45, Specular_IOR_Level=0.3)
    sil = mat('silver', (0.70, 0.72, 0.75), 1, 0.3)
    pip = mat('pip', (0.62, 0.64, 0.66), 0.2, 0.5)
    cl = mat('cloth', (0.3, 0.3, 0.3), 0, 0.7)
    cl.node_tree.links.new(tex(cl, 'silver.png', 0.96, None, True).outputs[0], B(cl).inputs['Base Color'])
    bump(cl, tex(cl, 'silver_h.png', 0.96).outputs[0], 0.6, 0.02)
    ix = combo(c, p, sil, cl, 2.36, 0.50, 0.30)
    frame(-ix - 0.01, ix + 0.01, 0.49, 2.37, -ix + 0.035, ix - 0.035, 0.53, 2.33, 0.02, 0.14, sil, 0.012, 0.02, 0.02)
    frame(-ix - 0.01, ix + 0.01, -5.9, 0.31, -ix + 0.05, ix - 0.05, -5.85, 0.25, 0.05, 0.16, pip, 0.02, 0.03, 0.03)
elif WHAT == 'tweed':
    c = woven('tweed', 1.55, 0.42, 0.8, 0.02, Coat_Weight=0.35, Coat_Roughness=0.35)
    p = brushed('chromep', (0.50, 0.50, 0.49), 0.30, 0.16)
    cl = woven('ox', 1.35, 0.75)
    pl = mat('plate', (0.055, 0.022, 0.014), 0, 0.35, Coat_Weight=0.4)
    F = 0.34
    ix = 5.8 - F
    bot = -6.2
    frame(L, R_, bot, 2.62, -ix, ix, bot + F, 2.40, 1.6, 1.9, c, 0.12, 0.18, 0.05)
    box(0, 0.9, -1.3, 11.2, 0.1, 7.4, DARK)
    # front board with a large round-cornered opening
    shape([rrpts(2 * ix + 0.3, 10.65, 0.05, 6, 0, -4.67), rrpts(9.96, 8, 0.30, 12, 0, -4.42)], 0.30, 0.50, c, 0.07, 'board', 6)
    plate(-ix + 0.02, ix - 0.02, 0.64, 2.39, 0.12, 0.16, p, 0.012, 0.02)
    frame(-ix - 0.01, ix + 0.01, 0.62, 2.41, -ix + 0.03, ix - 0.03, 0.655, 2.375, 0.0, 0.10, CHROME, 0.012, 0.02, 0.02)
    box(0, 0.18, -3, 10.3, 0.05, 7, cl)
    plate(-1.75, 1.75, -0.24, 0.40, -0.17, 0.07, pl, 0.015, 0.05)
    frame(-1.75, 1.75, -0.24, 0.40, -1.70, 1.70, -0.19, 0.35, -0.22, 0.035, GOLD, 0.008, 0.05, 0.03)
    screw(-1.60, 0.08, -0.24, 0.035, GOLD)
    screw(1.60, 0.08, -0.24, 0.035, GOLD, 80)
elif WHAT == 'gold':
    c = suede('sued', (0.20, 0.078, 0.016), (0.47, 0.21, 0.055))
    p = brushed('champ', (0.62, 0.475, 0.27), 0.36, 0.20)
    cl = woven('diamond', 1.5, 0.8, h=2.1)
    al = mat('al', (0.80, 0.76, 0.68), 1, 0.25)
    ix = combo(c, p, al, cl, 2.36, 0.50, 0.36)
    box(0, 0.06, 0.42, 2 * ix, 0.30, 0.13, al, 0.03)
    for x in (-4.9, -2.45, 0, 2.45, 4.9):
        screw(x, 0.42, -0.10, 0.05, al, 20 + x * 31)
    frame(-ix - 0.01, ix + 0.01, 0.49, 2.37, -ix + 0.03, ix - 0.03, 0.52, 2.34, 0.03, 0.12, al, 0.012, 0.02, 0.02)
    for sx in (-1, 1):
        corner(sx, 2.62, 1, NICK)
        box(sx * (ix - 0.03), -0.02, -2.8, 0.07, 0.2, 6.3, al, 0.02)
elif WHAT == 'brit':
    c = leather('levant', 'levant', (0.016, 0.0145, 0.013), 2.4, 0.36, 0.9, 0.028)
    p = mat('cream', (0.60, 0.535, 0.40), 0, 0.4, Coat_Weight=0.3, Coat_Roughness=0.15)
    cl = woven('dash', 1.9, 0.85)
    br = mat('brass', (0.85, 0.60, 0.25), 1, 0.22)
    pp = mat('pipw', (0.78, 0.66, 0.42), 0, 0.5)
    # head
    F = 0.17
    bz = -0.86
    ix = 5.8 - F
    frame(L, R_, bz, 2.72, -ix, ix, bz + F, 2.72 - F, 1.6, 1.9, c, 0.08, 0.20, 0.12)
    frame(
        -ix - 0.02,
        ix + 0.02,
        bz + F - 0.02,
        2.57,
        -ix + 0.035,
        ix - 0.035,
        bz + F + 0.035,
        2.515,
        -0.12,
        0.08,
        pp,
        0.022,
        0.12,
        0.10,
    )
    px0, px1, pz0, pz1 = -5.36, 5.36, KY - 0.93, KY + 0.93
    box(0, 0.12, 2.0, 2 * ix, 0.2, 1.20, c, 0.02)
    box(0, 0.12, 1.46, 2 * ix, 0.10, 0.5, cl)
    box(0, 0.0, 1.48, 2 * ix - 0.08, 0.12, 0.045, br, 0.015)
    # lower board with the cut-out, behind it the panel
    shape(
        [
            rrpts(2 * ix - 0.02, 1.45 - (bz + F) + 0.02, 0.03, 4, 0, (1.45 + bz + F) / 2),
            rrpts(px1 - px0, pz1 - pz0, 0.16, 10, 0, KY),
        ],
        0.10,
        0.22,
        c,
        0.05,
        'board',
        5,
    )
    plate(px0 - 0.1, px1 + 0.1, pz0 - 0.1, pz1 + 0.1, 0.20, 0.10, p, 0.01, 0.03)
    box(0, 0.5, 0.8, 11, 0.05, 3.4, DARK)
    plate(-1.62, 1.62, 1.64, 2.40, 0.0, 0.06, brushed('brp', (0.50, 0.32, 0.10), 0.3, 0.18), 0.012, 0.03)
    screw(-1.47, 2.02, -0.055, 0.045, br)
    screw(1.47, 2.02, -0.055, 0.045, br, 75)
    # cabinet below
    frame(L, R_, -7, -1.0, -5.42, 5.42, -6.6, -1.36, 1.6, 1.95, c, 0.09, 0.20, 0.10)
    frame(-5.44, 5.44, -6.6, -1.34, -5.39, 5.39, -6.5, -1.39, -0.10, 0.08, pp, 0.022, 0.10, 0.08)
    box(0, 0.10, -4, 10.9, 0.05, 5.4, cl)
    box(0, 0.8, -0.93, 11, 1.5, 0.2, DARK)
elif WHAT == 'steel':
    c = suede('blau', (0.006, 0.040, 0.105), (0.026, 0.150, 0.31))
    p = brushed('steelp', (0.46, 0.48, 0.51), 0.36, 0.22)
    cl = woven('grey', 1.0, 0.8)
    al = mat('al', (0.78, 0.80, 0.82), 1, 0.25)
    F = 0.32
    ix = 5.8 - F
    bz = -2.42
    frame(L, R_, bz, 2.62, -ix, ix, bz + F, 2.36, 1.6, 1.9, c, 0.11, 0.16, 0.05)
    box(0, 0.45, 0.36, 2 * ix + 0.1, 1.4, 0.28, c, 0.05)
    box(0, 0.9, 0, 11.2, 0.1, 4.6, DARK)
    plate(-ix + 0.02, ix - 0.02, 0.51, 2.35, 0.12, 0.16, p, 0.012, 0.02)
    frame(-ix - 0.01, ix + 0.01, 0.50, 2.37, -ix + 0.03, ix - 0.03, 0.53, 2.34, 0.03, 0.12, al, 0.012, 0.02, 0.02)
    box(0, 0.12, -0.95, 2 * ix, 0.05, 2.6, cl)
    frame(
        -ix - 0.01, ix + 0.01, bz + F - 0.01, 0.23, -ix + 0.05, ix - 0.05, bz + F + 0.05, 0.17, 0.05, 0.16, al, 0.02, 0.03, 0.03
    )
    for sx in (-1, 1):
        corner(sx, 2.62, 1, NICK)
        corner(sx, bz, -1, CHROME)
        cyl(sx * 4.6, 0.4, bz - 0.14, 0.22, 0.3, DARK).rotation_euler = (0, 0, 0)
    box(0, 0.6, -2.78, 40, 4, 0.25, mat('top', (0.02, 0.022, 0.026), 0, 0.55))
elif WHAT == 'carbon':
    c = woven('carbon', 1.8, 0.30, 0.30, 0.012, Coat_Weight=0.55, Coat_Roughness=0.18)
    p = pebble('charcoal', (0.030, 0.032, 0.036), 0.42, 0.22, 34, 0.008)
    cl = woven('cane', 1.0, 0.55)
    sil = mat('silver', (0.66, 0.68, 0.71), 0.6, 0.3)
    bk = mat('bkm', (0.03, 0.032, 0.036), 1, 0.28)
    F = 0.36
    ix = 5.8 - F
    bz = -2.42
    frame(L, R_, bz, 2.62, -ix, ix, bz + F, 2.32, 1.6, 1.9, c, 0.12, 0.22, 0.05)
    box(0, 0.45, 0.30, 2 * ix + 0.1, 1.4, 0.44, c, 0.07)
    box(0, 0.9, 0, 11.2, 0.1, 4.6, DARK)
    plate(-ix + 0.02, ix - 0.02, 0.50, 2.33, 0.16, 0.16, p, 0.012, 0.02)
    box(0, 0.20, -1.0, 2 * ix, 0.05, 2.6, cl)
    frame(
        -ix + 0.02,
        ix - 0.02,
        bz + F + 0.02,
        0.06,
        -ix + 0.10,
        ix - 0.10,
        bz + F + 0.10,
        -0.02,
        0.10,
        0.20,
        sil,
        0.035,
        0.18,
        0.14,
    )
    frame(-ix - 0.1, ix + 0.1, bz + F - 0.1, 0.15, -ix + 0.04, ix - 0.04, bz + F + 0.04, 0.04, 0.12, 0.20, c, 0.03, 0.03, 0.16)
    for sx in (-1, 1):
        corner(sx, 2.62, 1, bk)
        corner(sx, bz, -1, bk)
        cyl(sx * 4.6, 0.4, bz - 0.14, 0.22, 0.3, DARK).rotation_euler = (0, 0, 0)
    box(0, 0.6, -2.78, 40, 4, 0.25, mat('top', (0.02, 0.022, 0.026), 0, 0.55))
elif WHAT == 'texas':
    # a combo with one big speaker, not young any more: cloth gone yellow, nickel corners
    c = leather('tolex', 'tolex', (0.019, 0.018, 0.017), 2.0, 0.44)
    p = mat('panel', (0.007, 0.007, 0.008), 0, 0.42, Specular_IOR_Level=0.3)
    sil = mat('silver', (0.66, 0.64, 0.58), 1, 0.34)
    cl = mat('cloth', (0.3, 0.3, 0.3), 0, 0.75)
    cl.node_tree.links.new(tex(cl, 'aged.png', 0.96, None, True).outputs[0], B(cl).inputs['Base Color'])
    bump(cl, tex(cl, 'silver_h.png', 0.96).outputs[0], 0.6, 0.02)
    ix = combo(c, p, sil, cl, 2.36, 0.50, 0.30)
    frame(-ix - 0.01, ix + 0.01, 0.49, 2.37, -ix + 0.035, ix - 0.035, 0.53, 2.33, 0.02, 0.14, sil, 0.012, 0.02, 0.02)
    frame(-ix - 0.01, ix + 0.01, -5.9, 0.31, -ix + 0.045, ix - 0.045, -5.85, 0.255, 0.05, 0.16, sil, 0.018, 0.03, 0.03)
    for sx in (-1, 1):
        corner(sx, 2.62, 1, NICK, 0.74)
elif WHAT == 'stack':
    c = leather('levant', 'levant', (0.013, 0.0125, 0.0125), 2.4, 0.34, 0.9, 0.028)
    p = brushed('goldp', (0.66, 0.475, 0.185), 0.30, 0.22)
    cl = woven('basket', 1.5, 0.85)
    br = mat('brass', (0.86, 0.62, 0.26), 1, 0.20)
    wp = mat('pipw', (0.80, 0.77, 0.70), 0, 0.45)
    F = 0.15
    bz = -0.86
    ix = 5.8 - F
    frame(L, R_, bz, 2.72, -ix, ix, bz + F, 2.72 - F, 1.6, 1.9, c, 0.07, 0.20, 0.12)
    frame(-ix - 0.02, ix + 0.02, bz + F - 0.02, 2.59, -ix + 0.035, ix - 0.035, bz + F + 0.035, 2.535, -0.12, 0.08, wp, 0.022, 0.12, 0.10)
    px0, px1, pz0, pz1 = -5.36, 5.36, KY - 0.93, KY + 0.93
    # one board from edge to edge, the panel lies in its cut-out behind a white line
    top = 2.55
    shape(
        [rrpts(2 * ix - 0.02, top - (bz + F) + 0.02, 0.03, 4, 0, (top + bz + F) / 2), rrpts(px1 - px0, pz1 - pz0, 0.10, 10, 0, KY)],
        0.10, 0.22, c, 0.05, 'board', 5,
    )
    frame(px0 - 0.02, px1 + 0.02, pz0 - 0.02, pz1 + 0.02, px0 + 0.02, px1 - 0.02, pz0 + 0.02, pz1 - 0.02, 0.07, 0.10, wp, 0.014, 0.12, 0.09)
    plate(px0 - 0.1, px1 + 0.1, pz0 - 0.1, pz1 + 0.1, 0.20, 0.10, p, 0.01, 0.03)
    box(0, 0.5, 0.8, 11, 0.05, 3.4, DARK)
    for sx in (-1, 1):
        for sz in (-1, 1):
            screw(sx * 5.22, KY + sz * 0.79, 0.135, 0.045, br, 30 + 40 * sx + 15 * sz)
    # cabinet below
    frame(L, R_, -7, -1.0, -5.46, 5.46, -6.6, -1.32, 1.6, 1.95, c, 0.09, 0.20, 0.10)
    frame(-5.48, 5.48, -6.6, -1.30, -5.42, 5.42, -6.5, -1.36, -0.10, 0.08, wp, 0.024, 0.10, 0.08)
    box(0, 0.10, -4, 10.98, 0.05, 5.5, cl)
    box(0, 0.8, -0.93, 11, 1.5, 0.2, DARK)
for x in d['toggles']:
    nut(x, KY, GOLD if WHAT in ('brit', 'stack') else CHROME)
lampring(d['lamp'], KY, GOLD if WHAT in ('brit', 'stack') else CHROME)
wall()
studio()
area(0, 2.4, 3.6, 9, 0.9, 80, (1, 0.80, 0.58), (math.radians(-55), 0, 0))    # on the wall behind and the top edge
render(12, 5.7)
