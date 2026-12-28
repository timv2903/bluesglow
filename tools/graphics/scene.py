"""Building blocks of all pictures: materials, shapes, light and camera.

1 unit = 100 px in the plugin, x to the right, z up, the front looks towards -y. Every script that uses
this module makes one picture:  <script>.py <what> <out.png> <pixels per px of the plugin> <samples> <threads>
"""

import bpy, bmesh, math, sys, os, json

HERE = os.path.dirname(os.path.abspath(__file__))
bpy.ops.wm.read_factory_settings(use_empty=True)
S = bpy.context.scene
WHAT, OUT, SCALE, SAMPLES, THREADS = sys.argv[1], sys.argv[2], float(sys.argv[3]), int(sys.argv[4]), int(sys.argv[5])
TEXTURES = os.path.join(os.path.dirname(os.path.abspath(OUT)), "textures")


def mat(name, base, metal=0, rough=0.5, **k):
    # a material; k: other inputs of the shader, with _ for a blank
    m = bpy.data.materials.new(name)
    m.use_nodes = True
    b = m.node_tree.nodes['Principled BSDF']
    b.inputs['Base Color'].default_value = (*base, 1)
    b.inputs['Metallic'].default_value = metal
    b.inputs['Roughness'].default_value = rough
    for a, v in k.items():
        i = b.inputs[a.replace('_', ' ')]
        i.default_value = (*v, 1) if isinstance(v, tuple) else v
    m['b'] = 1
    return m


def B(m):
    # the shader of a material
    return m.node_tree.nodes['Principled BSDF']


def tex(m, f, w, h=None, color=False, axes='XZ'):
    # one of our own patterns (textures.py) laid on the front, w x h units large, repeated
    nt = m.node_tree
    t = nt.nodes.new('ShaderNodeTexImage')
    t.image = bpy.data.images.load(os.path.join(TEXTURES, f), check_existing=True)
    t.image.colorspace_settings.name = 'sRGB' if color else 'Non-Color'
    c = nt.nodes.new('ShaderNodeNewGeometry')
    p = nt.nodes.new('ShaderNodeMapping')
    p.inputs['Scale'].default_value = (1 / w, 1 / (h or w), 1)
    s = nt.nodes.new('ShaderNodeSeparateXYZ')
    j = nt.nodes.new('ShaderNodeCombineXYZ')
    nt.links.new(c.outputs['Position'], s.inputs[0])
    nt.links.new(s.outputs[axes[0]], j.inputs['X'])
    nt.links.new(s.outputs[axes[1]], j.inputs['Y'])
    nt.links.new(j.outputs[0], p.inputs[0])
    nt.links.new(p.outputs[0], t.inputs[0])
    return t


def bump(m, src, st, dist):
    nt = m.node_tree
    n = nt.nodes.new('ShaderNodeBump')
    n.inputs['Strength'].default_value = st
    n.inputs['Distance'].default_value = dist
    nt.links.new(src, n.inputs['Height'])
    nt.links.new(n.outputs[0], B(m).inputs['Normal'])


# coverings and cloths: cloth and tolex, leather, metal
def woven(name, w, rough=0.75, st=0.6, dist=0.02, h=None, **k):
    m = mat(name, (0.3, 0.3, 0.3), 0, rough, **k)
    m.node_tree.links.new(tex(m, f'{name}.png', w, h, True).outputs[0], B(m).inputs['Base Color'])
    bump(m, tex(m, f'{name}_h.png', w, h).outputs[0], st, dist)
    return m


def noise(m, scale, detail=6):
    nt = m.node_tree
    c = nt.nodes.new('ShaderNodeNewGeometry')
    n = nt.nodes.new('ShaderNodeTexNoise')
    n.inputs['Scale'].default_value = scale
    n.inputs['Detail'].default_value = detail
    nt.links.new(c.outputs['Position'], n.inputs['Vector'])
    return n


def leather(name, grain, col, w, rough=0.36, st=0.8, dist=0.018, **k):
    # a covering with grain (tolex_h, levant_h): the furrows are duller and darker than the bumps
    m = mat(name, col, 0, rough, **k)
    nt = m.node_tree
    t = tex(m, f'{grain}_h.png', w)
    r = nt.nodes.new('ShaderNodeMapRange')
    r.inputs['To Min'].default_value = min(1, rough + 0.35)
    r.inputs['To Max'].default_value = rough
    nt.links.new(t.outputs[0], r.inputs['Value'])
    nt.links.new(r.outputs[0], B(m).inputs['Roughness'])
    x = nt.nodes.new('ShaderNodeMix')
    x.data_type = 'RGBA'
    x.inputs[6].default_value = (*[c * 0.25 for c in col], 1)
    x.inputs[7].default_value = (*col, 1)
    nt.links.new(t.outputs[0], x.inputs[0])
    nt.links.new(x.outputs[2], B(m).inputs['Base Color'])
    bump(m, t.outputs[0], st, dist)
    return m


def pebble(name, col, rough=0.38, st=0.5, sc=26, dist=0.018, **k):
    m = mat(name, col, 0, rough, **k)
    nt = m.node_tree
    c = nt.nodes.new('ShaderNodeNewGeometry')
    v = nt.nodes.new('ShaderNodeTexVoronoi')
    v.inputs['Scale'].default_value = sc
    n = noise(m, sc * 0.6)
    a = nt.nodes.new('ShaderNodeMath')
    a.operation = 'ADD'
    nt.links.new(c.outputs['Position'], v.inputs['Vector'])
    nt.links.new(v.outputs['Distance'], a.inputs[0])
    nt.links.new(n.outputs[0], a.inputs[1])
    bump(m, a.outputs[0], st, dist)
    return m


def suede(name, c1, c2):
    m = mat(
        name,
        c1,
        0,
        0.95,
        Sheen_Weight=0.55,
        Sheen_Roughness=0.5,
        Sheen_Tint=tuple(min(1, q * 2.2 + 0.05) for q in c2),
        Specular_IOR_Level=0.12,
    )
    nt = m.node_tree
    r = nt.nodes.new('ShaderNodeValToRGB')
    r.color_ramp.elements[0].color = (*c1, 1)
    r.color_ramp.elements[1].color = (*c2, 1)
    r.color_ramp.elements[0].position = 0.36
    r.color_ramp.elements[1].position = 0.66
    a = noise(m, 2.6, 14)
    a.inputs['Roughness'].default_value = 0.80
    nt.links.new(a.outputs[0], r.inputs[0])
    nt.links.new(r.outputs[0], B(m).inputs['Base Color'])
    bump(m, noise(m, 55, 4).outputs[0], 1.0, 0.03)
    return m


def brushed(name, col, rough=0.32, var=0.22, metal=1, axes='XZ', **k):
    # streaks: roughness and colour follow a brushed texture
    m = mat(name, col, metal, rough, **k)
    nt = m.node_tree
    t = tex(m, 'brushed.png', 3, 1.2, axes=axes)
    r = nt.nodes.new('ShaderNodeMapRange')
    r.inputs['To Min'].default_value = rough - var * 0.5
    r.inputs['To Max'].default_value = rough + var * 0.5
    nt.links.new(t.outputs[0], r.inputs['Value'])
    nt.links.new(r.outputs[0], B(m).inputs['Roughness'])
    x = nt.nodes.new('ShaderNodeMix')
    x.data_type = 'RGBA'
    x.inputs[6].default_value = (*[c * 0.80 for c in col], 1)
    x.inputs[7].default_value = (*[min(1, c * 1.12) for c in col], 1)
    nt.links.new(t.outputs[0], x.inputs[0])
    nt.links.new(x.outputs[2], B(m).inputs['Base Color'])
    bump(m, t.outputs[0], 0.06, 0.01)
    return m


def fin(o, m, bev=0, seg=5, smooth=True):
    # finishes a part: material, round edges
    if m:
        o.data.materials.append(m)
    if bev:
        q = o.modifiers.new('b', 'BEVEL')
        q.width = bev
        q.segments = seg
        q.limit_method = 'ANGLE'
    if smooth:
        for p in o.data.polygons:
            p.use_smooth = True
        if bev:
            o.modifiers.new('w', 'WEIGHTED_NORMAL')
    return o


def box(x, y, z, sx, sy, sz, m, bev=0, seg=5):
    bpy.ops.mesh.primitive_cube_add(size=1, location=(x, y, z))
    o = bpy.context.object
    o.scale = (sx, sy, sz)
    bpy.ops.object.transform_apply(location=False, rotation=False, scale=True)
    return fin(o, m, bev, seg)


def cyl(x, y, z, r, d, m, bev=0, vert=96, seg=3, r2=None):
    bpy.ops.mesh.primitive_cone_add(
        radius1=r, radius2=r if r2 is None else r2, depth=d, vertices=vert, location=(x, y, z), rotation=(math.pi / 2, 0, 0)
    )
    return fin(bpy.context.object, m, bev, seg)


def ball(x, y, z, r, m, sy=1):
    bpy.ops.mesh.primitive_uv_sphere_add(radius=r, segments=48, ring_count=24, location=(x, y, z))
    o = bpy.context.object
    o.scale = (1, sy, 1)
    o.data.materials.append(m)
    bpy.ops.object.shade_smooth()
    return o


def revolve(P, m, axis='y', steps=128, a0=0, a1=360, loc=(0, 0, 0), closed=False):
    # P: points (r, along the axis)
    me = bpy.data.meshes.new('r')
    o = bpy.data.objects.new('r', me)
    S.collection.objects.link(o)
    bm = bmesh.new()
    full = a1 - a0 >= 360
    n = steps + (0 if full else 1)
    V = []
    for i in range(n):
        a = math.radians(a0 + (a1 - a0) * i / steps)
        c, s = math.cos(a), math.sin(a)
        V.append(
            [
                bm.verts.new((r * c, t, r * s) if axis == 'y' else (t, r * s, r * c) if axis == 'x' else (r * c, r * s, t))
                for r, t in P
            ]
        )
    for i in range(steps):
        A, Bv = V[i], V[(i + 1) % n]
        for j in range(len(P) - (0 if closed else 1)):
            k = (j + 1) % len(P)
            try:
                bm.faces.new((A[j], A[k], Bv[k], Bv[j]))
            except ValueError:
                pass
    bmesh.ops.remove_doubles(bm, verts=bm.verts, dist=1e-5)
    bmesh.ops.recalc_face_normals(bm, faces=bm.faces)
    bm.to_mesh(me)
    bm.free()
    o.location = loc
    fin(o, m)
    return o


def rrpts(w, h, r, n=12, cx=0, cz=0):
    # outline of a rectangle with round corners
    P = []
    for sx, sz, a0 in ((1, 1, 0), (-1, 1, 90), (-1, -1, 180), (1, -1, 270)):
        for k in range(n + 1):
            a = math.radians(a0 + 90 * k / n)
            P.append((cx + sx * (w / 2 - r) + r * math.cos(a), cz + sz * (h / 2 - r) + r * math.sin(a)))
    return P


def shape(rings, y, depth, m, bev=0.0, name='s', res=3, offset=None):
    # closed outlines in the x-z plane, extruded towards the viewer; front face at y-depth
    c = bpy.data.curves.new(name, 'CURVE')
    c.dimensions = '2D'
    c.fill_mode = 'BOTH'
    c.extrude = max(0, depth / 2 - bev)
    c.bevel_depth = bev
    c.bevel_resolution = res
    c.offset = -bev if offset is None else offset
    for R in rings:
        sp = c.splines.new('POLY')
        sp.points.add(len(R) - 1)
        sp.use_cyclic_u = True
        for p, (a, b) in zip(sp.points, R):
            p.co = (a, b, 0, 1)
    o = bpy.data.objects.new(name, c)
    S.collection.objects.link(o)
    o.location = (0, y - depth / 2, 0)
    o.rotation_euler = (math.pi / 2, 0, 0)
    c.materials.append(m)
    return o


# x0, x1, z0, z1: outside, ix0 ...: opening
def frame(x0, x1, z0, z1, ix0, ix1, iz0, iz1, y, depth, m, bev=0.08, ro=0.10, ri=0.04):
    return shape(
        [
            rrpts(x1 - x0, z1 - z0, ro, 10, (x0 + x1) / 2, (z0 + z1) / 2),
            rrpts(ix1 - ix0, iz1 - iz0, ri, 10, (ix0 + ix1) / 2, (iz0 + iz1) / 2),
        ],
        y,
        depth,
        m,
        bev,
        'f',
        6,
    )


def plate(x0, x1, z0, z1, y, depth, m, bev=0.012, r=0.03):
    return shape([rrpts(x1 - x0, z1 - z0, r, 8, (x0 + x1) / 2, (z0 + z1) / 2)], y, depth, m, bev, 'p')


def screw(x, z, y, r, m, a=30):
    o = cyl(x, y - 0.012, z, r, 0.03, m, 0.01, 40)
    s = box(x, y - 0.029, z, r * 1.5, 0.006, r * 0.26, DARK)
    s.rotation_euler = (0, math.radians(a), 0)


DARK = mat('black', (0.004, 0.004, 0.005), 0, 0.7)


def area(x, y, z, sx, sy, p, col, rot, glossy=True):
    l = bpy.data.lights.new('l', 'AREA')
    l.shape = 'RECTANGLE'
    l.size = sx
    l.size_y = sy
    l.energy = p
    l.color = col
    o = bpy.data.objects.new('l', l)
    S.collection.objects.link(o)
    o.location = (x, y, z)
    o.rotation_euler = rot
    o.visible_glossy = glossy
    return o


def card(lo=0.40, hi=0.62, st=1.0, dark=(0.03, 0.035, 0.05), light=(1, 0.94, 0.86)):
    # a large card behind the camera, bright at the top, that only the metal sees
    cm = bpy.data.materials.new('card')
    cm.use_nodes = True
    nt = cm.node_tree
    nt.nodes.clear()
    e = nt.nodes.new('ShaderNodeEmission')
    o = nt.nodes.new('ShaderNodeOutputMaterial')
    nt.links.new(e.outputs[0], o.inputs[0])
    g = nt.nodes.new('ShaderNodeTexCoord')
    sp = nt.nodes.new('ShaderNodeSeparateXYZ')
    ra = nt.nodes.new('ShaderNodeValToRGB')
    nt.links.new(g.outputs['Generated'], sp.inputs[0])
    nt.links.new(sp.outputs['Y'], ra.inputs[0])
    nt.links.new(ra.outputs[0], e.inputs[0])
    cr = ra.color_ramp
    cr.elements[0].position = lo
    cr.elements[0].color = (*dark, 1)
    cr.elements[1].position = hi
    cr.elements[1].color = (*light, 1)
    e.inputs['Strength'].default_value = st
    bpy.ops.mesh.primitive_plane_add(size=1, location=(0, -14, 0), rotation=(math.pi / 2, 0, 0))
    q = bpy.context.object
    q.scale = (26, 20, 1)
    q.data.materials.append(cm)
    q.visible_camera = False
    q.visible_diffuse = False
    q.visible_shadow = False


def gloss(st=1.0, tilt=24, edge=0.35, at=0.55, w=4.0):
    # a window that lies in the lacquer of flat fronts: a soft diagonal band across the upper left part, only reflections see it
    m = bpy.data.materials.new('gloss')
    m.use_nodes = True
    nt = m.node_tree
    nt.nodes.clear()
    o = nt.nodes.new('ShaderNodeOutputMaterial')
    e = nt.nodes.new('ShaderNodeEmission')
    g = nt.nodes.new('ShaderNodeTexCoord')
    p = nt.nodes.new('ShaderNodeSeparateXYZ')
    r = nt.nodes.new('ShaderNodeMapRange')
    r.interpolation_type = 'SMOOTHERSTEP'
    r.inputs['From Min'].default_value = 0.0
    r.inputs['From Max'].default_value = edge
    r.inputs['To Max'].default_value = st
    nt.links.new(g.outputs['Generated'], p.inputs[0])
    nt.links.new(p.outputs['Y'], r.inputs['Value'])
    nt.links.new(r.outputs[0], e.inputs['Strength'])
    e.inputs['Color'].default_value = (1, 0.97, 0.93, 1)
    x = nt.nodes.new('ShaderNodeAddShader')    # added to what lies behind it
    nt.links.new(e.outputs[0], x.inputs[0])
    nt.links.new(nt.nodes.new('ShaderNodeBsdfTransparent').outputs[0], x.inputs[1])
    nt.links.new(x.outputs[0], o.inputs[0])
    a = math.radians(tilt)
    bpy.ops.mesh.primitive_plane_add(size=1, location=(-math.sin(a) * (at + w / 2), -8, math.cos(a) * (at + w / 2)))
    q = bpy.context.object
    q.rotation_mode = 'XYZ'
    q.rotation_euler = (math.pi / 2, -a, 0)
    q.scale = (30, w, 1)
    q.data.materials.append(m)
    q.visible_camera = q.visible_diffuse = q.visible_shadow = False


def studio(k=1, world=0.02):
    # the same light for everything: warm from above, cool from the right
    area(-1.5, -5, 6.5, 7, 1.6, 620 * k, (1, 0.93, 0.84), (math.radians(42), 0, math.radians(-6)))
    area(6.5, -5, 1.5, 1.2, 5, 130 * k, (0.55, 0.72, 1), (math.radians(85), 0, math.radians(55)))
    area(-7, -4, 0, 1.2, 5, 80 * k, (1, 0.75, 0.5), (math.radians(88), 0, math.radians(-58)))
    area(-1.2, -9, 1.5, 5, 3, 300 * k, (1, 0.95, 0.88), (math.radians(80), 0, math.radians(-7)), False)
    card()
    w = bpy.data.worlds.new('w')
    S.world = w
    w.use_nodes = True
    b = w.node_tree.nodes['Background']
    b.inputs[0].default_value = (world, world * 1.25, world * 1.75, 1)
    b.inputs[1].default_value = 1


def render(w, h, alpha=False, cx=0, cz=0, exposure=0.35, look='AgX - Medium High Contrast', view='AgX', out=OUT):
    cam = bpy.data.cameras.new('c')
    cam.type = 'ORTHO'
    cam.ortho_scale = max(w, h)
    co = bpy.data.objects.new('c', cam)
    S.collection.objects.link(co)
    co.location = (cx, -20, cz)
    co.rotation_euler = (math.pi / 2, 0, 0)
    S.camera = co
    S.render.engine = 'CYCLES'
    S.cycles.device = 'CPU'
    S.cycles.samples = SAMPLES
    S.cycles.use_denoising = True
    S.cycles.use_adaptive_sampling = True
    S.render.threads_mode = 'FIXED'
    S.render.threads = THREADS
    S.render.resolution_x = round(w * 100 * SCALE)
    S.render.resolution_y = round(h * 100 * SCALE)
    S.view_settings.view_transform = view
    S.view_settings.look = look
    S.view_settings.exposure = exposure
    S.render.film_transparent = alpha
    S.render.filepath = out
    S.render.image_settings.file_format = 'PNG'
    S.render.image_settings.color_mode = 'RGBA' if alpha else 'RGB'
    bpy.ops.render.render(write_still=True)


CHROME = mat('chrome', (0.66, 0.68, 0.71), 1, 0.16)
ALU = mat('alu', (0.50, 0.51, 0.53), 1, 0.28, Anisotropic=0.75)
GOLD = mat('gold', (0.80, 0.52, 0.21), 1, 0.24)


def wall(m=None):
    m = m or mat('wall', (0.05, 0.055, 0.07), 0, 0.75)
    box(0, 3.2, 0, 40, 0.1, 30, m)


def catcher(y=0.55, grey=0.3):
    # a wall that is invisible itself and only shows the shadow
    o = box(0, y + 0.05, 0, 60, 0.1, 60, mat('w', (grey, grey, grey), 0, 0.8))
    o.is_shadow_catcher = True
