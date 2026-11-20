"""Croissants de Sévère (projectiles) : éclats d'obsidienne facettés en arc, fissures de lave incandescentes.
Même structure que assets/models/weapons/wpn_croissant_severe.glb : Equipment > Croissant (z 0.35) > Fragment (x +0.27), Fragment2 (x -0.27).
Usage : python3 crescent.py <sortie.glb> [aperçu.png]"""
import bpy, bmesh, sys, os, math, numpy as np
from mathutils import Vector
from scipy.spatial import cKDTree
from scipy import ndimage as ndi
from PIL import Image

OUT = sys.argv[1]; PREV = sys.argv[2] if len(sys.argv) > 2 else None
D = os.path.dirname(os.path.abspath(OUT)); os.makedirs(D, exist_ok=True)
bpy.ops.wm.read_factory_settings(use_empty=True)
rng = np.random.default_rng(7)


def shard(R, ang, W, T, seed, N=56, dec=0.16):
    """Arc de croissant dans le plan XZ (épaisseur selon Y) : pointes effilées, tranchant extérieur, facettes."""
    r_ = np.random.default_rng(seed)
    a0, a1 = math.radians(90 - ang / 2), math.radians(90 + ang / 2)
    secs = []
    for i in range(N + 1):
        s = i / N; th = a0 + (a1 - a0) * s
        prof = math.sin(math.pi * s) ** 0.75
        w = W * (math.sin(math.pi * (s ** 0.72)) ** 0.8) + 0.003; t = T * math.sin(math.pi * (s ** 0.72)) ** 0.6 + 0.002
        c, si = math.cos(th), math.sin(th); Rs = R * (1 - 0.16 * abs(2 * s - 1) ** 2.2)      # pointes recourbées vers l'intérieur
        # section : tranchant extérieur, deux facettes de chaque face, dos intérieur
        pts = [(Rs, 0.0), (Rs - 0.32 * w, 0.78 * t), (Rs - 0.72 * w, 1.0 * t), (Rs - w, 0.38 * t), (Rs - w, -0.38 * t), (Rs - 0.72 * w, -1.0 * t), (Rs - 0.32 * w, -0.78 * t)]
        ring = []
        for r, y in pts:
            j = r_.normal(0, 1, 3) * 0.0015 * prof
            ring.append((r * c + j[0], y + j[1] * 0.6, r * si + j[2]))
        secs.append(ring)
    bm = bmesh.new(); vs = [[bm.verts.new(p) for p in ring] for ring in secs]; M = len(vs[0])
    for i in range(N):
        for k in range(M):
            bm.faces.new([vs[i][k], vs[i][(k + 1) % M], vs[i + 1][(k + 1) % M], vs[i + 1][k]])
    for i_, rev in ((0, True), (N, False)):
        f = bm.faces.new(vs[i_][::-1] if rev else vs[i_])
    bmesh.ops.triangulate(bm, faces=bm.faces[:])
    bmesh.ops.recalc_face_normals(bm, faces=bm.faces[:])
    me = bpy.data.meshes.new("frag"); bm.to_mesh(me); bm.free()
    co = np.array([v.co for v in me.vertices]); cen = (co.min(0) + co.max(0)) / 2
    for v in me.vertices: v.co = Vector(v.co) - Vector(cen)
    o_ = bpy.data.objects.new("tmp", me); bpy.context.scene.collection.objects.link(o_)
    dm = o_.modifiers.new("Facettes", 'DECIMATE'); dm.decimate_type = 'COLLAPSE'; dm.ratio = dec; dm.use_collapse_triangulate = True
    bpy.context.view_layer.objects.active = o_; bpy.ops.object.modifier_apply(modifier="Facettes")
    bpy.data.objects.remove(o_)
    for p in me.polygons: p.use_smooth = False
    return me


def raster_uv(me, T):
    """Position 3D de chaque texel (dépliage déjà fait)."""
    uvl = me.uv_layers.active.data; pos = np.full((T, T, 3), np.nan, np.float32); nrm = np.zeros((T, T, 3), np.float32)
    co = np.array([v.co for v in me.vertices])
    for p in me.polygons:
        li = list(p.loop_indices); vi = [me.loops[l].vertex_index for l in li]
        uv = np.array([uvl[l].uv for l in li]) * (T - 1); P3 = co[vi]
        for k in range(1, len(li) - 1):
            tri = uv[[0, k, k + 1]]; pp = P3[[0, k, k + 1]]
            x0, y0 = np.floor(tri.min(0)).astype(int); x1, y1 = np.ceil(tri.max(0)).astype(int)
            gx, gy = np.meshgrid(np.arange(max(x0 - 1, 0), min(x1 + 2, T)), np.arange(max(y0 - 1, 0), min(y1 + 2, T)))
            A = np.array([[tri[1, 0] - tri[0, 0], tri[2, 0] - tri[0, 0]], [tri[1, 1] - tri[0, 1], tri[2, 1] - tri[0, 1]]])
            if abs(np.linalg.det(A)) < 1e-9: continue
            Ai = np.linalg.inv(A); d = np.stack([gx - tri[0, 0], gy - tri[0, 1]], -1) @ Ai.T
            b1, b2 = d[..., 0], d[..., 1]; b0 = 1 - b1 - b2; ins = (b0 > -0.02) & (b1 > -0.02) & (b2 > -0.02)
            q = b0[..., None] * pp[0] + b1[..., None] * pp[1] + b2[..., None] * pp[2]
            yy, xx = gy[ins], gx[ins]; pos[T - 1 - yy, xx] = q[ins]; nrm[T - 1 - yy, xx] = np.array(p.normal)
    return pos, nrm


def paint(pos, seed):
    T = pos.shape[0]; ok = ~np.isnan(pos[..., 0]); P = np.where(ok[..., None], pos, 0)
    r_ = np.random.default_rng(seed)
    lo, hi = P[ok].min(0) - 0.02, P[ok].max(0) + 0.02
    pts = r_.uniform(lo, hi, (int(np.prod(hi - lo) / 0.0006 ** 1 * 0.0) + 260, 3))
    d, _ = cKDTree(pts).query(P.reshape(-1, 3), k=2); edge = (d[:, 1] - d[:, 0]).reshape(T, T)
    pts2 = r_.uniform(lo, hi, (40, 3)); d2, _ = cKDTree(pts2).query(P.reshape(-1, 3), k=2); edge2 = (d2[:, 1] - d2[:, 0]).reshape(T, T)
    fine = np.exp(-(edge / 0.0011) ** 2); big = np.exp(-(edge2 / 0.0022) ** 2)
    n_ = ndi.gaussian_filter(r_.standard_normal((T, T)).astype(np.float32), 18); n_ /= n_.std() + 1e-6
    glow = np.clip(0.15 + 0.6 * n_, 0, 1)      # zones où la lave affleure
    crack = np.clip(0.45 * fine + big, 0, 1)
    base = np.array([0.075, 0.068, 0.075]) * (1 + 0.18 * ndi.gaussian_filter(r_.standard_normal((T, T)).astype(np.float32), 2)[..., None])
    alb = base * (1 - 0.6 * crack[..., None]) + np.array([0.40, 0.08, 0.03]) * (crack * glow)[..., None]
    em = np.array([1.0, 0.30, 0.06]) * (crack * glow)[..., None] ** 1.3
    em = em + ndi.gaussian_filter(em, (3, 3, 0)) * 0.6
    # fond hors îlots : couleur voisine (pas de liseré au filtrage)
    idx = ndi.distance_transform_edt(~ok, return_distances=False, return_indices=True)
    alb = alb[idx[0], idx[1]]; em = em[idx[0], idx[1]]
    return np.clip(alb, 0, 1), np.clip(em, 0, 1)


root = bpy.data.objects.new("Equipment", None); bpy.context.scene.collection.objects.link(root)
cro = bpy.data.objects.new("Croissant", None); bpy.context.scene.collection.objects.link(cro); cro.parent = root; cro.location = (0, 0, 0.35)
mat = bpy.data.materials.new("crescent"); mat.use_nodes = True; nt = mat.node_tree; bs = nt.nodes["Principled BSDF"]
T = 1024; alb_all = np.zeros((T, T, 3), np.float32); em_all = np.zeros((T, T, 3), np.float32)
specs = [("Fragment", (0.27, 0, 0), dict(R=0.215, ang=150, W=0.10, T=0.044, seed=11), 0),
         ("Fragment2", (-0.27, 0, 0), dict(R=0.195, ang=140, W=0.088, T=0.040, seed=23), 1)]
objs = []
for name, loc, sp, slot in specs:
    me = shard(**sp); me.name = name
    o = bpy.data.objects.new(name, me); bpy.context.scene.collection.objects.link(o); o.parent = cro; o.location = loc
    if slot == 1: o.rotation_euler = (0, math.radians(180), 0)
    me.materials.append(mat); objs.append(o)
    # dépliage : chaque fragment dans sa moitié de texture
    bpy.context.view_layer.objects.active = o; o.select_set(True); bpy.ops.object.mode_set(mode='EDIT'); bpy.ops.mesh.select_all(action='SELECT')
    bpy.ops.uv.smart_project(angle_limit=math.radians(50), island_margin=0.01); bpy.ops.object.mode_set(mode='OBJECT'); o.select_set(False)
    uvl = me.uv_layers.active.data
    for l in uvl: l.uv = Vector((l.uv[0], 0.5 * l.uv[1] + 0.5 * (1 - slot)))      # moitié haute / basse
    pos, nrm = raster_uv(me, T)
    half = slice(0, T // 2) if slot == 0 else slice(T // 2, T)
    a_, e_ = paint(pos, sp["seed"]); alb_all[half] = a_[half]; em_all[half] = e_[half]
    print(name, len(me.vertices), "sommets", len(me.polygons), "triangles")
Image.fromarray((alb_all * 255).astype(np.uint8)).save(os.path.join(D, "crescent_albedo.png"))
Image.fromarray((em_all * 255).astype(np.uint8)).save(os.path.join(D, "crescent_emission.png"))
ta = nt.nodes.new("ShaderNodeTexImage"); ta.image = bpy.data.images.load(os.path.join(D, "crescent_albedo.png")); nt.links.new(ta.outputs[0], bs.inputs["Base Color"])
te = nt.nodes.new("ShaderNodeTexImage"); te.image = bpy.data.images.load(os.path.join(D, "crescent_emission.png")); nt.links.new(te.outputs[0], bs.inputs["Emission Color"])
bs.inputs["Emission Strength"].default_value = 2.5; bs.inputs["Roughness"].default_value = 0.5
try: bs.inputs["Specular IOR Level"].default_value = 0.55
except KeyError: pass
for o in bpy.data.objects: o.select_set(True)
bpy.ops.export_scene.gltf(filepath=OUT, export_format='GLB', use_selection=True, export_image_format='WEBP', export_yup=True)
print("exporté", OUT, os.path.getsize(OUT))
if PREV:
    sc = bpy.context.scene; sc.render.engine = 'CYCLES'; sc.cycles.samples = 48; sc.cycles.device = 'CPU'
    sc.render.resolution_x = 900; sc.render.resolution_y = 420
    w = bpy.data.worlds.new("W"); sc.world = w; w.use_nodes = True; w.node_tree.nodes["Background"].inputs[0].default_value = (0.13, 0.12, 0.13, 1)
    cam = bpy.data.objects.new("Cam", bpy.data.cameras.new("Cam")); sc.collection.objects.link(cam); sc.camera = cam
    cam.location = (0, -1.3, 0.52); cam.rotation_euler = (math.radians(82), 0, 0); cam.data.lens = 50
    L = bpy.data.objects.new("L", bpy.data.lights.new("L", 'AREA')); L.data.energy = 260; L.data.size = 2; L.location = (0.8, -1.2, 1.4); L.rotation_euler = (math.radians(40), 0, math.radians(30)); sc.collection.objects.link(L)
    sc.view_settings.view_transform = 'Standard'
    sc.render.filepath = PREV; bpy.ops.render.render(write_still=True); print("aperçu", PREV)
