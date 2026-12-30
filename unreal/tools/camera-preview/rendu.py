"""Rend les cadres avant et après des boss avec leurs vrais modèles. bpy (Cycles, sans carte graphique).
Usage : BS_SHOT_DUMP=cadres.jsonl bs-test camera ; python rendu.py <dépôt> <cadres.jsonl> <dossier>
Puis planche.py pose l'interface et compose la planche."""
import json, math, os, sys
import bpy
from mathutils import Vector
REPO, SHOTS, OUT = sys.argv[1:4]
MODELS = {"contremaitre": "contremaitre_robot", "mere_crachat": "mere_crachat_tripo", "grand_recycleur": "grand_recycleur_tripo", "astrarique": "astrarique_tripo"}
bosses = json.load(open(REPO + "/assets/data/bosses.json"))

def bring(path):
    before = set(bpy.data.objects)
    bpy.ops.import_scene.gltf(filepath=path)
    new = [o for o in bpy.data.objects if o not in before]
    seat = bpy.data.objects.new("seat", None)
    bpy.context.scene.collection.objects.link(seat)
    for o in new:
        if o.parent is None: o.parent = seat
    return new, seat

def pose(new, wanted, at):
    rig = next((o for o in new if o.type == "ARMATURE"), None)
    act = next((a for a in bpy.data.actions if a.name.split(".")[0] in (wanted, wanted.capitalize() + "_Loop") and a in fresh), None)
    if rig is None or act is None: print("pose absente", wanted, [a.name for a in fresh][:12], file=sys.stderr); return
    if not rig.animation_data: rig.animation_data_create()
    for tr in rig.animation_data.nla_tracks: tr.mute = True
    rig.animation_data.action = act
    if hasattr(rig.animation_data, "action_slot") and act.slots: rig.animation_data.action_slot = act.slots[0]
    bpy.context.scene.frame_set(int(act.frame_range[1] * at))

def flat(name, color, rough=0.8, glow=0.0):
    m = bpy.data.materials.new(name); m.use_nodes = True
    n = m.node_tree.nodes["Principled BSDF"]
    n.inputs["Base Color"].default_value = (*color, 1); n.inputs["Roughness"].default_value = rough
    if glow: n.inputs["Emission Color"].default_value = (*color, 1); n.inputs["Emission Strength"].default_value = glow
    return m

def box(at, size, mat):
    bpy.ops.mesh.primitive_cube_add(size=1, location=at)
    o = bpy.context.object; o.scale = size; o.data.materials.append(mat); return o

def light(kind, at, energy, color, size=4.0, aim=(0, 2, 3)):
    d = bpy.data.lights.new("l", kind); d.energy = energy; d.color = color
    if kind == "AREA": d.size = size
    o = bpy.data.objects.new("l", d); o.location = at
    o.rotation_euler = (Vector(aim) - Vector(at)).to_track_quat("-Z", "Y").to_euler()
    bpy.context.scene.collection.objects.link(o)

rows = [json.loads(x) for x in open(SHOTS)]
for i in range(0, len(rows), 2):
    pair = rows[i:i + 2]; boss = pair[0]["boss"]
    bpy.ops.wm.read_factory_settings(use_empty=True)
    s = bpy.context.scene
    fresh = []
    new, seat = bring(f"{REPO}/assets/models/bosses/bos_{MODELS[boss]}.glb"); fresh = list(bpy.data.actions)
    seat.scale = (bosses[boss]["model"]["scale"],) * 3; seat.location = (0, pair[0]["boss_m"], 0)
    pose(new, pair[0]["pose"], 0.95)
    old = set(bpy.data.actions)
    hero, base = bring(REPO + "/assets/models/characters/chr_severe_rig.glb"); fresh = [a for a in bpy.data.actions if a not in old]
    base.rotation_euler = (0, 0, math.pi)
    keep = s.frame_current
    pose(hero, "idle", 0.5)
    if s.frame_current != keep: s.frame_set(keep)
    bpy.context.view_layer.update()
    tall = max((o.matrix_world @ Vector(c)).z for o in hero if o.type == "MESH" for c in o.bound_box)
    base.scale = (1.8 / tall,) * 3
    # Arène sobre : dalles, piliers et fond, pour lire les distances
    stone, joint, warm = flat("dalle", (0.055, 0.06, 0.075)), flat("joint", (0.02, 0.022, 0.03)), flat("braise", (1.0, 0.33, 0.08), glow=3.0)
    box((0, 0, -0.06), (60, 60, 0.02), joint)
    for x in range(-9, 10):
        for y in range(-5, 11): box((x * 2.0, y * 2.0, -0.05), (1.95, 1.95, 0.1), stone)
    for x in (-13, -5.5, 5.5, 13): box((x, 17, 6), (1.6, 1.6, 12), stone); box((x, 16.1, 2.2), (0.3, 0.1, 1.2), warm)
    box((0, 20, 7), (60, 1, 14), joint)
    light("AREA", (-7, -6, 11), 2600, (0.72, 0.82, 1.0), 6); light("AREA", (8, 9, 9), 2200, (1.0, 0.62, 0.35), 5); light("AREA", (4, -9, 4), 700, (0.9, 0.92, 1.0), 6)
    w = bpy.data.worlds.new("w"); s.world = w; w.use_nodes = True
    w.node_tree.nodes["Background"].inputs[0].default_value = (0.035, 0.045, 0.075, 1); w.node_tree.nodes["Background"].inputs[1].default_value = 1.2
    s.render.engine = "CYCLES"; s.cycles.samples = 24; s.cycles.use_denoising = True; s.cycles.max_bounces = 3
    s.render.resolution_x, s.render.resolution_y = 960, 540
    s.view_settings.view_transform = "AgX" if "AgX" in {v.identifier for v in type(s.view_settings).bl_rna.properties["view_transform"].enum_items} else s.view_settings.view_transform
    for row in pair:
        cam = bpy.data.objects.new("cam", bpy.data.cameras.new("cam")); s.collection.objects.link(cam); s.camera = cam
        cam.data.sensor_fit = "VERTICAL"; cam.data.angle = math.radians(row["fov"]); cam.data.clip_start = 0.05
        cam.location = (row["shoulder"], -row["back"], row["height"])
        cam.rotation_euler = (math.radians(90 + row["pitch"]), 0, 0)
        s.render.filepath = os.path.join(OUT, f"{i // 2}_{'apres' if row['after'] else 'avant'}.png")
        bpy.ops.render.render(write_still=True)
