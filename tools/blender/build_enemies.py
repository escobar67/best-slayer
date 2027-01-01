"""Construit les quatre ennemis de base en modèles 3D riggés et animés (Chantier 3, 2026-11-14).

Usage :  python3 tools/blender/build_enemies.py [faucheur|tireur|tank|petard ...]   (sans argument : les quatre)
         (module `bpy` de Blender 5.3 ; option `--blend` : garde aussi un .blend à côté, jamais commité)
Sortie : assets/models/enemies/enm_<id>_rig.glb

Principe (pièces dures, rig rigide) :
  1. chaque ennemi est modélisé par des pièces mécaniques simples (blocs biseautés, cylindres, sphères, tores, profils
     extrudés, haillons, tuyaux) d'après son visuel du moodboard (moodboard/<id>.png) ;
  2. chaque pièce est rattachée à UN os (poids 100 %) : pas de déformation molle, les pièces tournent comme des pièces ;
  3. une texture peinte est cuite (Cycles, passe d'émission) depuis des matières procédurales : variation, rouille,
     usure claire sur les arêtes (nœud Biseau), salissure dans les creux (occlusion locale), lumière douce venue du haut
     (rendu peint façon LoL, sans contour) ;
  4. deux matériaux en jeu : « peint » (texture 1024) et « lueur » (yeux, bouche, mèche : émissif, couleur du danger) ;
  5. animations écrites à la main : idle, move, attack_windup, attack, hit, death (+ pistes NLA exportées).

Conventions : Blender Z = haut, l'avant du modèle regarde -Y (donc +Z dans le GLB, le jeu le tourne de PI), pivot aux
pieds. Tous les os sont verticaux au repos : leurs axes locaux suivent le monde (X = monde X, Y = haut, Z = avant).
Rotations écrites en degrés (rx, ry, rz) : rx > 0 penche vers l'avant un os qui monte (et ramène vers l'arrière une pièce
qui pend), ry = lacet, rz = roulis. Déplacements : (dx, avant, haut).
"""
import math
import os
import sys

import bpy  # avant bmesh : le module bpy l'installe
import bmesh
from mathutils import Euler, Matrix, Quaternion, Vector

ROOT = os.path.abspath(os.path.join(os.path.dirname(__file__), "..", ".."))
OUT_DIR = os.path.join(ROOT, "assets", "models", "enemies")
FPS = 30
TEX = 1024
MAX_TRIS = 6000


def srgb(c):
    """Couleur sRGB (0-1) -> linéaire (les nœuds travaillent en linéaire)."""
    return tuple(((x + 0.055) / 1.055) ** 2.4 if x > 0.04045 else x / 12.92 for x in c) + (1.0,)


# Palette commune : grandes surfaces désaturées (fer sombre, rouille, bronze). [couleur sRGB, rouille, usure d'arête]
KINDS = {
    "iron": ((0.31, 0.30, 0.31), 0.40, 1.0),
    "iron_dark": ((0.18, 0.17, 0.18), 0.30, 0.8),
    "steel": ((0.40, 0.39, 0.38), 0.30, 1.1),
    "bronze": ((0.42, 0.33, 0.21), 0.15, 1.1),
    "leather": ((0.27, 0.19, 0.13), 0.0, 0.3),
    "cloth_red": ((0.45, 0.12, 0.10), 0.0, 0.1),
    "cloth_tan": ((0.52, 0.47, 0.39), 0.0, 0.1),
    "rope": ((0.56, 0.48, 0.34), 0.0, 0.2),
    "bomb": ((0.14, 0.14, 0.17), 0.25, 0.9),
    "gauge": ((0.80, 0.75, 0.63), 0.0, 0.2),
    "hazard": ((0.52, 0.43, 0.20), 0.25, 0.6),
    "slime": ((0.09, 0.17, 0.04), 0.0, 0.0),
    "glow": ((1.0, 1.0, 1.0), 0.0, 0.0),
}
RUST = (0.40, 0.22, 0.12)


# --- Construction des pièces ----------------------------------------------------------------------------------------

class Builder:
    """Accumule les pièces d'un ennemi : chacune est un objet maillage avec son matériau (genre) et son os."""

    def __init__(self, enemy_id, glow_color):
        self.id = enemy_id
        self.glow_color = glow_color
        self.parts = []
        self.mats = {}

    def mat(self, kind):
        if kind not in self.mats:
            self.mats[kind] = bpy.data.materials.new("k_" + kind)
        return self.mats[kind]

    def add_bm(self, bm, kind, bone, bevel=0.0, recalc=True, smooth=False):
        if bevel > 0.0:
            edges = [e for e in bm.edges if len(e.link_faces) == 2 and e.calc_face_angle(0.0) > math.radians(35)]
            if edges:
                bmesh.ops.bevel(bm, geom=edges, offset=bevel, offset_type="OFFSET", segments=1, profile=0.5,
                                affect="EDGES", clamp_overlap=True)
        if recalc:
            bmesh.ops.recalc_face_normals(bm, faces=bm.faces)
        for f in bm.faces:
            f.smooth = True
        me = bpy.data.meshes.new("p")
        bm.to_mesh(me)
        bm.free()
        ob = bpy.data.objects.new("p_%s_%d" % (bone, len(self.parts)), me)
        bpy.context.scene.collection.objects.link(ob)
        ob.data.materials.append(self.mat(kind))
        vg = ob.vertex_groups.new(name=bone)
        vg.add(list(range(len(me.vertices))), 1.0, "REPLACE")
        ob["sharp"] = 0 if smooth else 1
        self.parts.append(ob)
        return ob


def mtx(loc=(0, 0, 0), rot=(0, 0, 0), scale=(1, 1, 1)):
    return Matrix.LocRotScale(Vector(loc), Euler([math.radians(a) for a in rot], "XYZ"), Vector(scale))


def box(B, size, loc, kind, bone, rot=(0, 0, 0), bevel=0.02, taper=None):
    """Bloc biseauté. `taper` = (sx, sy) : facteur appliqué à la face du haut (blocs effilés)."""
    bm = bmesh.new()
    bmesh.ops.create_cube(bm, size=1.0)
    if taper:
        for v in bm.verts:
            if v.co.z > 0:
                v.co.x *= taper[0]
                v.co.y *= taper[1]
    bmesh.ops.transform(bm, matrix=mtx(loc, rot, size), verts=bm.verts)
    return B.add_bm(bm, kind, bone, bevel)


def cyl(B, r, depth, loc, kind, bone, rot=(0, 0, 0), sides=10, r2=None, bevel=0.01, scale=(1, 1, 1)):
    """Cylindre (axe Z local) ; `r2` = rayon du haut (0 = cône)."""
    bm = bmesh.new()
    bmesh.ops.create_cone(bm, cap_ends=True, cap_tris=False, segments=sides, radius1=r,
                          radius2=r if r2 is None else r2, depth=depth)
    bmesh.ops.transform(bm, matrix=mtx(loc, rot, scale), verts=bm.verts)
    return B.add_bm(bm, kind, bone, bevel if (r2 is None or r2 > 0) else 0.0)


def between(B, p1, p2, r, kind, bone, sides=8, r2=None, bevel=0.01, flat=(1, 1)):
    """Cylindre tendu entre deux points (membres, tiges, pistons)."""
    p1, p2 = Vector(p1), Vector(p2)
    d = p2 - p1
    bm = bmesh.new()
    bmesh.ops.create_cone(bm, cap_ends=True, cap_tris=False, segments=sides, radius1=r,
                          radius2=r if r2 is None else r2, depth=d.length)
    q = d.normalized().to_track_quat("Z", "Y")
    m = Matrix.Translation((p1 + p2) / 2) @ q.to_matrix().to_4x4() @ Matrix.Diagonal((flat[0], flat[1], 1, 1))
    bmesh.ops.transform(bm, matrix=m, verts=bm.verts)
    return B.add_bm(bm, kind, bone, bevel if (r2 is None or r2 > 0) else 0.0)


def plate_between(B, p1, p2, w, t, kind, bone, bevel=0.015, up=(0, 0, 1), taper=1.0):
    """Plaque (bloc) tendue entre deux points : largeur `w`, épaisseur `t`, `up` oriente l'épaisseur."""
    p1, p2 = Vector(p1), Vector(p2)
    d = p2 - p1
    bm = bmesh.new()
    bmesh.ops.create_cube(bm, size=1.0)
    for v in bm.verts:
        if v.co.z > 0:
            v.co.x *= taper
    q = d.normalized().to_track_quat("Z", "Y")
    m = Matrix.Translation((p1 + p2) / 2) @ q.to_matrix().to_4x4() @ Matrix.Diagonal((w, t, d.length, 1))
    bmesh.ops.transform(bm, matrix=m, verts=bm.verts)
    return B.add_bm(bm, kind, bone, bevel)


def sphere(B, r, loc, kind, bone, scale=(1, 1, 1), rot=(0, 0, 0), u=14, v=9, cut=None):
    """Sphère ; `cut(centre_de_face)` vrai -> face retirée (ouverture, ex. la bouche du Tireur)."""
    bm = bmesh.new()
    bmesh.ops.create_uvsphere(bm, u_segments=u, v_segments=v, radius=r)
    bmesh.ops.transform(bm, matrix=mtx(loc, rot, scale), verts=bm.verts)
    if cut:
        bmesh.ops.delete(bm, geom=[f for f in bm.faces if cut(f.calc_center_median())], context="FACES")
    return B.add_bm(bm, kind, bone, 0.0, smooth=True)


def torus(B, R, r, loc, kind, bone, rot=(0, 0, 0), U=18, V=5, scale=(1, 1, 1), arc=1.0, flat=1.0):
    """Tore (anneau dans le plan XY local). `arc` < 1 : portion d'anneau ; `flat` aplatit la section (cerclage)."""
    bm = bmesh.new()
    rings = []
    closed = arc >= 0.999
    n = U if closed else U + 1
    for i in range(n):
        a = 2 * math.pi * arc * i / U
        ring = []
        for j in range(V):
            b = 2 * math.pi * j / V
            rr = R + r * math.cos(b)
            ring.append(bm.verts.new((rr * math.cos(a), rr * math.sin(a), r * math.sin(b) * flat)))
        rings.append(ring)
    for i in range(n if closed else n - 1):
        r0, r1 = rings[i], rings[(i + 1) % n]
        for j in range(V):
            bm.faces.new((r0[j], r1[j], r1[(j + 1) % V], r0[(j + 1) % V]))
    if not closed:
        bm.faces.new(list(reversed(rings[0])))
        bm.faces.new(rings[-1])
    bmesh.ops.transform(bm, matrix=mtx(loc, rot, scale), verts=bm.verts)
    return B.add_bm(bm, kind, bone, 0.0, smooth=True)


def prism(B, pts, thick, kind, bone, matrix, bevel=0.01, edge_thin=None):
    """Profil 2D (plan XY local) extrudé sur `thick` (axe Z local). `edge_thin` : indices des points amincis (fil)."""
    bm = bmesh.new()
    lo = [bm.verts.new((x, y, -thick / 2)) for x, y in pts]
    hi = [bm.verts.new((x, y, thick / 2)) for x, y in pts]
    if edge_thin:
        for i in edge_thin:
            lo[i].co.z = -thick * 0.12
            hi[i].co.z = thick * 0.12
    n = len(pts)
    bm.faces.new(list(reversed(lo)))
    bm.faces.new(hi)
    for i in range(n):
        j = (i + 1) % n
        bm.faces.new((lo[i], lo[j], hi[j], hi[i]))
    bmesh.ops.triangulate(bm, faces=[f for f in bm.faces if len(f.verts) > 4])
    bmesh.ops.transform(bm, matrix=matrix, verts=bm.verts)
    return B.add_bm(bm, kind, bone, bevel)


def rag(B, width, length, loc, kind, bone, rot=(0, 0, 0), teeth=4, curl=0.06, thick=0.012, seed=0, rows=3):
    """Haillon : bande pendante (vers -Z local) au bas déchiqueté, légèrement bombée, avec une épaisseur."""
    bm = bmesh.new()
    cols = teeth * 2
    grid = []
    for r in range(rows + 1):
        row = []
        for c in range(cols + 1):
            u = c / cols
            x = (u - 0.5) * width
            z = -length * r / rows
            if r == rows:
                tooth = (c % 2 == 0)
                jag = ((c * 7 + seed * 3) % 5) / 5.0
                z = -length * (1.0 + (0.12 + 0.18 * jag if tooth else -0.12 - 0.1 * jag))
            y = -curl * math.sin(math.pi * u) + 0.02 * math.sin(r * 2.1 + c * 1.3 + seed)
            row.append(bm.verts.new((x, y, z)))
        grid.append(row)
    front = []
    for r in range(rows):
        for c in range(cols):
            front.append(bm.faces.new((grid[r][c], grid[r + 1][c], grid[r + 1][c + 1], grid[r][c + 1])))
    # épaisseur : copie décalée vers l'arrière, normales retournées (pas de couture : invisible à 6 m)
    back = bmesh.ops.duplicate(bm, geom=front)
    bverts = [g for g in back["geom"] if isinstance(g, bmesh.types.BMVert)]
    bfaces = [g for g in back["geom"] if isinstance(g, bmesh.types.BMFace)]
    for v in bverts:
        v.co.y += thick
    bmesh.ops.reverse_faces(bm, faces=bfaces)
    bmesh.ops.transform(bm, matrix=mtx(loc, rot), verts=bm.verts)
    return B.add_bm(bm, kind, bone, 0.0, recalc=False, smooth=True)


def tube(B, pts, r, kind, bone, res=3, sides=6):
    """Tuyau / corde : courbe de Bézier (points) épaissie, convertie en maillage."""
    cu = bpy.data.curves.new("tube", "CURVE")
    cu.dimensions = "3D"
    cu.bevel_depth = r
    cu.bevel_resolution = max(0, (sides - 4) // 2)
    cu.resolution_u = res
    cu.use_fill_caps = True
    sp = cu.splines.new("BEZIER")
    sp.bezier_points.add(len(pts) - 1)
    for bp, p in zip(sp.bezier_points, pts):
        bp.co = p
        bp.handle_left_type = bp.handle_right_type = "AUTO"
    ob = bpy.data.objects.new("tube", cu)
    bpy.context.scene.collection.objects.link(ob)
    dg = bpy.context.evaluated_depsgraph_get()
    me = bpy.data.meshes.new_from_object(ob.evaluated_get(dg))
    bpy.data.objects.remove(ob)
    bm = bmesh.new()
    bm.from_mesh(me)
    bpy.data.meshes.remove(me)
    return B.add_bm(bm, kind, bone, 0.0, smooth=True)


def rivets(B, pts, normal, kind, bone, r=0.022):
    """Rivets (petits dômes à 6 pans) posés sur une surface de normale `normal`."""
    for p in pts:
        n = Vector(normal).normalized()
        q = n.to_track_quat("Z", "Y")
        bm = bmesh.new()
        bmesh.ops.create_cone(bm, cap_ends=True, cap_tris=False, segments=6, radius1=r, radius2=r * 0.55, depth=r * 0.9)
        m = Matrix.Translation(Vector(p) + n * r * 0.3) @ q.to_matrix().to_4x4()
        bmesh.ops.transform(bm, matrix=m, verts=bm.verts)
        B.add_bm(bm, kind, bone, 0.0, smooth=True)


def mirror(fn, *args, **kw):
    """Appelle `fn` pour les deux côtés : `side` vaut +1 (gauche du modèle, +X) puis -1."""
    for side in (1.0, -1.0):
        fn(side, *args, **kw)


# --- Squelette et animations ----------------------------------------------------------------------------------------

def make_rig(bones):
    arm = bpy.data.armatures.new("Rig")
    rig = bpy.data.objects.new("Rig", arm)
    bpy.context.scene.collection.objects.link(rig)
    bpy.context.view_layer.objects.active = rig
    bpy.ops.object.mode_set(mode="EDIT")
    for name, head, parent in bones:
        eb = arm.edit_bones.new(name)
        eb.head = head
        eb.tail = Vector(head) + Vector((0, 0, 0.12))
        eb.roll = 0.0
        if parent:
            eb.parent = arm.edit_bones[parent]
    bpy.ops.object.mode_set(mode="OBJECT")
    return rig


def local_quat(rx, ry, rz):
    return Euler((math.radians(rx), math.radians(ry), math.radians(rz)), "XYZ").to_quaternion()


def add_clips(rig, clips, interp=None):
    """clips : nom -> (durée s, [(t 0..1, pose)]) ; pose : os -> (rx, ry, rz) | os@loc -> (dx, avant, haut)
    | os@scale -> s ou (sx, s_haut, s_avant).
    interp (facultatif, 2026-12-10, Tireur mécanique) : nom de clip -> {"*": mode, "<os>": mode} avec mode
    "BEZIER" (défaut : mouvement souple), "LINEAR" (servo : vitesse constante, arrêts nets) ou "CONSTANT" (cliquet)."""
    rig.animation_data_create()
    bpy.context.view_layer.objects.active = rig
    bpy.ops.object.mode_set(mode="POSE")
    for pb in rig.pose.bones:
        pb.rotation_mode = "QUATERNION"
    for name, (duration, keys) in clips.items():
        action = bpy.data.actions.new(name)
        action.use_fake_user = True
        rig.animation_data.action = action
        frames = max(2, round(duration * FPS))
        used = set()
        for _t, pose in keys:
            used.update(k.split("@")[0] + ("@" + k.split("@")[1] if "@" in k else "") for k in pose)
        previous = {}
        for t, pose in keys:
            frame = 1 + round(t * frames)
            for key in used:
                bone, _, chan = key.partition("@")
                pb = rig.pose.bones[bone]
                value = pose.get(key)
                if chan == "loc":
                    v = value or (0, 0, 0)
                    pb.location = Vector((v[0], v[2], v[1]))
                    pb.keyframe_insert("location", frame=frame)
                elif chan == "scale":
                    v = 1.0 if value is None else value
                    v = (v, v, v) if isinstance(v, (int, float)) else v
                    pb.scale = Vector(v)
                    pb.keyframe_insert("scale", frame=frame)
                else:
                    q = local_quat(*(value or (0, 0, 0)))
                    if bone in previous and previous[bone].dot(q) < 0:
                        q.negate()
                    previous[bone] = q.copy()
                    pb.rotation_quaternion = q
                    pb.keyframe_insert("rotation_quaternion", frame=frame)
        modes = (interp or {}).get(name, {})
        for layer in action.layers:
            for strip in layer.strips:
                for bag in strip.channelbags:
                    for curve in bag.fcurves:
                        bone = curve.data_path.split('"')[1] if '"' in curve.data_path else ""
                        mode = modes.get(bone, modes.get("*", "BEZIER"))
                        for point in curve.keyframe_points:
                            point.interpolation = mode
                            point.handle_left_type = point.handle_right_type = "AUTO_CLAMPED"
                        curve.update()
        track = rig.animation_data.nla_tracks.new()
        track.name = name
        track.strips.new(name, 1, action)
        print("CLIP", name, frames)
    rig.animation_data.action = None
    bpy.ops.object.mode_set(mode="OBJECT")


# --- Texture peinte cuite -------------------------------------------------------------------------------------------

def _mix(nt, blend, fac, a, b):
    n = nt.nodes.new("ShaderNodeMix")
    n.data_type = "RGBA"
    n.blend_type = blend
    ins = [s for s in n.inputs if s.type == "RGBA"]
    _set(nt, n.inputs[0], fac)
    _set(nt, ins[0], a)
    _set(nt, ins[1], b)
    return [s for s in n.outputs if s.type == "RGBA"][0]


def _set(nt, socket, value):
    if isinstance(value, bpy.types.NodeSocket):
        nt.links.new(value, socket)
    else:
        socket.default_value = value


def _range(nt, value, a, b, c, d):
    n = nt.nodes.new("ShaderNodeMapRange")
    n.clamp = True
    _set(nt, n.inputs[0], value)
    n.inputs[1].default_value, n.inputs[2].default_value = a, b
    n.inputs[3].default_value, n.inputs[4].default_value = c, d
    return n.outputs[0]


def bake_material(mat, kind, image, glow_color):
    color, rust, edge = KINDS[kind]
    mat.use_nodes = True
    nt = mat.node_tree
    nt.nodes.clear()
    out = nt.nodes.new("ShaderNodeOutputMaterial")
    emit = nt.nodes.new("ShaderNodeEmission")
    img = nt.nodes.new("ShaderNodeTexImage")
    img.image = image
    nt.nodes.active = img
    nt.links.new(emit.outputs[0], out.inputs["Surface"])
    if kind == "glow":
        emit.inputs["Color"].default_value = srgb(glow_color)
        return
    coord = nt.nodes.new("ShaderNodeTexCoord")
    geo = nt.nodes.new("ShaderNodeNewGeometry")
    base = srgb(color)
    if kind == "hazard":   # bandes de danger (ocre / noir) de la presse du Tank
        wave = nt.nodes.new("ShaderNodeTexWave")
        wave.inputs["Scale"].default_value = 3.2
        wave.wave_profile = "SAW"
        nt.links.new(coord.outputs["Object"], wave.inputs["Vector"])
        stripes = _range(nt, wave.outputs["Fac"], 0.48, 0.52, 0.0, 1.0)
        col = _mix(nt, "MIX", stripes, base, srgb((0.10, 0.09, 0.09)))
    elif kind.startswith("wood"):   # veinage des planches, fibres le long de Y (épave du convoi, convoy_wreck.py)
        grain = nt.nodes.new("ShaderNodeTexNoise")
        grain.inputs["Scale"].default_value = 1.0
        grain.inputs["Detail"].default_value = 6.0
        grain.inputs["Roughness"].default_value = 0.6
        stretch = nt.nodes.new("ShaderNodeMapping")
        stretch.inputs["Scale"].default_value = (38.0, 1.2, 38.0)
        nt.links.new(coord.outputs["Object"], stretch.inputs["Vector"])
        nt.links.new(stretch.outputs[0], grain.inputs["Vector"])
        col = _mix(nt, "MULTIPLY", 1.0, base, _range(nt, grain.outputs["Fac"], 0.3, 0.7, 0.68, 1.12))
    else:
        col = base
    # variation large de teinte
    n1 = nt.nodes.new("ShaderNodeTexNoise")
    n1.inputs["Scale"].default_value = 6.0
    n1.inputs["Detail"].default_value = 4.0
    nt.links.new(coord.outputs["Object"], n1.inputs["Vector"])
    var = _range(nt, n1.outputs["Fac"], 0.3, 0.7, 0.82, 1.14)
    col = _mix(nt, "MULTIPLY", 1.0, col, var)
    # taches de rouille
    if rust > 0:
        n2 = nt.nodes.new("ShaderNodeTexNoise")
        n2.inputs["Scale"].default_value = 3.0
        n2.inputs["Detail"].default_value = 8.0
        n2.inputs["Roughness"].default_value = 0.65
        nt.links.new(coord.outputs["Object"], n2.inputs["Vector"])
        mask = _range(nt, n2.outputs["Fac"], 0.50, 0.62, 0.0, rust)
        col = _mix(nt, "MIX", mask, col, srgb(RUST))
    # fines taches et piqûres (lisibles de près, adoucies de loin)
    n3 = nt.nodes.new("ShaderNodeTexNoise")
    n3.inputs["Scale"].default_value = 28.0
    n3.inputs["Detail"].default_value = 2.0
    nt.links.new(coord.outputs["Object"], n3.inputs["Vector"])
    col = _mix(nt, "MULTIPLY", 1.0, col, _range(nt, n3.outputs["Fac"], 0.35, 0.75, 0.86, 1.06))
    # usure claire sur les arêtes vives (nœud Biseau)
    if edge > 0:
        bev = nt.nodes.new("ShaderNodeBevel")
        bev.inputs["Radius"].default_value = 0.018
        bev.samples = 8
        dot = nt.nodes.new("ShaderNodeVectorMath")
        dot.operation = "DOT_PRODUCT"
        nt.links.new(bev.outputs["Normal"], dot.inputs[0])
        nt.links.new(geo.outputs["Normal"], dot.inputs[1])
        wear = _range(nt, dot.outputs["Value"], 0.985, 0.80, 0.0, min(1.0, 0.75 * edge))
        col = _mix(nt, "SCREEN", wear, col, srgb((0.42, 0.40, 0.37)))
    # salissure dans les creux (occlusion locale)
    ao = nt.nodes.new("ShaderNodeAmbientOcclusion")
    ao.only_local = True
    ao.samples = 12
    ao.inputs["Distance"].default_value = 0.14
    col = _mix(nt, "MULTIPLY", 1.0, col, _range(nt, ao.outputs["AO"], 0.0, 1.0, 0.38, 1.0))
    # lumière peinte : dessus un peu plus clair, dessous plus sombre
    sep = nt.nodes.new("ShaderNodeSeparateXYZ")
    nt.links.new(geo.outputs["Normal"], sep.inputs[0])
    col = _mix(nt, "MULTIPLY", 1.0, col, _range(nt, sep.outputs["Z"], -1.0, 1.0, 0.72, 1.16))
    _set(nt, emit.inputs["Color"], col)


def finish(B, rig, clips, out_path):
    """Assemble les pièces, cuit la texture, pose les matériaux finaux, rattache au squelette et exporte."""
    scene = bpy.context.scene
    bpy.ops.object.select_all(action="DESELECT")
    for ob in B.parts:
        ob.select_set(True)
    bpy.context.view_layer.objects.active = B.parts[0]
    bpy.ops.object.join()
    body = bpy.context.view_layer.objects.active
    body.name = "%s_%s" % (getattr(B, "prefix", "enm"), B.id)   # les boss (build_bosses.py) posent prefix = "bos"
    body.data.name = body.name
    # normales : lisses, arêtes vives au-delà de 40°
    body.data.shade_smooth()
    body.data.set_sharp_from_angle(angle=math.radians(40))
    tris = sum(len(p.vertices) - 2 for p in body.data.polygons)
    # UV + cuisson
    bpy.ops.object.mode_set(mode="EDIT")
    bpy.ops.mesh.select_all(action="SELECT")
    bpy.ops.uv.smart_project(angle_limit=math.radians(60), island_margin=0.004, scale_to_bounds=False)
    bpy.ops.object.mode_set(mode="OBJECT")
    tex_size = getattr(B, "tex", TEX)
    image = bpy.data.images.new("%s_peint" % B.id, tex_size, tex_size, alpha=False)
    for slot in body.material_slots:
        kind = slot.material.name[2:].split(".")[0]
        bake_material(slot.material, kind, image, B.glow_color)
    scene.render.engine = "CYCLES"
    scene.cycles.device = "CPU"
    scene.cycles.samples = getattr(B, "samples", 16)
    scene.render.bake.margin = 6
    bpy.ops.object.select_all(action="DESELECT")
    body.select_set(True)
    bpy.context.view_layer.objects.active = body
    bpy.ops.object.bake(type="EMIT", margin=6, use_clear=True)
    image.pack()
    # Boss et accessoires : cartes rugosité/métal et normale cuites sur les mêmes UV (pbr_bake.py, audit 2026-12-03)
    pbr_maps = None
    if getattr(B, "pbr", False):
        import pbr_bake
        kinds = [slot.material.name[2:].split(".")[0] for slot in body.material_slots]
        pbr_maps = pbr_bake.bake_maps(body, kinds, tex_size)
    # matériaux finaux : 0 = peint (texture), 1 = lueur (émissif)
    peint = bpy.data.materials.new("%s_peint" % B.id)
    peint.use_nodes = True
    bsdf = peint.node_tree.nodes["Principled BSDF"]
    tex = peint.node_tree.nodes.new("ShaderNodeTexImage")
    tex.image = image
    peint.node_tree.links.new(tex.outputs["Color"], bsdf.inputs["Base Color"])
    bsdf.inputs["Metallic"].default_value = 0.25
    bsdf.inputs["Roughness"].default_value = 0.72
    if pbr_maps is not None:
        pbr_bake.wire_material(peint, *pbr_maps)
    lueur = bpy.data.materials.new("%s_lueur" % B.id)
    lueur.use_nodes = True
    lb = lueur.node_tree.nodes["Principled BSDF"]
    lb.inputs["Base Color"].default_value = srgb(B.glow_color)
    lb.inputs["Emission Color"].default_value = srgb(B.glow_color)
    lb.inputs["Emission Strength"].default_value = getattr(B, "glow_strength", 3.0)
    remap = [1 if s.material.name.startswith("k_glow") else 0 for s in body.material_slots]
    # materials.clear() remet l'indice de toutes les faces à 0 (bpy 5.x) : on note les indices voulus avant de vider,
    # on les repose après. Sans cela le matériau « lueur » n'a aucune face et l'export glTF le supprime.
    wanted = [remap[p.material_index] for p in body.data.polygons]
    body.data.materials.clear()
    body.data.materials.append(peint)
    if 1 in remap:
        body.data.materials.append(lueur)
    for p, index in zip(body.data.polygons, wanted):
        p.material_index = index
    # squelette
    body.parent = rig
    mod = body.modifiers.new("Armature", "ARMATURE")
    mod.object = rig
    add_clips(rig, clips)
    dims = body.dimensions
    print("STATS %s tris=%d taille x=%.2f y=%.2f z=%.2f os=%d" % (B.id, tris, dims.x, dims.y, dims.z,
                                                                  len(rig.data.bones)))
    if tris > getattr(B, "max_tris", MAX_TRIS):
        print("ATTENTION budget dépassé :", tris, ">", getattr(B, "max_tris", MAX_TRIS))
    bpy.ops.object.select_all(action="DESELECT")
    body.select_set(True)
    rig.select_set(True)
    bpy.ops.export_scene.gltf(
        filepath=out_path, export_format="GLB", use_selection=True, export_image_format="WEBP",
        export_image_quality=90, export_animations=True, export_animation_mode="NLA_TRACKS",
        export_force_sampling=True, export_optimize_animation_size=True, export_skins=True, export_yup=True,
        export_tangents=False, export_apply=False, export_materials="EXPORT",
    )
    if "--blend" in sys.argv:
        bpy.ops.wm.save_as_mainfile(filepath=out_path.replace(".glb", ".blend"))
    print("OK", out_path)


# --- Faucheur : squelette mécanique voûté, bras-faux, haillons rouges, yeux rouges -------------------------------------

def build_faucheur():
    B = Builder("faucheur", (1.0, 0.16, 0.10))
    # bassin, ceinture, haillons
    box(B, (0.34, 0.22, 0.16), (0, 0.02, 0.95), "iron", "hips", bevel=0.03)
    cyl(B, 0.21, 0.07, (0, 0.01, 1.03), "leather", "hips", sides=10, scale=(1, 0.72, 1))
    box(B, (0.09, 0.03, 0.08), (0.0, -0.145, 1.03), "bronze", "hips", bevel=0.01)
    cyl(B, 0.05, 0.09, (0.19, -0.08, 0.93), "bronze", "hips", sides=8)
    rag(B, 0.34, 0.50, (0, -0.15, 1.02), "cloth_red", "rag_F", rot=(8, 0, 0), teeth=4, seed=1)
    rag(B, 0.40, 0.56, (0, 0.16, 1.02), "cloth_red", "rag_B", rot=(-10, 0, 180), teeth=5, seed=2)
    for s in (1, -1):
        rag(B, 0.22, 0.38, (0.19 * s, 0.0, 1.0), "leather", "hips", rot=(0, 10 * s, 90 * s), teeth=3, seed=3, curl=0.03)
    # colonne et cage thoracique, voûtée vers l'avant
    for i, (y, z) in enumerate(((0.05, 1.10), (0.03, 1.19))):
        box(B, (0.10, 0.09, 0.07), (0, y, z), "iron_dark", "hips" if i == 0 else "chest", bevel=0.015)
    cyl(B, 0.20, 0.36, (0, -0.10, 1.40), "iron", "chest", rot=(28, 0, 0), sides=10, scale=(1.15, 0.9, 1), bevel=0.03)
    for z, rr in ((1.30, 0.20), (1.42, 0.22)):
        torus(B, rr, 0.025, (0, -0.07 - (z - 1.3) * 0.5, z), "iron_dark", "chest", rot=(28, 0, 0), U=14, V=4,
              scale=(1.15, 0.9, 1))
    box(B, (0.66, 0.24, 0.13), (0, -0.10, 1.58), "iron", "chest", rot=(22, 0, 0), bevel=0.03)
    # épaulières pointues
    def pauldron(s):
        big = 1.25 if s < 0 else 1.0
        box(B, (0.26 * big, 0.30 * big, 0.10), (0.34 * s, -0.10, 1.64), "iron", "chest", rot=(18, -22 * s, 0),
            bevel=0.02, taper=(0.6, 0.85))
        cyl(B, 0.055 * big, 0.26 * big, (0.42 * s, -0.06, 1.78), "iron_dark", "chest", rot=(-12, 26 * s, 0), r2=0.0,
            sides=6)
        rivets(B, [(0.30 * s, -0.20, 1.66), (0.40 * s, -0.04, 1.68)], (0.2 * s, -0.2, 1), "bronze", "chest", r=0.02)
    mirror(pauldron)
    # écharpe rouge en haillons sur les épaules, cape dans le dos
    rag(B, 0.30, 0.36, (0.16, -0.22, 1.60), "cloth_red", "chest", rot=(18, 0, -8), teeth=3, seed=4)
    rag(B, 0.26, 0.30, (-0.17, -0.23, 1.60), "cloth_red", "chest", rot=(16, 0, 10), teeth=3, seed=5)
    rag(B, 0.52, 0.62, (0, 0.10, 1.62), "cloth_red", "cape", rot=(-14, 0, 180), teeth=5, seed=6, curl=0.10)
    # piques du dos
    for i, (y, z, a) in enumerate(((0.12, 1.66, -42), (0.18, 1.50, -55), (0.20, 1.34, -65))):
        cyl(B, 0.05, 0.30 - i * 0.05, (0, y + 0.08, z + 0.08), "iron_dark", "chest", rot=(a, 0, 0), r2=0.0, sides=6)
    # tête : crâne de fer allongé, mâchoire, crête pointue, treuil à câble, yeux rouges
    cyl(B, 0.05, 0.16, (0, -0.24, 1.64), "iron_dark", "head", rot=(60, 0, 0), sides=6)
    box(B, (0.22, 0.30, 0.20), (0, -0.38, 1.72), "iron", "head", rot=(12, 0, 0), bevel=0.045, taper=(0.85, 0.8))
    box(B, (0.16, 0.14, 0.07), (0, -0.44, 1.60), "iron_dark", "head", rot=(20, 0, 0), bevel=0.02)
    for s in (1, -1):
        cyl(B, 0.022, 0.05, (0.05 * s, -0.50, 1.61), "steel", "head", rot=(180, 0, 0), r2=0.0, sides=5)
    cyl(B, 0.14, 0.42, (0, -0.24, 1.90), "iron", "head", rot=(-62, 0, 0), r2=0.0, sides=6, scale=(0.9, 1.25, 1))
    cyl(B, 0.10, 0.28, (0, -0.22, 1.83), "bronze", "head", rot=(0, 90, 0), sides=10)
    cyl(B, 0.085, 0.20, (0, -0.22, 1.83), "iron_dark", "head", rot=(0, 90, 0), sides=10)
    tube(B, [(0.06, -0.20, 1.92), (0.16, -0.14, 1.96), (0.24, -0.10, 1.86), (0.26, -0.12, 1.74)], 0.012, "iron_dark",
         "head", res=4)
    torus(B, 0.035, 0.010, (0.26, -0.12, 1.71), "steel", "head", rot=(90, 0, 0), U=8, V=4, arc=0.7)
    for s in (1, -1):
        box(B, (0.07, 0.03, 0.025), (0.055 * s, -0.525, 1.75), "glow", "head", rot=(14, 0, -18 * s), bevel=0.0)
    # bras-faux (côté droit du modèle, -X) : épaule, bras mécanique à pistons, avant-bras blindé, grande lame
    sh, el, wr = Vector((-0.38, -0.10, 1.54)), Vector((-0.52, -0.30, 1.22)), Vector((-0.58, -0.62, 1.06))
    between(B, sh, el, 0.07, "iron_dark", "arm_R", sides=8)
    for off in (0.06, -0.06):
        between(B, sh + Vector((off, 0.03, -0.04)), el + Vector((off, 0.03, 0.04)), 0.022, "bronze", "arm_R", sides=6)
    cyl(B, 0.085, 0.16, tuple(el), "bronze", "forearm_R", rot=(0, 90, 0), sides=10)
    plate_between(B, el + Vector((0, 0, 0.02)), wr, 0.22, 0.20, "iron", "forearm_R", taper=1.2, bevel=0.03)
    plate_between(B, el + Vector((0, 0.05, 0.12)), wr + Vector((0, 0.02, 0.12)), 0.16, 0.06, "iron_dark", "forearm_R",
                  taper=1.1)
    for k in (0.35, 0.65):
        p = el.lerp(wr, k)
        box(B, (0.025, 0.08, 0.02), (p.x - 0.115, p.y, p.z + 0.02), "glow", "forearm_R", rot=(-28, 0, 0), bevel=0.0)
    rivets(B, [el.lerp(wr, 0.2) + Vector((0, 0, 0.11)), el.lerp(wr, 0.8) + Vector((0, 0, 0.11))], (0, 0, 1), "bronze",
           "forearm_R")
    cyl(B, 0.10, 0.10, tuple(wr), "bronze", "forearm_R", rot=(62, 0, 0), sides=10)
    blade = [(-0.04, 0.04), (-0.10, -0.22), (-0.10, -0.48), (-0.04, -0.68), (0.08, -0.84), (0.30, -0.93),
             (0.16, -0.76), (0.10, -0.56), (0.10, -0.34), (0.12, -0.12), (0.08, 0.04)]
    m = Matrix(((0, 0, -1, wr.x - 0.02), (-1, 0, 0, wr.y - 0.02), (0, 1, 0, wr.z - 0.02), (0, 0, 0, 1)))
    prism(B, blade, 0.05, "steel", "forearm_R", m, bevel=0.008, edge_thin=[5, 6, 7, 8, 9])
    # bras gauche (+X) : bras squelettique, griffe à trois doigts
    sh, el, wr = Vector((0.36, -0.08, 1.52)), Vector((0.46, -0.16, 1.16)), Vector((0.54, -0.28, 0.88))
    between(B, sh, el, 0.042, "iron_dark", "arm_L")
    cyl(B, 0.05, 0.08, tuple(el), "bronze", "forearm_L", rot=(0, 90, 0), sides=8)
    between(B, el, wr, 0.036, "iron_dark", "forearm_L")
    cyl(B, 0.05, 0.07, tuple(wr + Vector((0, 0.02, 0.06))), "bronze", "forearm_L", rot=(20, 0, 0), sides=8)
    box(B, (0.10, 0.07, 0.08), tuple(wr + Vector((0, -0.01, -0.02))), "iron_dark", "forearm_L", bevel=0.015)
    for k in (-1, 0, 1):
        cyl(B, 0.018, 0.17, tuple(wr + Vector((0.035 * k, -0.06, -0.12))), "steel", "forearm_L",
            rot=(150, 0, 12 * k), r2=0.0, sides=5)

    # jambes : cuisse blindée, genou de bronze, tibia bandé, pied griffu
    def leg(s):
        hip, knee, ank = Vector((0.15 * s, 0.0, 0.92)), Vector((0.21 * s, -0.12, 0.52)), Vector((0.21 * s, 0.02, 0.11))
        th, sn = "thigh_" + ("L" if s > 0 else "R"), "shin_" + ("L" if s > 0 else "R")
        between(B, hip, knee, 0.05, "iron_dark", th)
        plate_between(B, hip + Vector((0, -0.06, -0.04)), knee + Vector((0, -0.05, 0.06)), 0.13, 0.05, "iron", th)
        cyl(B, 0.065, 0.12, tuple(knee), "bronze", sn, rot=(0, 90, 0), sides=8)
        between(B, knee, ank, 0.045, "iron_dark", sn)
        plate_between(B, knee + Vector((0, -0.06, -0.04)), ank + Vector((0, -0.05, 0.10)), 0.11, 0.05, "iron", sn)
        cyl(B, 0.06, 0.06, tuple(knee.lerp(ank, 0.55)), "cloth_tan", sn, rot=(-18, 0, 0), sides=8)
        box(B, (0.13, 0.22, 0.07), (ank.x, ank.y - 0.06, 0.04), "iron", sn, bevel=0.02, taper=(0.9, 0.7))
        for k in (-1, 0, 1):
            cyl(B, 0.022, 0.12, (ank.x + 0.04 * k, ank.y - 0.21, 0.03), "iron_dark", sn, rot=(95, 0, 0), r2=0.0, sides=5)
        cyl(B, 0.02, 0.08, (ank.x, ank.y + 0.08, 0.03), "iron_dark", sn, rot=(-100, 0, 0), r2=0.0, sides=5)
    mirror(leg)

    rig = make_rig([
        ("root", (0, 0, 0), None), ("hips", (0, 0.02, 0.95), "root"), ("chest", (0, 0.02, 1.16), "hips"),
        ("head", (0, -0.24, 1.62), "chest"), ("cape", (0, 0.10, 1.62), "chest"),
        ("arm_R", (-0.38, -0.10, 1.54), "chest"), ("forearm_R", (-0.52, -0.30, 1.22), "arm_R"),
        ("arm_L", (0.36, -0.08, 1.52), "chest"), ("forearm_L", (0.46, -0.16, 1.16), "arm_L"),
        ("thigh_L", (0.15, 0, 0.92), "hips"), ("shin_L", (0.21, -0.12, 0.52), "thigh_L"),
        ("thigh_R", (-0.15, 0, 0.92), "hips"), ("shin_R", (-0.21, -0.12, 0.52), "thigh_R"),
        ("rag_F", (0, -0.15, 1.02), "hips"), ("rag_B", (0, 0.16, 1.02), "hips"),
    ])

    def P(**k):
        out = {}
        for key, v in k.items():
            out[key.replace("__", "@")] = v
        return out

    idle_a = P(chest=(0, 0, 0), head=(0, 0, 0), arm_R=(0, 0, 0), arm_L=(0, 0, 0))
    idle_b = P(chest=(-3, 0, 0), head=(-5, 4, 0), arm_R=(-4, 0, 0), arm_L=(-6, 0, 4), hips__loc=(0, 0, 0.015),
               cape=(-5, 0, 0), rag_F=(4, 0, 0), rag_B=(-4, 0, 0), forearm_L=(-6, 0, 0))

    def run(ph):   # ph = +1 : jambe gauche devant
        return P(hips=(10, 6 * ph, 0), chest=(6, -8 * ph, 0), head=(-12, 6 * ph, 0),
                 thigh_L=(-34 * ph, 0, 0), shin_L=(18 if ph > 0 else 48, 0, 0),
                 thigh_R=(34 * ph, 0, 0), shin_R=(48 if ph > 0 else 18, 0, 0),
                 arm_L=(30 * ph, 0, 6), forearm_L=(-20, 0, 0), arm_R=(-12 * ph - 8, 0, -4), forearm_R=(-8, 0, 0),
                 rag_F=(28, 0, 0), rag_B=(-30, 0, 0), cape=(-28, 0, 0), hips__loc=(0, 0, -0.03))

    def run_up(ph):
        p = run(ph)
        p.update(P(hips__loc=(0, 0, 0.05), thigh_L=(-8 * ph, 0, 0), thigh_R=(8 * ph, 0, 0),
                   shin_L=(50 if ph > 0 else 30, 0, 0), shin_R=(30 if ph > 0 else 50, 0, 0)))
        return p

    windup = P(hips=(-6, -12, 0), chest=(-22, -20, 0), head=(-14, 18, 0), hips__loc=(0, -0.10, -0.12),
               arm_R=(-150, 0, -26), forearm_R=(-52, 0, 0), arm_L=(-58, 0, 18), forearm_L=(-30, 0, 0),
               thigh_L=(-36, 0, 0), shin_L=(54, 0, 0), thigh_R=(-10, 0, 0), shin_R=(44, 0, 0),
               cape=(-18, 0, 0), rag_F=(10, 0, 0), rag_B=(-12, 0, 0))
    windup_hold = dict(windup)
    windup_hold.update(P(arm_R=(-158, 0, -30), chest=(-25, -22, 0), hips__loc=(0, -0.12, -0.13)))
    strike = P(hips=(16, 14, 0), chest=(34, 16, 0), head=(-26, -8, 0), hips__loc=(0, 0.22, -0.10),
               arm_R=(-38, 0, -8), forearm_R=(12, 0, 0), arm_L=(30, 0, 14), forearm_L=(-10, 0, 0),
               thigh_L=(-50, 0, 0), shin_L=(40, 0, 0), thigh_R=(30, 0, 0), shin_R=(34, 0, 0),
               cape=(-36, 0, 0), rag_F=(30, 0, 0), rag_B=(-36, 0, 0))
    follow = dict(strike)
    follow.update(P(arm_R=(-22, 0, -4), chest=(30, 18, 0), forearm_R=(22, 0, 0)))
    hit = P(chest=(-18, 8, 0), head=(-22, -10, 0), hips__loc=(0, -0.07, 0), arm_R=(12, 0, -10), arm_L=(18, 0, 16),
            hips=(-6, 0, 0), cape=(12, 0, 0))
    kneel = P(hips=(8, 0, 0), chest=(-16, 0, 0), head=(-26, 0, 0), hips__loc=(0, 0.02, -0.40),
              thigh_L=(-62, 0, 0), shin_L=(122, 0, 0), thigh_R=(-56, 0, 0), shin_R=(118, 0, 0),
              arm_R=(-10, 0, -10), arm_L=(10, 0, 10))
    slump = dict(kneel)
    slump.update(P(hips=(22, 0, 0), chest=(48, 10, 6), head=(34, 0, 0), arm_R=(-30, 0, -6), forearm_R=(20, 0, 0),
                   arm_L=(-10, 0, 20), forearm_L=(10, 0, 0), hips__loc=(0, 0.06, -0.48), cape=(-70, 0, 0),
                   rag_B=(-60, 0, 0), rag_F=(-20, 0, 0)))
    clips = {
        "idle": (1.6, [(0.0, idle_a), (0.5, idle_b), (1.0, idle_a)]),
        "move": (0.62, [(0.0, run(1)), (0.25, run_up(1)), (0.5, run(-1)), (0.75, run_up(-1)), (1.0, run(1))]),
        "attack_windup": (0.55, [(0.0, idle_a), (0.65, windup), (1.0, windup_hold)]),
        "attack": (0.9, [(0.0, windup_hold), (0.16, strike), (0.40, follow), (1.0, idle_a)]),
        "hit": (0.32, [(0.0, idle_a), (0.28, hit), (1.0, idle_a)]),
        "death": (1.0, [(0.0, idle_a), (0.22, hit), (0.60, kneel), (1.0, slump)]),
    }
    return B, rig, clips


# --- Tireur : cuve ronde rivetée cerclée de bronze, bouche béante à slime vert acide, 4 pattes trapues ----------------

def build_tireur():
    B = Builder("tireur", (0.62, 1.0, 0.14))
    c = Vector((0, 0.04, 0.86))
    sphere(B, 0.58, tuple(c), "iron_dark", "body", scale=(1.0, 1.06, 0.92), u=20, v=12,
           cut=lambda p: p.y < -0.3 and math.hypot(p.x, p.z - 0.86) < 0.31)
    # cerclages : un horizontal (interrompu par la bouche), deux méridiens
    torus(B, 0.585, 0.032, tuple(c), "bronze", "body", rot=(0, 0, 310), U=22, V=4, scale=(1.0, 1.06, 1), flat=0.6,
          arc=0.78)
    for a in (-38, 38):
        torus(B, 0.555, 0.032, tuple(c), "bronze", "body", rot=(90, 0, 90 + a), U=22, V=4, scale=(1, 0.95, 1),
              flat=0.6)
    for i in range(12):
        a = 2 * math.pi * (i + 0.5) / 12
        if abs(math.sin(a) + 1) < 0.35:
            continue   # pas de rivet dans la bouche
        p = c + Vector((math.cos(a) * 0.6, math.sin(a) * 0.63, 0.0))
        rivets(B, [tuple(p)], (math.cos(a), math.sin(a), 0), "bronze", "body", r=0.026)
    # bouche : gros rebord rouillé, dents, gorge sombre, cœur de slime et coulures (lueur verte)
    mc = Vector((0, -0.52, 0.86))
    torus(B, 0.32, 0.085, tuple(mc), "iron", "lip", rot=(90, 0, 0), U=18, V=6, scale=(1, 1, 1))
    cyl(B, 0.31, 0.14, tuple(mc + Vector((0, 0.13, 0))), "slime", "body", rot=(90, 0, 0), sides=14, bevel=0.0)
    for i in range(8):
        a = 2 * math.pi * i / 8 + 0.2
        d = Vector((math.cos(a), 0, math.sin(a)))
        between(B, mc + d * 0.30 + Vector((0, -0.02, 0)), mc + d * 0.21 + Vector((0, 0.0, 0)), 0.035, "iron", "lip",
                sides=4, r2=0.0, flat=(1.0, 0.5))
    sphere(B, 0.25, tuple(mc + Vector((0, 0.06, 0))), "glow", "body", scale=(1, 0.24, 1), u=12, v=7)
    for x, ln in ((-0.08, 0.15), (0.10, 0.10)):
        sphere(B, 0.025, (x, -0.58, 0.57 - ln / 2), "glow", "lip", scale=(1, 1, ln / 0.05), u=6, v=5)
    # dessus : trappe, tige, volant de vanne ; manomètre ; réservoir latéral et tuyaux ; fanion
    cyl(B, 0.17, 0.12, (0, 0.12, 1.39), "bronze", "body", sides=12)
    cyl(B, 0.13, 0.05, (0, 0.12, 1.47), "iron", "body", sides=12)
    cyl(B, 0.025, 0.14, (0, 0.12, 1.55), "iron_dark", "body", sides=6)
    torus(B, 0.12, 0.018, (0, 0.12, 1.61), "bronze", "valve", U=14, V=4)
    for a in (0, 60, 120):
        box(B, (0.22, 0.02, 0.02), (0, 0.12, 1.61), "bronze", "valve", rot=(0, 0, a), bevel=0.0)
    cyl(B, 0.085, 0.05, (0.24, -0.16, 1.36), "bronze", "body", rot=(-42, 0, -20), sides=12)
    cyl(B, 0.07, 0.02, (0.255, -0.18, 1.38), "gauge", "body", rot=(-42, 0, -20), sides=12, bevel=0.0)
    box(B, (0.012, 0.055, 0.006), (0.265, -0.19, 1.395), "cloth_red", "body", rot=(-42, 0, -60), bevel=0.0)
    cyl(B, 0.11, 0.36, (0.55, 0.26, 1.06), "bronze", "body", sides=10)
    cyl(B, 0.12, 0.04, (0.55, 0.26, 1.25), "iron", "body", sides=10)
    cyl(B, 0.12, 0.04, (0.55, 0.26, 0.88), "iron", "body", sides=10)
    tube(B, [(0.55, 0.26, 1.27), (0.50, 0.22, 1.46), (0.30, 0.16, 1.52), (0.14, 0.12, 1.45)], 0.045, "iron_dark", "body")
    tube(B, [(-0.45, 0.36, 1.18), (-0.62, 0.20, 1.20), (-0.60, -0.10, 1.05), (-0.48, -0.22, 0.98)], 0.04, "iron_dark",
         "body")
    rag(B, 0.20, 0.34, (0.58, -0.10, 1.10), "cloth_tan", "body", rot=(0, 0, 90), teeth=3, seed=7, curl=0.04)
    # pattes trapues aux quatre coins
    def leg(sx, sy, bone):
        hip = Vector((0.40 * sx, 0.30 * sy, 0.44))
        foot = Vector((0.55 * sx, 0.42 * sy, 0.05))
        box(B, (0.20, 0.22, 0.20), tuple(hip), "iron", bone, rot=(0, -18 * sx, 0), bevel=0.03)
        knee = hip.lerp(foot, 0.5)
        cyl(B, 0.08, 0.22, tuple(knee), "bronze", bone, rot=(0, 90, 0), sides=8)
        plate_between(B, knee, foot + Vector((0, 0, 0.06)), 0.17, 0.19, "iron", bone, taper=0.85, bevel=0.025)
        box(B, (0.24, 0.28, 0.09), (foot.x, foot.y - 0.03, 0.045), "iron_dark", bone, bevel=0.025)
        for k in (-1, 0, 1):
            box(B, (0.065, 0.08, 0.07), (foot.x + 0.075 * k, foot.y - 0.19, 0.035), "iron", bone, bevel=0.015)
    for sx in (1, -1):
        for sy in (1, -1):
            leg(sx, sy, "leg_%s%s" % ("F" if sy < 0 else "B", "L" if sx > 0 else "R"))

    rig = make_rig([
        ("root", (0, 0, 0), None), ("body", (0, 0.04, 0.50), "root"), ("lip", (0, -0.52, 0.86), "body"),
        ("valve", (0, 0.12, 1.58), "body"),
        ("leg_FL", (0.40, -0.30, 0.50), "body"), ("leg_FR", (-0.40, -0.30, 0.50), "body"),
        ("leg_BL", (0.40, 0.30, 0.50), "body"), ("leg_BR", (-0.40, 0.30, 0.50), "body"),
    ])
    rest = {}
    idle_b = {"body@loc": (0, 0, 0.025), "body": (-2, 0, 0), "lip@scale": 1.05, "valve": (0, 25, 0)}

    def trot(ph):
        return {"body@loc": (0, 0, 0.0), "body": (4, 0, 5 * ph), "leg_FL": (-26 * ph, 0, 0), "leg_BR": (-26 * ph, 0, 0),
                "leg_FR": (26 * ph, 0, 0), "leg_BL": (26 * ph, 0, 0), "valve": (0, 30 * ph, 0)}

    def trot_up(ph):
        return {"body@loc": (0, 0, 0.06), "body": (4, 0, 0), "leg_FL": (0, 0, 0), "leg_BR": (0, 0, 0),
                "leg_FR": (0, 0, 0), "leg_BL": (0, 0, 0), "valve": (0, 30 * ph, 0)}
    windup = {"body": (-20, 0, 0), "body@loc": (0, -0.08, 0.10), "lip@scale": 1.30, "valve": (0, 200, 0),
              "body@scale": (1.06, 1.06, 1.0), "leg_FL": (-22, 0, 0), "leg_FR": (-22, 0, 0), "leg_BL": (-10, 0, 0),
              "leg_BR": (-10, 0, 0)}
    windup_hold = dict(windup)
    windup_hold.update({"lip@scale": 1.38, "body": (-23, 0, 0), "valve": (0, 330, 0)})
    spit = {"body": (16, 0, 0), "body@loc": (0, 0.12, 0.0), "lip@scale": 0.82, "body@scale": (0.94, 0.94, 1.08),
            "leg_FL": (16, 0, 0), "leg_FR": (16, 0, 0), "leg_BL": (12, 0, 0), "leg_BR": (12, 0, 0),
            "valve": (0, 360, 0)}
    hit = {"body": (-12, 0, 8), "body@loc": (0, -0.06, 0.02), "lip@scale": 0.88, "body@scale": (1.04, 1.04, 0.96)}
    bloat = {"body": (-10, 0, -6), "body@loc": (0, 0, 0.08), "lip@scale": 1.35, "body@scale": 1.10}
    slump = {"body": (14, 0, 22), "body@loc": (0, 0.04, -0.30), "lip@scale": 0.78, "body@scale": (1.05, 0.92, 1.0),
             "leg_FL": (-30, 0, 50), "leg_FR": (-30, 0, -50), "leg_BL": (30, 0, 50), "leg_BR": (30, 0, -50)}
    clips = {
        "idle": (1.8, [(0.0, rest), (0.5, idle_b), (1.0, rest)]),
        "move": (0.56, [(0.0, trot(1)), (0.25, trot_up(1)), (0.5, trot(-1)), (0.75, trot_up(-1)), (1.0, trot(1))]),
        "attack_windup": (0.6, [(0.0, rest), (0.7, windup), (1.0, windup_hold)]),
        "attack": (0.55, [(0.0, windup_hold), (0.14, spit), (0.45, {"lip@scale": 1.1, "body": (6, 0, 0)}),
                          (1.0, rest)]),
        "hit": (0.30, [(0.0, rest), (0.3, hit), (1.0, rest)]),
        "death": (1.1, [(0.0, rest), (0.3, bloat), (0.65, dict(slump, **{"body@loc": (0, 0.02, -0.24)})),
                        (1.0, slump)]),
    }
    return B, rig, clips


# --- Tank : golem de fer à blocs, énorme bouclier-porte riveté avec presse ---------------------------------------------

def build_tank():
    B = Builder("tank", (1.0, 0.18, 0.10))
    # bassin, ceinture, pagne
    box(B, (0.74, 0.52, 0.30), (0, 0.05, 0.95), "iron", "hips", bevel=0.04)
    box(B, (0.82, 0.58, 0.10), (0, 0.05, 1.10), "iron_dark", "hips", bevel=0.02)
    torus(B, 0.05, 0.014, (0.12, -0.25, 1.03), "bronze", "hips", rot=(90, 0, 0), U=10, V=4)
    rag(B, 0.44, 0.48, (-0.10, -0.25, 1.06), "cloth_red", "rag", rot=(6, 0, 0), teeth=4, seed=8)
    cyl(B, 0.15, 0.62, (0, 0.04, 1.20), "bronze", "torso", rot=(0, 90, 0), sides=12)
    # torse : gros bloc, plastron riveté, dos
    box(B, (1.05, 0.74, 0.70), (0, 0.06, 1.55), "iron", "torso", bevel=0.05, taper=(1.08, 1.0))
    box(B, (0.78, 0.12, 0.48), (0, -0.34, 1.56), "iron_dark", "torso", bevel=0.03)
    rivets(B, [(x, -0.405, z) for x in (-0.32, 0.32) for z in (1.38, 1.74)], (0, -1, 0), "bronze", "torso", r=0.03)
    box(B, (0.70, 0.18, 0.44), (0, 0.46, 1.58), "iron_dark", "torso", bevel=0.03)
    for x in (-0.18, 0.18):
        cyl(B, 0.07, 0.30, (x, 0.50, 1.86), "iron", "torso", sides=8)
    # tête enfoncée entre les épaules, visière rouge
    box(B, (0.36, 0.34, 0.30), (0, -0.10, 1.98), "iron", "head", bevel=0.04)
    box(B, (0.40, 0.10, 0.08), (0, -0.25, 2.07), "iron_dark", "head", bevel=0.02)
    box(B, (0.24, 0.03, 0.045), (0, -0.275, 1.98), "glow", "head", bevel=0.0)
    box(B, (0.30, 0.10, 0.10), (0, -0.24, 1.88), "iron_dark", "head", bevel=0.02)
    # épaulières
    def pauldron(s):
        bone = "arm_L" if s > 0 else "arm_R"
        box(B, (0.52, 0.60, 0.40), (0.80 * s, 0.04, 1.80), "iron", bone, rot=(0, -10 * s, 0), bevel=0.05)
        box(B, (0.56, 0.64, 0.08), (0.82 * s, 0.04, 1.62), "iron_dark", bone, rot=(0, -10 * s, 0), bevel=0.02)
        rivets(B, [(0.80 * s + dx, 0.04 + dy, 2.01) for dx in (-0.16, 0.16) for dy in (-0.2, 0.2)], (0, 0, 1),
               "bronze", bone, r=0.03)
        box(B, (0.34, 0.36, 0.42), (0.80 * s, 0.05, 1.38), "iron", bone, bevel=0.04)
    mirror(pauldron)
    # bras droit (-X) : coude de bronze, avant-bras massif, poing en blocs
    cyl(B, 0.13, 0.30, (-0.82, 0.04, 1.14), "bronze", "forearm_R", rot=(0, 90, 0), sides=10)
    box(B, (0.42, 0.44, 0.44), (-0.84, -0.02, 0.88), "iron", "forearm_R", bevel=0.045)
    box(B, (0.40, 0.38, 0.28), (-0.85, -0.06, 0.56), "iron_dark", "forearm_R", bevel=0.04)
    for k in (-1, 0, 1):
        box(B, (0.11, 0.14, 0.12), (-0.85 + 0.12 * k, -0.26, 0.50), "iron", "forearm_R", bevel=0.02)
    rivets(B, [(-1.055, -0.02, 0.98), (-1.055, -0.02, 0.78)], (-1, 0, 0), "bronze", "forearm_R", r=0.03)
    # bouclier-porte (+X devant) : porte chanfreinée, cadre, rivets, presse à vis, barre à bandes de danger
    sc = Vector((0.30, -0.66, 1.0))
    w, h = 1.20, 1.76
    ch = 0.16
    door = [(-w / 2 + ch, -h / 2), (w / 2 - ch, -h / 2), (w / 2, -h / 2 + ch), (w / 2, h / 2 - ch), (w / 2 - ch, h / 2),
            (-w / 2 + ch, h / 2), (-w / 2, h / 2 - ch), (-w / 2, -h / 2 + ch)]
    face = Matrix.Translation(sc) @ mtx(rot=(90, 0, 0))
    prism(B, door, 0.12, "iron", "shield", face, bevel=0.02)
    inner = [(x * 0.84, y * 0.88) for x, y in door]
    prism(B, inner, 0.04, "iron", "shield", Matrix.Translation(sc + Vector((0, -0.07, 0))) @ mtx(rot=(90, 0, 0)),
          bevel=0.012)
    for x in (-w / 2 + 0.06, w / 2 - 0.06):
        box(B, (0.10, 0.06, h - 0.34), (sc.x + x, sc.y - 0.08, sc.z), "iron_dark", "shield", bevel=0.015)
    for z in (-h / 2 + 0.06, h / 2 - 0.06):
        box(B, (w - 0.34, 0.06, 0.10), (sc.x, sc.y - 0.08, sc.z + z), "iron_dark", "shield", bevel=0.015)
    pts = [(sc.x + x, sc.y - 0.11, sc.z + z) for x in (-0.58, 0.58) for z in (-0.6, -0.2, 0.2, 0.6)]
    pts += [(sc.x + x, sc.y - 0.11, sc.z + z) for x in (-0.25, 0.25) for z in (-0.84, 0.84)]
    rivets(B, pts, (0, -1, 0), "bronze", "shield", r=0.032)
    px = sc.x + 0.20
    box(B, (0.30, 0.10, 0.12), (px, sc.y - 0.12, sc.z + 0.80), "iron_dark", "shield", bevel=0.02)
    for i in range(5):
        cyl(B, 0.075, 0.035, (px, sc.y - 0.17, sc.z + 0.70 - i * 0.06), "bronze", "shield", sides=10, bevel=0.006)
    cyl(B, 0.05, 0.36, (px, sc.y - 0.17, sc.z + 0.58), "iron_dark", "shield", sides=8)
    box(B, (0.62, 0.09, 0.16), (sc.x + 0.05, sc.y - 0.15, sc.z + 0.36), "hazard", "shield", bevel=0.02)
    rivets(B, [(sc.x - 0.22, sc.y - 0.20, sc.z + 0.36), (sc.x + 0.32, sc.y - 0.20, sc.z + 0.36)], (0, -1, 0),
           "bronze", "shield", r=0.03)
    box(B, (0.46, 0.10, 0.16), (sc.x + 0.02, sc.y - 0.12, sc.z - 0.66), "iron_dark", "shield", bevel=0.02)
    # main gauche derrière le bouclier
    box(B, (0.30, 0.30, 0.42), (0.62, -0.42, 1.10), "iron_dark", "shield", bevel=0.03)
    # jambes en blocs
    def leg(s):
        th, sn = ("thigh_L", "shin_L") if s > 0 else ("thigh_R", "shin_R")
        box(B, (0.38, 0.40, 0.42), (0.36 * s, 0.06, 0.70), "iron", th, bevel=0.04)
        cyl(B, 0.12, 0.34, (0.37 * s, 0.03, 0.47), "bronze", sn, rot=(0, 90, 0), sides=10)
        box(B, (0.40, 0.44, 0.34), (0.38 * s, 0.02, 0.30), "iron", sn, bevel=0.04)
        box(B, (0.48, 0.62, 0.15), (0.38 * s, -0.06, 0.075), "iron_dark", sn, bevel=0.03)
        for k in (-1, 0, 1):
            box(B, (0.13, 0.12, 0.11), (0.38 * s + 0.15 * k, -0.40, 0.055), "iron", sn, bevel=0.02)
        rivets(B, [(0.38 * s, -0.20, 0.36)], (0, -1, 0), "bronze", sn, r=0.03)
    mirror(leg)

    rig = make_rig([
        ("root", (0, 0, 0), None), ("hips", (0, 0.05, 0.95), "root"), ("torso", (0, 0.05, 1.15), "hips"),
        ("head", (0, -0.06, 1.84), "torso"), ("arm_R", (-0.80, 0.05, 1.70), "torso"),
        ("forearm_R", (-0.82, 0.04, 1.14), "arm_R"), ("arm_L", (0.80, 0.05, 1.70), "torso"),
        ("shield", (0.40, -0.50, 1.10), "torso"),
        ("thigh_L", (0.36, 0.06, 0.92), "hips"), ("shin_L", (0.37, 0.03, 0.47), "thigh_L"),
        ("thigh_R", (-0.36, 0.06, 0.92), "hips"), ("shin_R", (-0.37, 0.03, 0.47), "thigh_R"),
        ("rag", (0, -0.25, 1.06), "hips"),
    ])
    rest = {}
    idle_b = {"torso": (2, 0, 0), "hips@loc": (0, 0, -0.02), "head": (-3, 4, 0), "arm_R": (-3, 0, 0),
              "shield@loc": (0, 0, 0.01)}

    def stomp(ph):
        return {"hips@loc": (0, 0, -0.04), "hips": (4, 0, 4 * ph), "torso": (2, 4 * ph, -3 * ph),
                "thigh_L": (-22 * ph, 0, 0), "shin_L": (8 if ph > 0 else 26, 0, 0),
                "thigh_R": (22 * ph, 0, 0), "shin_R": (26 if ph > 0 else 8, 0, 0),
                "arm_R": (14 * ph, 0, 0), "forearm_R": (-10, 0, 0), "shield@loc": (0, 0, -0.03), "rag": (14, 0, 0)}

    def stomp_up(ph):
        p = stomp(ph)
        p.update({"hips@loc": (0, 0, 0.04), "thigh_L": (-6 * ph, 0, 0), "thigh_R": (6 * ph, 0, 0),
                  "shin_L": (30 if ph > 0 else 12, 0, 0), "shin_R": (12 if ph > 0 else 30, 0, 0),
                  "shield@loc": (0, 0, 0.02)})
        return p
    windup = {"torso": (-12, -8, 0), "hips@loc": (0, -0.06, -0.10), "head": (-8, 0, 0),
              "shield": (-16, 0, 0), "shield@loc": (-0.12, 0.08, 0.55), "arm_L": (-50, 0, 10),
              "arm_R": (-70, 0, -10), "forearm_R": (-30, 0, 0),
              "thigh_L": (-24, 0, 0), "shin_L": (34, 0, 0), "thigh_R": (-12, 0, 0), "shin_R": (30, 0, 0)}
    windup_hold = dict(windup)
    windup_hold.update({"shield@loc": (-0.12, 0.06, 0.62), "torso": (-14, -9, 0)})
    slam = {"torso": (20, 6, 0), "hips@loc": (0, 0.14, -0.16), "head": (6, 0, 0),
            "shield": (22, 0, 0), "shield@loc": (-0.05, 0.40, -0.30), "arm_L": (-30, 0, 4),
            "arm_R": (-20, 0, -6), "forearm_R": (-10, 0, 0),
            "thigh_L": (-40, 0, 0), "shin_L": (36, 0, 0), "thigh_R": (16, 0, 0), "shin_R": (30, 0, 0), "rag": (-20, 0, 0)}
    lowered = {"torso": (10, 0, 0), "hips@loc": (0, 0.04, -0.06), "head": (10, 0, 0),
               "shield": (14, 0, 0), "shield@loc": (0.0, 0.10, -0.46), "arm_L": (-8, 0, 6), "arm_R": (6, 0, -4),
               "thigh_L": (-16, 0, 0), "shin_L": (20, 0, 0), "thigh_R": (-6, 0, 0), "shin_R": (14, 0, 0)}
    hit = {"torso": (-8, 6, 0), "hips@loc": (0, -0.05, 0), "head": (-14, 0, 0), "shield@loc": (0, -0.06, 0.02),
           "arm_R": (10, 0, -6)}
    kneel = {"torso": (-10, 0, 0), "hips@loc": (0, 0.02, -0.40), "head": (-12, 0, 0),
             "thigh_L": (-62, 0, 0), "shin_L": (118, 0, 0), "thigh_R": (-56, 0, 0), "shin_R": (114, 0, 0),
             "shield": (30, 0, 0), "shield@loc": (0, 0.20, -0.40)}
    fallen = dict(kneel)
    fallen.update({"torso": (34, 0, 8), "head": (24, 0, 0), "arm_R": (-20, 0, -14), "forearm_R": (10, 0, 0),
                   "shield": (78, 0, 0), "shield@loc": (0, 0.42, -0.62), "hips@loc": (0, 0.06, -0.46)})
    clips = {
        "idle": (2.0, [(0.0, rest), (0.5, idle_b), (1.0, rest)]),
        "move": (0.95, [(0.0, stomp(1)), (0.25, stomp_up(1)), (0.5, stomp(-1)), (0.75, stomp_up(-1)),
                        (1.0, stomp(1))]),
        "attack_windup": (0.8, [(0.0, rest), (0.7, windup), (1.0, windup_hold)]),
        "attack": (1.25, [(0.0, windup_hold), (0.10, slam), (0.28, slam), (0.42, lowered), (0.80, lowered),
                          (1.0, rest)]),
        "shield_up": (0.4, [(0.0, rest), (1.0, {"shield@loc": (-0.06, 0.04, 0.22), "torso": (-4, 0, 0),
                                                "arm_L": (-18, 0, 4)})]),
        "hit": (0.30, [(0.0, rest), (0.3, hit), (1.0, rest)]),
        "death": (1.3, [(0.0, rest), (0.22, hit), (0.6, kneel), (1.0, fallen)]),
    }
    return B, rig, clips


# --- Pétard : bombe sphérique noire cerclée, mèche de corde allumée, petits bras et pieds -----------------------------

def build_petard():
    B = Builder("petard", (1.0, 0.50, 0.10))
    c = Vector((0, 0, 0.52))
    sphere(B, 0.34, tuple(c), "bomb", "body", u=18, v=12)
    torus(B, 0.345, 0.035, (0, 0, 0.47), "bronze", "body", rot=(4, 0, 0), U=22, V=4, flat=0.7)
    box(B, (0.13, 0.05, 0.11), (0.10, -0.355, 0.455), "bronze", "body", rot=(4, 0, -16), bevel=0.012)
    box(B, (0.05, 0.03, 0.06), (0.10, -0.38, 0.455), "iron_dark", "body", rot=(4, 0, -16), bevel=0.0)
    # plaques d'armure boulonnées (haut gauche, flanc droit)
    for d, size in (((0.55, -0.55, 0.62), (0.26, 0.20)), ((-0.85, 0.15, 0.40), (0.24, 0.22))):
        n = Vector(d).normalized()
        q = n.to_track_quat("Z", "Y").to_matrix().to_4x4()
        box_m = Matrix.Translation(c + n * 0.362) @ q
        bm = bmesh.new()
        bmesh.ops.create_cube(bm, size=1.0)
        for v in bm.verts:   # plaque bombée : les coins suivent la sphère
            v.co.x *= size[0]
            v.co.y *= size[1]
            v.co.z = v.co.z * 0.04 - (v.co.x ** 2 + v.co.y ** 2) / (2 * 0.34)
        bmesh.ops.transform(bm, matrix=box_m, verts=bm.verts)
        B.add_bm(bm, "iron", "body", 0.012)
        rivets(B, [tuple(c + n * 0.38 + q.to_3x3() @ Vector((x * size[0] * 0.38, size[1] * 0.3, 0)))
                   for x in (-1, 1)], tuple(n), "bronze", "body", r=0.018)
    # yeux méchants (lueur orange) sous des arcades de fer
    for s in (1, -1):
        box(B, (0.085, 0.03, 0.028), (0.09 * s, -0.335, 0.60), "glow", "body", rot=(18, 0, 20 * s), bevel=0.0)
        box(B, (0.12, 0.05, 0.035), (0.095 * s, -0.33, 0.655), "iron_dark", "body", rot=(18, 0, 24 * s), bevel=0.01)
    # col et mèche de corde, flamme au bout
    cyl(B, 0.10, 0.11, (0, 0, 0.87), "bronze", "body", sides=12)
    cyl(B, 0.065, 0.02, (0, 0, 0.925), "iron_dark", "body", sides=10, bevel=0.0)
    tube(B, [(0, 0, 0.88), (-0.01, 0.03, 0.97), (0.03, 0.03, 1.04), (0.11, -0.02, 1.05), (0.15, -0.07, 0.99)], 0.034,
         "rope", "fuse", res=5,
         sides=6)
    sphere(B, 0.05, (0.155, -0.075, 0.97), "glow", "fuse", u=8, v=6)
    for a in (0, 120, 240):
        cyl(B, 0.013, 0.10, (0.17, -0.09, 0.99), "glow", "fuse", rot=(60, 0, a), r2=0.0, sides=4)
    # petits bras (épaule de bronze, avant-bras, poing)
    def arm(s):
        bone = "arm_L" if s > 0 else "arm_R"
        cyl(B, 0.06, 0.07, (0.37 * s, -0.02, 0.48), "bronze", bone, rot=(0, 90, 0), sides=8)
        between(B, (0.40 * s, -0.02, 0.46), (0.44 * s, -0.08, 0.34), 0.04, "iron_dark", bone)
        box(B, (0.10, 0.11, 0.09), (0.45 * s, -0.10, 0.30), "iron", bone, bevel=0.02)
    mirror(arm)
    # jambes courtes, gros pieds
    def leg(s):
        bone = "leg_L" if s > 0 else "leg_R"
        between(B, (0.13 * s, 0, 0.22), (0.15 * s, -0.02, 0.10), 0.045, "iron_dark", bone)
        cyl(B, 0.05, 0.10, (0.15 * s, -0.02, 0.13), "bronze", bone, rot=(0, 90, 0), sides=8)
        box(B, (0.17, 0.25, 0.08), (0.15 * s, -0.06, 0.04), "iron", bone, bevel=0.025, taper=(0.85, 0.8))
    mirror(leg)

    rig = make_rig([
        ("root", (0, 0, 0), None), ("body", (0, 0, 0.30), "root"), ("fuse", (0, 0, 0.92), "body"),
        ("arm_L", (0.37, -0.02, 0.48), "body"), ("arm_R", (-0.37, -0.02, 0.48), "body"),
        ("leg_L", (0.13, 0, 0.22), "root"), ("leg_R", (-0.13, 0, 0.22), "root"),
    ])
    rest = {}
    idle_b = {"body@loc": (0, 0, 0.02), "body": (-3, 0, 2), "fuse": (-10, 0, 6), "arm_L": (-8, 0, 6),
              "arm_R": (-8, 0, -6)}

    def waddle(ph):
        return {"body": (10, 8 * ph, 9 * ph), "body@loc": (0, 0, 0.0), "leg_L": (-38 * ph, 0, 0),
                "leg_R": (38 * ph, 0, 0), "arm_L": (40 * ph, 0, 10), "arm_R": (-40 * ph, 0, -10),
                "fuse": (24, 0, -10 * ph)}

    def waddle_up(ph):
        p = waddle(ph)
        p.update({"body@loc": (0, 0, 0.07), "leg_L": (0, 0, 0), "leg_R": (0, 0, 0), "body": (10, 0, 0),
                  "fuse": (30, 0, 0)})
        return p
    crouch = {"body@loc": (0, 0, -0.06), "body@scale": (1.08, 0.92, 1.08), "arm_L": (-30, 0, 40),
              "arm_R": (-30, 0, -40), "fuse": (-20, 0, 0), "leg_L": (-10, 0, 10), "leg_R": (-10, 0, -10)}

    def shake(k):
        p = dict(crouch)
        p["body"] = (4 * k, 0, 7 * k)
        p["fuse"] = (-20, 0, 18 * k)
        return p
    burst = {"body@loc": (0, 0, 0.12), "body@scale": (0.86, 1.25, 0.86), "arm_L": (-60, 0, 70),
             "arm_R": (-60, 0, -70), "fuse": (-30, 0, 0)}
    hit = {"body": (-14, 0, 14), "body@loc": (0, -0.04, 0.03), "fuse": (30, 0, -20), "arm_L": (-30, 0, 20)}
    topple = {"body": (10, 0, 40), "body@loc": (0.06, 0, 0.10), "fuse": (40, 0, 20), "leg_L": (-30, 0, 0),
              "arm_L": (-50, 0, 30), "arm_R": (-40, 0, -30)}
    fallen = {"body": (6, 0, 88), "body@loc": (0.24, 0, -0.10), "fuse": (60, 0, 10), "leg_L": (-20, 0, 60),
              "leg_R": (20, 0, 40), "arm_L": (-80, 0, 20), "arm_R": (30, 0, -10)}
    clips = {
        "idle": (1.2, [(0.0, rest), (0.5, idle_b), (1.0, rest)]),
        "move": (0.38, [(0.0, waddle(1)), (0.25, waddle_up(1)), (0.5, waddle(-1)), (0.75, waddle_up(-1)),
                        (1.0, waddle(1))]),
        "attack_windup": (1.0, [(0.0, rest), (0.25, crouch)] + [(0.3 + i * 0.07, shake(1 if i % 2 else -1))
                                                                for i in range(10)] + [(1.0, crouch)]),
        "attack": (0.25, [(0.0, crouch), (0.5, burst), (1.0, burst)]),
        "hit": (0.26, [(0.0, rest), (0.3, hit), (1.0, rest)]),
        "death": (0.9, [(0.0, rest), (0.3, topple), (0.75, fallen), (1.0, fallen)]),
    }
    return B, rig, clips


BUILDERS = {"faucheur": build_faucheur, "tireur": build_tireur, "tank": build_tank, "petard": build_petard}


def main():
    ids = [a for a in sys.argv[1:] if a in BUILDERS] or list(BUILDERS)
    for enemy_id in ids:
        bpy.ops.wm.read_factory_settings(use_empty=True)
        bpy.context.scene.render.fps = FPS
        B, rig, clips = BUILDERS[enemy_id]()
        finish(B, rig, clips, os.path.join(OUT_DIR, "enm_%s_rig.glb" % enemy_id))


if __name__ == "__main__":
    main()
