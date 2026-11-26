"""Tete v8 : cheveux en grandes meches (cartes de section lenticulaire : 3 sommets en travers, centre bombe).
Meches en S, larges a la racine, effilees, pointe relevee en crochet ; frange posee a la main en travers du front
et de l'oeil sain ; gros volume au sommet ; cotes evases ; nuque courte. Texture peinte par script (racine sombre,
rubans clairs, lisere bleu clair sur les bords et vers la pointe, alpha doux). Unites internes : cm."""
import bpy, bmesh, math, numpy as np
from mathutils import Vector
from mathutils.bvhtree import BVHTree
import v8pc as K
C = np.array([0.0, -2.5, 168.5])            # centre du crane
EPI = np.array([1.5, -6.5, 176.5])          # depart des meches : avant du sommet, cote consume (raie de l'illustration)
SEG = 8                                     # 7 segments pleins (4 triangles) + pointe (2 triangles) = 30 triangles
HAIRLINE_Y = [-12.5, -9.0, -5.0, -1.5, 1.5, 4.0, 8.0]; HAIRLINE_Z = [172.6, 172.3, 170.6, 168.6, 164.0, 160.5, 159.5]
def _bvh():
    return BVHTree.FromObject(bpy.data.objects['T8'], bpy.context.evaluated_depsgraph_get())
def _n(v): return v / (np.linalg.norm(v) + 1e-9)
def sm(a, b, x): t = np.clip((x - a) / (b - a), 0, 1); return t * t * (3 - 2 * t)
def racines(bvh, dmin=2.55, seed=3, n=5000):
    """Racines sur le cuir chevelu (rayons depuis le centre), tirage a distance minimale."""
    rng = np.random.default_rng(seed); R = []
    for _ in range(n):
        d = _n(rng.normal(size=3))
        if d[2] < -0.75: continue
        h = bvh.ray_cast(Vector(C / 100), Vector(d), 0.5)
        if h[0] is None: continue
        p = np.array(h[0]) * 100; nn = np.array(h[1])
        if p[2] < np.interp(p[1], HAIRLINE_Y, HAIRLINE_Z) + 0.6: continue
        if abs(p[0]) > 6.2 and -5.5 < p[1] < 2.0 and p[2] < 167.8: continue
        if R and min(np.linalg.norm(p - r[0]) for r in R) < dmin: continue
        R.append((p, nn))
    return R
def spine_auto(p, n, rng):
    up = max(n[2], 0.0); bas = p[2] < 164.5
    L = (4.8 + 2.0 * rng.random()) if bas else 6.5 + 3.5 * up + 2.2 * rng.random()
    H = 1.0 + 4.0 * up ** 1.5 + 0.8 * rng.random()
    r = p - EPI; d = r - n * (r @ n); d = _n(d) if np.linalg.norm(d) > 0.5 else np.array([-1.0, 0, 0])
    z = np.array([0, 0, -1.0]); zt = _n(z - n * (z @ n) + 1e-6); d = _n(d * (0.5 + up) + zt * (1.1 - up))
    bal = np.array([-1.0 if p[0] < 2.2 else 1.0, 0.25, 0]); bt = bal - n * (bal @ n); d = _n(d + bt * 0.55 * up)       # sommet balaye vers le cote sain
    s = np.cross(n, d); a = rng.normal() * 0.3; d = _n(d * math.cos(a) + s * math.sin(a)); s = np.cross(n, d)
    rad = _n(np.array([p[0], p[1] - C[1], 0.0]) + 1e-6); croc = _n(np.array([0, 0, 1.0]) * (0.75 + 0.3 * rng.random()) + rad * 0.75)
    Hk = (1.8 + 1.8 * rng.random()) * (0.7 if bas else 1.0); A = (1.5 + 1.2 * rng.random()) * rng.choice([-1, 1]); g = 0.08 + 0.22 * (1 - up)
    ev = (1.5 + 1.5 * rng.random()) * (1 - up) * (0.6 if bas else 1.0)                    # cotes evases
    if up > 0.75 and rng.random() < 0.4: H *= 1.2; g = 0.0; Hk *= 1.4; L *= 0.8                # epis du sommet : montent et se recourbent
    t = np.linspace(0, 1, SEG + 1)[:, None]
    P = p - n * 0.3 + d * L * t + n * H * np.sin(math.pi * t ** 0.75) + s * A * np.sin(2 * math.pi * t * 0.85) * t + z * g * L * t ** 2 + croc * Hk * sm(0.55, 1.0, t) ** 1.5 + rad * ev * t ** 1.5
    W = (3.3 + 1.4 * up + 0.9 * rng.random()) * (0.75 if bas else 1.0); return P, W, n
# meches posees a la main : racine (approx.), pointe, largeur (cm). Cote sain = -X. Frange puis tempes des deux cotes.
FRANGE = [((2.0, -9.5, 175.0), (-2.0, -14.8, 165.6), 4.0), ((0.5, -10.0, 174.8), (-4.4, -14.2, 170.0), 3.8), ((-1.5, -10.0, 174.5), (-6.9, -12.0, 169.2), 3.6),
          ((-3.5, -9.0, 174.0), (-8.0, -9.6, 165.2), 3.4), ((3.0, -9.5, 174.8), (0.6, -14.8, 169.2), 3.2), ((4.0, -9.0, 174.5), (5.6, -13.2, 171.4), 3.4),
          ((5.2, -8.0, 173.8), (8.6, -10.6, 170.6), 3.2), ((-5.0, -7.5, 173.5), (-8.8, -7.2, 163.4), 3.2), ((-0.5, -10.2, 174.6), (-3.0, -14.8, 170.4), 3.0),
          ((1.2, -8.5, 176.0), (-1.2, -15.0, 170.5), 3.8), ((-2.5, -8.5, 175.5), (-5.6, -13.8, 169.6), 3.6),
          ((6.0, -6.5, 172.5), (10.5, -7.5, 168.2), 3.2), ((6.5, -4.5, 171.0), (11.0, -5.0, 165.0), 3.2), ((4.5, -8.5, 174.2), (9.2, -10.0, 173.0), 3.2),
          ((-6.0, -6.5, 172.5), (-10.8, -7.0, 166.5), 3.2), ((-6.5, -4.5, 171.0), (-11.0, -4.5, 163.5), 3.2), ((-6.3, -5.5, 170.0), (-9.0, -6.5, 160.5), 3.0),
          ((-1.0, -9.8, 175.2), (-3.8, -14.4, 169.8), 3.6), ((-3.0, -9.3, 174.8), (-6.2, -13.2, 170.0), 3.4), ((0.8, -9.8, 175.4), (-1.6, -15.0, 168.8), 3.6),
          ((2.8, -7.5, 176.3), (6.5, -11.5, 175.5), 3.6), ((-0.5, -7.0, 176.5), (-6.5, -11.0, 173.0), 4.0), ((-3.5, -6.5, 176.0), (-9.5, -8.5, 171.5), 3.8)]
def spine_frange(bvh, a, b, W):
    h = bvh.ray_cast(Vector(C / 100), Vector(_n(np.array(a) - C)), 0.5); p = np.array(h[0]) * 100; n = np.array(h[1]); b = np.array(b)
    up = np.array([0, 0, 1.0]); av = _n(n * np.array([1, 1, 0]) + np.array([0, -0.7, 0])); P1 = p + n * 3.0 + av * 2.2 + up * 1.2; P2 = b + av * 2.4 + up * 3.6 + (p - b) * 0.12
    t = np.linspace(0, 1, SEG + 1)[:, None]; P = (1 - t) ** 3 * (p - n * 0.3) + 3 * (1 - t) ** 2 * t * P1 + 3 * (1 - t) * t ** 2 * P2 + t ** 3 * b
    lat = _n(np.cross(b - p, av)); P = P + lat * 0.8 * np.sin(2 * math.pi * t * 0.9) * t + (av * 0.9 + up * 0.7 + _n(np.array([b[0], 0, 0]) + 1e-6) * 0.6) * sm(0.62, 1.0, t) ** 1.5 * 1.9
    return P, W, av
def degager(bvh, P, marge0=0.25, marge1=0.9):
    """Sort la meche de la tete : distance minimale a la peau, croissante vers la pointe."""
    P = P.copy()
    for i in range(1, len(P)):
        loc, nor, idx, dist = bvh.find_nearest(Vector(P[i] / 100)); loc = np.array(loc) * 100; nor = np.array(nor); sd = (P[i] - loc) @ nor
        m = marge0 + (marge1 - marge0) * i / (len(P) - 1)
        if sd < m: P[i] = loc + nor * m
    return P
def carte(bm, uvl, P, W, col, rng, ref):
    """Ruban lenticulaire : la face bombee regarde ref (normale du cuir chevelu, ou l'avant pour la frange), transportee le long de la meche."""
    n = len(P); T = np.gradient(P, axis=0); T /= np.linalg.norm(T, axis=1)[:, None] + 1e-9; rings = []; prev = None; tw = rng.normal() * 0.2
    for i in range(n):
        t = i / (n - 1); m = None
        for cand in (ref, P[i] - C, np.array([0, 0, 1.0]), np.array([0, -1.0, 0])):
            c = cand - T[i] * (cand @ T[i])
            if np.linalg.norm(c) > 0.3 * np.linalg.norm(cand): m = _n(c); break
        if prev is not None:
            pt = prev - T[i] * (prev @ T[i]); m = _n(0.65 * _n(pt) + 0.35 * m)
        prev = m; s = np.cross(T[i], m); a = tw * t; s2 = s * math.cos(a) + m * math.sin(a); m2 = m * math.cos(a) - s * math.sin(a)
        w = W * (0.6 + 0.4 * sm(0.0, 0.25, t)) * (1 - t ** 2.1) ** 0.95
        if i == n - 1: rings.append([bm.verts.new(tuple(P[i] / 100))]); continue
        rings.append([bm.verts.new(tuple((P[i] - s2 * w / 2) / 100)), bm.verts.new(tuple((P[i] + m2 * w * 0.30) / 100)), bm.verts.new(tuple((P[i] + s2 * w / 2) / 100))])
    u0 = col / 4.0; U = [u0 + 0.012, u0 + 0.125, u0 + 0.238]
    def face(vs, uvs):
        f = bm.faces.new(vs); f.smooth = True
        for l, uv in zip(f.loops, uvs): l[uvl].uv = uv
    for i in range(n - 2):
        a, b = rings[i], rings[i + 1]; v0, v1 = i / (n - 1), (i + 1) / (n - 1)
        for k in (0, 1):
            face([a[k], a[k + 1], b[k + 1]], [(U[k], v0), (U[k + 1], v0), (U[k + 1], v1)]); face([a[k], b[k + 1], b[k]], [(U[k], v0), (U[k + 1], v1), (U[k], v1)])
    a = rings[-2]; tip = rings[-1][0]; v0 = (n - 2) / (n - 1)
    for k in (0, 1): face([a[k], a[k + 1], tip], [(U[k], v0), (U[k + 1], v0), (U[1], 1.0)])
def construire(seed=3, dmin=1.68, nom='Cheveux8'):
    bvh = _bvh(); rng = np.random.default_rng(seed); R = racines(bvh, dmin, seed); bm = bmesh.new(); uvl = bm.loops.layers.uv.new('UVMap'); nb = 0
    for p, n in R:
        if p[1] < -7.0 and p[2] > 171.0 and abs(p[0]) < 6.0: continue                     # zone de la frange : meches posees a la main
        P, W, ref = spine_auto(p, n, rng); carte(bm, uvl, degager(bvh, P), W, int(rng.integers(4)), rng, ref); nb += 1
    for a, b, W in FRANGE:
        P, W, ref = spine_frange(bvh, a, b, W); carte(bm, uvl, degager(bvh, P, 0.3, 1.3), W * 1.2, int(rng.integers(4)), rng, ref); nb += 1
    old = bpy.data.objects.get(nom)
    if old: me = old.data; bpy.data.objects.remove(old); bpy.data.meshes.remove(me)
    me = bpy.data.meshes.new(nom); bm.to_mesh(me); bm.free(); o = bpy.data.objects.new(nom, me); bpy.context.scene.collection.objects.link(o)
    materiau(o); return nb, len(me.polygons)
def texture(Wd=512, H=1024, seed=4):
    """4 colonnes de meche. u en travers, v racine (bas de l'image = v 0) -> pointe."""
    rng = np.random.default_rng(seed); a = np.zeros((H, Wd, 4), 'f4'); cw = Wd // 4; v = (1 - (np.arange(H) + 0.5) / H)[:, None]; u = ((np.arange(cw) + 0.5) / cw)[None]
    for c in range(4):
        base = np.array([0.040, 0.024, 0.026]) * (1 - sm(0.0, 0.35, v))[..., None] + np.array([0.125, 0.072, 0.074]) * sm(0.0, 0.35, v)[..., None]
        base = base * np.ones((1, cw, 1)); rub = np.zeros((H, cw))
        for _ in range(6):                                                               # rubans peints, larges et lisses
            cu = rng.random(); wu = 0.035 + 0.07 * rng.random(); amp = 0.4 + 0.6 * rng.random(); ph = rng.random() * 6.28
            rub += amp * np.exp(-((u - cu - 0.03 * np.sin(v * 5 + ph)) / wu) ** 2) * (0.5 + 0.5 * np.sin(v * (2 + 3 * rng.random()) + ph))
        base = base * (1 + 0.85 * np.clip(rub, 0, 1.4)[..., None]) + np.array([0.05, 0.03, 0.03]) * np.clip(rub, 0, 1)[..., None] * 0.35
        som = 0.5 * np.exp(-((v - 0.42 - 0.05 * np.sin(u * 9 + c)) / 0.10) ** 2)         # reflet peint en bande
        base = base + np.array([0.11, 0.075, 0.07]) * som[..., None] * (0.4 + 0.6 * np.clip(rub, 0, 1))[..., None]
        bord = np.minimum(u, 1 - u); lis = sm(0.11, 0.02, bord) * (0.25 + 0.75 * sm(0.2, 0.9, v)); lis = np.maximum(lis, sm(0.9, 1.0, v) * 0.6)
        base = base * (1 - lis[..., None]) + np.array([0.26, 0.55, 0.78]) * lis[..., None]
        al = sm(0.0, 0.045, bord) * np.ones((H, 1)); a[:, c * cw:(c + 1) * cw, :3] = base; a[:, c * cw:(c + 1) * cw, 3] = al
    p = K.T8D + '\\chr_fantassin_v8_cheveux.png'; K.save(np.clip(a, 0, 1), p); return p
def materiau(o):
    p = texture(); m = bpy.data.materials.get('M8_CHEVEUX') or bpy.data.materials.new('M8_CHEVEUX'); m.use_nodes = True; nt = m.node_tree; nt.nodes.clear()
    out = nt.nodes.new('ShaderNodeOutputMaterial'); b = nt.nodes.new('ShaderNodeBsdfPrincipled'); nt.links.new(b.outputs[0], out.inputs[0]); t = nt.nodes.new('ShaderNodeTexImage')
    old = bpy.data.images.get('v8_cheveux')
    if old: bpy.data.images.remove(old)
    im = bpy.data.images.load(p); im.name = 'v8_cheveux'; t.image = im; nt.links.new(t.outputs[0], b.inputs['Base Color']); nt.links.new(t.outputs[1], b.inputs['Alpha'])
    b.inputs['Roughness'].default_value = 0.8; b.inputs['Specular IOR Level'].default_value = 0.15
    m.use_backface_culling = False
    try: m.surface_render_method = 'DITHERED'
    except Exception: pass
    o.data.materials.clear(); o.data.materials.append(m); return m
