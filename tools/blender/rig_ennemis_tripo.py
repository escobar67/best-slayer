"""Rig des modèles Tripo des ennemis de base (Pétard, Tank au bouclier, Faucheur), 2026-12-09.

Usage :  python3 tools/blender/rig_ennemis_tripo.py <petard|tank|faucheur|tireur|fissureur> --src <GLB Tripo brut> [--out <glb>] [--blend]
         (module `bpy` de Blender 5.3 ; bruts : /mnt/project-files/ennemis-squelettes/bruts/)
Sortie : assets/models/enemies/enm_<id>_tripo_rig.glb (PAS branché sur le jeu : enemy_shapes.gd > RIGGED_MODELS
         pointe toujours sur enm_<id>_rig.glb ; le branchement est une tâche à part, après validation au PC).

Choix de Juan David (2026-12-09, option « mixte ») :
  * Pétard et Tank : squelette simple aux MÊMES noms et à la même hiérarchie que build_enemies.py ; leurs 6 clips
    (idle, move, attack_windup, attack, hit, death, + shield_up du Tank) sont repris tels quels depuis build_enemies.py.
    Pièces dures : chaque île de maillage (ou région, pour le gros bloc du Tank) suit UN os à 100 %.
  * Faucheur : on garde le squelette humanoïde Mixamo posé par Tripo (65 os), on corrige les poids (faux et épaulettes
    collées au cou, haillons aux épaules, pagne aux cuisses), on ajoute l'os « faux » (sous RightShoulder) et on
    reporte les 6 clips du Faucheur de build_enemies.py sur l'humanoïde (rotations converties en espace monde).

Corrections communes : soudure des sommets dupliqués, taille des anciens modèles (pieds au sol, avant vers -Y),
réduction des triangles (budget ennemi), textures 4K -> 2K WEBP (le JPEG sRGB de Blender porte un profil ICC que Godot 4.7.2 refuse de lire).
"""
import math
import os
import sys

import bpy  # avant bmesh
import bmesh
from mathutils import Matrix, Quaternion, Vector

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.abspath(os.path.join(HERE, "..", ".."))
sys.path.insert(0, HERE)
import build_enemies as BE  # noqa: E402  (make_rig, add_clips, clips d'origine)

OUT_DIR = os.path.join(ROOT, "assets", "models", "enemies")
TEX = 2048

# Hauteur des anciens modèles (enm_<id>_rig.glb) ; triangles = budget d'un ennemi riggé (ADR-0012, enemy_animator_test).
CONFIG = {
    "petard": {"height": 1.088, "tris": 6000},
    "tank": {"height": 2.13, "tris": 6000},
    "faucheur": {"height": 2.0, "tris": 6000},
    "tireur": {"height": 1.70, "tris": 6000},
    "fissureur": {"height": 1.20, "tris": 6000},
}


# --- Outils communs ---------------------------------------------------------------------------------------------------
def arg(name, default=None):
    return sys.argv[sys.argv.index(name) + 1] if name in sys.argv else default


def old_clips(enemy_id):
    """Les clips d'origine de build_enemies.py (le modèle procédural est construit puis jeté)."""
    bpy.ops.wm.read_factory_settings(use_empty=True)
    _B, _rig, clips = BE.BUILDERS[enemy_id]()
    bpy.ops.wm.read_factory_settings(use_empty=True)
    bpy.context.scene.render.fps = BE.FPS
    return clips


def import_tripo(src):
    bpy.ops.import_scene.gltf(filepath=src)
    for ob in list(bpy.data.objects):
        if ob.name.startswith("Icosphere"):   # objet parasite du bpy pip
            bpy.data.objects.remove(ob)
    mesh = [o for o in bpy.data.objects if o.type == "MESH"][0]
    arm = next((o for o in bpy.data.objects if o.type == "ARMATURE"), None)
    return mesh, arm


def weld(mesh):
    bm = bmesh.new()
    bm.from_mesh(mesh.data)
    n = len(bm.verts)
    bmesh.ops.remove_doubles(bm, verts=bm.verts, dist=1e-5)
    bm.to_mesh(mesh.data)
    bm.free()
    print("SOUDURE", n, "->", len(mesh.data.vertices))


def tris(mesh):
    return sum(len(p.vertices) - 2 for p in mesh.data.polygons)


def decimate(mesh, target):
    t0 = tris(mesh)
    if t0 <= target:
        return
    mod = mesh.modifiers.new("Decimate", "DECIMATE")
    mod.ratio = target / t0
    mod.use_collapse_triangulate = True
    bpy.context.view_layer.objects.active = mesh
    bpy.ops.object.modifier_move_to_index(modifier="Decimate", index=0)
    bpy.ops.object.modifier_apply(modifier="Decimate")
    print("TRIANGLES", t0, "->", tris(mesh))


def shrink_textures(mesh, enemy_id):
    """Textures 4K -> 2K, renommées <id>_tripo_<base|normal|rm> (noms ASCII stables pour l'import Godot)."""
    for mat in mesh.data.materials:
        if mat:
            mat.name = "%s_tripo" % enemy_id
    for mat in mesh.data.materials:
        if not mat or not mat.node_tree:
            continue
        for node in mat.node_tree.nodes:
            if node.type == "TEX_IMAGE" and node.image:
                low = node.image.name.lower()
                kind = "normal" if "normal" in low else "rm" if ("_rm" in low or "rough" in low) else "base"
                node.image.name = "%s_tripo_%s" % (enemy_id, kind)
            if node.type == "TEX_IMAGE" and node.image and max(node.image.size) > TEX:
                old = tuple(node.image.size)
                node.image.scale(TEX, TEX)
                node.image.pack()
                print("TEXTURE", node.image.name, old, "->", TEX)
        # Tripo pose des extensions que Godot ignore (volume, spéculaire) : sans effet, on ne touche à rien d'autre


def bbox(mesh):
    pts = [mesh.matrix_world @ v.co for v in mesh.data.vertices]
    mn = Vector([min(p[i] for p in pts) for i in range(3)])
    mx = Vector([max(p[i] for p in pts) for i in range(3)])
    return mn, mx


def normalize_static(mesh, height):
    """Maillage sans os : transformations appliquées, pieds à z = 0, centré en x/y, hauteur voulue."""
    bpy.ops.object.select_all(action="DESELECT")
    mesh.parent = None
    mesh.select_set(True)
    bpy.context.view_layer.objects.active = mesh
    bpy.ops.object.transform_apply(location=True, rotation=True, scale=True)
    mn, mx = bbox(mesh)
    s = height / (mx.z - mn.z)
    off = Vector(((mn.x + mx.x) / 2, (mn.y + mx.y) / 2, mn.z))
    mesh.data.transform(Matrix.Diagonal((s, s, s, 1)) @ Matrix.Translation(-off))
    for ob in list(bpy.data.objects):
        if ob.type == "EMPTY":
            bpy.data.objects.remove(ob)
    return s


def islands(mesh):
    """Listes d'indices de sommets connexes."""
    me = mesh.data
    adj = [[] for _ in me.vertices]
    for e in me.edges:
        a, b = e.vertices
        adj[a].append(b)
        adj[b].append(a)
    seen = [False] * len(me.vertices)
    out = []
    for i in range(len(me.vertices)):
        if seen[i]:
            continue
        seen[i] = True
        stack, isl = [i], []
        while stack:
            v = stack.pop()
            isl.append(v)
            for w in adj[v]:
                if not seen[w]:
                    seen[w] = True
                    stack.append(w)
        out.append(isl)
    return out


def assign_rigid(mesh, rig, owner_of_vertex):
    """Chaque sommet suit un seul os (pièces dures, comme build_enemies.py)."""
    groups = {}
    for b in rig.data.bones:
        groups[b.name] = mesh.vertex_groups.new(name=b.name)
    by_bone = {}
    for i, bone in enumerate(owner_of_vertex):
        by_bone.setdefault(bone, []).append(i)
    for bone, idx in by_bone.items():
        groups[bone].add(idx, 1.0, "REPLACE")
    print("POIDS", {k: len(v) for k, v in sorted(by_bone.items())})
    mesh.parent = rig
    mod = mesh.modifiers.new("Armature", "ARMATURE")
    mod.object = rig


def export(mesh, rig, out_path):
    bpy.ops.object.select_all(action="DESELECT")
    mesh.select_set(True)
    rig.select_set(True)
    mn, mx = bbox(mesh)
    print("STATS tris=%d taille x=%.3f y=%.3f z=%.3f (z min %.3f) os=%d" % (
        tris(mesh), mx.x - mn.x, mx.y - mn.y, mx.z - mn.z, mn.z, len(rig.data.bones)))
    bpy.ops.export_scene.gltf(
        filepath=out_path, export_format="GLB", use_selection=True, export_image_format="WEBP",
        export_image_quality=90, export_animations=True, export_animation_mode="NLA_TRACKS",
        export_force_sampling=True, export_optimize_animation_size=True, export_skins=True, export_yup=True,
        export_tangents=False, export_apply=False, export_materials="EXPORT",
    )
    if "--blend" in sys.argv:
        bpy.ops.wm.save_as_mainfile(filepath=out_path.replace(".glb", ".blend"))
    print("ECRIT", out_path)


# --- Pétard -----------------------------------------------------------------------------------------------------------
def rig_petard(src):
    clips = old_clips("petard")
    mesh, _ = import_tripo(src)
    weld(mesh)
    s = normalize_static(mesh, CONFIG["petard"]["height"]) / 1.0
    # repères mesurés sur le brut (1 m de haut), remis à l'échelle
    k = CONFIG["petard"]["height"] / 0.999
    rig = BE.make_rig([
        ("root", (0, 0, 0), None), ("body", (0, 0, 0.30 * k), "root"), ("fuse", (0, 0.02 * k, 0.86 * k), "body"),
        ("arm_L", (0.25 * k, 0, 0.49 * k), "body"), ("arm_R", (-0.25 * k, 0, 0.49 * k), "body"),
        ("leg_L", (0.11 * k, 0, 0.29 * k), "root"), ("leg_R", (-0.11 * k, 0, 0.29 * k), "root"),
    ])
    me = mesh.data
    owner = ["body"] * len(me.vertices)
    for isl in islands(mesh):
        pts = [me.vertices[i].co for i in isl]
        c = sum(pts, Vector()) / len(pts)
        zmax = max(p.z for p in pts) / k
        cx, cz = c.x / k, c.z / k
        if cz > 0.865:
            bone = "fuse"                                   # tresse de la mèche (le culot de cuivre reste au corps)
        elif zmax < 0.31 and abs(cx) > 0.03:
            bone = "leg_L" if cx > 0 else "leg_R"           # bottes, tibias, genoux
        elif abs(cx) > 0.22 and 0.38 < cz < 0.62:
            bone = "arm_L" if cx > 0 else "arm_R"           # rotules d'épaule, tiges, clés
        else:
            continue
        for i in isl:
            owner[i] = bone
    decimate_after = CONFIG["petard"]["tris"]
    assign_rigid(mesh, rig, owner)
    decimate(mesh, decimate_after)
    shrink_textures(mesh, "petard")
    BE.add_clips(rig, clips)
    return mesh, rig


# --- Tank au bouclier -------------------------------------------------------------------------------------------------
TANK_SHOULDER_R = Vector((-0.165, -0.03, 0.68))   # pivot de l'épaule droite (brut, 0,91 m)
TANK_ARM_DROP = -68.0                              # bras droit tendu -> pendant (rotation autour de l'axe avant)


def rig_tank(src):
    clips = old_clips("tank")
    mesh, _ = import_tripo(src)
    weld(mesh)
    me = mesh.data
    # 1) classement sur le brut (repères mesurés en 0..0,912 m)
    isls = islands(mesh)
    owner = [None] * len(me.vertices)
    shield = max((isl for isl in isls), key=lambda isl: (min(me.vertices[i].co.x for i in isl) > 0.25 and
                                                         max(me.vertices[i].co.z for i in isl) > 0.85, len(isl)))
    for i in shield:
        owner[i] = "shield"
    for isl in isls:
        if isl is shield:
            continue
        pts = [me.vertices[i].co for i in isl]
        c = sum(pts, Vector()) / len(pts)
        if len(isl) < 5000:                                  # petites pièces : un os pour toute l'île
            bone = tank_region(c)
            if c.x > 0.29 and c.z < 0.52:
                bone = "shield"                              # rivets et cornières du bas du bouclier
            for i in isl:
                owner[i] = bone
        else:                                                # gros bloc (corps, jambes, bras droit) : par sommet
            for i in isl:
                owner[i] = tank_region(me.vertices[i].co)
    # 2) bras droit baissé dans la pose de repos
    rot = Matrix.Translation(TANK_SHOULDER_R) @ Matrix.Rotation(math.radians(TANK_ARM_DROP), 4, "Y") \
        @ Matrix.Translation(-TANK_SHOULDER_R)
    for i, v in enumerate(me.vertices):
        if owner[i] in ("arm_R", "forearm_R"):
            v.co = rot @ v.co
    elbow = rot @ Vector((-0.33, -0.08, 0.68))
    # 3) taille et squelette
    k = CONFIG["tank"]["height"] / 0.912
    normalize_static(mesh, CONFIG["tank"]["height"])
    sh = TANK_SHOULDER_R
    rig = BE.make_rig([
        ("root", (0, 0, 0), None), ("hips", (0, 0, 0.44 * k), "root"), ("torso", (0, 0, 0.53 * k), "hips"),
        ("head", (0, -0.04 * k, 0.74 * k), "torso"), ("arm_R", (sh.x * k, sh.y * k, sh.z * k), "torso"),
        ("forearm_R", (elbow.x * k, elbow.y * k, elbow.z * k), "arm_R"), ("arm_L", (0.17 * k, 0, 0.70 * k), "torso"),
        ("shield", (0.33 * k, -0.02 * k, 0.48 * k), "torso"),
        ("thigh_L", (0.09 * k, 0, 0.40 * k), "hips"), ("shin_L", (0.10 * k, -0.02 * k, 0.22 * k), "thigh_L"),
        ("thigh_R", (-0.09 * k, 0, 0.40 * k), "hips"), ("shin_R", (-0.10 * k, -0.02 * k, 0.22 * k), "thigh_R"),
        ("rag", (0, -0.09 * k, 0.53 * k), "hips"),
    ])
    assign_rigid(mesh, rig, owner)
    decimate(mesh, CONFIG["tank"]["tris"])
    shrink_textures(mesh, "tank")
    BE.add_clips(rig, clips)
    return mesh, rig


def tank_region(p):
    """Os d'un point du brut (x : gauche du perso = +x ; avant = -y ; 0,912 m de haut)."""
    x, y, z = p.x, p.y, p.z
    if x < -0.33 and z > 0.5:
        return "forearm_R"
    if x < -0.12 and z > 0.55:
        return "arm_R"                     # épaulière et haut du bras droit
    if x > 0.24 and z > 0.36:
        return "shield" if z < 0.52 else "arm_L"     # avant-bras qui tient le bouclier / épaulière gauche
    if x > 0.12 and z > 0.60:
        return "arm_L"
    if z > 0.74 and abs(x) < 0.12:
        return "head"
    if y < -0.055 and abs(x) < 0.13 and 0.15 < z < 0.55:
        return "rag"                       # pagne rouge de devant
    if z > 0.53:
        return "torso"
    if z > 0.40 or abs(x) < 0.03:
        return "hips"
    side = "L" if x > 0 else "R"
    return ("thigh_" if z > 0.22 else "shin_") + side


# --- Faucheur (humanoïde Tripo/Mixamo) --------------------------------------------------------------------------------
MX = "mixamorig:"
FAUCHEUR_AXIS_X = 0.055          # le brut est décalé : axe du corps à x = 0,055 (0,919 m de haut)
# Os du Faucheur procédural -> os de l'humanoïde. `chest` est réparti sur les 3 vertèbres.
FAUCHEUR_MAP = {"hips": ["Hips"], "head": ["Head"], "arm_R": ["RightArm"], "forearm_R": ["RightForeArm"],
                "arm_L": ["LeftArm"], "forearm_L": ["LeftForeArm"], "thigh_L": ["LeftUpLeg"], "shin_L": ["LeftLeg"],
                "thigh_R": ["RightUpLeg"], "shin_R": ["RightLeg"]}
FAUCHEUR_OLD_PARENT = {"hips": None, "chest": "hips", "head": "chest", "cape": "chest", "arm_R": "chest",
                       "forearm_R": "arm_R", "arm_L": "chest", "forearm_L": "arm_L", "thigh_L": "hips",
                       "shin_L": "thigh_L", "thigh_R": "hips", "shin_R": "thigh_R", "rag_F": "hips", "rag_B": "hips"}
FAUCHEUR_ARM_DROP = 72.0         # bras en T (repos Tripo) -> bras pendants (repos du Faucheur procédural)
FAUCHEUR_KEYED = ["Hips", "Spine", "Spine1", "Spine2", "Neck", "Head", "LeftShoulder", "RightShoulder", "LeftArm",
                  "RightArm", "LeftForeArm", "RightForeArm", "LeftUpLeg", "RightUpLeg", "LeftLeg", "RightLeg", "faux"]


def rig_faucheur(src):
    clips = old_clips("faucheur")
    mesh, arm = import_tripo(src)
    # 1) transformations des parents (RootNode, node_0...) appliquées : monde = données
    bpy.ops.object.select_all(action="DESELECT")
    for ob in (mesh, arm):
        ob.select_set(True)
    bpy.context.view_layer.objects.active = arm
    bpy.ops.object.parent_clear(type="CLEAR_KEEP_TRANSFORM")
    bpy.ops.object.transform_apply(location=True, rotation=True, scale=True)
    for ob in list(bpy.data.objects):
        if ob.type == "EMPTY":
            bpy.data.objects.remove(ob)
    weld(mesh)
    fix_faucheur_weights(mesh, arm)
    # 2) taille : pieds au sol, axe du corps en x = 0
    mn, mx = bbox(mesh)
    s = CONFIG["faucheur"]["height"] / (mx.z - mn.z)
    tm = Matrix.Diagonal((s, s, s, 1)) @ Matrix.Translation(Vector((-FAUCHEUR_AXIS_X, 0, -mn.z)))
    mesh.data.transform(tm)
    bpy.context.view_layer.objects.active = arm
    bpy.ops.object.mode_set(mode="EDIT")
    for eb in arm.data.edit_bones:
        eb.transform(tm, scale=True, roll=True)
    bpy.ops.object.mode_set(mode="OBJECT")
    mesh.parent = arm
    mesh.matrix_parent_inverse = Matrix()
    decimate(mesh, CONFIG["faucheur"]["tris"])
    shrink_textures(mesh, "faucheur")
    add_humanoid_clips(arm, clips, hips_scale=arm.data.bones[MX + "Hips"].head_local.z / 0.95)
    return mesh, arm


def fix_faucheur_weights(mesh, arm):
    """Faux et épaulettes collées au cou, haillons aux épaules : reportés sur les bons os (repères du brut)."""
    me = mesh.data
    vg = {g.name: g for g in mesh.vertex_groups}
    idx = {g.index: g.name for g in mesh.vertex_groups}
    ax = FAUCHEUR_AXIS_X
    is_cloth = cloth_test(mesh)
    faux_pts = []
    moves = {}
    for v in me.vertices:
        if not v.groups:
            continue
        dom = idx[max(v.groups, key=lambda g: g.weight).group]
        x, y, z = v.co
        target = None
        if dom == MX + "Neck":
            if x < -0.10 and is_cloth(v.index):
                target = MX + "Spine2"                            # haillon rouge accroché près de la faux
            elif x < -0.10 and (z > 0.66 or x < -0.25):
                target = "faux"                                   # les deux faux et leurs bras mécaniques
            elif x < -0.10:
                target = MX + "Spine2"                            # haut des haillons de droite
            elif x - ax > 0.05:
                target = MX + ("LeftShoulder" if z > 0.68 else "Spine2")    # épaulette / haillon gauche
            elif x - ax < -0.05:
                target = MX + ("RightShoulder" if z > 0.68 else "Spine2")
            elif z < 0.70:
                target = MX + "Spine2"
        elif dom in (MX + "RightShoulder", MX + "LeftShoulder") and z < 0.66:
            target = MX + "Spine2"                                # haillons pendus aux épaules
        elif dom in (MX + "LeftUpLeg", MX + "RightUpLeg") and abs(x - ax) < 0.05 and 0.2 < z < 0.52:
            target = "pagne"                                      # pan central du pagne : bassin surtout
        if target:
            moves[v.index] = (target, dom)
            if target == "faux":
                faux_pts.append(v.co.copy())
    # os de la faux : à l'attache, sous l'épaule droite
    near = sorted(faux_pts, key=lambda p: -p.x)[: max(20, len(faux_pts) // 50)]
    mount = sum(near, Vector()) / len(near)
    bpy.context.view_layer.objects.active = arm
    bpy.ops.object.mode_set(mode="EDIT")
    eb = arm.data.edit_bones.new("faux")
    eb.head = mount
    eb.tail = mount + Vector((0, 0, 0.06))
    eb.parent = arm.data.edit_bones[MX + "RightShoulder"]
    bpy.ops.object.mode_set(mode="OBJECT")
    vg["faux"] = mesh.vertex_groups.new(name="faux")
    counts = {}
    for i, (target, dom) in moves.items():
        for g in list(me.vertices[i].groups):
            mesh.vertex_groups[g.group].remove([i])
        if target == "pagne":
            vg[MX + "Hips"].add([i], 0.75, "REPLACE")
            vg[dom].add([i], 0.25, "REPLACE")
        else:
            vg[target].add([i], 1.0, "REPLACE")
        counts[target] = counts.get(target, 0) + 1
    print("POIDS corrigés", counts, "attache faux", tuple(round(c, 3) for c in mount))


def cloth_test(mesh):
    """Sommet -> True s'il est peint en tissu rouge (couleur de base lue sous ses UV)."""
    import numpy as np
    me = mesh.data
    img = next(n.image for n in mesh.data.materials[0].node_tree.nodes
               if n.type == "TEX_IMAGE" and n.image and "base" in n.image.name.lower())
    w, h = img.size
    px = np.empty(w * h * 4, dtype=np.float32)
    img.pixels.foreach_get(px)
    px = px.reshape(h, w, 4)
    uv = me.uv_layers.active.data
    red = set()
    for loop in me.loops:
        u, v = uv[loop.index].uv
        r, g, b, _a = px[min(h - 1, max(0, int((v % 1.0) * h))), min(w - 1, max(0, int((u % 1.0) * w)))]
        if r > 0.08 and r > 1.8 * g and r > 1.4 * b:
            red.add(loop.vertex_index)
    print("TISSU rouge", len(red), "sommets")
    return lambda i: i in red


def _old_world(q_local):
    """Rotation locale d'un os vertical de build_enemies.py (X monde, Y haut, Z avant) -> rotation monde."""
    r = Matrix(((1, 0, 0), (0, 0, -1), (0, 1, 0)))   # colonnes : X, Z monde, -Y monde
    return (r @ q_local.to_matrix() @ r.inverted()).to_quaternion()


def add_humanoid_clips(arm, clips, hips_scale):
    """Reporte les clips du Faucheur procédural sur l'humanoïde : même rotation monde pour chaque membre."""
    bones = arm.data.bones
    rest = {b.name: b.matrix_local.to_3x3().normalized().to_quaternion() for b in bones}
    drop = {"LeftArm": Quaternion((0, 1, 0), math.radians(FAUCHEUR_ARM_DROP)),
            "RightArm": Quaternion((0, 1, 0), math.radians(-FAUCHEUR_ARM_DROP))}
    drop["LeftForeArm"], drop["RightForeArm"] = drop["LeftArm"], drop["RightArm"]
    order = [b.name for b in bones]   # parents avant enfants
    bpy.context.view_layer.objects.active = arm
    arm.animation_data_create()
    bpy.ops.object.mode_set(mode="POSE")
    for pb in arm.pose.bones:
        pb.rotation_mode = "QUATERNION"

    def solve(pose):
        # rotation monde cumulée de chaque os procédural
        W = {}
        for o in FAUCHEUR_OLD_PARENT:
            p = FAUCHEUR_OLD_PARENT[o]
            w = _old_world(BE.local_quat(*pose.get(o, (0, 0, 0))))
            W[o] = (W[p] @ w) if p else w
        target = {}
        for o, news in FAUCHEUR_MAP.items():
            for n in news:
                target[MX + n] = W[o] @ drop.get(n, Quaternion()) @ rest[MX + n]
        wc = _old_world(BE.local_quat(*pose.get("chest", (0, 0, 0))))
        for k, n in enumerate(("Spine", "Spine1", "Spine2")):
            target[MX + n] = W["hips"] @ Quaternion().slerp(wc, (k + 1) / 3) @ rest[MX + n]
        target["faux"] = W["arm_R"] @ rest["faux"]
        posed, basis = {}, {}
        for name in order:
            b = bones[name]
            p = b.parent.name if b.parent else None
            if name in target:
                posed[name] = target[name]
            elif p:
                posed[name] = posed[p] @ rest[p].inverted() @ rest[name]
            else:
                posed[name] = rest[name]
            if p:
                basis[name] = rest[name].inverted() @ rest[p] @ posed[p].inverted() @ posed[name]
            else:
                basis[name] = rest[name].inverted() @ posed[name]
        d = pose.get("hips@loc", (0, 0, 0))
        loc = rest[MX + "Hips"].inverted() @ (Vector((d[0], -d[1], d[2])) * hips_scale)
        return basis, loc

    for clip, (duration, keys) in clips.items():
        action = bpy.data.actions.new(clip)
        action.use_fake_user = True
        arm.animation_data.action = action
        frames = max(2, round(duration * BE.FPS))
        prev = {}
        for t, pose in keys:
            frame = 1 + round(t * frames)
            basis, loc = solve(pose)
            for n in FAUCHEUR_KEYED:
                name = n if n == "faux" else MX + n
                q = basis[name].normalized()
                if name in prev and prev[name].dot(q) < 0:
                    q.negate()
                prev[name] = q.copy()
                pb = arm.pose.bones[name]
                pb.rotation_quaternion = q
                pb.keyframe_insert("rotation_quaternion", frame=frame)
            hp = arm.pose.bones[MX + "Hips"]
            hp.location = loc
            hp.keyframe_insert("location", frame=frame)
        for layer in action.layers:
            for strip in layer.strips:
                for bag in strip.channelbags:
                    for curve in bag.fcurves:
                        for point in curve.keyframe_points:
                            point.interpolation = "BEZIER"
                            point.handle_left_type = point.handle_right_type = "AUTO_CLAMPED"
                        curve.update()
        track = arm.animation_data.nla_tracks.new()
        track.name = clip
        track.strips.new(clip, 1, action)
        print("CLIP", clip, frames)
    arm.animation_data.action = None
    for pb in arm.pose.bones:
        pb.matrix_basis = Matrix()
    bpy.ops.object.mode_set(mode="OBJECT")


# --- Tireur (2026-12-10, GLB envoyé par Juan David) --------------------------------------------------------------------
# Cuve à canon sur 6 pattes (3 par côté) ; brut de 0,862 m de haut, avant -Y. Squelette de build_enemies.py (mêmes
# noms, mêmes clips) + 2 os de pattes du milieu, qui marchent en opposition des pattes avant de leur côté.
TIREUR_BRUT_H = 0.862


LEGS = ("leg_FL", "leg_FR", "leg_ML", "leg_MR", "leg_BL", "leg_BR")
TRIPOD_A = ("leg_FL", "leg_MR", "leg_BL")   # marche en trépied d'un hexapode : A et B alternent
TRIPOD_B = ("leg_FR", "leg_ML", "leg_BR")
# Interpolation des clips (build_enemies.add_clips > interp) : servos à vitesse constante et arrêts nets, volant de
# vanne en cliquet. Aucune courbe souple : « une petite machine de métal » (Juan David, 2026-12-10).
TIREUR_INTERP = {name: {"*": "LINEAR", "valve": "CONSTANT"}
                 for name in ("idle", "move", "attack_windup", "attack", "hit", "death")}


def _lift(leg, deg):
    """Patte levée sur le côté : + pour une patte gauche (L), − pour une droite (R) (axe local Z = avant)."""
    return deg if leg.endswith("L") else -deg


def _planted(pose, body_rx):
    """Pattes qui compensent le tangage du corps : les pieds restent au sol quand la cuve s'incline."""
    out = dict(pose)
    for leg in LEGS:
        rx, ry, rz = out.get(leg, (0, 0, 0))
        out[leg] = (rx - body_rx, ry, rz)
    return out


def tireur_clips_meca():
    """Clips du Tireur Tripo refaits « machine » (2026-12-10) : mêmes 6 noms que build_enemies.py, mêmes durées de
    référence (la préparation est recalée sur la durée réelle par enemy_animator.gd). Poses par paliers : chaque
    mouvement part et s'arrête net (interpolation LINEAR), tient la pose, puis repart ; aucun gonflement ni
    écrasement du corps (fer rigide), le recul passe par le canon (os `lip`, translation) et la cuve (translation)."""
    rest = {}
    # Repos : la cuve « respire » par petits crans de vérin, le canon se recale, la vanne avance d'un cran
    settle = _planted({"body@loc": (0, 0, -0.012), "body": (-2.5, 0, 0), "lip@loc": (0, -0.012, 0),
                       "valve": (0, 30, 0)}, -2.5)
    settle2 = _planted({"body@loc": (0, 0, -0.012), "body": (-2.5, 0, 0), "lip@loc": (0, 0, 0),
                        "valve": (0, 60, 0)}, -2.5)
    idle = (1.8, [(0.0, rest), (0.30, rest), (0.36, settle), (0.62, settle), (0.66, settle2), (0.92, settle2),
                  (0.97, dict(rest, valve=(0, 90, 0))), (1.0, dict(rest, valve=(0, 90, 0)))])

    # Marche en trépied : appui à vitesse constante (le pied glisse en arrière au sol), envol en triangle
    stride, lift = 22.0, 26.0

    def gait(a_rx, b_rx, a_up, b_up, bob, valve):
        pose = {"body@loc": (0, 0, bob), "valve": (0, valve, 0)}
        for leg in TRIPOD_A:
            pose[leg] = (a_rx, 0, _lift(leg, lift if a_up else 0))
        for leg in TRIPOD_B:
            pose[leg] = (b_rx, 0, _lift(leg, lift if b_up else 0))
        return pose
    move = (0.40, [(0.0, gait(stride, -stride, False, False, 0.0, 0)),
                   (0.25, gait(0, 0, True, False, 0.018, 0)),
                   (0.5, gait(-stride, stride, False, False, 0.0, 45)),
                   (0.75, gait(0, 0, False, True, 0.018, 45)),
                   (1.0, gait(stride, -stride, False, False, 0.0, 90))])

    # Préparation : le canon se rétracte d'un coup (culasse), la cuve se cabre par crans pour viser, le moteur
    # vibre de plus en plus vite (petits allers-retours latéraux), la vanne tourne en cliquet
    aim1 = _planted({"body": (-10, 0, 0), "body@loc": (0, 0.03, 0.02), "lip@loc": (0, -0.11, 0), "valve": (0, 60, 0)}, -10)
    aim2 = _planted({"body": (-18, 0, 0), "body@loc": (0, 0.05, 0.05), "lip@loc": (0, -0.11, 0),
                     "valve": (0, 120, 0)}, -18)
    windup_keys = [(0.0, rest), (0.10, _planted({"lip@loc": (0, -0.11, 0)}, 0)), (0.22, _planted(
        {"lip@loc": (0, -0.11, 0)}, 0)), (0.30, aim1), (0.42, aim1), (0.52, aim2)]
    frames = round(0.6 * BE.FPS)   # une clé par image : vibration de moteur à ~15 Hz
    k = 0
    for f in range(round(0.52 * frames) + 1, frames):
        keyed = dict(aim2)
        keyed["body@loc"] = (0.009 * (1 if k % 2 == 0 else -1) * (0.5 + 0.5 * f / frames), 0.05, 0.05)
        keyed["valve"] = (0, 120 + 60 * (k + 1), 0)
        windup_keys.append((f / frames, keyed))
        k += 1
    hold = dict(aim2)
    hold["valve"] = (0, 120 + 60 * (k + 1), 0)
    windup_keys.append((1.0, hold))
    windup = (0.6, windup_keys)

    # Tir : le canon claque vers l'avant, la cuve recule d'un bloc et se cabre (recul), tient, puis revient au
    # repos en deux crans de vérin
    fire = _planted({"body": (-27, 0, 0), "body@loc": (0, -0.13, 0.06), "lip@loc": (0, 0.04, 0),
                     "valve": (0, 300, 0)}, -27)
    back = _planted({"body": (-22, 0, 0), "body@loc": (0, -0.11, 0.05), "lip@loc": (0, -0.03, 0),
                     "valve": (0, 300, 0)}, -22)
    step = _planted({"body": (-9, 0, 0), "body@loc": (0, -0.045, 0.02), "lip@loc": (0, 0, 0),
                     "valve": (0, 330, 0)}, -9)
    attack = (0.55, [(0.0, hold), (0.07, fire), (0.18, back), (0.45, back), (0.55, step), (0.78, step),
                     (0.88, dict(rest, valve=(0, 360, 0))), (1.0, dict(rest, valve=(0, 360, 0)))])

    # Coup reçu : choc sec (bascule et glissade d'un bloc), tient, revient en deux crans
    jolt = _planted({"body": (11, 0, 9), "body@loc": (0, -0.06, 0), "lip@loc": (0, -0.05, 0)}, 11)
    jolt2 = _planted({"body": (5, 0, 3), "body@loc": (0, -0.025, 0)}, 5)
    hit = (0.30, [(0.0, rest), (0.12, jolt), (0.45, jolt), (0.6, jolt2), (0.8, jolt2), (1.0, rest)])

    # Mort : panne. Sursaut, puis les paires de pattes lâchent l'une après l'autre (avant, milieu, arrière), la
    # cuve descend par à-coups, le canon pique du nez ; la vanne s'arrête
    def broken(pairs, drop, rx, rz):
        pose = {"body": (rx, 0, rz), "body@loc": (0, 0.0, -drop), "lip@loc": (0, 0.0, -0.04 * min(1, drop / 0.2)),
                "valve": (0, 30, 0)}
        for leg, deg in pairs.items():
            pose[leg] = (0, 0, _lift(leg, deg))
        return pose
    twitch = {"body": (-4, 0, 7), "body@loc": (0, 0, 0.03), "valve": (0, 30, 0)}
    front = {"leg_FL": 45, "leg_FR": 45}
    mid = dict(front, leg_ML=50, leg_MR=50)
    full = dict(mid, leg_BL=55, leg_BR=55)
    death = (1.1, [(0.0, rest), (0.08, twitch), (0.18, twitch), (0.26, broken(front, 0.14, 16, 5)),
                   (0.40, broken(front, 0.14, 16, 5)), (0.48, broken(mid, 0.27, 12, 10)),
                   (0.62, broken(mid, 0.27, 12, 10)), (0.72, broken(full, 0.42, 8, 14)),
                   (0.80, broken(full, 0.38, 8, 14)), (0.88, broken(full, 0.43, 9, 15)),
                   (1.0, broken(full, 0.43, 9, 15))])
    return {"idle": idle, "move": move, "attack_windup": windup, "attack": attack, "hit": hit, "death": death}


def rig_tireur(src):
    bpy.ops.wm.read_factory_settings(use_empty=True)
    bpy.context.scene.render.fps = BE.FPS
    clips = tireur_clips_meca()
    mesh, _ = import_tripo(src)
    weld(mesh)
    me = mesh.data
    k = CONFIG["tireur"]["height"] / TIREUR_BRUT_H
    normalize_static(mesh, CONFIG["tireur"]["height"])

    def leg_of(co):   # co en m du brut
        side = "L" if co.x > 0 else "R"
        row = "F" if co.y < -0.15 else ("M" if co.y < 0.17 else "B")
        return "leg_%s%s" % (row, side)

    owner = ["body"] * len(me.vertices)
    for isl in islands(mesh):
        pts = [me.vertices[i].co / k for i in isl]
        c = sum(pts, Vector()) / len(pts)
        zmin = min(p.z for p in pts)
        zmax = max(p.z for p in pts)
        if zmax < 0.36 and abs(c.x) > 0.09:                 # pattes, pieds, boulons des genoux
            for i, p in zip(isl, pts):
                owner[i] = leg_of(p)
        elif zmin > 0.77 and abs(c.x) < 0.1:                # volant de vanne et lanterne du sommet
            for i in isl:
                owner[i] = "valve"
        elif len(isl) > 4000:                               # cuve et canon d'une seule pièce : le bout du canon = lèvre
            for i, p in zip(isl, pts):
                if p.y < -0.40 and abs(p.x) < 0.17 and 0.30 < p.z < 0.60:
                    owner[i] = "lip"
        elif c.y < -0.40 and 0.30 < c.z < 0.60:             # cœur de la bouche (lueur)
            for i in isl:
                owner[i] = "lip"
    rig = BE.make_rig([
        ("root", (0, 0, 0), None), ("body", (0, 0, 0.30 * k), "root"),
        ("lip", (0, -0.45 * k, 0.455 * k), "body"), ("valve", (0, 0.105 * k, 0.78 * k), "body"),
        ("leg_FL", (0.16 * k, -0.18 * k, 0.30 * k), "body"), ("leg_FR", (-0.16 * k, -0.18 * k, 0.30 * k), "body"),
        ("leg_ML", (0.14 * k, -0.02 * k, 0.30 * k), "body"), ("leg_MR", (-0.14 * k, -0.02 * k, 0.30 * k), "body"),
        ("leg_BL", (0.15 * k, 0.25 * k, 0.30 * k), "body"), ("leg_BR", (-0.15 * k, 0.25 * k, 0.30 * k), "body"),
    ])
    assign_rigid(mesh, rig, owner)
    decimate(mesh, CONFIG["tireur"]["tris"])
    shrink_textures(mesh, "tireur")
    BE.add_clips(rig, clips, TIREUR_INTERP)
    return mesh, rig


# --- Fissureur (2026-12-11, GLB « lava monster » envoyé par Juan David) ----------------------------------------------
# Bête de roche et de lave à quatre pattes, basse et large : gros bras avant, pattes arrière courtes, queue. Brut de
# 0,606 m de haut, 1 m de long, avant -Y, un seul maillage (96 îles : plaques de roche). Pas de squelette Tripo.
# Squelette simple aux os verticaux de build_enemies.make_rig (convention des clips : rx + = pique du nez / membre
# vers l'arrière, ry = lacet, rz + = bascule vers la droite du perso ; @loc = (côté, avant, haut)).
# Poids : chaque sommet va à l'os dont le segment est le plus proche (moins son rayon), puis les poids sont lissés
# le long des arêtes (articulations souples sur la peau continue) ; les plaques détachées restent rigides.
FISS_BRUT_H = 0.606
FISS_BONES = [   # nom, tête, bout du segment de poids, parent, rayon (m du brut)
    ("root", (0, 0, 0), None, None, 0.0),
    ("body", (0, 0.15, 0.27), (0, -0.15, 0.32), "root", 0.17),
    ("chest", (0, -0.15, 0.34), (0, -0.32, 0.40), "body", 0.19),
    ("head", (0, -0.33, 0.30), (0, -0.50, 0.24), "chest", 0.12),
    ("arm_L", (0.22, -0.25, 0.44), (0.27, -0.26, 0.20), "chest", 0.07),
    ("forearm_L", (0.27, -0.26, 0.20), (0.26, -0.36, 0.03), "arm_L", 0.06),
    ("arm_R", (-0.22, -0.25, 0.44), (-0.27, -0.26, 0.20), "chest", 0.07),
    ("forearm_R", (-0.27, -0.26, 0.20), (-0.26, -0.36, 0.03), "arm_R", 0.06),
    ("thigh_L", (0.12, 0.0, 0.25), (0.15, 0.0, 0.12), "body", 0.06),
    ("shin_L", (0.15, 0.0, 0.12), (0.18, 0.03, 0.02), "thigh_L", 0.05),
    ("thigh_R", (-0.12, 0.0, 0.25), (-0.15, 0.0, 0.12), "body", 0.06),
    ("shin_R", (-0.15, 0.0, 0.12), (-0.18, 0.03, 0.02), "thigh_R", 0.05),
    ("tail_1", (0, 0.18, 0.27), (0, 0.33, 0.20), "body", 0.05),
    ("tail_2", (0, 0.33, 0.20), (0, 0.50, 0.14), "tail_1", 0.04),
]
FISS_SMOOTH = 4          # passes de lissage des poids le long des arêtes
FISS_MAX_INFLUENCES = 3


def _seg_dist(p, a, b):
    ab = b - a
    t = max(0.0, min(1.0, (p - a).dot(ab) / max(ab.length_squared, 1e-9)))
    return (p - (a + ab * t)).length


def fissureur_weights(mesh, k):
    """Poids souples : os le plus proche (segment − rayon), lissés FISS_SMOOTH fois sur les arêtes."""
    me = mesh.data
    bones = [b for b in FISS_BONES if b[2] is not None]
    names = [b[0] for b in bones]
    segs = [(Vector(b[1]) * k, Vector(b[2]) * k, b[4] * k) for b in bones]
    n = len(me.vertices)
    w = []
    for v in me.vertices:
        d = [_seg_dist(v.co, a, b) - r for a, b, r in segs]
        row = [0.0] * len(names)
        row[d.index(min(d))] = 1.0
        w.append(row)
    adj = [[] for _ in range(n)]
    for e in me.edges:
        a, b = e.vertices
        adj[a].append(b)
        adj[b].append(a)
    for _ in range(FISS_SMOOTH):
        nxt = []
        for i in range(n):
            if not adj[i]:
                nxt.append(w[i])
                continue
            m = [0.0] * len(names)
            for j in adj[i]:
                for c in range(len(names)):
                    m[c] += w[j][c]
            nxt.append([0.5 * w[i][c] + 0.5 * m[c] / len(adj[i]) for c in range(len(names))])
        w = nxt
    groups = {name: mesh.vertex_groups.new(name=name) for name in names}
    counts = {}
    for i, row in enumerate(w):
        top = sorted(range(len(names)), key=lambda c: -row[c])[:FISS_MAX_INFLUENCES]
        total = sum(row[c] for c in top) or 1.0
        for c in top:
            if row[c] > 0.02:
                groups[names[c]].add([i], row[c] / total, "REPLACE")
        counts[names[top[0]]] = counts.get(names[top[0]], 0) + 1
    print("POIDS (os dominant)", dict(sorted(counts.items())))


def fissureur_clips():
    """Clips de la bête : lourde, organique (courbes souples), mêmes 6 noms que les autres ennemis. Le coup = les deux
    poings écrasés au sol (la fissure part de là, fissureur.gd) ; préparation = la bête se cabre, poings levés."""
    rest = {}
    breathe = {"chest@loc": (0, 0, 0.018), "chest": (-3, 0, 0), "head": (-4, 6, 0), "tail_1": (0, 8, 0),
               "tail_2": (0, 10, 0)}
    breathe2 = {"chest@loc": (0, 0, 0.004), "chest": (-1, 0, 0), "head": (2, -5, 0), "tail_1": (0, -7, 0),
                "tail_2": (0, -9, 0)}
    idle = (2.2, [(0.0, rest), (0.3, breathe), (0.62, breathe2), (1.0, rest)])

    # Marche lourde en diagonale : bras gauche + patte arrière droite ensemble ; le corps roule et pèse à chaque appui
    def step(side, phase):
        o = "R" if side == "L" else "L"
        fwd, back = -24.0, 18.0
        lift = phase == "lift"
        pose = {
            "arm_" + side: (fwd if lift else back * 0.3, 0, 0), "forearm_" + side: (-28 if lift else 0, 0, 0),
            "arm_" + o: (back if lift else fwd * 0.3, 0, 0), "forearm_" + o: (8 if lift else 0, 0, 0),
            "thigh_" + o: (-20 if lift else 12, 0, 0), "shin_" + o: (22 if lift else 0, 0, 0),
            "thigh_" + side: (16 if lift else -8, 0, 0),
            "chest": (2, 6 if side == "L" else -6, 5 if side == "L" else -5),
            "body@loc": (0, 0, 0.03 if lift else -0.02), "head": (-2, -5 if side == "L" else 5, 0),
            "tail_1": (0, -10 if side == "L" else 10, 0), "tail_2": (0, -14 if side == "L" else 14, 0),
        }
        return pose
    move = (0.95, [(0.0, step("L", "plant")), (0.25, step("L", "lift")), (0.5, step("R", "plant")),
                   (0.75, step("R", "lift")), (1.0, step("L", "plant"))])

    # Préparation : se cabre sur ses pattes arrière, poings levés, tête rejetée (la lave s'allume, fissureur.gd)
    rear = {"body": (-14, 0, 0), "body@loc": (0, 0.04, 0.06), "chest": (-12, 0, 0), "head": (-16, 0, 0),
            "arm_L": (-34, 0, 10), "forearm_L": (-30, 0, 0), "arm_R": (-34, 0, -10), "forearm_R": (-30, 0, 0),
            "thigh_L": (16, 0, 0), "thigh_R": (16, 0, 0), "shin_L": (-6, 0, 0), "shin_R": (-6, 0, 0),
            "tail_1": (8, 0, 0), "tail_2": (10, 0, 0)}
    rear_hi = dict(rear, chest=(-17, 0, 0), head=(-22, 0, 0), arm_L=(-44, 0, 12), arm_R=(-44, 0, -12))
    windup = (0.9, [(0.0, rest), (0.45, rear), (0.85, rear_hi), (1.0, rear_hi)])

    # Coup : les deux poings s'écrasent au sol devant lui, le corps plonge, tient (le sol se fend), puis se relève
    slam = {"body": (10, 0, 0), "body@loc": (0, -0.05, -0.08), "chest": (14, 0, 0), "head": (8, 0, 0),
            "arm_L": (-8, 0, 8), "forearm_L": (-16, 0, 0), "arm_R": (-8, 0, -8), "forearm_R": (-16, 0, 0),
            "thigh_L": (-8, 0, 0), "thigh_R": (-8, 0, 0), "tail_1": (-12, 0, 0), "tail_2": (-14, 0, 0)}
    settle = dict(slam, body=(6, 0, 0), chest=(9, 0, 0), head=(2, 0, 0))
    settle["body@loc"] = (0, -0.03, -0.05)
    attack = (0.75, [(0.0, rear_hi), (0.12, slam), (0.45, slam), (0.7, settle), (1.0, rest)])

    # Coup reçu : la masse encaisse, recule d'un bloc, la tête part en arrière
    jolt = {"chest": (-9, 0, 6), "head": (-14, 8, 0), "body@loc": (0, -0.06, 0.01), "arm_L": (8, 0, 0),
            "arm_R": (8, 0, 0), "tail_1": (0, 12, 0)}
    hit = (0.35, [(0.0, rest), (0.25, jolt), (1.0, rest)])

    # Mort : les bras cèdent l'un après l'autre, le ventre s'écrase au sol, la tête retombe, la queue se pose
    fold_l = {"arm_L": (-10, 0, 38), "forearm_L": (30, 0, 0), "chest": (10, 0, 12), "chest@loc": (0, 0, -0.08),
              "head": (10, -8, 0), "body@loc": (0, 0, -0.03)}
    flat = {"arm_L": (-18, 0, 55), "forearm_L": (40, 0, 0), "arm_R": (-18, 0, -55), "forearm_R": (40, 0, 0),
            "chest": (14, 0, 4), "chest@loc": (0, 0, -0.14), "head": (26, -14, 10), "body@loc": (0, 0, -0.13),
            "thigh_L": (-30, 0, 40), "thigh_R": (-30, 0, -40), "shin_L": (30, 0, 0), "shin_R": (30, 0, 0),
            "tail_1": (14, 0, 0), "tail_2": (10, 12, 0)}
    death = (1.2, [(0.0, rest), (0.12, jolt), (0.38, fold_l), (0.7, flat), (0.82, dict(flat, head=(30, -14, 10))),
                   (1.0, flat)])
    return {"idle": idle, "move": move, "attack_windup": windup, "attack": attack, "hit": hit, "death": death}


def rig_fissureur(src):
    bpy.ops.wm.read_factory_settings(use_empty=True)
    bpy.context.scene.render.fps = BE.FPS
    clips = fissureur_clips()
    mesh, _ = import_tripo(src)
    weld(mesh)
    k = CONFIG["fissureur"]["height"] / FISS_BRUT_H
    normalize_static(mesh, CONFIG["fissureur"]["height"])
    decimate(mesh, CONFIG["fissureur"]["tris"])
    rig = BE.make_rig([(b[0], tuple(c * k for c in b[1]), b[3]) for b in FISS_BONES])
    fissureur_weights(mesh, k)
    mesh.parent = rig
    mod = mesh.modifiers.new("Armature", "ARMATURE")
    mod.object = rig
    shrink_textures(mesh, "fissureur")
    BE.add_clips(rig, clips)
    return mesh, rig


RIGGERS = {"petard": rig_petard, "tank": rig_tank, "faucheur": rig_faucheur, "tireur": rig_tireur,
           "fissureur": rig_fissureur}


def main():
    enemy_id = next(a for a in sys.argv if a in RIGGERS)
    src = arg("--src")
    out = arg("--out", os.path.join(OUT_DIR, "enm_%s_tripo_rig.glb" % enemy_id))
    mesh, rig = RIGGERS[enemy_id](src)
    export(mesh, rig, out)


if __name__ == "__main__":
    main()
