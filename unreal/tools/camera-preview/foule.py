"""Repère de cible au milieu de trente ennemis, sur neige et sur braise. bpy (Cycles), vrais modèles. Aperçu, pas le moteur.
Usage : python foule.py <dépôt> <dossier>, puis planche_foule.py pose le repère."""
import json, math, os, random, sys
import bpy
from mathutils import Vector
REPO, OUT = sys.argv[1], sys.argv[2]
KINDS = [("enm_faucheur_tripo_rig", 1.8), ("enm_tireur_tripo_rig", 1.8), ("enm_petard_tripo_rig", 1.3), ("enm_tank_tripo_rig", 2.4)]
CAM = (1.1, -3.85, 2.3); PITCH = -8.0; FOV = 70.0; TARGET = (0.4, 8.0)

def light(kind, at, energy, color, size=6.0, aim=(0, 7, 0)):
    d = bpy.data.lights.new("l", kind); d.energy = energy; d.color = color
    if kind == "AREA": d.size = size
    o = bpy.data.objects.new("l", d); o.location = at
    o.rotation_euler = (Vector(aim) - Vector(at)).to_track_quat("-Z", "Y").to_euler()
    bpy.context.scene.collection.objects.link(o)

def bring(path, tall, at, turn):
    before = set(bpy.data.objects)
    bpy.ops.import_scene.gltf(filepath=path)
    new = [o for o in bpy.data.objects if o not in before]
    seat = bpy.data.objects.new("seat", None); bpy.context.scene.collection.objects.link(seat)
    for o in new:
        if o.parent is None: o.parent = seat
    bpy.context.view_layer.update()
    top = max((o.matrix_world @ Vector(c)).z for o in new if o.type == "MESH" and o.name != "Icosphere" for c in o.bound_box)
    seat.scale = (tall / top,) * 3; seat.location = (*at, 0); seat.rotation_euler = (0, 0, turn)
    for o in new:
        if o.name.startswith("Icosphere"): o.hide_render = True

for ground in ("neige", "braise"):
    bpy.ops.wm.read_factory_settings(use_empty=True)
    s = bpy.context.scene; random.seed(4)
    spots = [TARGET]
    while len(spots) < 30:
        p = (random.uniform(-9, 9), random.uniform(4.0, 18.0))
        if all(math.dist(p, q) > 1.25 for q in spots): spots.append(p)
    for i, p in enumerate(spots):
        name, tall = KINDS[0] if i == 0 else KINDS[i % len(KINDS)]
        own = f"{REPO}/unreal/tools/props/{name}.glb"   # Tank, Tireur, Pétard refaits
        bring(own if os.path.exists(own) else f"{REPO}/assets/models/enemies/{name}.glb", tall, p, math.atan2(p[0], -p[1]) * -1 + random.uniform(-.3, .3))
    bring(REPO + "/assets/models/characters/chr_severe_rig.glb", 1.8, (0, 0), math.pi)
    bpy.ops.mesh.primitive_plane_add(size=80, location=(0, 10, 0))
    m = bpy.data.materials.new("sol"); m.use_nodes = True; bpy.context.object.data.materials.append(m)
    t = m.node_tree; b = t.nodes["Principled BSDF"]
    if ground == "neige":
        b.inputs["Base Color"].default_value = (.78, .82, .88, 1); b.inputs["Roughness"].default_value = .7
        n = t.nodes.new("ShaderNodeTexNoise"); n.inputs["Scale"].default_value = 60; u = t.nodes.new("ShaderNodeBump"); u.inputs["Strength"].default_value = .35
        t.links.new(n.outputs[0], u.inputs["Height"]); t.links.new(u.outputs[0], b.inputs["Normal"])
        light("AREA", (-6, -4, 12), 2600, (.86, .92, 1)); light("AREA", (9, 16, 9), 1500, (1, .93, .84))
        sky = (.55, .65, .78, 1); power = .9
    else:
        b.inputs["Base Color"].default_value = (.03, .025, .025, 1)
        v = t.nodes.new("ShaderNodeTexVoronoi"); v.feature = "DISTANCE_TO_EDGE"; v.inputs["Scale"].default_value = 45
        r = t.nodes.new("ShaderNodeValToRGB"); r.color_ramp.elements[0].color = (1, .3, .04, 1); r.color_ramp.elements[1].position = .07; r.color_ramp.elements[1].color = (0, 0, 0, 1)
        t.links.new(v.outputs["Distance"], r.inputs[0]); t.links.new(r.outputs[0], b.inputs["Emission Color"]); b.inputs["Emission Strength"].default_value = 5
        light("AREA", (-6, -4, 11), 1300, (1, .62, .36)); light("AREA", (8, 15, 9), 900, (.8, .4, .3))
        sky = (.09, .035, .025, 1); power = 1
    w = bpy.data.worlds.new("w"); s.world = w; w.use_nodes = True
    w.node_tree.nodes["Background"].inputs[0].default_value = sky; w.node_tree.nodes["Background"].inputs[1].default_value = power
    s.render.engine = "CYCLES"; s.cycles.samples = 24; s.cycles.use_denoising = True; s.cycles.max_bounces = 3
    s.render.resolution_x, s.render.resolution_y = 1280, 720
    cam = bpy.data.objects.new("cam", bpy.data.cameras.new("cam")); s.collection.objects.link(cam); s.camera = cam
    cam.data.sensor_fit = "VERTICAL"; cam.data.angle = math.radians(FOV); cam.location = CAM; cam.rotation_euler = (math.radians(90 + PITCH), 0, 0)
    s.render.filepath = os.path.join(OUT, f"foule_{ground}.png"); bpy.ops.render.render(write_still=True)
