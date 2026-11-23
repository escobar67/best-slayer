"""À exécuter DANS Blender (variables HERO_DIR, SRC_GLB, OUT_GLB) : assemble un héros construit par heroes_fb.py
sur le squelette et les animations du GLB du jeu, simule les tissus, réunit tout dans un seul maillage et exporte."""
import bpy, bmesh, json, math, os, numpy as np
from mathutils import Matrix
man = json.load(open(os.path.join(HERO_DIR, "pieces.json"), encoding="utf-8"))
for o in list(bpy.data.objects): bpy.data.objects.remove(o, do_unlink=True)
for coll in (bpy.data.meshes, bpy.data.armatures, bpy.data.materials, bpy.data.images, bpy.data.actions):
    for d in list(coll): coll.remove(d)
# repos_du_squelette : le squelette est lu dans son repos (nœuds du GLB), pas dans sa pose de liaison. Un GLB déjà passé par
# relier_pose.py (celui du jeu, une fois le héros installé) a des matrices de liaison bras baissés : sans cette option Blender
# en fait le repos et les pièces dessinées bras en croix se lient de travers (Fantassin, 2026-11-23).
bpy.ops.import_scene.gltf(filepath=SRC_GLB, guess_original_bind_pose=not man.get("repos_du_squelette", False))
arm = next(o for o in bpy.data.objects if o.type == 'ARMATURE')      # le squelette garde le nom qu'il a dans le GLB du jeu : les animations le retrouvent par ce nom
GARDES = [o for o in bpy.data.objects if o.type == 'MESH' and o.name in man.get("garder", [])]      # pièces du GLB du jeu à conserver telles quelles (Fantassin : épée dans la main, lames du dos)
for o in [o for o in bpy.data.objects if o.type == 'MESH' and o not in GARDES]: bpy.data.objects.remove(o, do_unlink=True)
for nom, chemin in man.get("remplacer", {}).items():      # pièce gardée dont le maillage vient d'un autre GLB (Fantassin : l'épée du jeu, wpn_epee_fantassin.glb), même attache
    avant = set(bpy.data.objects); bpy.ops.import_scene.gltf(filepath=chemin); neufs = [o for o in bpy.data.objects if o not in avant]
    src = next(o for o in neufs if o.type == 'MESH'); cible = next(o for o in GARDES if o.name == nom); cible.data = src.data; cible.data.name = nom
    for o in neufs: bpy.data.objects.remove(o, do_unlink=True)
for nom, pr in man.get("prise", {}).items():      # objet tenu en main : son origine et son axe de longueur (Z local) sont donnés bras en croix ; la face de la lame garde son orientation d'avant
    from mathutils import Vector, Matrix
    cible = next(o for o in GARDES if o.name == nom); pp = arm.data.pose_position; arm.data.pose_position = 'REST'; bpy.context.view_layer.update(); W0 = cible.matrix_world.copy(); z = Vector(pr["axe"]).normalized(); z0 = W0.col[2].xyz.normalized()
    if z.dot(z0) < 0: print("  prise %s : axe opposé à l'ancien, retourné" % nom); z = -z
    x = W0.col[0].xyz; x = (x - z * x.dot(z)).normalized(); y = z.cross(x); ech = W0.col[2].xyz.length
    cible.matrix_world = Matrix(((x.x * ech, y.x * ech, z.x * ech, pr["origine"][0]), (x.y * ech, y.y * ech, z.y * ech, pr["origine"][1]), (x.z * ech, y.z * ech, z.z * ech, pr["origine"][2]), (0, 0, 0, 1)))
    bpy.context.view_layer.update(); arm.data.pose_position = pp
    print("  prise %s : axe tourné de %.1f°, origine déplacée de %.1f cm" % (nom, math.degrees(z.angle(z0)), 100 * (Vector(pr["origine"]) - W0.translation).length))
_utiles = {id(o.data) for o in GARDES} | {id(m) for o in GARDES for m in o.data.materials if m} | {id(n.image) for o in GARDES for m in o.data.materials if m and m.use_nodes for n in m.node_tree.nodes if getattr(n, "image", None)}
for coll in (bpy.data.meshes, bpy.data.materials, bpy.data.images):      # matériaux de l'ancien modèle : sinon les nouveaux s'appellent « atlas.001 »
    for d in list(coll):
        if id(d) not in _utiles: coll.remove(d)
if man.get("os_deplaces"):      # articulations ramenées sur le dessin (heroes_fb, option os_x) : les os se déplacent sans tourner, les animations restent valables
    from mathutils import Vector
    bpy.context.view_layer.objects.active = arm; bpy.ops.object.mode_set(mode='EDIT')
    for eb in arm.data.edit_bones: eb.use_connect = False
    for b, hd in man["os_deplaces"].items():
        eb = arm.data.edit_bones[b]; d = Vector(hd) - eb.head; eb.head += d; eb.tail += d
    bpy.ops.object.mode_set(mode='OBJECT'); print("os déplacés :", ", ".join(man["os_deplaces"]))
arm.data.pose_position = 'REST'
sun = bpy.data.objects.new("CtrlSun", bpy.data.lights.new("CtrlSun", 'SUN')); sun.data.energy = 3.0; sun.rotation_euler = (0.9, 0, 0.5); bpy.context.scene.collection.objects.link(sun)
MATS = {}
def material(key):
    if key in MATS: return MATS[key]
    spec = man.get("materials", {}).get(key, {"albedo": key + ".png", "emission": key + "_emission.png"})
    m = bpy.data.materials.new(key); m.use_nodes = True; nt = m.node_tree; bs = next(n for n in nt.nodes if n.type == 'BSDF_PRINCIPLED')
    sk = lambda *names: next(s for s in bs.inputs if s.name in names or s.identifier in names)
    if spec.get("albedo"):
        ta = nt.nodes.new("ShaderNodeTexImage"); ta.image = bpy.data.images.load(os.path.join(HERO_DIR, spec["albedo"])); nt.links.new(ta.outputs[0], sk("Base Color"))
    else: sk("Base Color").default_value = list(spec["color"]) + [1]
    if spec.get("emission") and os.path.exists(os.path.join(HERO_DIR, spec["emission"])):
        te = nt.nodes.new("ShaderNodeTexImage"); te.image = bpy.data.images.load(os.path.join(HERO_DIR, spec["emission"])); nt.links.new(te.outputs[0], sk("Emission Color", "Emission")); sk("Emission Strength").default_value = spec.get("emit", 1.4)
    elif spec.get("emit_color"):
        sk("Emission Color", "Emission").default_value = list(spec["emit_color"]) + [1]; sk("Emission Strength").default_value = spec.get("emit", 1.0)
    if spec.get("normal"):
        tn = nt.nodes.new("ShaderNodeTexImage"); tn.image = bpy.data.images.load(os.path.join(HERO_DIR, spec["normal"])); tn.image.colorspace_settings.name = "Non-Color"
        nm = nt.nodes.new("ShaderNodeNormalMap"); nm.inputs["Strength"].default_value = spec.get("normal_strength", 1.0)
        nt.links.new(tn.outputs[0], nm.inputs["Color"]); nt.links.new(nm.outputs[0], sk("Normal"))
    if spec.get("alpha_tex") and spec.get("albedo"):      # cartes de cheveux : découpe nette (MASK en glTF)
        rd = nt.nodes.new("ShaderNodeMath"); rd.operation = 'ROUND'; nt.links.new(ta.outputs["Alpha"], rd.inputs[0]); nt.links.new(rd.outputs[0], sk("Alpha"))
        try: m.surface_render_method = 'DITHERED'
        except Exception: m.blend_method = 'CLIP'
    sk("Roughness").default_value = spec.get("rough", 0.85); sk("Metallic").default_value = spec.get("metal", 0.0)
    try: sk("Specular IOR Level", "Specular").default_value = spec.get("spec", 0.25)
    except StopIteration: pass
    if spec.get("alpha", 1.0) < 1.0:
        sk("Alpha").default_value = spec["alpha"]
        try: m.surface_render_method = 'BLENDED'
        except Exception: m.blend_method = 'BLEND'
    m.use_backface_culling = False; MATS[key] = m; return m
OBJ = {}
def make(piece):
    d = np.load(os.path.join(HERO_DIR, piece["name"] + ".npz")); V = d["V"]; F = d["F"]; UVc = d["UVc"]; W = d["W"]
    faces = [[int(i) for i in f if i >= 0] for f in F]; me = bpy.data.meshes.new(piece["name"]); me.from_pydata(V.tolist(), [], faces); me.update()
    uv = np.concatenate([UVc[i, :len(f)] for i, f in enumerate(faces)]).astype(np.float32); me.uv_layers.new(name="UVMap").data.foreach_set("uv", uv.ravel())
    me.polygons.foreach_set("use_smooth", [bool(d["smooth"])] * len(me.polygons)); me.materials.append(material(piece["mat"]))
    bm = bmesh.new(); bm.from_mesh(me); bmesh.ops.recalc_face_normals(bm, faces=bm.faces); bm.to_mesh(me); bm.free()
    o = bpy.data.objects.new(piece["name"], me); bpy.context.scene.collection.objects.link(o); o.parent = arm
    o.matrix_parent_inverse = arm.matrix_world.inverted()      # squelette tourné (Fantassin, rig Mixamo) : le maillage reste en coordonnées du monde
    for bi, b in enumerate(man["bones"]):
        idx = np.where(W[:, bi] > 1e-4)[0]
        if not len(idx): continue
        vg = o.vertex_groups.new(name=b)
        for i, x in zip(idx.tolist(), W[idx, bi].tolist()): vg.add([i], x, 'REPLACE')
    if "pin" in d.files:
        vg = o.vertex_groups.new(name="pin"); vg.add([int(i) for i in np.where(d["pin"] > 0.5)[0]], 1.0, 'REPLACE')
    else: o.modifiers.new("Armature", 'ARMATURE').object = arm
    if piece.get("alleger"):      # pièce dense (plaques) : allégée avant l'assemblage ; ses poids sont uniformes par plaque, elle ne se froisse pas
        dm = o.modifiers.new("Alleger", 'DECIMATE'); dm.ratio = piece["alleger"]; bpy.context.view_layer.objects.active = o
        o.modifiers.move(len(o.modifiers) - 1, 0); bpy.ops.object.modifier_apply(modifier="Alleger")
    OBJ[piece["name"]] = o; return o
for p in man["pieces"]: make(p)
body = OBJ["corps"]
cloths = [p for p in man["pieces"] if p.get("cloth")]
if cloths:
    col = body.modifiers.new("Collision", 'COLLISION'); body.collision.thickness_outer = 0.012; body.collision.cloth_friction = 10
    for p in cloths:
        o = OBJ[p["name"]]; cl = o.modifiers.new("Cloth", 'CLOTH'); s = cl.settings; c = p["cloth"]
        s.quality = 8; s.mass = c.get("mass", 0.3); s.tension_stiffness = c.get("tension", 25); s.compression_stiffness = c.get("tension", 25); s.shear_stiffness = 8
        s.bending_stiffness = c.get("bend", 1.0); s.tension_damping = 8; s.compression_damping = 8; s.shear_damping = 8; s.air_damping = 3.0; s.vertex_group_mass = "pin"
        cs = cl.collision_settings; cs.use_collision = True; cs.distance_min = 0.008; cs.collision_quality = 3; cs.use_self_collision = False
        cl.point_cache.frame_start = 1; cl.point_cache.frame_end = 250
    bpy.context.scene.frame_start = 1; bpy.context.scene.frame_end = 250
    nfr = max(p["cloth"].get("frames", 60) for p in cloths)
    for f in range(1, nfr + 1): bpy.context.scene.frame_set(f)
    dg = bpy.context.evaluated_depsgraph_get()
    for p in cloths:
        o = OBJ[p["name"]]; ev = o.evaluated_get(dg); co = np.empty(len(ev.data.vertices) * 3, np.float32); ev.data.vertices.foreach_get("co", co)
        o.modifiers.clear(); o.data.vertices.foreach_set("co", co); o.data.update()
        so = o.modifiers.new("Epaisseur", 'SOLIDIFY'); so.thickness = p["cloth"].get("thick", 0.006); so.offset = 1.0; so.use_rim = True
        bpy.context.view_layer.objects.active = o; bpy.ops.object.modifier_apply(modifier="Epaisseur")
        if "pin" in o.vertex_groups: o.vertex_groups.remove(o.vertex_groups["pin"])
        o.modifiers.new("Armature", 'ARMATURE').object = arm
    body.modifiers.remove(body.modifiers["Collision"]); bpy.context.scene.frame_set(0)
for p in [p for p in man["pieces"] if p.get("attache")]:      # pièce dure portée par un seul os : objet à part, attaché à l'os (Godot en fait un BoneAttachment3D)
    o = OBJ.pop(p["name"]); o.modifiers.clear(); o.vertex_groups.clear(); mw = o.matrix_world.copy()
    o.parent = arm; o.parent_type = 'BONE'; o.parent_bone = p["attache"]; bpy.context.view_layer.update(); o.matrix_world = mw
    o.name = p.get("objet", p["name"]); o.data.name = o.name
for o in bpy.data.objects: o.select_set(False)
for o in OBJ.values(): o.select_set(True)
bpy.context.view_layer.objects.active = body; bpy.ops.object.join(); body.name = man["mesh"]; body.data.name = man["mesh"]
arm.data.pose_position = 'POSE'
def do_export():
    ad = arm.animation_data
    if ad: ad.action = None
    bpy.context.scene.frame_set(0)
    for o in bpy.data.objects: o.select_set(o.type in ('ARMATURE', 'MESH'))
    bpy.context.view_layer.objects.active = arm
    anims = bool(ad and len(ad.nla_tracks))
    bpy.ops.export_scene.gltf(filepath=OUT_GLB, export_format='GLB', use_selection=True, export_animations=anims, export_animation_mode='NLA_TRACKS',
        export_force_sampling=True, export_image_format='WEBP', export_yup=True, export_skins=True, export_apply=False, export_def_bones=False)
    print("exporté", OUT_GLB, os.path.getsize(OUT_GLB), "| animations", [t.name for t in ad.nla_tracks] if anims else 0)
do_export()
me = body.data; from collections import Counter; c = Counter()
for p in me.polygons: c[me.materials[p.material_index].name] += len(p.vertices) - 2
print("triangles par matériau", dict(c), "| total", sum(c.values()))
