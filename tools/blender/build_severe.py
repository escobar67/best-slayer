"""Construit le modèle jouable de Sévère à partir du GLB brut (statue en T, sans squelette).

Usage :  python3 tools/blender/build_severe.py <severe_raw.glb> <chr_severe_rig.glb> [--texture-from <ancien.glb>]
         (module `bpy` de Blender, ou `blender -b -P tools/blender/build_severe.py -- <in> <out>`)

Reconstruction complète (texture repeinte et épines conservées) :
    cp assets/models/characters/chr_severe_rig.glb /tmp/severe_peint.glb
    python3 tools/blender/build_severe.py assets/models/characters/source/severe_raw.glb \
        assets/models/characters/chr_severe_rig.glb --texture-from /tmp/severe_peint.glb
    python3 tools/blender/build_severe_epines.py
    python3 tools/blender/align_faces.py severe /tmp/visages --apply   # visage recalé sur le relief
La décimation est déterministe (mêmes sommets, mêmes UV) : la texture repeinte par `reproject_reference.py` se
recopie telle quelle (`--texture-from`), sans relancer la reprojection.

Étapes :
  1. nettoyage : soudure des sommets dédoublés, normales recalculées, décimation (~30 000 triangles), trous bouchés,
     UV aberrantes neutralisées, couche intérieure des plis retirée (triangle sombre sur le front) ;
  2. matériau : le brut sort en métal à 100 % (noir en jeu) -> non métallique, double face (cape), texture 2048 ;
  3. mise à l'échelle (1,95 m), pieds à y = 0 ;
  4. squelette simple (bassin, buste, tête, bras, deux os de robe) et poids calculés par zones ;
  5. animations de lévitation écrites à la main (Sévère flotte : pas de cycle de marche).

Tous les os sont verticaux au repos : leurs axes locaux suivent les axes du monde, ce qui permet d'écrire les poses
en angles « monde » (X = tangage, Y = roulis, Z = lacet). Le personnage regarde vers -Y (Blender), sa gauche est +X.
"""
import math
import sys

import bpy
import bmesh  # noqa: E402 (module de Blender, disponible après bpy)
import numpy as np
from mathutils import Euler, Matrix, Vector
from mathutils.bvhtree import BVHTree

TEXTURE_FROM = sys.argv[sys.argv.index("--texture-from") + 1] if "--texture-from" in sys.argv else None
ARGS = [a for a in sys.argv[1:] if a.endswith(".glb") and a != TEXTURE_FROM]
SRC, OUT = ARGS[-2], ARGS[-1]
HEIGHT = 1.95
TARGET_TRIS = 30000
FPS = 30

bpy.ops.wm.read_factory_settings(use_empty=True)
bpy.ops.import_scene.gltf(filepath=SRC)
scene = bpy.context.scene
scene.render.fps = FPS
body = [o for o in scene.objects if o.type == "MESH"][0]
for o in list(scene.objects):
    if o is not body:
        body.parent = None if body.parent is o else body.parent
bpy.context.view_layer.objects.active = body
body.select_set(True)
bpy.ops.object.parent_clear(type="CLEAR_KEEP_TRANSFORM")
for o in list(scene.objects):
    if o is not body:
        bpy.data.objects.remove(o, do_unlink=True)

# --- 1. nettoyage et décimation ------------------------------------------------------
bpy.ops.object.transform_apply(location=True, rotation=True, scale=True)
bpy.ops.object.mode_set(mode="EDIT")
bpy.ops.mesh.select_all(action="SELECT")
bpy.ops.mesh.remove_doubles(threshold=0.00002)
bpy.ops.mesh.normals_make_consistent(inside=False)
bpy.ops.object.mode_set(mode="OBJECT")
tris = sum(len(p.vertices) - 2 for p in body.data.polygons)
mod = body.modifiers.new("decimate", "DECIMATE")
mod.ratio = min(1.0, TARGET_TRIS / tris)
mod.delimit = {"UV"}
bpy.ops.object.modifier_apply(modifier=mod.name)
print("TRIS", tris, "->", sum(len(p.vertices) - 2 for p in body.data.polygons))
# Trous laissés par la soudure et la décimation (2026-11-14) : on voyait au travers de petits triangles gris sur
# les joues. On bouche les trous de 3 à 8 côtés ; chaque coin d'une face ajoutée reprend l'UV de son sommet sur une
# face voisine (couleur de la peau autour, sans étirer la texture entre deux îles d'UV).
bpy.ops.object.mode_set(mode="EDIT")
bpy.ops.mesh.select_all(action="DESELECT")
bpy.ops.mesh.select_non_manifold(extend=False, use_wire=False, use_boundary=True, use_multi_face=False,
                                 use_non_contiguous=False, use_verts=False)
# fentes : bords libres dont les sommets se touchent presque -> soudés (seuls les sommets de bord bougent)
bpy.ops.mesh.remove_doubles(threshold=0.004)
bpy.ops.object.mode_set(mode="OBJECT")
before = len(body.data.polygons)
bpy.ops.object.mode_set(mode="EDIT")
bpy.ops.mesh.select_all(action="DESELECT")
bpy.ops.mesh.select_non_manifold(extend=False, use_wire=False, use_boundary=True, use_multi_face=False,
                                 use_non_contiguous=False, use_verts=False)
bpy.ops.mesh.fill_holes(sides=8)
bpy.ops.mesh.quads_convert_to_tris()
# les faces ajoutées et quelques faces de la décimation sortaient retournées (triangle sombre sur le front, vu en jeu
# le 2026-11-14) : on remet toutes les normales vers l'extérieur
bpy.ops.mesh.select_all(action="SELECT")
bpy.ops.mesh.normals_make_consistent(inside=False)
bpy.ops.object.mode_set(mode="OBJECT")
mesh_data = body.data
uv_layer = mesh_data.uv_layers.active.data
known = {}
added = [p for p in mesh_data.polygons if p.index >= before or len(p.vertices) > 3]
added_ids = {p.index for p in added}
for poly in mesh_data.polygons:
    if poly.index in added_ids:
        continue
    for li in poly.loop_indices:
        known.setdefault(mesh_data.loops[li].vertex_index, uv_layer[li].uv.copy())
for poly in added:
    corner = next((known[mesh_data.loops[li].vertex_index] for li in poly.loop_indices
                   if mesh_data.loops[li].vertex_index in known), None)
    for li in poly.loop_indices:
        uv_layer[li].uv = corner if corner is not None else uv_layer[li].uv
print("TROUS bouchés :", len(mesh_data.polygons) - before, "faces")
# Faces aux UV aberrantes (2026-11-14) : après décimation, quelques petites faces ont un coin dans une île d'UV et un
# autre dans une île lointaine ; elles affichent une bande de texture étrangère (taches grises sur les joues). Une
# face dont l'aire en UV est démesurée par rapport à son aire 3D prend, à tous ses coins, l'UV d'une face voisine
# saine : elle devient unie, de la couleur de la peau ou du tissu autour. Les UV sont par coin de face : les
# voisines ne bougent pas, et la texture repeinte reste valable pour toutes les autres faces.
uv_area = np.zeros(len(mesh_data.polygons))
area3d = np.array([p.area for p in mesh_data.polygons])
for poly in mesh_data.polygons:
    pts2 = [uv_layer[li].uv for li in poly.loop_indices]
    uv_area[poly.index] = abs(sum(pts2[i].x * pts2[i - 1].y - pts2[i - 1].x * pts2[i].y
                                  for i in range(len(pts2)))) / 2
ratio = uv_area / np.maximum(area3d, 1e-9)
bad = ratio > 25 * np.median(ratio[ratio > 0])
healthy_uv = {}
for poly in mesh_data.polygons:
    if not bad[poly.index]:
        for li in poly.loop_indices:
            healthy_uv.setdefault(mesh_data.loops[li].vertex_index, uv_layer[li].uv.copy())
fixed_faces = 0
for poly in mesh_data.polygons:
    if not bad[poly.index]:
        continue
    corner = next((healthy_uv[mesh_data.loops[li].vertex_index] for li in poly.loop_indices
                   if mesh_data.loops[li].vertex_index in healthy_uv), None)
    if corner is None:
        continue
    for li in poly.loop_indices:
        uv_layer[li].uv = corner
    fixed_faces += 1
print("UV aberrantes neutralisées :", fixed_faces, "faces")
# Plis (2026-11-14) : par endroits, le maillage généré se replie sur lui-même ; une seconde couche, de sens opposé,
# double la peau à quelques millimètres et la traverse (triangle sombre sur le front : le matériau est double face, la
# seconde couche ressort par plaques avec la texture d'une autre île d'UV). L'orientation des faces n'est pas fiable sur
# ce maillage (l'arrière du crâne est lui aussi retourné) : on compare plutôt l'ouverture des deux couches, la part de
# rayons qui partent de la face et s'échappent sans rien toucher. Celle qui regarde l'intérieur du corps (rayons
# arrêtés par l'autre côté du crâne) est retirée ; l'autre couche reste visible des deux côtés (double face), ce qui
# ne laisse aucun trou. Les deux faces d'une étoffe fine regardent l'extérieur et s'ouvrent autant : elles restent.
FOLD = 0.004   # écart maximal entre les deux couches d'un pli (unités du brut, ~8 mm une fois à l'échelle)
RAYS = [Vector((math.sin(t) * math.cos(a), math.sin(t) * math.sin(a), math.cos(t)))
        for t, a in [(0.0, 0.0)] + [(0.45, k * 2.0944) for k in range(3)] + [(0.9, 1.0472 + k * 1.2566) for k in range(5)]]
bm = bmesh.new()
bm.from_mesh(mesh_data)
bm.faces.ensure_lookup_table()
bm.normal_update()
tree = BVHTree.FromBMesh(bm)
_open = {}


def openness(index):
    """Part des rayons (cône de 50° autour de la normale) qui quittent le modèle sans rien toucher."""
    if index not in _open:
        face = bm.faces[index]
        n = face.normal
        start = face.calc_center_median() + n * FOLD
        basis = n.to_track_quat("Z", "Y").to_matrix()
        _open[index] = sum(tree.ray_cast(start, basis @ r, 4.0)[0] is None for r in RAYS) / len(RAYS)
    return _open[index]


inner = []
for face in bm.faces:
    n = face.normal
    if n.length < 0.5:
        continue
    c = face.calc_center_median()
    for d in (n, -n):
        hit, hit_n, idx, _ = tree.ray_cast(c + d * 1e-5, d, FOLD)
        if hit is not None and idx != face.index and hit_n.dot(n) < -0.5:
            if openness(face.index) + 0.25 < openness(idx):
                inner.append(face)
            break
bmesh.ops.delete(bm, geom=inner, context="FACES")
bm.to_mesh(mesh_data)
bm.free()
print("PLIS retirés :", len(inner), "faces (couche intérieure d'un pli)")
bpy.ops.object.shade_smooth()

# --- 2. matériau ---------------------------------------------------------------------
mat = body.data.materials[0]
mat.name = "Severe"
mat.use_backface_culling = False
nodes = mat.node_tree.nodes
bsdf = next(n for n in nodes if n.type == "BSDF_PRINCIPLED")
for socket in ("Metallic", "Roughness"):
    for link in list(bsdf.inputs[socket].links):
        mat.node_tree.links.remove(link)
bsdf.inputs["Metallic"].default_value = 0.0
bsdf.inputs["Roughness"].default_value = 0.82
base = bsdf.inputs["Base Color"].links[0].from_node.image
for image in list(bpy.data.images):
    if image is base:
        image.scale(2048, 2048)
        image.name = "severe_albedo"
    elif image.users == 0 or image is not base:
        for node in [n for n in nodes if n.type == "TEX_IMAGE" and n.image is image]:
            nodes.remove(node)
        bpy.data.images.remove(image)

# --- 3. échelle ----------------------------------------------------------------------
co = np.array([v.co[:] for v in body.data.vertices])
scale = HEIGHT / (co[:, 2].max() - co[:, 2].min())
offset = Vector((-(co[:, 0].max() + co[:, 0].min()) / 2, 0.0, -co[:, 2].min()))
body.data.transform(Matrix.Scale(scale, 4) @ Matrix.Translation(offset))
body.name = "Severe"
body.data.name = "Severe"
co = np.array([v.co[:] for v in body.data.vertices])
# coordonnées normalisées (hauteur 0..1) pour décrire les zones indépendamment de l'échelle
u = co / HEIGHT
ux, uy, uz = u[:, 0], u[:, 1], u[:, 2]

# --- 4. squelette et poids -----------------------------------------------------------
BONES = {  # nom : (tête normalisée, parent)
    "Hips": ((0, 0, 0.52), None),
    "Spine": ((0, 0, 0.60), "Hips"),
    "Spine2": ((0, 0, 0.72), "Spine"),
    "Neck": ((0, 0, 0.845), "Spine2"),
    "Head": ((0, 0, 0.885), "Neck"),
    # épaules (2026-11-14) : une part de l'abaissement du bras passe par l'épaule, ce qui évite d'écraser le
    # maillage au creux de l'aisselle quand le bras tombe le long du corps
    "LeftShoulder": ((0.07, -0.03, 0.82), "Spine2"),
    "RightShoulder": ((-0.07, -0.03, 0.82), "Spine2"),
    "LeftArm": ((0.165, -0.03, 0.82), "LeftShoulder"),
    "LeftForeArm": ((0.30, -0.03, 0.82), "LeftArm"),
    "LeftHand": ((0.41, -0.03, 0.82), "LeftForeArm"),
    "RightArm": ((-0.165, -0.03, 0.82), "RightShoulder"),
    "RightForeArm": ((-0.30, -0.03, 0.82), "RightArm"),
    "RightHand": ((-0.41, -0.03, 0.82), "RightForeArm"),
    "Robe1": ((0, 0, 0.50), "Hips"),
    "Robe2": ((0, 0, 0.27), "Robe1"),
}
arm_data = bpy.data.armatures.new("Severe_Rig")
rig = bpy.data.objects.new("Severe_Rig", arm_data)
scene.collection.objects.link(rig)
bpy.context.view_layer.objects.active = rig
bpy.ops.object.mode_set(mode="EDIT")
for name, (head, parent) in BONES.items():
    bone = arm_data.edit_bones.new(name)
    bone.head = Vector(head) * HEIGHT
    bone.tail = bone.head + Vector((0, 0, 0.06))
    bone.roll = 0.0
    if parent:
        bone.parent = arm_data.edit_bones[parent]
bpy.ops.object.mode_set(mode="OBJECT")


def ramp(value, start, end):
    """0 avant `start`, 1 après `end`, transition douce entre les deux."""
    t = np.clip((value - start) / (end - start), 0.0, 1.0)
    return t * t * (3 - 2 * t)


weights = {name: np.zeros(len(co)) for name in BONES}
# colonne : robe basse -> robe haute -> bassin -> buste -> cou -> tête
weights["Robe2"] = 1 - ramp(uz, 0.20, 0.34)
weights["Robe1"] = ramp(uz, 0.20, 0.34) * (1 - ramp(uz, 0.44, 0.56))
weights["Hips"] = ramp(uz, 0.44, 0.56) * (1 - ramp(uz, 0.56, 0.64))
weights["Spine"] = ramp(uz, 0.56, 0.64) * (1 - ramp(uz, 0.66, 0.76))
weights["Spine2"] = ramp(uz, 0.66, 0.76) * (1 - ramp(uz, 0.835, 0.865))
weights["Neck"] = ramp(uz, 0.835, 0.865) * (1 - ramp(uz, 0.875, 0.90))
weights["Head"] = ramp(uz, 0.875, 0.90)
# bras : le tube nu au-delà de l'épaule, au-dessus des pans de cape
for side, sign in (("Left", 1.0), ("Right", -1.0)):
    x = ux * sign
    # transition plus large qu'avant (0,135 -> 0,215) : la torsion de l'épaule se répartit sur plus de sommets
    in_arm = ramp(x, 0.135, 0.215) * ramp(uz, 0.765, 0.795)
    # épaule : haut du buste au-dessus de l'aisselle, entre le cou et le bras
    in_shoulder = ramp(x, 0.085, 0.150) * ramp(uz, 0.785, 0.815) * (1 - in_arm)
    fore = ramp(x, 0.285, 0.315)
    hand = ramp(x, 0.395, 0.425)
    for name in weights:
        weights[name] *= 1 - in_arm - in_shoulder
    weights[side + "Shoulder"] = in_shoulder
    weights[side + "Arm"] = in_arm * (1 - fore)
    weights[side + "ForeArm"] = in_arm * fore * (1 - hand)
    weights[side + "Hand"] = in_arm * hand
total = sum(weights.values())
for name, values in weights.items():
    group = body.vertex_groups.new(name=name)
    normalized = values / total
    for index in np.nonzero(normalized > 0.003)[0]:
        group.add([int(index)], float(normalized[index]), "REPLACE")
body.parent = rig
body.modifiers.new("Armature", "ARMATURE").object = rig

# --- 5. animations -------------------------------------------------------------------
# Une pose = {os: (rx, ry, rz) en degrés, axes monde} ; "Hips_loc" = décalage du bassin en mètres (x, y, z).
# Rappels : rx > 0 penche vers l'arrière (le haut part en +Y) ; pour le bras gauche, ry > 0 l'abaisse et rz < 0
# l'amène vers l'avant ; le bras droit est miroir (signes opposés), d'où la fonction `arms`.
BASIS = Matrix(((1, 0, 0), (0, 0, -1), (0, 1, 0)))  # colonnes = axes locaux d'un os vertical exprimés dans le monde


def local_quat(rx, ry, rz):
    world = Euler((math.radians(rx), math.radians(ry), math.radians(rz)), "XYZ").to_matrix()
    return (BASIS.inverted() @ world @ BASIS).to_quaternion()


SHOULDER_SHARE = 0.22  # part de l'abaissement (ou de l'élévation) du bras prise par l'épaule


def _arm(sign, down, forward, elbow, twist):
    """Un bras : l'épaule prend SHOULDER_SHARE de `down`, le bras le reste (angles monde, miroir pour la droite)."""
    shoulder = down * SHOULDER_SHARE
    side = "Left" if sign > 0 else "Right"
    return {
        side + "Shoulder": (0, sign * shoulder, 0),
        side + "Arm": (twist, sign * (down - shoulder), -sign * forward),
        side + "ForeArm": (0, 0, -sign * elbow),
    }


def arms(down=76.0, forward=14.0, elbow=24.0, twist=0.0, left=None, right=None):
    """Bras : `down` degrés sous l'horizontale (90 = le long du corps), `forward` vers l'avant, coude plié vers
    l'avant. `left` / `right` = (down, forward, elbow[, twist]) pour un seul bras."""
    pose = _arm(1.0, down, forward, elbow, twist)
    pose.update(_arm(-1.0, down, forward, elbow, twist))
    if left:
        pose.update(_arm(1.0, left[0], left[1], left[2], left[3] if len(left) > 3 else 0))
    if right:
        pose.update(_arm(-1.0, right[0], right[1], right[2], right[3] if len(right) > 3 else 0))
    return pose


## Sens du tangage des os du corps (2026-11-14) : vu de profil en jeu, `robe` < 0 portait les jambes VERS L'AVANT
## (genoux qui semblaient pliés à l'envers en déplacement) et `lean` / `spine` < 0 renversaient le buste vers
## l'arrière pendant le dash, à l'opposé des intentions écrites ici. On inverse le tangage des os du buste, de la
## tête et de la robe pour que les valeurs gardent leur sens documenté (les bras ne sont pas concernés).
PITCH = -1.0


def pose(spine=0.0, head=0.0, robe=0.0, robe_tip=None, lift=0.0, lean=0.0, yaw=0.0, back=0.0, **arm_args):
    """Pose complète. `spine` < 0 = buste penché en avant ; `robe` < 0 = robe (et jambes) qui traînent vers
    l'arrière ; `lean` < 0 = tout le corps incliné vers l'avant."""
    out = arms(**arm_args)
    tip = robe * 1.3 if robe_tip is None else robe_tip
    out.update({
        "Hips": (PITCH * lean, 0, yaw), "Spine": (PITCH * spine * 0.5, 0, 0), "Spine2": (PITCH * spine * 0.5, 0, 0),
        "Neck": (PITCH * head * 0.4, 0, 0), "Head": (PITCH * head * 0.6, 0, 0),
        "Robe1": (PITCH * robe, 0, 0), "Robe2": (PITCH * tip, 0, 0),
        "Hips_loc": (0, back, lift),
    })
    return out


# Repos (2026-11-14) : bras relâchés le long du corps (76° sous l'horizontale, ~14° de la verticale), avant-bras
# un peu fléchis, mains devant, épaules basses. Avant : 38°, d'où l'air de T-pose. Durées des clips inchangées
# (le code règle la vitesse de lecture sur la durée de chaque clip).
REST_ARMS = dict(down=76, forward=14, elbow=24)
IDLE = pose(**REST_ARMS)
# lévitation : bras un peu écartés et en arrière, paumes vers le sol, comme portée par l'air
AIR = pose(spine=4, head=5, robe=3, robe_tip=-4, down=68, forward=-6, elbow=20)
REST_L = (74, 12, 26)   # bras qui ne lance pas : reste bas pendant les attaques
CLIPS = {
    # boucles
    "Idle_Loop": (2.6, True, [
        (0.0, IDLE),
        (0.5, pose(spine=1.5, head=1, robe=1.5, lift=0.035, down=73, forward=16, elbow=28)),
        (1.0, IDLE)]),
    # déplacement : elle glisse, buste un peu en avant, bras bas et en arrière, robe qui traîne
    "Float_Loop": (1.4, True, [
        (0.0, pose(spine=-7, head=6, robe=-12, lift=0.0, down=72, forward=-16, elbow=18)),
        (0.5, pose(spine=-8, head=6, robe=-15, robe_tip=-24, lift=0.03, down=70, forward=-20, elbow=22)),
        (1.0, pose(spine=-7, head=6, robe=-12, lift=0.0, down=72, forward=-16, elbow=18))]),
    "Hover_Loop": (1.8, True, [
        (0.0, AIR),
        (0.5, pose(spine=5, head=4, robe=-3, robe_tip=5, lift=0.03, down=64, forward=-2, elbow=24)),
        (1.0, AIR)]),
    # élévation (remplace le saut) : les bras s'ouvrent un peu vers le bas, le buste se cambre
    "Rise": (0.45, False, [
        (0.0, pose(spine=-4, head=-4, robe=2, lift=-0.05, down=74, forward=16, elbow=28)),
        (0.45, pose(spine=7, head=8, robe=-6, robe_tip=-12, lift=0.05, down=56, forward=-10, elbow=14)),
        (1.0, AIR)]),
    # attaque aérienne : bras levés (armement), puis rabattus vers le sol, buste penché
    "Air_Cast": (0.60, False, [
        (0.0, AIR),
        (0.30, pose(spine=10, head=10, robe=-5, lift=0.06, down=-55, forward=12, elbow=24)),
        (0.48, pose(spine=-16, head=-12, robe=8, robe_tip=12, lift=-0.04, down=62, forward=58, elbow=10)),
        (0.75, pose(spine=-13, head=-10, robe=5, robe_tip=9, lift=-0.02, down=66, forward=48, elbow=14)),
        (1.0, AIR)]),
    # atterrissage doux : la robe se pose et gonfle, les bras freinent
    "Land": (0.50, False, [
        (0.0, pose(spine=3, head=-4, robe=5, robe_tip=10, lift=0.0, down=60, forward=8, elbow=18)),
        (0.35, pose(spine=-4, head=-6, robe=-4, robe_tip=-9, lift=-0.05, down=66, forward=18, elbow=28)),
        (1.0, IDLE)]),
    # combo : croissant gauche, croissant droit, séparation (le bras qui lance balaie à l'horizontale)
    "Cast_Left": (0.40, False, [
        (0.0, pose(yaw=12, spine=2, left=(40, -28, 44), right=REST_L)),
        (0.40, pose(yaw=-14, spine=-5, head=-3, robe=-5, left=(10, 80, 6), right=(72, -10, 24))),
        (0.70, pose(yaw=-10, spine=-4, robe=-3, left=(24, 70, 12), right=(73, -6, 24))),
        (1.0, IDLE)]),
    "Cast_Right": (0.40, False, [
        (0.0, pose(yaw=-12, spine=2, right=(40, -28, 44), left=REST_L)),
        (0.40, pose(yaw=14, spine=-5, head=-3, robe=-5, right=(10, 80, 6), left=(72, -10, 24))),
        (0.70, pose(yaw=10, spine=-4, robe=-3, right=(24, 70, 12), left=(73, -6, 24))),
        (1.0, IDLE)]),
    "Cast_Split": (0.60, False, [
        # armement : avant-bras croisés devant le buste, sans traverser la robe
        (0.0, pose(spine=-7, head=-5, down=44, forward=62, elbow=44)),
        (0.30, pose(spine=-9, head=-7, robe=4, down=40, forward=68, elbow=50)),
        (0.50, pose(spine=8, head=6, robe=-8, lift=0.05, down=8, forward=-6, elbow=8)),
        (0.78, pose(spine=6, head=5, robe=-5, lift=0.03, down=20, forward=-4, elbow=12)),
        (1.0, IDLE)]),
    # dash : elle file, buste incliné vers l'avant (sans se coucher), bras et robe en arrière
    "Dash": (0.30, False, [
        (0.0, pose(lean=-6, spine=-8, head=7, robe=-8, down=70, forward=-12, elbow=14)),
        (0.35, pose(lean=-13, spine=-11, head=13, robe=-14, robe_tip=-20, down=74, forward=-34, elbow=10)),
        (0.80, pose(lean=-11, spine=-9, head=11, robe=-12, robe_tip=-17, down=73, forward=-28, elbow=12)),
        (1.0, pose(spine=-4, robe=4, robe_tip=8, **REST_ARMS))]),
    # sceau de braise : une main se lève, l'autre désigne le sol devant elle
    "Seal": (0.50, False, [
        (0.0, IDLE),
        (0.30, pose(spine=4, head=-4, left=(-40, 22, 34), right=(70, 18, 30))),
        (0.55, pose(spine=-9, head=-9, robe=-4, left=(58, 56, 8), right=(74, -10, 18))),
        (0.80, pose(spine=-7, head=-7, left=(60, 50, 12), right=(74, -6, 20))),
        (1.0, IDLE)]),
    # couronne ardente : montée des bras pendant la charge, puis projection vers l'avant
    "Charge": (1.0, False, [
        (0.0, IDLE),
        (0.35, pose(spine=4, head=3, robe=-3, lift=0.03, down=40, forward=16, elbow=34)),
        (1.0, pose(spine=10, head=7, robe=-8, robe_tip=-14, lift=0.09, down=-44, forward=16, elbow=34))]),
    "Crown": (0.72, False, [
        (0.0, pose(spine=10, head=7, robe=-8, lift=0.09, down=-44, forward=16, elbow=34)),
        (0.22, pose(spine=-14, head=-7, robe=9, robe_tip=16, lift=0.02, back=0.05, down=14, forward=80, elbow=4)),
        (0.70, pose(spine=-11, head=-5, robe=6, robe_tip=11, lift=0.02, down=20, forward=74, elbow=8)),
        (1.0, IDLE)]),
    # réactions
    "Hit_Chest": (0.26, False, [
        (0.0, IDLE),
        (0.30, pose(spine=11, head=-9, robe=-8, back=0.06, down=58, forward=30, elbow=40)),
        (1.0, IDLE)]),
    "Death01": (0.85, False, [
        (0.0, IDLE),
        (0.30, pose(spine=12, head=14, robe=-6, lift=0.08, down=50, forward=-6, elbow=14)),
        (1.0, pose(lean=-30, spine=-40, head=-26, robe=26, robe_tip=34, lift=-0.62, down=80, forward=22, elbow=30))]),
}

rig.animation_data_create()
bpy.context.view_layer.objects.active = rig
bpy.ops.object.mode_set(mode="POSE")
for pbone in rig.pose.bones:
    pbone.rotation_mode = "QUATERNION"
tracks = []
for name, (duration, loop, keys) in CLIPS.items():
    action = bpy.data.actions.new(name)
    action.use_fake_user = True
    rig.animation_data.action = action
    frames = max(2, round(duration * FPS))
    previous = {}
    for t, key in keys:
        frame = 1 + round(t * frames)
        for bone_name, value in key.items():
            if bone_name == "Hips_loc":
                pbone = rig.pose.bones["Hips"]
                # axes locaux de l'os : X = monde X, Y = monde Z, Z = monde -Y
                pbone.location = Vector((value[0], value[2], -value[1]))
                pbone.keyframe_insert("location", frame=frame)
                continue
            pbone = rig.pose.bones[bone_name]
            quat = local_quat(*value)
            if bone_name in previous and previous[bone_name].dot(quat) < 0:
                quat.negate()
            previous[bone_name] = quat.copy()
            pbone.rotation_quaternion = quat
            pbone.keyframe_insert("rotation_quaternion", frame=frame)
    for layer in action.layers:
        for strip in layer.strips:
            for bag in strip.channelbags:
                for curve in bag.fcurves:
                    for point in curve.keyframe_points:
                        point.interpolation = "BEZIER"
                        point.handle_left_type = point.handle_right_type = "AUTO_CLAMPED"
                    curve.update()
    track = rig.animation_data.nla_tracks.new()
    track.name = name
    track.strips.new(name, 1, action)
    tracks.append(track)
    print("CLIP", name, frames)
rig.animation_data.action = None
bpy.ops.object.mode_set(mode="OBJECT")

bpy.ops.export_scene.gltf(
    filepath=OUT, export_format="GLB", export_image_format="WEBP", export_image_quality=88,
    export_animations=True, export_animation_mode="NLA_TRACKS", export_force_sampling=True,
    export_optimize_animation_size=True, export_skins=True, export_yup=True, export_tangents=False,
    export_apply=False, export_materials="EXPORT",
)
if TEXTURE_FROM:
    # Recopie la texture repeinte (reproject_reference.py) de l'ancien GLB : mêmes UV, voir l'en-tête.
    import os
    sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
    from glb_edit import Glb

    def _base_image(glb):
        texture = glb.json["textures"][glb.material("Severe")["pbrMetallicRoughness"]["baseColorTexture"]["index"]]
        source = texture.get("source", texture.get("extensions", {}).get("EXT_texture_webp", {}).get("source"))
        return glb.json["images"][source]

    old, new = Glb.load(TEXTURE_FROM), Glb.load(OUT)
    old_image, new_image = _base_image(old), _base_image(new)
    new.views[new_image["bufferView"]] = old.views[old_image["bufferView"]]
    new_image["mimeType"] = old_image["mimeType"]
    new_image["name"] = old_image.get("name", new_image.get("name"))  # même fichier extrait par Godot
    new.save(OUT)
    print("TEXTURE recopiée depuis", TEXTURE_FROM)
if "--blend" in sys.argv:
    bpy.ops.wm.save_as_mainfile(filepath=OUT.replace(".glb", ".blend"))
print("OK", OUT)
