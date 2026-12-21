"""Render the BLK-73 hardware UI assets with Blender (Cycles, CPU).

Usage (with the `bpy` wheel installed):  python render_assets.py <outdir> [only-name ...]

Every knob strip is a vertical film-strip of square frames, frame k rotated to
    angle(k) = start + (end - start) * k / (frames - 1)   degrees, clockwise from 12 o'clock.
The angles here must match blk73/plugin/Assets.h.
"""
import math, os, sys, tempfile
import bpy, bmesh
from mathutils import Vector
from PIL import Image

# name: (frames, start_deg, end_deg, px, builder)
STRIPS = {}
PLATE_W, PLATE_H = 2200, 1400  # 2x of the editor base size (1100 x 700)


def reset():
    bpy.ops.wm.read_factory_settings(use_empty=True)
    s = bpy.context.scene
    s.render.engine = 'CYCLES'
    s.cycles.device = 'CPU'
    s.cycles.use_denoising = False
    s.cycles.samples = 256
    s.cycles.use_adaptive_sampling = True
    s.cycles.adaptive_threshold = 0.004
    s.cycles.max_bounces = 6
    s.render.film_transparent = True
    s.render.image_settings.file_format = 'PNG'
    s.render.image_settings.color_mode = 'RGBA'
    s.view_settings.view_transform = 'AgX'
    s.view_settings.look = 'AgX - Medium High Contrast'
    s.render.filter_size = 1.2
    world = bpy.data.worlds.new('w')
    s.world = world
    world.use_nodes = True
    bg = world.node_tree.nodes['Background']
    # A soft studio gradient: brighter above, so glossy tops pick up a sheen.
    nt = world.node_tree
    tc = nt.nodes.new('ShaderNodeTexCoord')
    sep = nt.nodes.new('ShaderNodeSeparateXYZ')
    ramp = nt.nodes.new('ShaderNodeValToRGB')
    ramp.color_ramp.elements[0].position = 0.45
    ramp.color_ramp.elements[0].color = (0.004, 0.004, 0.005, 1)
    ramp.color_ramp.elements[1].position = 1.0
    ramp.color_ramp.elements[1].color = (0.20, 0.20, 0.21, 1)
    nt.links.new(tc.outputs['Generated'], sep.inputs[0])
    nt.links.new(sep.outputs['Z'], ramp.inputs[0])
    nt.links.new(ramp.outputs['Color'], bg.inputs['Color'])
    bg.inputs['Strength'].default_value = 1.0
    return s


def lights(scale=1.0):
    def area(name, loc, size, energy, color=(1, 1, 1)):
        d = bpy.data.lights.new(name, 'AREA')
        d.size = size * scale
        d.energy = energy * scale * scale
        d.color = color
        o = bpy.data.objects.new(name, d)
        o.location = Vector(loc) * scale
        bpy.context.scene.collection.objects.link(o)
        direction = -o.location
        o.rotation_euler = direction.to_track_quat('-Z', 'Y').to_euler()
    area('key', (-3.0, 4.0, 6.0), 4.0, 620, (1.0, 0.97, 0.92))   # top-left softbox
    area('fill', (4.0, -2.0, 5.0), 6.0, 160, (0.85, 0.9, 1.0))
    area('rim', (2.0, 5.0, 1.6), 2.0, 260)                     # grazing light for edges


def camera_top(width_units, perspective=True):
    """Straight down. Knobs use a mild perspective so their sides show all round, like a
    photo taken from about arm's length; the plate stays orthographic (it is flat)."""
    cd = bpy.data.cameras.new('cam')
    co = bpy.data.objects.new('cam', cd)
    if perspective:
        dist = 7.0 * width_units
        cd.type = 'PERSP'
        cd.sensor_fit = 'HORIZONTAL'
        cd.angle = 2.0 * math.atan(width_units * 0.5 / dist)
        co.location = (0, 0, dist)
    else:
        cd.type = 'ORTHO'
        cd.ortho_scale = width_units
        co.location = (0, 0, 20)
    bpy.context.scene.collection.objects.link(co)
    bpy.context.scene.camera = co
    cd.clip_end = 100


def mat(name, color, metallic=0.0, rough=0.4, coat=0.0, aniso=0.0, emit=None, emit_strength=0.0,
        transmission=0.0):
    m = bpy.data.materials.new(name)
    p = m.node_tree.nodes['Principled BSDF']
    p.inputs['Base Color'].default_value = (*color, 1)
    p.inputs['Metallic'].default_value = metallic
    p.inputs['Roughness'].default_value = rough
    p.inputs['Coat Weight'].default_value = coat
    p.inputs['Coat Roughness'].default_value = 0.08
    p.inputs['Anisotropic'].default_value = aniso
    p.inputs['Transmission Weight'].default_value = transmission
    if emit:
        p.inputs['Emission Color'].default_value = (*emit, 1)
        p.inputs['Emission Strength'].default_value = emit_strength
    return m


def brushed(m, scale=(1.0, 60.0, 1.0), radial=False, strength=0.25):
    """Adds a brushed-metal micro-groove bump to a Principled material."""
    nt = m.node_tree
    p = nt.nodes['Principled BSDF']
    tc = nt.nodes.new('ShaderNodeTexCoord')
    noise = nt.nodes.new('ShaderNodeTexNoise')
    noise.inputs['Scale'].default_value = 40.0
    noise.inputs['Detail'].default_value = 8.0
    if radial:
        # Spun (lathe) finish: anisotropic highlights around the shaft give the machined
        # "cross" sheen, plus very fine concentric grooves.
        tan = nt.nodes.new('ShaderNodeTangent')
        tan.direction_type = 'RADIAL'
        tan.axis = 'Z'
        nt.links.new(tan.outputs['Tangent'], p.inputs['Tangent'])
        p.inputs['Anisotropic'].default_value = 0.85
        wave = nt.nodes.new('ShaderNodeTexWave')
        wave.wave_type = 'RINGS'
        wave.inputs['Scale'].default_value = 60.0
        wave.inputs['Distortion'].default_value = 1.5
        nt.links.new(tc.outputs['Object'], wave.inputs['Vector'])
        bump = nt.nodes.new('ShaderNodeBump')
        bump.inputs['Strength'].default_value = strength
        bump.inputs['Distance'].default_value = 0.002
        nt.links.new(wave.outputs['Fac'], bump.inputs['Height'])
        nt.links.new(bump.outputs['Normal'], p.inputs['Normal'])
        return m
    else:
        mapping = nt.nodes.new('ShaderNodeMapping')
        mapping.inputs['Scale'].default_value = scale
        nt.links.new(tc.outputs['Object'], mapping.inputs['Vector'])
        nt.links.new(mapping.outputs['Vector'], noise.inputs['Vector'])
    bump = nt.nodes.new('ShaderNodeBump')
    bump.inputs['Strength'].default_value = strength
    bump.inputs['Distance'].default_value = 0.02
    nt.links.new(noise.outputs['Fac'], bump.inputs['Height'])
    nt.links.new(bump.outputs['Normal'], p.inputs['Normal'])
    return m


def link(obj):
    bpy.context.scene.collection.objects.link(obj)
    return obj


def solid_of_revolution(name, profile, segments=192, flutes=0, flute_depth=0.0, flute_zmin=-1e9, flute_zmax=1e9):
    """profile: list of (r, z) from the outside bottom up to the top centre. Flutes cut the side."""
    bm = bmesh.new()
    rings = []
    for (r, z) in profile:
        ring = []
        for i in range(segments):
            a = 2 * math.pi * i / segments
            rr = r
            if flutes and flute_zmin <= z <= flute_zmax and r > 0:
                c = 0.5 + 0.5 * math.cos(flutes * a)
                rr = r * (1.0 - flute_depth * c ** 3)
            ring.append(bm.verts.new((rr * math.sin(a), rr * math.cos(a), z)))
        rings.append(ring)
    for k in range(len(rings) - 1):
        a, b = rings[k], rings[k + 1]
        for i in range(segments):
            j = (i + 1) % segments
            f = bm.faces.new((a[i], a[j], b[j], b[i]))
            f.smooth = True
    if profile[-1][0] > 0:
        bm.faces.new(rings[-1]).smooth = False
    me = bpy.data.meshes.new(name)
    bm.normal_update()
    bm.to_mesh(me)
    bm.free()
    return link(bpy.data.objects.new(name, me))


def tube(name, r_in, r_out, z0, z1, segments=192, flutes=0, flute_depth=0.0, top_bevel=0.03):
    """A ring (outer selector knob): fluted outside, plain bore, bevelled top."""
    prof_out = [(r_out, z0), (r_out, z1 - top_bevel), (r_out - top_bevel * 0.6, z1)]
    bm = bmesh.new()
    def ring_at(r, z, flute):
        out = []
        for i in range(segments):
            a = 2 * math.pi * i / segments
            rr = r
            if flute and flutes:
                c = 0.5 + 0.5 * math.cos(flutes * a)
                rr = r * (1.0 - flute_depth * c ** 3)
            out.append(bm.verts.new((rr * math.sin(a), rr * math.cos(a), z)))
        return out
    loops = [ring_at(r, z, True) for (r, z) in prof_out]
    loops.append(ring_at(r_in + top_bevel * 0.6, z1, False))
    loops.append(ring_at(r_in, z1 - top_bevel, False))
    loops.append(ring_at(r_in, z0, False))
    for k in range(len(loops) - 1):
        a, b = loops[k], loops[k + 1]
        for i in range(segments):
            j = (i + 1) % segments
            f = bm.faces.new((a[i], a[j], b[j], b[i]))
            f.smooth = k != 2  # the flat top face shades flat
    me = bpy.data.meshes.new(name)
    bm.normal_update()
    bm.to_mesh(me)
    bm.free()
    return link(bpy.data.objects.new(name, me))


def box(name, size, loc, m):
    """A bevelled box centred on its own origin (so rotating it spins it in place)."""
    bm = bmesh.new()
    bmesh.ops.create_cube(bm, size=1.0)
    for v in bm.verts:
        v.co = Vector((v.co.x * size[0], v.co.y * size[1], v.co.z * size[2]))
    me = bpy.data.meshes.new(name)
    bm.to_mesh(me)
    bm.free()
    o = link(bpy.data.objects.new(name, me))
    o.location = loc
    bev = o.modifiers.new('bev', 'BEVEL')
    bev.width = min(size) * 0.25
    bev.segments = 3
    o.data.materials.append(m)
    return o


def shadow_catcher(size=6.0):
    bpy.ops.mesh.primitive_plane_add(size=size, location=(0, 0, 0))
    p = bpy.context.active_object
    p.is_shadow_catcher = True
    return p


def parent_all(objs):
    root = bpy.data.objects.new('root', None)
    link(root)
    for o in objs:
        o.parent = root
    return root


# ── Knob models (1 unit = knob-frame half width / 1.0) ──────────────────────
def build_red():
    red = mat('red', (0.26, 0.010, 0.008), rough=0.26, coat=0.6)
    white = mat('ink', (0.85, 0.83, 0.78), rough=0.5)
    skirt = solid_of_revolution('skirt', [(0.86, 0.0), (0.86, 0.10), (0.80, 0.14), (0.66, 0.16), (0.0, 0.16)])
    skirt.data.materials.append(red)
    body = solid_of_revolution('body', [(0.62, 0.14), (0.62, 0.52), (0.60, 0.56), (0.55, 0.585), (0.0, 0.60)],
                               flutes=24, flute_depth=0.07, flute_zmin=0.13, flute_zmax=0.53)
    body.data.materials.append(red)
    line = box('line', (0.045, 0.40, 0.02), (0, 0.33, 0.60), white)
    tick = box('tick', (0.04, 0.16, 0.02), (0, 0.74, 0.155), white)
    return [skirt, body, line, tick]


def build_ring():
    dark = mat('ringdark', (0.012, 0.012, 0.013), rough=0.32, coat=0.35)
    white = mat('ink', (0.85, 0.83, 0.78), rough=0.5)
    ring = tube('ring', 0.50, 0.84, 0.0, 0.30, flutes=40, flute_depth=0.025)
    ring.data.materials.append(dark)
    # Pointer fin that sticks out past the skirt, like a selector switch knob.
    fin = box('fin', (0.12, 0.26, 0.22), (0, 0.86, 0.11), dark)
    line = box('line', (0.035, 0.24, 0.02), (0, 0.80, 0.305), white)
    return [ring, fin, line]


def build_cap():
    sides = mat('capside', (0.035, 0.035, 0.038), rough=0.42, coat=0.2)
    top = brushed(mat('captop', (0.70, 0.70, 0.72), metallic=1.0, rough=0.40), radial=True, strength=0.15)
    black = mat('capline', (0.01, 0.01, 0.01), rough=0.4)
    body = solid_of_revolution('cap', [(0.80, 0.0), (0.80, 0.62), (0.77, 0.67), (0.70, 0.68)],
                               flutes=20, flute_depth=0.07, flute_zmin=0.0, flute_zmax=0.63)
    body.data.materials.append(sides)
    insert = solid_of_revolution('insert', [(0.70, 0.66), (0.70, 0.685), (0.0, 0.70)], segments=192)
    insert.data.materials.append(top)
    line = box('line', (0.07, 0.50, 0.02), (0, 0.40, 0.70), black)
    return [body, insert, line]


def build_trim():
    sides = mat('trimside', (0.05, 0.05, 0.055), rough=0.4, coat=0.2)
    top = brushed(mat('trimtop', (0.66, 0.66, 0.68), metallic=1.0, rough=0.40), radial=True, strength=0.15)
    black = mat('trimline', (0.01, 0.01, 0.01), rough=0.4)
    skirt = solid_of_revolution('skirt', [(0.80, 0.0), (0.80, 0.08), (0.70, 0.12), (0.0, 0.12)])
    skirt.data.materials.append(sides)
    body = solid_of_revolution('body', [(0.60, 0.10), (0.60, 0.52), (0.57, 0.56), (0.52, 0.57)],
                               flutes=18, flute_depth=0.08, flute_zmin=0.1, flute_zmax=0.53)
    body.data.materials.append(sides)
    insert = solid_of_revolution('insert', [(0.52, 0.56), (0.52, 0.575), (0.0, 0.585)])
    insert.data.materials.append(top)
    line = box('line', (0.06, 0.36, 0.02), (0, 0.29, 0.585), black)
    tick = box('tick', (0.04, 0.12, 0.02), (0, 0.72, 0.12), mat('ink', (0.85, 0.83, 0.78), rough=0.5))
    return [skirt, body, insert, line, tick]


STRIPS = {
    'gain_red': (11, -150.0, 150.0, 240, build_red),
    'ring_5':   (5,  -60.0,  60.0, 240, build_ring),
    'ring_7':   (7,  -90.0,  90.0, 240, build_ring),
    'cap':      (129, -150.0, 150.0, 140, build_cap),
    'trim':     (129, -150.0, 150.0, 128, build_trim),
}


def clean_alpha(img):
    """The shadow catcher leaves a faint ambient veil over the whole frame. Remove it (so a
    frame drawn over the plate leaves the plate untouched away from the knob) and fade the
    shadow out before the frame edge so it never shows a square border."""
    import numpy as np
    a = np.asarray(img).astype(np.float32)
    h, w = a.shape[:2]
    alpha = a[..., 3] / 255.0
    floor = float(np.median(np.concatenate([alpha[:4].ravel(), alpha[-4:].ravel(),
                                            alpha[:, :4].ravel(), alpha[:, -4:].ravel()])))
    alpha = np.clip((alpha - floor) / max(1e-6, 1.0 - floor), 0.0, 1.0)
    yy, xx = np.mgrid[0:h, 0:w]
    r = np.hypot((xx + 0.5) / w - 0.5, (yy + 0.5) / h - 0.5) * 2.0
    alpha *= np.clip((1.0 - r) / 0.12, 0.0, 1.0)
    a[..., 3] = alpha * 255.0
    return Image.fromarray(a.round().astype(np.uint8), 'RGBA')


def render_strip(name, outdir):
    frames, a0, a1, px, builder = STRIPS[name]
    s = reset()
    s.render.resolution_x = s.render.resolution_y = px
    camera_top(2.2)          # knob radius ~0.86 of 1.1 half-width, room for the shadow
    lights(1.0)
    shadow_catcher()
    root = parent_all(builder())
    tmp = tempfile.mkdtemp()
    tiles = []
    for k in range(frames):
        ang = a0 + (a1 - a0) * k / max(1, frames - 1)
        root.rotation_euler = (0, 0, math.radians(-ang))
        s.render.filepath = os.path.join(tmp, f'{k:04d}.png')
        bpy.ops.render.render(write_still=True)
        tiles.append(clean_alpha(Image.open(s.render.filepath).convert('RGBA')))
    strip = Image.new('RGBA', (px, px * frames))
    for k, t in enumerate(tiles):
        strip.paste(t, (0, k * px))
    strip.save(os.path.join(outdir, name + '.png'), optimize=True)


def render_lamp(outdir):
    w, h = 96, 64
    out = Image.new('RGBA', (w, h * 2))
    for state in (0, 1):
        s = reset()
        s.render.resolution_x, s.render.resolution_y = w, h
        if state:
            s.view_settings.view_transform = 'Standard'  # keep the lit lens saturated, not washed to white
            s.view_settings.look = 'None'
        camera_top(2.4)
        lights(1.0)
        shadow_catcher()
        bezel = box('bezel', (1.9, 1.2, 0.18), (0, 0, 0.09), mat('bezel', (0.02, 0.02, 0.022), rough=0.35, coat=0.3))
        glow = (1.0, 0.16, 0.03)
        lens = mat('lens', (0.10, 0.012, 0.006) if not state else (0.8, 0.12, 0.02), rough=0.18, coat=0.8,
                   emit=glow, emit_strength=0.0 if not state else 0.9)
        cap = box('cap', (1.6, 0.92, 0.22), (0, 0, 0.26 if not state else 0.22), lens)
        tmp = tempfile.mkdtemp()
        s.render.filepath = os.path.join(tmp, 'l.png')
        bpy.ops.render.render(write_still=True)
        out.paste(Image.open(s.render.filepath).convert('RGBA'), (0, state * h))
    out.save(os.path.join(outdir, 'lamp.png'), optimize=True)


def render_plate(outdir):
    s = reset()
    s.render.film_transparent = False
    s.cycles.samples = 384
    s.render.resolution_x, s.render.resolution_y = PLATE_W, PLATE_H
    W, H = PLATE_W / 100.0, PLATE_H / 100.0
    camera_top(W, perspective=False)
    lights(4.0)
    plate_m = brushed(mat('plate', (0.055, 0.057, 0.062), metallic=1.0, rough=0.34, aniso=0.6),
                      scale=(0.04, 30.0, 1.0), strength=0.12)
    plate = box('plate', (W + 0.4, H + 0.4, 0.3), (0, 0, -0.15), plate_m)
    plate.modifiers['bev'].width = 0.04
    screw_m = mat('screw', (0.55, 0.55, 0.56), metallic=1.0, rough=0.25)
    slot_m = mat('slot', (0.01, 0.01, 0.01), rough=0.6)
    for sx in (-1, 1):
        for sy in (-1, 1):
            x, y = sx * (W / 2 - 0.42), sy * (H / 2 - 0.42)
            head = solid_of_revolution('screw', [(0.16, 0.0), (0.16, 0.03), (0.14, 0.06), (0.08, 0.075), (0.0, 0.078)])
            head.location = (x, y, 0.0)
            head.data.materials.append(screw_m)
            ang = math.radians(25 * sx + 10 * sy)
            for rot in (0.0, math.pi / 2):
                sl = box('slot', (0.03, 0.22, 0.03), (x, y, 0.08), slot_m)
                sl.rotation_euler = (0, 0, ang + rot)
    tmp = tempfile.mkdtemp()
    s.render.filepath = os.path.join(tmp, 'plate.png')
    bpy.ops.render.render(write_still=True)
    Image.open(s.render.filepath).convert('RGB').save(os.path.join(outdir, 'plate.png'), optimize=True)


if __name__ == '__main__':
    outdir = sys.argv[1]
    only = set(sys.argv[2:])
    os.makedirs(outdir, exist_ok=True)
    for name in STRIPS:
        if not only or name in only:
            render_strip(name, outdir)
    if not only or 'lamp' in only:
        render_lamp(outdir)
    if not only or 'plate' in only:
        render_plate(outdir)
