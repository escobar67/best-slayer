"""Construit le modèle jouable de Sévère à partir du GLB brut (statue en T, sans squelette).

Usage :  python3 tools/blender/build_severe.py <severe_raw.glb> <chr_severe_rig.glb>
         (module `bpy` de Blender, ou `blender -b -P tools/blender/build_severe.py -- <in> <out>`)

Étapes :
  1. nettoyage : soudure des sommets dédoublés, normales recalculées, décimation (~30 000 triangles) ;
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
import numpy as np
from mathutils import Euler, Matrix, Vector

ARGS = [a for a in sys.argv[1:] if a.endswith(".glb")]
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
bpy.ops.object.shade_smooth()
print("TRIS", tris, "->", sum(len(p.vertices) - 2 for p in body.data.polygons))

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
    "LeftArm": ((0.165, -0.03, 0.82), "Spine2"),
    "LeftForeArm": ((0.30, -0.03, 0.82), "LeftArm"),
    "LeftHand": ((0.41, -0.03, 0.82), "LeftForeArm"),
    "RightArm": ((-0.165, -0.03, 0.82), "Spine2"),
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
    in_arm = ramp(x, 0.150, 0.195) * ramp(uz, 0.770, 0.790)
    fore = ramp(x, 0.285, 0.315)
    hand = ramp(x, 0.395, 0.425)
    for name in weights:
        weights[name] *= 1 - in_arm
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


def arms(down=38.0, forward=12.0, elbow=18.0, twist=0.0, left=None, right=None):
    """Bras symétriques : `down` degrés sous l'horizontale, `forward` vers l'avant, coude plié vers l'avant."""
    pose = {
        "LeftArm": (twist, down, -forward), "RightArm": (twist, -down, forward),
        "LeftForeArm": (0, 0, -elbow), "RightForeArm": (0, 0, elbow),
    }
    if left:
        pose.update({"LeftArm": (left[3] if len(left) > 3 else 0, left[0], -left[1]), "LeftForeArm": (0, 0, -left[2])})
    if right:
        pose.update({"RightArm": (right[3] if len(right) > 3 else 0, -right[0], right[1]), "RightForeArm": (0, 0, right[2])})
    return pose


def pose(spine=0.0, head=0.0, robe=0.0, robe_tip=None, lift=0.0, lean=0.0, yaw=0.0, back=0.0, **arm_args):
    """Pose complète. `spine` < 0 = buste penché en avant ; `robe` < 0 = robe qui traîne vers l'arrière."""
    out = arms(**arm_args)
    out.update({
        "Hips": (lean, 0, yaw), "Spine": (spine * 0.5, 0, 0), "Spine2": (spine * 0.5, 0, 0),
        "Neck": (head * 0.4, 0, 0), "Head": (head * 0.6, 0, 0),
        "Robe1": (robe, 0, 0), "Robe2": (robe * 1.3 if robe_tip is None else robe_tip, 0, 0),
        "Hips_loc": (0, back, lift),
    })
    return out


REST_ARMS = dict(down=38, forward=12, elbow=18)
IDLE = pose(**REST_ARMS)
AIR = pose(spine=5, head=6, robe=3, robe_tip=-4, down=44, forward=-8, elbow=16)
CLIPS = {
    # boucles
    "Idle_Loop": (2.6, True, [
        (0.0, IDLE),
        (0.5, pose(spine=1.5, head=1, robe=1.5, lift=0.035, down=34, forward=12, elbow=20)),
        (1.0, IDLE)]),
    "Float_Loop": (1.4, True, [
        (0.0, pose(spine=-9, head=7, robe=-13, lift=0.0, down=52, forward=-14, elbow=14)),
        (0.5, pose(spine=-11, head=8, robe=-17, robe_tip=-27, lift=0.03, down=56, forward=-18, elbow=18)),
        (1.0, pose(spine=-9, head=7, robe=-13, lift=0.0, down=52, forward=-14, elbow=14))]),
    "Hover_Loop": (1.8, True, [
        (0.0, AIR),
        (0.5, pose(spine=6, head=5, robe=-3, robe_tip=5, lift=0.03, down=38, forward=-4, elbow=20)),
        (1.0, AIR)]),
    # élévation (remplace le saut) : les bras s'ouvrent, le buste se cambre, la robe s'étire vers le bas
    "Rise": (0.45, False, [
        (0.0, pose(spine=-4, head=-4, robe=2, lift=-0.05, down=50, forward=16, elbow=26)),
        (0.45, pose(spine=8, head=10, robe=-6, robe_tip=-12, lift=0.05, down=24, forward=-12, elbow=8)),
        (1.0, AIR)]),
    # attaque aérienne : bras levés (armement), puis rabattus vers le sol, buste penché
    "Air_Cast": (0.60, False, [
        (0.0, AIR),
        (0.30, pose(spine=12, head=12, robe=-5, lift=0.06, down=-62, forward=10, elbow=20)),
        (0.48, pose(spine=-20, head=-16, robe=9, robe_tip=14, lift=-0.04, down=58, forward=62, elbow=8)),
        (0.75, pose(spine=-17, head=-14, robe=6, robe_tip=10, lift=-0.02, down=54, forward=56, elbow=10)),
        (1.0, AIR)]),
    # atterrissage doux : la robe se pose et gonfle, les bras freinent
    "Land": (0.50, False, [
        (0.0, pose(spine=3, head=-4, robe=5, robe_tip=10, lift=0.0, down=20, forward=8, elbow=14)),
        (0.35, pose(spine=-4, head=-6, robe=-4, robe_tip=-9, lift=-0.05, down=30, forward=18, elbow=24)),
        (1.0, IDLE)]),
    # combo : croissant gauche, croissant droit, séparation
    "Cast_Left": (0.40, False, [
        (0.0, pose(yaw=14, spine=2, left=(20, -30, 40), right=(44, 6, 20))),
        (0.40, pose(yaw=-16, spine=-6, head=-3, robe=-5, left=(6, 84, 4), right=(50, -16, 22))),
        (0.70, pose(yaw=-12, spine=-5, robe=-3, left=(8, 76, 8), right=(48, -10, 20))),
        (1.0, IDLE)]),
    "Cast_Right": (0.40, False, [
        (0.0, pose(yaw=-14, spine=2, right=(20, -30, 40), left=(44, 6, 20))),
        (0.40, pose(yaw=16, spine=-6, head=-3, robe=-5, right=(6, 84, 4), left=(50, -16, 22))),
        (0.70, pose(yaw=12, spine=-5, robe=-3, right=(8, 76, 8), left=(48, -10, 20))),
        (1.0, IDLE)]),
    "Cast_Split": (0.60, False, [
        (0.0, pose(spine=-8, head=-6, down=22, forward=78, elbow=58)),
        (0.30, pose(spine=-10, head=-8, robe=4, down=18, forward=86, elbow=70)),
        (0.50, pose(spine=10, head=8, robe=-9, lift=0.05, down=-8, forward=-12, elbow=4)),
        (0.78, pose(spine=8, head=6, robe=-6, lift=0.03, down=-2, forward=-8, elbow=6)),
        (1.0, IDLE)]),
    # dash : elle file, buste en avant, bras et robe en arrière
    "Dash": (0.30, False, [
        (0.0, pose(lean=-10, spine=-12, head=10, robe=-10, down=50, forward=-10, elbow=10)),
        (0.35, pose(lean=-26, spine=-18, head=22, robe=-24, robe_tip=-40, down=66, forward=-44, elbow=6)),
        (0.80, pose(lean=-22, spine=-14, head=18, robe=-20, robe_tip=-34, down=62, forward=-38, elbow=8)),
        (1.0, pose(spine=-6, robe=6, robe_tip=12, **REST_ARMS))]),
    # sceau de braise : une main désigne le sol, l'autre se lève
    "Seal": (0.50, False, [
        (0.0, IDLE),
        (0.30, pose(spine=4, head=-4, left=(-48, 22, 30), right=(40, 20, 30))),
        (0.55, pose(spine=-10, head=-10, robe=-4, left=(62, 58, 6), right=(58, -14, 12))),
        (0.80, pose(spine=-8, head=-8, left=(58, 52, 8), right=(54, -10, 14))),
        (1.0, IDLE)]),
    # couronne ardente : montée des bras pendant la charge, puis projection vers l'avant
    "Charge": (1.0, False, [
        (0.0, IDLE),
        (0.35, pose(spine=4, head=3, robe=-3, lift=0.03, down=10, forward=10, elbow=30)),
        (1.0, pose(spine=11, head=8, robe=-8, robe_tip=-14, lift=0.09, down=-48, forward=14, elbow=34))]),
    "Crown": (0.72, False, [
        (0.0, pose(spine=11, head=8, robe=-8, lift=0.09, down=-48, forward=14, elbow=34)),
        (0.22, pose(spine=-16, head=-8, robe=10, robe_tip=18, lift=0.02, back=0.05, down=6, forward=84, elbow=2)),
        (0.70, pose(spine=-13, head=-6, robe=7, robe_tip=12, lift=0.02, down=8, forward=80, elbow=4)),
        (1.0, IDLE)]),
    # réactions
    "Hit_Chest": (0.26, False, [
        (0.0, IDLE),
        (0.30, pose(spine=13, head=-10, robe=-8, back=0.06, down=24, forward=30, elbow=36)),
        (1.0, IDLE)]),
    "Death01": (0.85, False, [
        (0.0, IDLE),
        (0.30, pose(spine=14, head=16, robe=-6, lift=0.08, down=4, forward=-6, elbow=8)),
        (1.0, pose(lean=-34, spine=-46, head=-30, robe=30, robe_tip=38, lift=-0.62, down=74, forward=22, elbow=30))]),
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
if "--blend" in sys.argv:
    bpy.ops.wm.save_as_mainfile(filepath=OUT.replace(".glb", ".blend"))
print("OK", OUT)
