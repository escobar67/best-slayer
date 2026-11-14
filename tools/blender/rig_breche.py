"""Construit le squelette de Brèche à partir du GLB source et exporte le modèle lié."""
from pathlib import Path
import bpy
from mathutils import Matrix, Vector

PROJECT = Path(__file__).resolve().parents[2]
RAW = PROJECT / "assets/models/characters/source/breche_raw.glb"
OUTPUT = PROJECT / "assets/models/characters/chr_breche_rig.glb"
SCALE = 1.9 / (0.49872935 + 0.49713963)
FLOOR = -0.49713963


def point(x, y, z):
    return Vector((x, -z, y - FLOOR)) * SCALE


def smooth(low, high, value):
    t = max(0.0, min(1.0, (value - low) / (high - low)))
    return t * t * (3.0 - 2.0 * t)


def arm_floor(x):
    """Bas de la zone du bras (2026-11-14). Contre le buste, le bras commence au-dessus de l'aisselle (0,24) ; hors
    du buste (|x| > 0,17), tout le bas de la manche bouffante descend jusqu'à 0,17 et suit le bras. Avant, ce bas de
    manche restait au buste : quand le bras s'abaissait, il formait un aileron sombre à l'horizontale."""
    return 0.24 - 0.07 * smooth(0.14, 0.17, x)


def weights(x, y, z):
    side = "Left" if x >= 0.0 else "Right"
    x = abs(x)
    if y > arm_floor(x) and x > 0.10:
        shoulder = smooth(0.105, 0.17, x)
        elbow = smooth(0.203, 0.264, x)
        wrist = smooth(0.331, 0.370, x)
        return {
            "Spine2": 1.0 - shoulder,
            side + "Arm": shoulder * (1.0 - elbow),
            side + "ForeArm": shoulder * elbow * (1.0 - wrist),
            side + "Hand": shoulder * elbow * wrist,
        }
    if y > 0.346:
        head = smooth(0.349, 0.389, y)
        neck = smooth(0.344, 0.36, y)
        return {"Spine2": 1.0 - neck, "Neck": neck * (1.0 - head), "Head": neck * head}
    if y < 0.07:
        leg = 1.0 - smooth(-0.095, 0.060, y)
        knee = 1.0 - smooth(-0.283, -0.205, y)
        ankle = 1.0 - smooth(-0.447, -0.392, y)
        return {
            "Hips": 1.0 - leg,
            side + "UpLeg": leg * (1.0 - knee),
            side + "Leg": leg * knee * (1.0 - ankle),
            side + "Foot": leg * knee * ankle,
        }
    spine = smooth(0.075, 0.14, y)
    chest = smooth(0.13, 0.225, y)
    return {"Hips": 1.0 - spine, "Spine": spine * (1.0 - chest), "Spine2": spine * chest}


def build():
    before = set(bpy.context.scene.objects)
    bpy.ops.import_scene.gltf(filepath=str(RAW))
    imports = set(bpy.context.scene.objects) - before
    mesh = next(obj for obj in imports if obj.type == "MESH")
    world = mesh.matrix_world.copy()
    mesh.parent = None
    mesh.matrix_world = Matrix.Identity(4)
    for obj in imports:
        if obj != mesh:
            bpy.data.objects.remove(obj, do_unlink=True)
    mesh.name = "Breche"
    bpy.context.view_layer.objects.active = mesh
    mesh.select_set(True)
    # Limite le coût des traînées de dash qui figent la pose du maillage.
    simplify = mesh.modifiers.new("Maillage de jeu", "DECIMATE")
    simplify.ratio = 0.24
    bpy.ops.object.modifier_apply(modifier=simplify.name)
    armature = bpy.data.armatures.new("Breche_Skeleton")
    rig = bpy.data.objects.new("Breche_Rig", armature)
    bpy.context.collection.objects.link(rig)
    bpy.context.view_layer.objects.active = rig
    bpy.ops.object.mode_set(mode="EDIT")

    def bone(name, head, tail, parent=None):
        joint = armature.edit_bones.new(name)
        joint.head = point(*head)
        joint.tail = point(*tail)
        if parent:
            joint.parent = armature.edit_bones[parent]
        return joint

    bone("Hips", (0, 0.026, -0.020), (0, 0.105, -0.022))
    bone("Spine", (0, 0.105, -0.022), (0, 0.190, -0.028), "Hips")
    bone("Spine2", (0, 0.190, -0.028), (0, 0.322, -0.030), "Spine")
    bone("Neck", (0, 0.322, -0.030), (0, 0.386, -0.023), "Spine2")
    bone("Head", (0, 0.386, -0.023), (0, 0.495, -0.017), "Neck")
    for side, sign in [("Left", 1), ("Right", -1)]:
        shoulder = (sign * 0.126, 0.302, -0.033)
        elbow = (sign * 0.233, 0.291, -0.038)
        wrist = (sign * 0.352, 0.294, -0.026)
        bone(side + "Arm", shoulder, elbow, "Spine2")
        bone(side + "ForeArm", elbow, wrist, side + "Arm")
        bone(side + "Hand", wrist, (sign * 0.435, 0.292, -0.022), side + "ForeArm")
        hip = (sign * 0.063, 0.013, -0.023)
        knee = (sign * 0.087, -0.243, -0.030)
        ankle = (sign * 0.104, -0.430, -0.034)
        bone(side + "UpLeg", hip, knee, "Hips")
        bone(side + "Leg", knee, ankle, side + "UpLeg")
        bone(side + "Foot", ankle, (sign * 0.104, -0.477, 0.055), side + "Leg")
    bpy.ops.object.mode_set(mode="OBJECT")

    groups = {joint.name: mesh.vertex_groups.new(name=joint.name) for joint in armature.bones}
    for vertex in mesh.data.vertices:
        location = world @ vertex.co
        x, y, z = location.x, location.z, -location.y
        vertex.co = point(x, y, z)
        for name, value in weights(x, y, z).items():
            if value > 0.0:
                groups[name].add([vertex.index], value, "REPLACE")
    mesh.parent = rig
    modifier = mesh.modifiers.new("Breche Skin", "ARMATURE")
    modifier.object = rig
    bpy.ops.object.select_all(action="DESELECT")
    mesh.select_set(True)
    rig.select_set(True)
    bpy.context.view_layer.objects.active = rig
    bpy.ops.export_scene.gltf(
        filepath=str(OUTPUT), use_selection=True, use_active_scene=True, export_animations=False
    )
    print("Brèche exporté :", len(mesh.data.vertices), "sommets,", len(armature.bones), "os")


if __name__ == "__main__":
    build()
