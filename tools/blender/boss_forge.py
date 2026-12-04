"""Atelier des boss (refonte 2026-11-18) : formes courbes et détails de ferraille par-dessus l'atelier des ennemis.

Les ennemis (`build_enemies.py`) sont faits de boîtes biseautées. Les boss ont besoin de volumes plus riches pour tenir
à 3-5 fois la taille d'un héros : ce module ajoute des formes « tirées » le long d'un chemin (`loft` : torses, membres,
cuves, cheminées, cornes, à section ronde ou carrée arrondie), des tôles courbes (`shell`, `sph_plate`), des chaînes,
engrenages, dents, tuyaux, cerclages et rangées de rivets. Tout reste « une pièce = un os » (rig rigide), la texture
peinte et le matériau lumineux sont cuits par `build_enemies.finish`.

Repères : Z en haut, l'avant du modèle est -Y, +X est la gauche du personnage. Les modèles sont construits à l'échelle
d'un ennemi (2 m environ) puis agrandis en jeu (`bosses.json > model.scale`) : rivets, usure et grain restent épais.
"""
import math
import os
import random

import bmesh
import bpy
from mathutils import Matrix, Vector

import build_enemies as be
from build_enemies import box, cyl, mtx, prism, rag, rivets, sphere, torus, tube  # noqa: F401

OUT_DIR = os.path.join(be.ROOT, "assets", "models", "bosses")
PREVIEW_DIR = "/tmp/boss_preview"

# Matières en plus de celles des ennemis : [couleur sRGB, rouille, usure d'arête]
be.KINDS.update({
    "plate": ((0.27, 0.265, 0.28), 0.26, 1.0),
    "plate_dark": ((0.16, 0.155, 0.165), 0.22, 0.9),
    "plate_light": ((0.42, 0.41, 0.40), 0.30, 1.0),
    "helmet": ((0.58, 0.47, 0.22), 0.34, 0.9),
    "hazard_y": ((0.70, 0.54, 0.16), 0.30, 0.7),
    "brass": ((0.50, 0.37, 0.17), 0.24, 1.2),
    "copper": ((0.52, 0.30, 0.20), 0.10, 1.0),
    "stone": ((0.78, 0.74, 0.66), 0.0, 0.4),
    "stone_dark": ((0.42, 0.40, 0.42), 0.0, 0.5),
    "gold": ((0.84, 0.63, 0.24), 0.0, 1.0),
    "asteroid": ((0.16, 0.15, 0.18), 0.0, 0.8),
    "mask": ((0.80, 0.78, 0.75), 0.0, 0.2),
    "rubber": ((0.10, 0.10, 0.11), 0.08, 0.5),
    "soot": ((0.07, 0.065, 0.065), 0.0, 0.2),
    "glass": ((0.45, 0.58, 0.52), 0.0, 0.3),
    "bone": ((0.74, 0.70, 0.58), 0.05, 0.4),
})


class Boss(be.Builder):
    """Builder des boss : préfixe `bos`, texture 2048, budget 50 000 triangles (art bible § 8)."""
    prefix = "bos"
    tex = 2048
    max_tris = 50000
    # Éclat exporté du matériau « lueur » ; le niveau en jeu se règle dans bosses.json > model > glow, sans reconstruire.
    glow_strength = 1.0
    # Cartes rugosité/métal et normale cuites (pbr_bake.py) : la matière ne paraît plus en plastique
    pbr = True

    def __init__(self, boss_id, glow_color):
        super().__init__(boss_id, glow_color)
        self.xf = None

    def add_bm(self, bm, kind, bone, bevel=0.0, recalc=True, smooth=False):
        if self.xf is not None:
            bmesh.ops.transform(bm, matrix=self.xf, verts=bm.verts)
        return super().add_bm(bm, kind, bone, bevel, recalc, smooth)


# ---------------------------------------------------------------- formes tirées le long d'un chemin
def _resample(rows, res):
    """Catmull-Rom sur des lignes (x, y, z, rx, ry) : quelques points de contrôle donnent une forme lisse."""
    if res <= 1 or len(rows) < 3:
        return rows
    out = []
    n = len(rows)
    for i in range(n - 1):
        p0, p1, p2, p3 = rows[max(i - 1, 0)], rows[i], rows[i + 1], rows[min(i + 2, n - 1)]
        for s in range(res):
            t = s / res
            out.append(tuple(0.5 * (2 * b + (c - a) * t + (2 * a - 5 * b + 4 * c - d) * t * t
                                    + (3 * b - a - 3 * c + d) * t ** 3) for a, b, c, d in zip(p0, p1, p2, p3)))
    out.append(rows[-1])
    return out


def loft(B, path, radii, kind, bone, sides=12, power=2.0, res=1, up=(0, -1, 0), caps=(True, True), bevel=0.0,
         smooth=True, twist=0.0):
    """Volume tiré le long de `path` avec une section par point : rayon r ou (rx, ry).
    power 2 = ellipse, 4 à 8 = boîte arrondie. `up` oriente ry (par défaut la profondeur -Y pour un chemin vertical ;
    donner (0, 0, 1) pour un chemin qui file vers l'avant). res > 1 lisse le chemin et les rayons."""
    rows = []
    for p, r in zip(path, radii):
        rx, ry = (r, r) if isinstance(r, (int, float)) else r
        rows.append((p[0], p[1], p[2], rx, ry))
    rows = _resample(rows, res)
    bm = bmesh.new()
    rings = []
    upv = Vector(up).normalized()
    n = len(rows)
    e = 2.0 / power
    for i, row in enumerate(rows):
        p = Vector(row[:3])
        d = Vector(rows[min(i + 1, n - 1)][:3]) - Vector(rows[max(i - 1, 0)][:3])
        tan = d.normalized() if d.length > 1e-6 else Vector((0, 0, 1))
        side = tan.cross(upv)
        if side.length < 1e-4:
            side = tan.cross(Vector((1, 0, 0)))
        side.normalize()
        upv = side.cross(tan).normalized()
        rx, ry = max(row[3], 1e-4), max(row[4], 1e-4)
        ring = []
        for k in range(sides):
            ang = 2 * math.pi * k / sides + twist * i / max(n - 1, 1)
            c, s = math.cos(ang), math.sin(ang)
            ring.append(bm.verts.new(p + side * (math.copysign(abs(c) ** e, c) * rx)
                                     + upv * (math.copysign(abs(s) ** e, s) * ry)))
        rings.append(ring)
    for i in range(n - 1):
        for k in range(sides):
            bm.faces.new((rings[i][k], rings[i][(k + 1) % sides], rings[i + 1][(k + 1) % sides], rings[i + 1][k]))
    if caps[0]:
        bm.faces.new(list(reversed(rings[0])))
    if caps[1]:
        bm.faces.new(rings[-1])
    return B.add_bm(bm, kind, bone, bevel=bevel, smooth=smooth)


def rbox(B, size, loc, kind, bone, rot=(0, 0, 0), power=6.0, taper=1.0, sides=16, bevel=0.0):
    """Boîte aux arêtes arrondies (section en superellipse), debout sur Z avant rotation ; taper resserre le haut."""
    sx, sy, sz = size
    keep = B.xf
    m = mtx(loc, rot)
    B.xf = m if keep is None else keep @ m
    ob = loft(B, [(0, 0, -sz / 2), (0, 0, -sz / 2 + sz * 0.06), (0, 0, sz / 2 - sz * 0.06), (0, 0, sz / 2)],
              [(sx / 2 * 0.94, sy / 2 * 0.94), (sx / 2, sy / 2), (sx / 2 * taper, sy / 2 * taper),
               (sx / 2 * taper * 0.94, sy / 2 * taper * 0.94)], kind, bone, sides=sides, power=power, bevel=bevel)
    B.xf = keep
    return ob


def spike(B, base, tip, r, kind, bone, bend=(0, 0, 0), sides=6, power=2.0, up=(0, -1, 0)):
    """Corne, dent ou pointe : part de `base` (rayon r) vers `tip`, courbée par `bend` (décalage du milieu)."""
    b, t = Vector(base), Vector(tip)
    mid = (b + t) / 2 + Vector(bend)
    return loft(B, [b, b.lerp(mid, 0.6), mid.lerp(t, 0.55), t], [r, r * 0.78, r * 0.42, r * 0.04], kind, bone,
                sides=sides, power=power, res=2, up=up, caps=(True, True))


def pipe(B, pts, r, kind, bone, sides=8, flange=None, res=3):
    """Tuyau lisse passant par `pts` ; flange = genre des collerettes posées aux deux bouts."""
    ob = loft(B, pts, [r] * len(pts), kind, bone, sides=sides, res=res)
    if flange:
        for a, b in ((pts[0], pts[1]), (pts[-1], pts[-2])):
            a, b = Vector(a), Vector(b)
            d = (b - a).normalized() * r * 0.9
            loft(B, [a - d * 0.2, a + d], [r * 1.45, r * 1.45], flange, bone, sides=sides,
                 up=(0, 0, 1) if abs(d.normalized().y) > 0.9 else (0, -1, 0))
    return ob


def band(B, center, rx, ry, width, kind, bone, axis="z", sides=20, power=2.0, rot=None):
    """Cerclage : anneau plein un peu plus large que le volume qu'il entoure (axe z, x ou y)."""
    c = Vector(center)
    d = {"z": Vector((0, 0, 1)), "x": Vector((1, 0, 0)), "y": Vector((0, 1, 0))}[axis] * (width / 2)
    up = (0, 0, 1) if axis == "y" else (0, -1, 0)
    keep = B.xf
    if rot is not None:
        m = mtx(tuple(c), rot)
        B.xf = m if keep is None else keep @ m
        c = Vector((0, 0, 0))
    ob = loft(B, [c - d, c + d], [(rx, ry), (rx, ry)], kind, bone, sides=sides, power=power, up=up, bevel=width * 0.12)
    B.xf = keep
    return ob


# ---------------------------------------------------------------- tôles courbes
def shell(B, fn, nu, nv, thick, kind, bone, bevel=0.0, smooth=True):
    """Tôle : surface fn(u, v) -> point (u, v dans 0..1), épaissie de `thick`."""
    bm = bmesh.new()
    grid = [[bm.verts.new(Vector(fn(i / nu, j / nv))) for j in range(nv + 1)] for i in range(nu + 1)]
    for i in range(nu):
        for j in range(nv):
            bm.faces.new((grid[i][j], grid[i + 1][j], grid[i + 1][j + 1], grid[i][j + 1]))
    bmesh.ops.recalc_face_normals(bm, faces=bm.faces)
    if thick:
        bmesh.ops.solidify(bm, geom=bm.faces[:], thickness=thick)
    return B.add_bm(bm, kind, bone, bevel=bevel, smooth=smooth)


def sph_plate(B, center, radii, az, el, thick, kind, bone, nu=8, nv=5, rot=None, lip=0.0, bevel=0.0):
    """Portion d'ellipsoïde (épaulière, capot, dôme) : az = (début, fin) en degrés autour de Z (0 = +X, -90 = avant),
    el = (bas, haut) en degrés d'élévation. lip retrousse le bord bas vers l'extérieur."""
    cx, cy, cz = center
    rx, ry, rz = radii
    m = mtx((0, 0, 0), rot) if rot else None

    def fn(u, v):
        a = math.radians(az[0] + (az[1] - az[0]) * u)
        e = math.radians(el[0] + (el[1] - el[0]) * v)
        k = 1.0 + lip * (1.0 - v) ** 3
        p = Vector((math.cos(a) * math.cos(e) * rx * k, math.sin(a) * math.cos(e) * ry * k, math.sin(e) * rz))
        if m is not None:
            p = m @ p
        return (cx + p.x, cy + p.y, cz + p.z)
    return shell(B, fn, nu, nv, thick, kind, bone, bevel=bevel)


# ---------------------------------------------------------------- détails de ferraille
def chain(B, pts, kind, bone, link=0.085, wire=0.02, sides=(8, 4)):
    """Chaîne de maillons le long de la ligne brisée `pts`. bone : nom d'os, ou fonction t (0..1) -> nom d'os."""
    poly = [Vector(p) for p in pts]
    seg = [(poly[i + 1] - poly[i]).length for i in range(len(poly) - 1)]
    total = sum(seg)
    step = link * 1.25
    count = max(1, int(total / step))
    U, V = sides
    for n in range(count):
        dist = (n + 0.5) * total / count
        i = 0
        while i < len(seg) - 1 and dist > seg[i]:
            dist -= seg[i]
            i += 1
        tan = (poly[i + 1] - poly[i]).normalized()
        pos = poly[i] + tan * dist
        ref = Vector((0, 0, 1)) if abs(tan.z) < 0.9 else Vector((1, 0, 0))
        a = tan.cross(ref).normalized()
        b = tan.cross(a).normalized()
        nrm = a if n % 2 == 0 else b
        other = tan.cross(nrm).normalized()
        bm = bmesh.new()
        ring = []
        for u in range(U):
            au = 2 * math.pi * u / U
            row = []
            for v in range(V):
                av = 2 * math.pi * v / V
                rr = link * 0.36 + wire * math.cos(av)
                local = Vector((math.cos(au) * rr * 1.5, math.sin(au) * rr, wire * math.sin(av)))
                row.append(bm.verts.new(pos + tan * local.x + other * local.y + nrm * local.z))
            ring.append(row)
        for u in range(U):
            for v in range(V):
                bm.faces.new((ring[u][v], ring[(u + 1) % U][v], ring[(u + 1) % U][(v + 1) % V], ring[u][(v + 1) % V]))
        B.add_bm(bm, kind, bone((n + 0.5) / count) if callable(bone) else bone, smooth=True)


def gear(B, r, teeth, thick, loc, kind, bone, rot=(0, 0, 0), depth=0.16, hole=0.0):
    """Roue dentée à plat dans le plan XY avant rotation."""
    pts = []
    for i in range(teeth):
        a0 = 2 * math.pi * i / teeth
        w = 2 * math.pi / teeth
        for da, rr in ((0.0, 1.0 - depth), (0.18, 1.0), (0.52, 1.0), (0.70, 1.0 - depth)):
            pts.append((math.cos(a0 + da * w) * r * rr, math.sin(a0 + da * w) * r * rr))
    prism(B, pts, thick, kind, bone, mtx(loc, rot), bevel=0.0)
    if hole > 0:
        cyl(B, hole, thick * 1.5, loc, "soot", bone, rot=rot, sides=10, bevel=0.0)


def rivet_line(B, p1, p2, count, normal, kind, bone, r=0.02):
    a, b = Vector(p1), Vector(p2)
    rivets(B, [tuple(a.lerp(b, (i + 0.5) / count)) for i in range(count)], normal, kind, bone, r=r)


def rivet_ring(B, center, radius, count, kind, bone, axis="y", r=0.02, front=-1.0, start=0.0):
    """Couronne de rivets autour d'un hublot ou d'une porte ; axis = normale du plan (y : façade)."""
    cx, cy, cz = center
    pts = []
    for i in range(count):
        a = 2 * math.pi * i / count + start
        if axis == "y":
            pts.append((cx + math.cos(a) * radius, cy, cz + math.sin(a) * radius))
        elif axis == "x":
            pts.append((cx, cy + math.cos(a) * radius, cz + math.sin(a) * radius))
        else:
            pts.append((cx + math.cos(a) * radius, cy + math.sin(a) * radius, cz))
    normal = {"y": (0, front, 0), "x": (front, 0, 0), "z": (0, 0, front)}[axis]
    rivets(B, pts, normal, kind, bone, r=r)


def teeth_row(B, pts, direction, size, kind, bone, jitter=0.25, seed=0, sides=4):
    """Rangée de dents pyramidales plantées aux points `pts`, pointées vers `direction` (vecteur ou fonction i)."""
    rnd = random.Random(seed)
    for i, p in enumerate(pts):
        d = Vector(direction(i) if callable(direction) else direction).normalized()
        k = 1.0 + (rnd.random() - 0.5) * 2 * jitter
        base = Vector(p)
        up = (0, 0, 1) if abs(d.y) > 0.9 else (0, -1, 0)
        loft(B, [base - d * size * 0.15, base + d * size * 0.35 * k, base + d * size * k],
             [size * 0.36, size * 0.26, size * 0.02], kind, bone, sides=sides, up=up, smooth=False)


def grille(B, center, w, h, kind, bone, bars=5, depth=0.05, back="soot", frame=True):
    """Grille en façade (-Y) : fond encastré et barreaux verticaux."""
    x, y, z = center
    if back:
        box(B, (w, abs(depth) * 0.5, h), (x, y + depth * 0.2, z), back, bone, bevel=0.0)
    if frame:
        box(B, (w + 0.05, abs(depth), 0.04), (x, y, z + h / 2 + 0.02), kind, bone, bevel=0.01)
        box(B, (w + 0.05, abs(depth), 0.04), (x, y, z - h / 2 - 0.02), kind, bone, bevel=0.01)
    for i in range(bars):
        bx = x + (i - (bars - 1) / 2) * (w / bars)
        box(B, (w / bars * 0.42, abs(depth), h), (bx, y - depth * 0.2, z), kind, bone, bevel=0.008)


def bolt(B, loc, r, kind, bone, axis="x", depth=None, sides=8):
    rot = {"x": (0, 90, 0), "y": (90, 0, 0), "z": (0, 0, 0)}[axis]
    return cyl(B, r, depth or r * 0.8, loc, kind, bone, rot=rot, sides=sides, bevel=r * 0.15)


def stripes(B, center, w, h, kind, bone, count=3, slant=0.5, normal=(0, -1, 0), thick=0.012):
    """Bandes de danger : `count` parallélogrammes minces plaqués sur une face (normale ±Y ou ±X)."""
    x, y, z = center
    band_w = w / (count * 2)
    for i in range(count):
        x0 = -w / 2 + band_w * (2 * i + 0.5)
        pts = [(x0, -h / 2), (x0 + band_w, -h / 2), (x0 + band_w + h * slant, h / 2), (x0 + h * slant, h / 2)]
        pts = [(max(-w / 2, min(w / 2, px)), py) for px, py in pts]
        if normal[1] != 0:
            m = mtx((x, y, z), (90, 0, 0 if normal[1] < 0 else 180))
        else:
            m = mtx((x, y, z), (90, 0, 90 if normal[0] > 0 else -90))
        prism(B, pts, thick, kind, bone, m, bevel=0.0)


def rock(B, r, loc, bone, seed=0, kind="asteroid", detail=2, rough=0.22, scale=(1, 1, 1)):
    """Bloc de roche cabossé (icosphère bruitée)."""
    rnd = random.Random(seed)
    bm = bmesh.new()
    bmesh.ops.create_icosphere(bm, subdivisions=detail, radius=r)
    offs = [Vector((rnd.uniform(-1, 1), rnd.uniform(-1, 1), rnd.uniform(-1, 1))) * 3 for _ in range(3)]
    for v in bm.verts:
        d = v.co.normalized()
        k = 1.0 + rough * sum(math.sin(d.dot(o) * 2.3 + i) for i, o in enumerate(offs)) / 3 \
            + rnd.uniform(-0.05, 0.05)
        v.co = Vector((v.co.x * k * scale[0], v.co.y * k * scale[1], v.co.z * k * scale[2]))
    bmesh.ops.translate(bm, vec=Vector(loc), verts=bm.verts)
    return B.add_bm(bm, kind, bone, smooth=False)


def cable(B, p1, p2, r, kind, bone, sag=0.12, sides=6):
    """Câble ou flexible pendant entre deux points."""
    a, b = Vector(p1), Vector(p2)
    pts = [a.lerp(b, t) - Vector((0, 0, sag * 4 * t * (1 - t))) for t in (0, 0.25, 0.5, 0.75, 1)]
    return loft(B, pts, [r] * 5, kind, bone, sides=sides, res=2)


# ---------------------------------------------------------------- aperçu et export
def preview(B, rig, clips, shots, size_px=760, samples=12):
    """Rend des aperçus (pas de cuisson) : `vue@clip:t`, vue = face, dos, cote, haut, pres."""
    scene = bpy.context.scene
    bpy.ops.object.select_all(action="DESELECT")
    for ob in B.parts:
        ob.select_set(True)
    bpy.context.view_layer.objects.active = B.parts[0]
    bpy.ops.object.join()
    body = bpy.context.view_layer.objects.active
    body.data.shade_smooth()
    body.data.set_sharp_from_angle(angle=math.radians(40))
    tris = sum(len(p.vertices) - 2 for p in body.data.polygons)
    dummy = bpy.data.images.new("dummy", 8, 8)
    for slot in body.material_slots:
        be.bake_material(slot.material, slot.material.name[2:].split(".")[0], dummy, B.glow_color)
    body.parent = rig
    body.modifiers.new("Armature", "ARMATURE").object = rig
    be.add_clips(rig, clips)
    for track in rig.animation_data.nla_tracks:   # sinon les os non animés d'un clip héritent des autres pistes
        track.mute = True
    dims = body.dimensions
    print("STATS %s tris=%d taille x=%.2f y=%.2f z=%.2f os=%d" % (B.id, tris, dims.x, dims.y, dims.z,
                                                                  len(rig.data.bones)))
    world = bpy.data.worlds.new("w")
    world.use_nodes = True
    world.node_tree.nodes["Background"].inputs[0].default_value = (0.045, 0.045, 0.055, 1)
    scene.world = world
    cam = bpy.data.objects.new("cam", bpy.data.cameras.new("cam"))
    scene.collection.objects.link(cam)
    scene.camera = cam
    cam.data.lens = 60
    scene.render.engine = "CYCLES"
    scene.cycles.device = "CPU"
    scene.cycles.samples = samples
    scene.cycles.use_denoising = False
    scene.render.resolution_x = scene.render.resolution_y = size_px
    scene.view_settings.view_transform = "Standard"
    os.makedirs(PREVIEW_DIR, exist_ok=True)
    size = max(dims.x, dims.z) * 1.12
    target = Vector((0, 0, dims.z * 0.47))
    views = {"face": Vector((0.55, -1.0, 0.28)), "dos": Vector((-0.6, 1.0, 0.3)), "cote": Vector((1.0, -0.12, 0.2)),
             "droit": Vector((0.0, -1.0, 0.12)), "haut": Vector((0.3, -0.7, 1.0)), "pres": Vector((0.35, -1.0, 0.2))}
    for shot in shots:
        view, _, rest_ = shot.partition("@")
        clip, _, t = rest_.partition(":")
        d = views.get(view, views["face"]).normalized()
        cam.location = target + d * size * (1.0 if view == "pres" else 1.5)
        cam.rotation_euler = (target - cam.location).to_track_quat("-Z", "Y").to_euler()
        if clip:
            action = bpy.data.actions[clip]
            rig.animation_data.action = action
            rig.animation_data.action_slot = action.slots[0]
            frames = max(2, round(clips[clip][0] * be.FPS))
            scene.frame_set(1 + round(float(t or 0) * frames))
        else:
            rig.animation_data.action = None
            for pb in rig.pose.bones:
                pb.location, pb.scale = (0, 0, 0), (1, 1, 1)
                pb.rotation_quaternion = (1, 0, 0, 0)
        scene.render.filepath = os.path.join(PREVIEW_DIR, "%s_%s.png" % (B.id, shot.replace("@", "_").replace(":", "_")))
        bpy.ops.render.render(write_still=True)
        print("APERCU", scene.render.filepath)
