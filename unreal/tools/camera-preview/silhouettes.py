"""Points de surface des quatre boss, dans leurs vraies poses : attente et fin de chaque préparation. bpy.
Usage : python silhouettes.py <dépôt> <sortie.json>
Repère : avant (vers le héros), droite, haut, en mètres, à l'échelle du jeu (bosses.json > model > scale)."""
import json, random, sys
import bpy
from mathutils import Vector
REPO, OUT = sys.argv[1], sys.argv[2]
MODELS = {"contremaitre": "contremaitre_robot", "mere_crachat": "mere_crachat_tripo", "grand_recycleur": "grand_recycleur_tripo", "astrarique": "astrarique_tripo"}
# Ce qui frappe : mains, armes, gueule
THREAT = {"contremaitre": ("Hand", "chaine", "crochet"), "mere_crachat": ("head", "canon", "jaw", "throat"),
          "grand_recycleur": ("claw", "saw", "magnet", "press"), "astrarique": ("plate", "weight", "crown", "ring")}
N = 260
bosses = json.load(open(REPO + "/assets/data/bosses.json"))
close = json.load(open(REPO + "/unreal/BestSlayer/Data/presentation.json", encoding="utf-8"))["boss_close"]
out = {}
for boss, model in MODELS.items():
    bpy.ops.wm.read_factory_settings(use_empty=True)
    bpy.ops.import_scene.gltf(filepath=f"{REPO}/assets/models/bosses/bos_{model}.glb")
    scale = bosses[boss]["model"]["scale"]
    rig = next(o for o in bpy.data.objects if o.type == "ARMATURE")
    body = max((o for o in bpy.data.objects if o.type == "MESH"), key=lambda o: len(o.data.vertices))
    groups = {g.index: g.name for g in body.vertex_groups}
    tris = []
    body.data.calc_loop_triangles()
    for t in body.data.loop_triangles: tris.append(tuple(t.vertices))
    random.seed(7)
    # Tirage pondéré par l'aire en pose de base, gardé d'une pose à l'autre
    v = body.data.vertices
    area = [((v[b].co - v[a].co).cross(v[c].co - v[a].co)).length for a, b, c in tris]
    picks = random.choices(range(len(tris)), weights=area, k=N)
    bary = []
    for _ in picks:
        r, s = random.random(), random.random()
        bary.append((1 - r - s, r, s) if r + s <= 1 else (r + s - 1, 1 - r, 1 - s))
    def threat(i):
        g = max(v[i].groups, key=lambda x: x.weight, default=None)
        return g is not None and any(k in groups[g.group] for k in THREAT[boss])
    flags = [threat(tris[t][0]) for t in picks]
    poses = {}
    acts = {a.name: a for a in bpy.data.actions}
    for name, act in sorted(acts.items()):
        if name != "idle" and not name.startswith("windup_"): continue
        for tr in rig.animation_data.nla_tracks if rig.animation_data else []: tr.mute = True
        if not rig.animation_data: rig.animation_data_create()
        rig.animation_data.action = act
        if hasattr(rig.animation_data, "action_slot") and act.slots: rig.animation_data.action_slot = act.slots[0]
        bpy.context.scene.frame_set(int(act.frame_range[1] * (0.5 if name == "idle" else 0.95)))
        dg = bpy.context.evaluated_depsgraph_get()
        ev = body.evaluated_get(dg)
        me = ev.to_mesh()
        co = [ev.matrix_world @ x.co for x in me.vertices]
        pts = []
        for t, b, f in zip(picks, bary, flags):
            p = sum((co[i] * w for i, w in zip(tris[t], b)), Vector())
            pts.append([round(-p.y * scale, 2), round(-p.x * scale, 2), round(p.z * scale, 2), int(f)])
        ev.to_mesh_clear()
        # Os que la caméra suit dans le moteur (presentation.json > boss_close > bones)
        seat = lambda q: [round(-q.y * scale, 2), round(-q.x * scale, 2), round(q.z * scale, 2)]
        bones = []
        for wanted in close["bones"][boss]:
            found = next((b for b in rig.pose.bones if b.name.replace(":", "_") == wanted), None)
            if found is None: sys.exit(f"{boss} : os {wanted} absent du modèle")
            bones.append(seat(rig.matrix_world @ found.head))
        poses[name] = {"dots": pts, "bones": bones}
        print(boss, name, "haut %.1f" % max(p[2] for p in pts), "large %.1f" % max(abs(p[1]) for p in pts), "avant %.1f" % max(p[0] for p in pts), "bas %.1f" % min(p[2] for p in pts), "menace", sum(p[3] for p in pts), file=sys.stderr)
    rest = [(body.matrix_world @ x.co).z * scale for x in v]
    out[boss] = {"rest_top": round(max(rest), 2), "poses": poses}
with open(OUT, "w") as f: json.dump(out, f, separators=(",", ":"))
