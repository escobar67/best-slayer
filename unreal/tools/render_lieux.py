"""Lieux des écrans : l'étal du Marchand Louche, l'atelier du Banc d'épreuve, le buste de Vulcain 2.0. Bâtis avec les vrais
objets du jeu (unreal/tools/props) et rendus une fois : l'écran pose dessus ses textes et ses boutons.

  python3 unreal/tools/render_lieux.py [etal] [banc] [vulcain]      (demande le paquet bpy)

Écrit unreal/BestSlayer/Data/lieux/<nom>.jpg (2560 × 1080, le centre 1440 suffit en 4:3) et vulcain.png (fond transparent).
"""
import math
import random
import sys
from pathlib import Path

import bpy
from mathutils import Quaternion, Vector
from PIL import Image

REPO = Path(__file__).resolve().parents[2]
PROPS, PBR, OUT = REPO / "unreal/tools/props", REPO / "assets/textures/pbr", REPO / "unreal/BestSlayer/Data/lieux"
WARM, COLD = (1.0, 0.62, 0.30), (0.45, 0.62, 1.0)


def fresh(world, strength):
    bpy.ops.wm.read_factory_settings(use_empty=True)
    w = bpy.data.worlds.new("nuit")
    w.use_nodes = True
    w.node_tree.nodes["Background"].inputs[0].default_value = (*world, 1)
    w.node_tree.nodes["Background"].inputs[1].default_value = strength
    bpy.context.scene.world = w


def link(obj):
    bpy.context.scene.collection.objects.link(obj)
    return obj


def prop(name, at=(0, 0, 0), turn=0.0, size=1.0):
    before = set(bpy.data.objects)
    bpy.ops.import_scene.gltf(filepath=str(PROPS / f"{name}.glb"))
    hold = link(bpy.data.objects.new(name, None))
    for obj in set(bpy.data.objects) - before:
        if obj.type == "MESH" and obj.name.startswith("Icosphere"):
            obj.hide_render = True
        if obj.parent is None and obj is not hold:
            obj.parent = hold
    hold.location, hold.rotation_euler, hold.scale = at, (0, 0, math.radians(turn)), (size,) * 3
    return hold


def area(at, aim, energy, size, color):
    data = bpy.data.lights.new("lampe", "AREA")
    data.energy, data.size, data.color = energy, size, color
    obj = link(bpy.data.objects.new("lampe", data))
    obj.location = at
    obj.rotation_euler = (Vector(aim) - Vector(at)).to_track_quat("-Z", "Y").to_euler()


def flame(at, energy, color=WARM, radius=0.05):
    data = bpy.data.lights.new("flamme", "POINT")
    data.energy, data.shadow_soft_size, data.color = energy, radius, color
    link(bpy.data.objects.new("flamme", data)).location = at


def skin(name, folder=None, scale=1.0, tint=(1, 1, 1), metal=0.0, rough=0.7, glow=0.0, bump=0.4):
    """Matière : une planche CC0 du dépôt posée en trois axes, ou une couleur unie."""
    mat = bpy.data.materials.new(name)
    mat.use_nodes = True
    tree = mat.node_tree
    shader = next(n for n in tree.nodes if n.type == "BSDF_PRINCIPLED")
    shader.inputs["Metallic"].default_value, shader.inputs["Roughness"].default_value = metal, rough
    shader.inputs["Base Color"].default_value = (*tint, 1)
    if glow > 0:
        shader.inputs["Emission Color"].default_value = (*tint, 1)
        shader.inputs["Emission Strength"].default_value = glow
    if folder:
        where = tree.nodes.new("ShaderNodeTexCoord")
        fit = tree.nodes.new("ShaderNodeMapping")
        fit.inputs["Scale"].default_value = (scale,) * 3
        tree.links.new(where.outputs["Object"], fit.inputs["Vector"])
        image = tree.nodes.new("ShaderNodeTexImage")
        image.image = bpy.data.images.load(str(folder / "albedo.jpg"), check_existing=True)
        image.projection, image.projection_blend = "BOX", 0.2
        tree.links.new(fit.outputs["Vector"], image.inputs["Vector"])
        mix = tree.nodes.new("ShaderNodeMix")
        mix.data_type, mix.blend_type = "RGBA", "MULTIPLY"
        mix.inputs["Factor"].default_value = 1.0
        tree.links.new(image.outputs["Color"], mix.inputs[6])
        mix.inputs[7].default_value = (*tint, 1)
        tree.links.new(mix.outputs[2], shader.inputs["Base Color"])
        rise = tree.nodes.new("ShaderNodeBump")
        rise.inputs["Strength"].default_value, rise.inputs["Distance"].default_value = bump, 0.02
        tree.links.new(image.outputs["Color"], rise.inputs["Height"])
        tree.links.new(rise.outputs["Normal"], shader.inputs["Normal"])
    return mat


def shaped(mat, soft=0.0):
    obj = bpy.context.object
    obj.data.materials.append(mat)
    if soft > 0:
        round_ = obj.modifiers.new("arrondi", "BEVEL")
        round_.width, round_.segments = soft, 3
    for face in obj.data.polygons:
        face.use_smooth = True
    if soft > 0:
        obj.modifiers.new("faces", "WEIGHTED_NORMAL")
    return obj


def block(mat, at, size, turn=(0, 0, 0), soft=0.01):
    bpy.ops.mesh.primitive_cube_add(size=1, location=at, rotation=[math.radians(a) for a in turn])
    obj = bpy.context.object
    obj.scale = size
    bpy.ops.object.transform_apply(location=False, rotation=False, scale=True)
    return shaped(mat, soft)


def tube(mat, at, radius, depth, turn=(0, 0, 0), top=None, sides=48, soft=0.008):
    bpy.ops.mesh.primitive_cone_add(vertices=sides, radius1=radius, radius2=radius if top is None else top, depth=depth, location=at, rotation=[math.radians(a) for a in turn])
    return shaped(mat, soft)


def ring(mat, at, radius, thick, turn=(0, 0, 0)):
    bpy.ops.mesh.primitive_torus_add(major_radius=radius, minor_radius=thick, major_segments=64, minor_segments=12, location=at, rotation=[math.radians(a) for a in turn])
    return shaped(mat)


def ball(mat, at, radius, squash=(1, 1, 1)):
    bpy.ops.mesh.primitive_uv_sphere_add(segments=40, ring_count=24, radius=radius, location=at)
    bpy.context.object.scale = squash
    return shaped(mat)


def patch(mat, keep):
    """Un morceau de peau tendu sur le ventre de la chaudière."""
    bpy.ops.mesh.primitive_uv_sphere_add(segments=320, ring_count=200, radius=0.62, location=(0, 0, 0.18))
    obj = bpy.context.object
    obj.scale = (1.085, 0.835, 0.885)
    import bmesh
    mesh = bmesh.new()
    mesh.from_mesh(obj.data)
    gone = [v for v in mesh.verts if not keep(v.co.x * 1.085, v.co.y * 0.835, v.co.z * 0.885)]
    bmesh.ops.delete(mesh, geom=gone, context="VERTS")
    mesh.to_mesh(obj.data)
    mesh.free()
    calm = obj.modifiers.new("bord", "SMOOTH")
    calm.factor, calm.iterations = 0.5, 14
    thick = obj.modifiers.new("épaisseur", "SOLIDIFY")
    thick.thickness = 0.022
    return shaped(mat)


def shot(name, eye, aim, lens, size, samples=96, focus=None, stop=2.0, clear=False, shift=(0, 0)):
    scene = bpy.context.scene
    data = bpy.data.cameras.new("vue")
    data.lens, data.shift_x, data.shift_y = lens, *shift
    if focus is not None:
        data.dof.use_dof, data.dof.focus_distance, data.dof.aperture_fstop = True, focus, stop
    cam = link(bpy.data.objects.new("vue", data))
    cam.location = eye
    cam.rotation_euler = (Vector(aim) - Vector(eye)).to_track_quat("-Z", "Y").to_euler()
    scene.camera = cam
    scene.render.resolution_x, scene.render.resolution_y = size
    scene.render.engine = "CYCLES"
    scene.cycles.samples, scene.cycles.use_denoising = samples, True
    scene.render.threads_mode, scene.render.threads = "FIXED", 3
    scene.render.film_transparent = clear
    scene.render.image_settings.file_format = "PNG"
    scene.render.image_settings.color_mode = "RGBA" if clear else "RGB"
    scene.view_settings.view_transform, scene.view_settings.look = "AgX", "AgX - Medium High Contrast"
    OUT.mkdir(parents=True, exist_ok=True)
    raw = OUT / f"{name}.png"
    scene.render.filepath = str(raw)
    bpy.ops.render.render(write_still=True)
    if clear:
        im = Image.open(raw).convert("RGBA")
        im.crop(im.getchannel("A").point(lambda a: 255 * (a > 12)).getbbox()).save(raw, optimize=True)
    else:
        Image.open(raw).convert("RGB").save(OUT / f"{name}.jpg", quality=88, optimize=True)
        raw.unlink()
    print("lieu", name)


QUICK = "--vite" in sys.argv


def wide(name, eye, aim, lens, **more):
    size = (1280, 540) if QUICK else (2560, 1080)
    shot(name, eye, aim, lens, size, samples=24 if QUICK else 64, **more)


def bistre(name, base, worn, rough=0.62, scale=1.0, grain=0.5):
    """Vieux cuir : grain, crasse au creux, bosses polies par l'usage, taches."""
    mat = bpy.data.materials.new(name)
    mat.use_nodes = True
    tree = mat.node_tree
    add, wire = tree.nodes.new, tree.links.new
    shader = next(n for n in tree.nodes if n.type == "BSDF_PRINCIPLED")
    where = add("ShaderNodeTexCoord")

    def noise(size, detail, low, high):
        n, ramp = add("ShaderNodeTexNoise"), add("ShaderNodeValToRGB")
        n.inputs["Scale"].default_value, n.inputs["Detail"].default_value = size * scale, detail
        wire(where.outputs["Object"], n.inputs["Vector"])
        wire(n.outputs[0], ramp.inputs[0])
        ramp.color_ramp.elements[0].position, ramp.color_ramp.elements[1].position = low, high
        return ramp.outputs[0]

    def mix(kind, k, a, b):
        m = add("ShaderNodeMix")
        m.data_type, m.blend_type = "RGBA", kind
        for slot, value in ((0, k), (6, a), (7, b)):
            if isinstance(value, (int, float, tuple)):
                m.inputs[slot].default_value = value if slot == 0 else (*value, 1)
            else:
                wire(value, m.inputs[slot])
        return m.outputs[2]

    bend = add("ShaderNodeNewGeometry")
    edge, hole = add("ShaderNodeValToRGB"), add("ShaderNodeValToRGB")
    for ramp, a, b in ((edge, 0.515, 0.60), (hole, 0.40, 0.495)):
        ramp.color_ramp.elements[0].position, ramp.color_ramp.elements[1].position = a, b
        wire(bend.outputs["Pointiness"], ramp.inputs[0])
    color = mix("MIX", noise(9, 6, 0.42, 0.66), base, tuple(c * 0.42 for c in base))
    color = mix("MIX", noise(38, 5, 0.50, 0.68), color, tuple(c * 0.25 for c in base))
    color = mix("MIX", edge.outputs[0], color, worn)
    color = mix("MULTIPLY", 0.9, color, hole.outputs[0])
    wire(color, shader.inputs["Base Color"])
    shader.inputs["Roughness"].default_value = rough
    cells, soft, bump = add("ShaderNodeTexVoronoi"), add("ShaderNodeTexNoise"), add("ShaderNodeBump")
    cells.feature, cells.inputs["Scale"].default_value = "DISTANCE_TO_EDGE", 190 * scale
    soft.inputs["Scale"].default_value, soft.inputs["Detail"].default_value = 30 * scale, 8
    for n in (cells, soft):
        wire(where.outputs["Object"], n.inputs["Vector"])
    total = add("ShaderNodeMath")
    total.operation = "MULTIPLY_ADD"
    total.inputs[1].default_value = 1.6
    wire(cells.outputs[0], total.inputs[0])
    wire(soft.outputs[0], total.inputs[2])
    bump.inputs["Strength"].default_value, bump.inputs["Distance"].default_value = grain, 0.004
    wire(total.outputs[0], bump.inputs["Height"])
    wire(bump.outputs[0], shader.inputs["Normal"])
    return mat


def skinned(mat, rings, close=False):
    """Une peau tendue d'anneau en anneau (listes de points de même longueur), lissée."""
    n = len(rings[0])
    verts = [p for r in rings for p in r]
    span = n if close else n - 1
    faces = [(i * n + k, i * n + (k + 1) % n, (i + 1) * n + (k + 1) % n, (i + 1) * n + k) for i in range(len(rings) - 1) for k in range(span)]
    mesh = bpy.data.meshes.new("peau")
    mesh.from_pydata(verts, [], faces)
    obj = link(bpy.data.objects.new("peau", mesh))
    bpy.context.view_layer.objects.active = obj
    return shaped(mat)


def points(mat, path, step_, size, side):
    """Des points de couture en travers d'un tracé : path rend un point et sa normale pour t de 0 à 1."""
    n = max(int(sum((path((k + 1) / 40)[0] - path(k / 40)[0]).length for k in range(40)) / step_), 2)
    for k in range(n):
        t = (k + 0.5) / n
        at, out = path(t)
        ahead = (path(min(t + 0.02, 1))[0] - path(max(t - 0.02, 0))[0]).normalized()
        cross = ahead.cross(out).normalized() * size + ahead * size * side * (1 if k % 2 else -1)
        bpy.ops.mesh.primitive_cylinder_add(vertices=8, radius=size * 0.17, depth=2 * cross.length, location=at + out * size * 0.12)
        obj = bpy.context.object
        obj.rotation_euler = cross.to_track_quat("Z", "Y").to_euler()
        shaped(mat)


def masque(mid):
    """Le masque du Marchand, par-dessus celui du jeu : cuir cousu en quatre pans, long bec, lunettes de laiton, et ses yeux derrière."""
    mid = Vector(mid)
    hide = bistre("cuir du masque", (0.150, 0.098, 0.062), (0.40, 0.29, 0.19))
    dark = bistre("cuir des sangles", (0.045, 0.034, 0.028), (0.16, 0.12, 0.09), 0.5)
    thread = skin("fil poissé", None, 1, (0.33, 0.28, 0.20), 0, 0.8)
    brass = bistre("laiton sale", (0.21, 0.135, 0.05), (0.62, 0.45, 0.20), 0.38, 1.0, 0.25)
    next(n for n in brass.node_tree.nodes if n.type == "BSDF_PRINCIPLED").inputs["Metallic"].default_value = 0.85

    def face(a, b, out=0.0):
        # a : tour de tête (0 = devant), b : hauteur ; une bosse au front, des joues creusées
        rx, ry, rz = 0.150 + out, 0.158 + out, 0.200 + out
        dent = 1 - 0.10 * math.exp(-((abs(a) - 0.95) / 0.35) ** 2 - ((b + 0.45) / 0.3) ** 2) + 0.05 * math.exp(-(a / 0.7) ** 2 - ((b - 0.62) / 0.2) ** 2)
        return mid + Vector((rx * math.sin(a) * math.cos(b) * dent, -ry * math.cos(a) * math.cos(b) * dent, rz * math.sin(b)))

    grid = [[face(-1.75 + 3.5 * k / 110, -1.05 + 2.15 * i / 80) for k in range(111)] for i in range(81)]
    skinned(hide, grid)

    def beak(t, turn, grow=1.0):
        # Section en goutte : l'arête du dessus est vive, le dessous rond ; le bec plonge et vrille un peu
        w, h = (0.082 * (1 - t) ** 0.82 + 0.008) * grow, (0.092 * (1 - t) ** 0.78 + 0.009) * grow
        at = mid + Vector((0.012 * math.sin(2.6 * t), -0.120 - 0.285 * t, -0.030 - 0.165 * t ** 1.7))
        ridge = 1 + 0.22 * max(math.cos(turn), 0) ** 6
        fold = 1 + 0.022 * math.sin(26 * t + 2 * math.sin(turn)) * (1 - t)
        lean = 0.55 * t
        up = Vector((0, -math.sin(lean), math.cos(lean)))
        return at + Vector((1, 0, 0)) * (w * math.sin(turn) * fold) + up * (h * math.cos(turn) * ridge * fold)

    skinned(hide, [[beak(t / 90, math.tau * k / 72) for k in range(72)] for t in range(91)], True)
    ball(brass, beak(1, 0) * 0.5 + beak(1, math.pi) * 0.5, 0.0135, (1, 1.5, 1))

    def along(turn):
        def path(t):
            u = 0.10 + 0.86 * t
            core = beak(u, 0) * 0.5 + beak(u, math.pi) * 0.5
            at = beak(u, turn, 1.0)
            return at, (at - core).normalized()
        return path

    points(thread, along(0.0), 0.0165, 0.0090, 0.35)
    for s in (-1, 1):
        points(thread, along(s * 1.75), 0.0165, 0.0075, 0.0)

    def brow(a0, b0, a1, b1):
        def path(t):
            a, b = a0 + (a1 - a0) * t, b0 + (b1 - b0) * t
            at = face(a, b)
            return at, (face(a, b, 0.05) - at).normalized()
        return path

    points(thread, brow(0.0, 0.42, 0.0, 1.0), 0.0165, 0.0095, 0.35)
    for s in (-1, 1):
        points(thread, brow(s * 0.62, -0.10, s * 1.30, -0.62), 0.0165, 0.0085, 0.0)
    # Une pièce rapportée sur la joue gauche, un accroc recousu au-dessus de l'œil droit
    bits = [[face(0.72 + 0.42 * k / 14 + 0.03 * math.sin(i), -0.62 + 0.36 * i / 12 + 0.02 * math.sin(2 * k), 0.006) for k in range(15)] for i in range(13)]
    skinned(dark, bits)
    for a0, b0, a1, b1 in ((0.74, -0.60, 1.12, -0.60), (1.12, -0.60, 1.12, -0.28), (1.12, -0.28, 0.74, -0.28), (0.74, -0.28, 0.74, -0.60)):
        points(thread, brow(a0, b0, a1, b1), 0.014, 0.0065, 0.0)
    points(thread, brow(-0.72, 0.50, -0.30, 0.78), 0.0125, 0.0100, 0.2)
    # Sangles vers la nuque
    for b, tilt in ((0.26, 0.10), (-0.50, -0.16)):
        for s in (-1, 1):
            strap = [[face(s * (0.80 + 0.95 * k / 30), b + tilt * k / 30 + 0.075 * i, 0.007) for k in range(31)] for i in range(3)]
            skinned(dark, strap)
    # Lunettes : bague vissée, verre bombé, et derrière un œil qui regarde celui qui marchande
    lash = bistre("paupière", (0.085, 0.050, 0.034), (0.20, 0.13, 0.09), 0.55, 2.0)
    white = skin("blanc de l'œil", None, 1, (0.13, 0.09, 0.05), 0, 0.3)
    iris = skin("iris", None, 1, (0.70, 0.27, 0.03), 0, 0.3, 0.8)
    black = skin("pupille", None, 1, (0.004, 0.004, 0.004), 0, 0.08)
    glass = skin("verre", None, 1, (1.0, 0.93, 0.80), 0, 0.03)
    pane = next(n for n in glass.node_tree.nodes if n.type == "BSDF_PRINCIPLED")
    pane.inputs["Transmission Weight"].default_value, pane.inputs["IOR"].default_value = 1.0, 1.12
    for s in (-1, 1):
        a, b = s * 0.50, 0.15
        at, out = face(a, b), (face(a, b, 0.05) - face(a, b)).normalized()
        out = (out + Vector((0, -0.55, 0))).normalized()
        turn = [math.degrees(v) for v in out.to_track_quat("Z", "Y").to_euler()]
        seat = at + out * 0.012
        tube(dark, seat - out * 0.004, 0.058, 0.030, turn, 0.052, soft=0.004)
        tube(black, seat + out * 0.0118, 0.0405, 0.002, turn, soft=0)
        ring(brass, seat + out * 0.016, 0.0445, 0.0082, turn)
        ring(brass, seat + out * 0.006, 0.0535, 0.0052, turn)
        side = out.cross(Vector((0, 0, 1))).normalized()
        high = side.cross(out).normalized()
        for k in range(6):
            r = math.tau * (k + 0.5) / 6
            ball(dark, seat + out * 0.0235 + (side * math.cos(r) + high * math.sin(r)) * 0.0445, 0.0034)
        eye = seat + out * 0.0135
        flat = lambda mat, off, r, lift: tube(mat, eye + off + out * lift, r, 0.0022, turn, soft=0)
        look = side * -0.0085 + high * -0.0070
        flat(white, Vector(), 0.0270, 0.0)
        flat(iris, look, 0.0158, 0.0018)
        flat(black, look, 0.0072, 0.0034)
        flat(skin("éclat", None, 1, (1, 0.95, 0.85), 0, 0.3, 1.6), look + side * 0.0055 + high * 0.0060, 0.0026, 0.0050)
        # Paupières lourdes, tombantes vers le bec, et celle du dessous relevée : il jauge la bourse, il ne s'étonne de rien
        spin = out.to_track_quat("Z", "Y")
        inward = 1 if (Vector((-s, 0, 0))).dot(side) > 0 else -1
        for rise, slope, thick in ((0.0170 if s < 0 else 0.0205, 13, 0.0), (-0.0275, -5, 0.001)):
            lean = Quaternion(out, math.radians(slope) * inward)
            held = lean @ spin
            block(lash, eye + lean @ (high * rise) + out * (0.0072 + thick), (0.074, 0.030, 0.0030), [math.degrees(v) for v in held.to_euler()], 0.001)


def salir(hold):
    """Le modèle du jeu, vieilli : crasse par taches, trame du cuir en relief."""
    for mat in {m for o in hold.children_recursive if o.type == "MESH" for m in o.data.materials if m}:
        tree = mat.node_tree
        add, wire = tree.nodes.new, tree.links.new
        shader = next(n for n in tree.nodes if n.type == "BSDF_PRINCIPLED")
        was = shader.inputs["Base Color"].links[0].from_socket
        where = add("ShaderNodeTexCoord")
        for size, low, high, dark in ((5, 0.40, 0.68, 0.30), (26, 0.52, 0.70, 0.45)):
            spot, ramp, mix = add("ShaderNodeTexNoise"), add("ShaderNodeValToRGB"), add("ShaderNodeMix")
            spot.inputs["Scale"].default_value, spot.inputs["Detail"].default_value = size, 7
            ramp.color_ramp.elements[0].position, ramp.color_ramp.elements[1].position = low, high
            ramp.color_ramp.elements[0].color, ramp.color_ramp.elements[1].color = (1.15, 1.12, 1.06, 1), (dark, dark * 0.92, dark * 0.8, 1)
            mix.data_type, mix.blend_type = "RGBA", "MULTIPLY"
            mix.inputs[0].default_value = 1
            wire(where.outputs["Object"], spot.inputs["Vector"])
            wire(spot.outputs[0], ramp.inputs[0])
            wire(was, mix.inputs[6])
            wire(ramp.outputs[0], mix.inputs[7])
            was = mix.outputs[2]
        wire(was, shader.inputs["Base Color"])
        weave, bump = add("ShaderNodeTexNoise"), add("ShaderNodeBump")
        weave.inputs["Scale"].default_value, weave.inputs["Detail"].default_value = 22, 9
        bump.inputs["Strength"].default_value, bump.inputs["Distance"].default_value = 0.55, 0.012
        wire(where.outputs["Object"], weave.inputs["Vector"])
        wire(weave.outputs[0], bump.inputs["Height"])
        wire(bump.outputs[0], shader.inputs["Normal"])


def etal():
    """Le marchand de face, derrière son comptoir : le haut de l'écran est à lui, le bas aux cartes."""
    fresh((0.05, 0.07, 0.12), 0.35)
    salir(prop("prp_marchand_louche"))
    masque((-0.05, 0.055, 1.775))
    wall = skin("mur", PBR / "pierre_blocs_medievaux", 0.45, (0.25, 0.28, 0.36))
    block(wall, (0, 3.2, 2), (14, 0.2, 8), soft=0)
    flame((-0.95, -0.75, 2.05), 60)
    flame((1.0, -0.75, 2.05), 48)
    area((-0.5, -2.2, 1.9), (0, 0.2, 1.7), 105, 0.7, (1.0, 0.74, 0.48))
    area((-3.5, -2.5, 3.6), (0, 0, 1.2), 60, 2.0, COLD)
    area((3.0, 2.2, 3.4), (0, 0.2, 1.8), 120, 1.2, COLD)
    # Décalé vers le haut : le masque et le chapeau passent au-dessus des cartes posées sur le comptoir
    wide("etal", (0.02, -3.5, 1.80), (0.02, 0, 1.50), 33, shift=(0, -0.078))


def banc():
    """L'atelier d'épreuve : râtelier, enclume et établi flous derrière les plaques, une lanterne à gauche."""
    fresh((0.05, 0.07, 0.11), 0.4)
    floor = skin("sol", PBR / "sol_dalles_chateau", 0.4, (0.4, 0.42, 0.5))
    wall = skin("mur", PBR / "pierre_blocs_medievaux", 0.45, (0.45, 0.47, 0.55))
    block(floor, (0, 0, -0.1), (16, 10, 0.2), soft=0)
    block(wall, (0, 1.5, 2.5), (16, 0.2, 7), soft=0)
    prop("hub_ratelier", (1.6, 1.2, 0.35))
    prop("hub_etabli", (0.9, 0.3, 0), 4)
    prop("hub_enclume", (-2.15, -0.35, 0), -16, 1.25)
    prop("hub_armure", (-3.5, 0.7, 0), 22, 1.1)
    prop("hub_bouclier", (3.7, 1.3, 2.0), 0, 1.0)
    prop("hub_trempe", (3.35, 0.1, 0), 0, 1.0)
    prop("hub_lanterne", (-1.15, 0.2, 2.45), 20, 1.0)
    flame((-1.15, 0.2, 2.2), 95)
    flame((-2.05, -0.95, 1.75), 26, (1.0, 0.42, 0.14), 0.08)
    area((4.5, -2.5, 3.8), (1, 0.5, 1), 90, 2.4, COLD)
    wide("banc", (0.1, -4.4, 1.75), (0.1, 0.4, 1.30), 30)


def vulcain():
    """Vulcain 2.0, l'automate forgeron : une chaudière pour buste, une porte de foyer pour bouche, une loupe sur l'œil droit."""
    fresh((0.10, 0.13, 0.18), 0.7)
    iron = skin("fonte", PBR / "metal_plaques_rouille", 1.6, (0.50, 0.50, 0.55), 0.75, 0.5, bump=0.6)
    dark = skin("fer noir", None, 1, (0.035, 0.035, 0.04), 0.85, 0.45)
    copper = skin("cuivre", PBR / "cuivre_patine", 1.8, (1.0, 0.78, 0.62), 0.9, 0.38, bump=0.4)
    hide = skin("cuir", None, 1, (0.050, 0.021, 0.010), 0.0, 0.55)
    fire = skin("feu", None, 1, (1.0, 0.16, 0.008), 0, 1, 1.5)
    glass = skin("loupe", None, 1, (1.0, 0.30, 0.03), 0.1, 0.1, 1.2)
    rng = random.Random(20)
    # Buste : un ventre de chaudière cerclé
    ball(iron, (0, 0, 0.18), 0.62, (1.06, 0.80, 0.86))
    for z, r in ((0.09, 0.645), (0.40, 0.595)):
        obj = ring(copper, (0, 0, z), r, 0.022)
        obj.scale = (1.06, 0.80, 1)
    for k in range(18):
        a = math.tau * k / 18
        ball(copper, (0.655 * math.cos(a), 0.50 * math.sin(a), 0.225 + 0.004 * rng.uniform(-1, 1)), 0.021)
    # Tablier de cuir et sa bretelle, en travers comme celle d'un forgeron pressé
    patch(hide, lambda x, y, z: y < 0 and abs(x) < 0.37 - 0.25 * max(z + 0.05, 0) and z < 0.07 + 0.02 * math.sin(9 * x))
    patch(hide, lambda x, y, z: y < 0.1 and abs(x + 0.02 + 0.62 * (z - 0.02)) < 0.045 and z > 0.02)
    # Épaules inégales : la gauche a été remplacée
    ball(iron, (-0.74, 0, 0.44), 0.235, (1, 0.95, 0.9))
    ball(copper, (0.74, 0, 0.40), 0.205)
    ring(dark, (0.74, 0, 0.40), 0.21, 0.02, (0, 78, 0))
    tube(iron, (-0.93, -0.02, 0.10), 0.115, 0.5, (0, 14, 0))
    tube(dark, (0.90, -0.02, 0.10), 0.085, 0.5, (0, -12, 0))
    # Cou en soufflet
    for k in range(5):
        ring(hide, (0, -0.01, 0.70 + 0.036 * k), 0.185 - 0.006 * (k % 2) * 3, 0.026)
    # Tête : un petit foyer couché, sa porte pour bouche
    tube(iron, (0, -0.02, 1.13), 0.30, 0.46, (90, 0, 0), 0.285, soft=0.03)
    ring(copper, (0, -0.255, 1.13), 0.298, 0.022, (90, 0, 0))
    for k in range(12):
        a = math.tau * (k + 0.5) / 12
        ball(dark, (0.262 * math.cos(a), -0.262, 1.13 + 0.262 * math.sin(a)), 0.014)
    block(fire, (0, -0.258, 1.015), (0.27, 0.02, 0.115), soft=0.004)
    for k in range(6):
        block(dark, (-0.125 + 0.05 * k + 0.004 * rng.uniform(-1, 1), -0.275, 1.015), (0.014, 0.022, 0.135), (0, rng.uniform(-3, 3), 0), 0.004)
    block(dark, (0, -0.277, 1.083), (0.31, 0.024, 0.018), soft=0.005)
    block(dark, (0, -0.277, 0.947), (0.31, 0.024, 0.018), soft=0.005)
    # Yeux : une fente à gauche, une loupe d'horloger à droite
    ball(dark, (-0.115, -0.25, 1.205), 0.062, (1, 0.5, 1))
    ball(glass, (-0.115, -0.283, 1.20), 0.026)
    block(iron, (-0.12, -0.285, 1.262), (0.15, 0.05, 0.024), (0, 14, 0), 0.006)
    tube(copper, (0.118, -0.315, 1.21), 0.078, 0.15, (90, 0, 0), 0.066)
    tube(glass, (0.118, -0.392, 1.21), 0.052, 0.008, (90, 0, 0), soft=0)
    ring(dark, (0.118, -0.394, 1.21), 0.066, 0.011, (90, 0, 0))
    # Cheminée tordue, le chapeau de travers
    tube(dark, (0.10, 0.02, 1.52), 0.072, 0.30, (0, 9, 0))
    tube(copper, (0.128, 0.02, 1.70), 0.135, 0.075, (0, 17, 0), 0.03)
    # Marteau sur l'épaule
    tube(skin("manche", REPO / "unreal/BestSlayer/Data/hub_textures/bois", 2.0, (0.8, 0.65, 0.5)), (-0.80, -0.14, 0.86), 0.026, 1.0, (10, -20, 0))
    block(iron, (-0.965, -0.055, 1.33), (0.36, 0.17, 0.17), (10, -20, 0), 0.02)
    # La forge éclaire d'en bas à droite, la nuit dans le dos
    area((1.5, -1.5, 0.1), (0, 0, 0.8), 60, 0.8, WARM)
    area((-1.6, -1.7, 2.2), (0, 0, 0.8), 55, 1.2, (0.85, 0.90, 1.0))
    area((-1.2, 1.7, 1.8), (0, 0, 0.9), 90, 0.8, COLD)
    flame((0, -0.42, 1.0), 1.6, (1.0, 0.36, 0.08), 0.06)
    shot("vulcain", (0.75, -3.9, 1.05), (0, 0, 0.78), 70, (560, 620) if QUICK else (840, 930), 40 if QUICK else 80, clear=True)


if __name__ == "__main__":
    names = [a for a in sys.argv[1:] if not a.startswith("--")] or ["etal", "banc", "vulcain"]
    for one in names:
        {"etal": etal, "banc": banc, "vulcain": vulcain}[one]()
