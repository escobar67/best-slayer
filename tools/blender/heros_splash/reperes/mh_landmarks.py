"""Repères MediaPipe sur la tête MakeHuman : rendu de face (bpy, Cycles) → détection → retour sur le maillage.
python3 mh_landmarks.py '<targets json>' <sortie.npz>
Sortie : pour chaque repère, le triangle (indices dans la liste des sommets MakeHuman) et les coordonnées barycentriques."""
import sys, json, math, subprocess, numpy as np
sys.path.insert(0, "/tmp/fb")
from heroes_fb import load_mh
import face_fb
import bpy, mathutils
from mathutils.bvhtree import BVHTree
targets = json.loads(sys.argv[1]); out = sys.argv[2]
MV, G, J = load_mh(targets); body = G["body"]
eL, eR = J["l-eye"], J["r-eye"]; em = (eL + eR) / 2
keep = [f for f in body if all(MV[i, 1] > J["neck"][1] - 0.05 for i in f)]
toB = lambda p: (p[0], -p[2], p[1])
bpy.ops.wm.read_factory_settings(use_empty=True); sc = bpy.context.scene
me = bpy.data.meshes.new("tete"); vids = sorted({i for f in keep for i in f}); rm = {v: k for k, v in enumerate(vids)}
me.from_pydata([toB(MV[i] - em) for i in vids], [], [[rm[i] for i in f] for f in keep]); me.update()
for p in me.polygons: p.use_smooth = True
ob = bpy.data.objects.new("tete", me); sc.collection.objects.link(ob)
m = bpy.data.materials.new("peau"); m.use_nodes = True; b = m.node_tree.nodes["Principled BSDF"]
b.inputs["Base Color"].default_value = (0.55, 0.36, 0.27, 1); b.inputs["Roughness"].default_value = 0.55; me.materials.append(m)
face_fb.eye_texture("/tmp/lm/oeil.png", [0.25, 0.16, 0.10])
mi = bpy.data.materials.new("oeil"); mi.use_nodes = True; nt = mi.node_tree; tx = nt.nodes.new("ShaderNodeTexImage"); tx.image = bpy.data.images.load("/tmp/lm/oeil.png")
nt.links.new(tx.outputs["Color"], nt.nodes["Principled BSDF"].inputs["Base Color"]); nt.nodes["Principled BSDF"].inputs["Roughness"].default_value = 0.1
for e in (eL, eR):
    bpy.ops.mesh.primitive_uv_sphere_add(radius=0.0118, location=toB(e - em - [0, 0, 0.002]), segments=32, ring_count=16)
    o = bpy.context.active_object; o.data.materials.append(mi)
    uvl = o.data.uv_layers.active.data
    for poly in o.data.polygons:
        for li in poly.loop_indices:
            v = o.data.vertices[o.data.loops[li].vertex_index].co / 0.0118; uvl[li].uv = (0.5 + 0.5 * v.x * 0.98, 0.5 + 0.5 * v.z * 0.98) if v.y < 0.2 else (0.03, 0.03)
    o.data.update()
cam = bpy.data.cameras.new("c"); cam.type = "ORTHO"; cam.ortho_scale = 0.30; co = bpy.data.objects.new("c", cam); sc.collection.objects.link(co)
co.location = (0, -1.0, -0.045); co.rotation_euler = (math.radians(90), 0, 0); sc.camera = co
for nm, rot, en in (("k", (math.radians(70), 0, math.radians(-25)), 3.0), ("f", (math.radians(80), 0, math.radians(20)), 1.5)):
    l = bpy.data.lights.new(nm, "SUN"); l.energy = en; l.angle = math.radians(20); lo = bpy.data.objects.new(nm, l); lo.rotation_euler = rot; sc.collection.objects.link(lo)
w = bpy.data.worlds.new("w"); sc.world = w; w.use_nodes = True; w.node_tree.nodes["Background"].inputs[0].default_value = (0.75, 0.75, 0.75, 1); w.node_tree.nodes["Background"].inputs[1].default_value = 0.6
sc.render.engine = "CYCLES"; sc.cycles.samples = 24; sc.cycles.device = "CPU"; sc.render.resolution_x = sc.render.resolution_y = 768; sc.render.filepath = "/tmp/lm/mh_front.png"
sc.view_settings.view_transform = "Standard"; bpy.ops.render.render(write_still=True)
r = subprocess.run(["python3.12", "/tmp/lm/detect.py", "/tmp/lm/mh_front.png", "/tmp/lm/mh_front.json"], capture_output=True, text=True); print(r.stdout.strip().splitlines()[-1])
pts = json.load(open("/tmp/lm/mh_front.json"))
# retour sur le maillage : rayon depuis la caméra (pixel → point) sur la tête seule
dg = bpy.context.evaluated_depsgraph_get(); bvh = BVHTree.FromObject(ob, dg)
tris = []; [tris.extend([[f[0], f[k], f[k + 1]] for k in range(1, len(f) - 1)]) for f in [[rm[i] for i in f] for f in keep]]
tris = np.array(tris); V = np.array([toB(MV[i] - em) for i in vids])
res = []; miss = 0
for x, y, z in pts:
    X = (x / 768 - 0.5) * 0.30; Z = -0.045 - (y / 768 - 0.5) * 0.30
    loc, nrm, fi, d = bvh.ray_cast(mathutils.Vector((X, -1.0, Z)), mathutils.Vector((0, 1, 0)))
    if loc is None: res.append((0, 0, 0, 0.0, 0.0, 0.0)); miss += 1; continue
    loc = np.array(loc)
    # triangle du maillage source contenant le point (le plus proche)
    best = None
    poly = me.polygons[fi]; vs = list(poly.vertices)
    for k in range(1, len(vs) - 1):
        a, b_, c = V[vs[0]], V[vs[k]], V[vs[k + 1]]
        v0, v1, v2 = b_ - a, c - a, loc - a; d00, d01, d11, d20, d21 = v0 @ v0, v0 @ v1, v1 @ v1, v2 @ v0, v2 @ v1
        den = d00 * d11 - d01 * d01; vv = (d11 * d20 - d01 * d21) / den; ww = (d00 * d21 - d01 * d20) / den; uu = 1 - vv - ww
        err = -min(uu, vv, ww)
        if best is None or err < best[0]: best = (err, vids[vs[0]], vids[vs[k]], vids[vs[k + 1]], uu, vv, ww)
    res.append(best[1:])
res = np.array(res, dtype=object)
np.savez(out, tri=np.array([[r[0], r[1], r[2]] for r in res], int), bary=np.array([[r[3], r[4], r[5]] for r in res], float), px=np.array(pts))
print("repères MakeHuman :", len(pts), "| ratés", miss, "→", out)
