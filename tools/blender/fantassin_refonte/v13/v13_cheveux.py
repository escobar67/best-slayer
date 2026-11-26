"""Tete v13 : coupe reconstruite d'apres cheveux_4vues.png. Chaque meche est un ruban lenticulaire (3 sommets en travers, bombe,
effile en pointe) qui NAIT sur le cuir chevelu, suit le crane en se decollant peu a peu (collision avec la tete : jamais dedans,
jamais de vide a la racine), ondule en S dans le plan tangent, tombe, puis se crochete vers l'exterieur et le haut.
Structure lue sur les 4 vues : epi / raie cote consume, etages en tuiles (nuque, tour bas, cotes, tour haut, couronne, dessus),
frange en rideau (grande meche en S entre les yeux, rideau cote consume, balayages vers la tempe saine). Aucun bleu, aucune emission."""
import bpy, math, numpy as np
from mathutils import Vector
from mathutils.bvhtree import BVHTree
import v13pc as K, v13_refs as R
C0 = np.array([0.0, -3.0, 167.0])                    # centre de la tete (cm) : azimut 0 = face, 90 = cote consume (+x), 180 = dos ; elevation
EPI = np.array([2.5, 0.5])                           # epi (x, y) au sommet, cote consume
LIGNE = [(0, 30), (35, 31), (55, 24), (68, 10), (76, -8), (84, -12), (88, 5), (112, 6), (122, -15), (140, -38), (180, -44)]
def sm(a, b, x): t = np.clip((np.asarray(x, 'f8') - a) / (b - a), 0, 1); return t * t * (3 - 2 * t)
def ligne(az): a = np.abs((np.asarray(az, 'f8') + 180) % 360 - 180); return np.interp(a, [x for x, _ in LIGNE], [y for _, y in LIGNE])
def azel(P):
    d = P - C0; return np.degrees(np.arctan2(d[:, 0], -d[:, 1])), np.degrees(np.arctan2(d[:, 2], np.hypot(d[:, 0], d[:, 1])))
def cuir(P):
    """Masque 0..1 du cuir chevelu (pour la peinture de la tete) : au-dessus de la ligne d'implantation, bord irregulier."""
    az, el = azel(P); n = 2.0 * np.sin(P[:, 0] * 1.7 + P[:, 2] * 2.3) + 1.5 * np.sin(P[:, 1] * 2.9 - P[:, 2] * 1.3); return sm(-3.5, 1.5, el - ligne(az) + n)
def rot(v, ax, a):
    ax = ax / (np.linalg.norm(ax) + 1e-12); return v * math.cos(a) + np.cross(ax, v) * math.sin(a) + ax * (ax @ v) * (1 - math.cos(a))
def unit(v): return v / (np.linalg.norm(v) + 1e-12)
class Tete:
    def __init__(self, nom='T13'):
        o = bpy.data.objects[nom]; P = K.co(o) * 100; self.bvh = BVHTree.FromPolygons([Vector(p) for p in P.tolist()], [tuple(p.vertices) for p in o.data.polygons])
    def scalp(self, az, el):
        a, e = math.radians(az), math.radians(el); d = Vector((math.sin(a) * math.cos(e), -math.cos(a) * math.cos(e), math.sin(e)))
        h = self.bvh.ray_cast(Vector(C0.tolist()), d, 40.0); p = np.array(h[0]); n = np.array(h[1]); n = n if n @ np.array(d) > 0 else -n; return p, n
    def dessus(self, x, y):
        loc, nv, sd = self.pres(np.array([x, y, 181.0])); az = math.degrees(math.atan2(loc[0] - C0[0], -(loc[1] - C0[1]))); el = math.degrees(math.atan2(loc[2] - C0[2], math.hypot(loc[0] - C0[0], loc[1] - C0[1]))); return self.scalp(az, el)
    def pres(self, p):
        loc, fn, idx, dist = self.bvh.find_nearest(Vector(p.tolist())); loc = np.array(loc); fn = np.array(fn); v = p - loc
        if v @ fn < 0: return loc, fn, -dist
        return loc, (v / dist if dist > 0.05 else fn), dist
def tracer(T, p, nv, t, L, h1, sway=30, freq=0.9, ph=0.0, grav=0.5, hook=60, hs=1, hf=0.3, up=0.3, h0=-0.15, cling=0.6, n=36, hors=0.9, ex=1.5, plan=0.5):
    """Chemin d'une meche depuis la racine p (normale nv), direction de depart t (tangente). h1 : decollement final (cm), lent au depart
    (la meche couvre les racines de l'etage du dessous) puis franc. hook : crochet final, surtout DANS le plan du ruban (faucille, sens hs),
    avec une part `hors` vers l'exterieur / le haut."""
    t = unit(t - (t @ nv) * nv); pts = []; nrm = []; upv = np.array([0, 0, 1.0]); ds = L / n
    for i in range(n + 1):
        s = i / n; loc, nv, sd = T.pres(p); h = h0 + (h1 - h0) * s ** ex; cro = s > 1 - hf
        if not cro:
            p = loc + nv * h if sd < h else loc + nv * (sd + (h - sd) * cling * (1 - s))
        elif sd < 0.4: p = loc + nv * 0.4
        pts.append(p.copy()); nrm.append(nv.copy())
        dth = math.radians(sway) * (math.sin(2 * math.pi * (freq * (s + 1 / n) + ph)) - math.sin(2 * math.pi * (freq * s + ph))); t = rot(t, nv, dth)
        t = unit(t + np.array([0, 0, -1.0]) * grav * 4.0 / n * float(sm(0.1, 0.5, s)))
        if cro:
            t = rot(t, nv, plan * hs * math.radians(hook) / (n * hf)); tg = unit(nv * (1 - up) + upv * up); ax = np.cross(t, tg)
            if np.linalg.norm(ax) > 1e-3: t = rot(t, ax, hors * math.radians(hook) / (n * hf))
        else: t = unit(t - (t @ nv) * nv * 0.7)
        p = p + t * ds
    return np.array(pts), np.array(nrm)
def spline(T, W, n=30):
    """Meche dessinee a la main : points de passage (azimut, elevation, decollement cm) -> courbe de Catmull-Rom."""
    Q = []
    for az, el, h in W: p, nv = T.scalp(az, el); Q.append(p + nv * h)
    Q = np.array(Q); Q = np.vstack([2 * Q[0] - Q[1], Q, 2 * Q[-1] - Q[-2]]); m = len(Q) - 3; pts = []
    for u in np.linspace(0, m, n + 1):
        i = min(int(u), m - 1); f = u - i; a, b, c, d = Q[i], Q[i + 1], Q[i + 2], Q[i + 3]
        pts.append(0.5 * ((2 * b) + (-a + c) * f + (2 * a - 5 * b + 4 * c - d) * f * f + (-a + 3 * b - 3 * c + d) * f ** 3))
    pts = np.array(pts); nrm = np.array([T.pres(p)[1] for p in pts]); return pts, nrm
def largeur(s): return (0.5 + 0.5 * sm(0.0, 0.22, s)) * np.where(s < 0.5, 1.0, (np.clip(1 - s, 0, 1) / 0.5) ** 0.8)
def ruban(G, pts, nrm, w, nseg, var, teinte, bombe=0.22):
    n = len(pts) - 1; u = n * (1 - (1 - np.linspace(0, 1, nseg + 1)) ** 1.35); i0 = np.minimum(u.astype(int), n - 1); f = (u - i0)[:, None]
    P = pts[i0] * (1 - f) + pts[i0 + 1] * f; N = nrm[i0] * (1 - f) + nrm[i0 + 1] * f; Tn = np.gradient(P, axis=0); Tn /= np.linalg.norm(Tn, axis=1, keepdims=True) + 1e-9
    La = np.cross(N, Tn); La /= np.linalg.norm(La, axis=1, keepdims=True) + 1e-9
    for i in range(1, len(La)):                           # pas de vrille : le travers garde son sens d'un anneau au suivant
        if La[i] @ La[i - 1] < 0: La[i] = -La[i]
    Nn = np.cross(Tn, La); s = u / n; ws = w * largeur(s); b0 = len(G['v']); ring = []
    for i in range(nseg):
        a = len(G['v']); G['v'] += [P[i] - La[i] * ws[i] / 2 - Nn[i] * 0.06 * ws[i], P[i] + Nn[i] * bombe * ws[i], P[i] + La[i] * ws[i] / 2 - Nn[i] * 0.06 * ws[i]]
        G['uv'] += [((var + 0.04) / 4, s[i]), ((var + 0.5) / 4, s[i]), ((var + 0.96) / 4, s[i])]; G['c'] += [teinte] * 3; ring.append(a)
    tip = len(G['v']); G['v'].append(P[nseg]); G['uv'].append(((var + 0.5) / 4, 1.0)); G['c'].append(teinte)
    for i in range(nseg - 1):
        a, b = ring[i], ring[i + 1]; G['f'] += [(a, a + 1, b + 1), (a, b + 1, b), (a + 1, a + 2, b + 2), (a + 1, b + 2, b + 1)]
    a = ring[-1]; G['f'] += [(a, a + 1, tip), (a + 1, a + 2, tip)]
# ---- etages : nom, elevation, azimut debut, fin, nombre, longueur, largeur, decollement, cap, ondulation, gravite, crochet, part vers le haut
ETAGES = [('N1', -36, 118, 242, 6, 8.0, 3.4, 1.0, 0, 18, 0.30, 35, 0.0),
          ('N2', -22, 104, 256, 8, 10.0, 3.8, 1.6, 0, 26, 0.30, 50, 0.1),
          ('B1', -6, 96, 264, 10, 11.5, 4.4, 2.6, 8, 34, 0.40, 70, 0.25),
          ('B2', 12, 62, 298, 12, 12.5, 4.8, 3.4, 12, 38, 0.50, 80, 0.35),
          ('B3', 30, 48, 312, 12, 13.5, 5.0, 4.0, 20, 42, 0.50, 90, 0.45),
          ('B4', 48, 52, 308, 10, 13.5, 5.2, 4.6, 25, 44, 0.50, 95, 0.55),
          ('B5', 63, 60, 300, 7, 11.0, 5.4, 2.6, 25, 36, 0.50, 70, 0.5)]
# ---- couronne autour de l'epi : nom, rayon de la racine (cm), nombre, longueur, largeur, decollement, cap (0 = radial sortant, 180 = traverse l'epi), ondulation, gravite, crochet, haut
COURONNE = [('C1', 5.5, 10, 13.5, 5.2, 5.2, 30, 40, 0.30, 110, 0.8),
            ('C2', 2.6, 8, 12.5, 5.0, 5.0, 42, 36, 0.20, 110, 0.9),
            ('C3', 2.2, 5, 9.0, 4.8, 3.6, 195, 20, 0.05, 70, 0.8)]
# ---- frange et balayages dessines a la main : (azimut, elevation, decollement) ; largeur ; segments
HEROS = dict(
    F1=([(20, 62, -0.1), (5, 50, 1.8), (-10, 40, 2.6), (-12, 30, 2.4), (-6, 20, 1.9), (0, 13, 1.8), (5, 8, 2.4), (10, 7, 3.2)], 3.0, 11),
    F2=([(30, 58, -0.1), (44, 45, 1.5), (56, 30, 2.2), (61, 14, 2.4), (60, 0, 2.2), (56, -12, 2.6), (50, -20, 3.6)], 3.4, 10),
    F3=([(15, 66, -0.1), (-10, 52, 2.0), (-30, 42, 3.0), (-48, 30, 3.2), (-58, 16, 3.0), (-60, 2, 3.0), (-56, -10, 4.0)], 3.8, 10),
    F4=([(10, 72, -0.1), (-20, 60, 2.5), (-45, 50, 3.6), (-65, 38, 4.0), (-78, 24, 4.0), (-84, 14, 4.4), (-88, 8, 5.4)], 3.2, 10),
    F5=([(24, 60, -0.1), (32, 48, 1.2), (38, 38, 1.6), (38, 30, 1.8), (34, 25, 2.6)], 2.4, 8),
    F6=([(12, 64, -0.1), (-8, 50, 1.6), (-24, 38, 2.2), (-32, 26, 2.2), (-30, 16, 2.0), (-25, 10, 2.8)], 3.0, 9),
    F7=([(34, 62, -0.1), (50, 52, 2.2), (66, 40, 3.2), (76, 26, 3.6), (80, 12, 3.8), (80, 0, 4.8), (78, -6, 6.0)], 3.8, 10))
REGL = dict(dens=1.0, lift=1.0, long=1.0, large=1.0, seg=10, sain=1.12)
def construire(seed=3, nom='Cheveux13', **kw):
    Rg = dict(REGL); Rg.update(kw); T = Tete(); rng = np.random.default_rng(seed); G = dict(v=[], f=[], uv=[], c=[]); nb = 0
    def meche(p, nv, t, L, w, h1, sw, gr, hk, up, sain, ex=1.5):
        nonlocal nb
        k = Rg['sain'] if sain else 1.0; sg = rng.choice([-1, 1])
        pts, nrm = tracer(T, p, nv, t, L * Rg['long'] * k * rng.uniform(0.88, 1.14), h1 * Rg['lift'] * k * rng.uniform(0.85, 1.15), sway=sw * sg * rng.uniform(0.7, 1.2), freq=rng.uniform(0.75, 1.1),
                          ph=rng.uniform(0, 1), grav=gr, hook=hk * rng.uniform(0.7, 1.3), hs=rng.choice([-1, 1]), hf=rng.uniform(0.30, 0.45), up=up, ex=ex)
        ruban(G, pts, nrm, w * Rg['large'] * rng.uniform(0.85, 1.15), Rg['seg'], int(rng.integers(0, 4)), float(rng.uniform(0.82, 1.08))); nb += 1
    for (et, el, a0, a1, cnt, L, w, h1, cap, sw, gr, hk, up) in ETAGES:
        cnt = max(2, int(round(cnt * Rg['dens']))); pas = (a1 - a0) / cnt
        for j in range(cnt):
            az = a0 + (j + 0.5) * pas + rng.uniform(-0.25, 0.25) * pas; e = el + rng.uniform(-3, 3); e = max(e, float(ligne(az)) + 3.0); p, nv = T.scalp(az, e)
            base = np.array([0, 0, -1.0]); base = unit(base - (base @ nv) * nv); side = np.cross(nv, base); c = math.radians(cap + rng.uniform(-14, 14))
            meche(p, nv, math.cos(c) * base + math.sin(c) * side, L, w, h1, sw, gr, hk, up, (az % 360) > 180)
    for (et, rho, cnt, L, w, h1, cap, sw, gr, hk, up) in COURONNE:
        ph0 = rng.uniform(0, 360)
        for j in range(cnt):
            phi = math.radians(ph0 + (j + rng.uniform(-0.2, 0.2)) * 360.0 / cnt); c = math.radians(cap + rng.uniform(-12, 12)); d = np.array([math.cos(phi), math.sin(phi), 0.0])
            p, nv = T.dessus(EPI[0] + rho * d[0], EPI[1] + rho * d[1]); t = rot(d, np.array([0, 0, 1.0]), c)
            if cap < 90 and t[1] < -0.8 * math.hypot(t[0], t[1]): continue                 # secteur du front : c'est la frange dessinee qui s'en charge
            meche(p, nv, t, L, w, h1, sw, gr, hk, up, t[0] < 0, ex=0.55)
    for nomh, (W, w, ns) in HEROS.items():
        pts, nrm = spline(T, W); ruban(G, pts, nrm, w * Rg['large'], ns, int(rng.integers(0, 4)), float(rng.uniform(0.9, 1.08))); nb += 1
    if nom in bpy.data.objects: bpy.data.objects.remove(bpy.data.objects[nom])
    me = bpy.data.meshes.new(nom); me.from_pydata([tuple((p / 100).tolist()) for p in G['v']], [], G['f']); me.update()
    uvl = me.uv_layers.new(name='UVMap'); li = np.empty(len(me.loops), 'i4'); me.loops.foreach_get('vertex_index', li); UV = np.array(G['uv'], 'f4'); uvl.data.foreach_set('uv', UV[li].ravel())
    ca = me.color_attributes.new('Col', 'FLOAT_COLOR', 'POINT'); c = np.array(G['c'], 'f4'); ca.data.foreach_set('color', np.column_stack([c, c, c, np.ones_like(c)]).ravel())
    for p in me.polygons: p.use_smooth = True
    o = bpy.data.objects.new(nom, me); bpy.context.scene.collection.objects.link(o); materiau(o)
    P = np.array(G['v']); return dict(meches=nb, triangles=len(me.polygons), sommets=len(me.vertices), x=(round(P[:, 0].min(), 1), round(P[:, 0].max(), 1)), y=(round(P[:, 1].min(), 1), round(P[:, 1].max(), 1)), z=(round(P[:, 2].min(), 1), round(P[:, 2].max(), 1)))
BRUN = np.array([0.215, 0.125, 0.108], 'f4')          # brun fonce chaud (valeurs du fichier, sRGB) ; aucun bleu
def texture(S=512):
    rng = np.random.default_rng(11); v, u = np.mgrid[0:S, 0:S].astype('f4'); u = (u + 0.5) / S; v = 1 - (v + 0.5) / S; col = (u * 4).astype(int).clip(0, 3); uu = u * 4 - col
    lum = np.ones((S, S), 'f4')
    for k in range(4):
        m = col == k; f = np.zeros((S, S), 'f4')
        for j in range(9):
            fr = rng.uniform(4, 34); f += rng.uniform(0.3, 1.0) * np.sin(2 * math.pi * (fr * uu + rng.uniform(0, 1) + rng.uniform(-0.15, 0.15) * np.sin(2 * math.pi * (v * rng.uniform(0.5, 1.5) + rng.uniform(0, 1))))) / (1 + fr / 12)
        lum = np.where(m, 1 + 0.085 * f, lum)
    lum *= 1 - 0.42 * np.abs(2 * uu - 1) ** 3; lum *= 1 + 0.10 * np.exp(-((uu - 0.42) / 0.16) ** 2)
    lum *= 0.55 + 0.45 * sm(0.0, 0.22, v) + 0.14 * sm(0.55, 1.0, v); lum *= 1 + 0.10 * np.exp(-((v - 0.48) / 0.14) ** 2)
    a = np.clip(BRUN[None, None] * lum[..., None], 0, 1); K.save(a, K.T9D + '\\chr_fantassin_v13_cheveux.png'); return dict(bleu_max=float((a[..., 2] / a[..., 0]).max()))
def materiau(o=None):
    o = o or bpy.data.objects['Cheveux13']; m = bpy.data.materials.get('M13_CHEVEUX') or bpy.data.materials.new('M13_CHEVEUX'); m.use_nodes = True; nt = m.node_tree; nt.nodes.clear()
    out = nt.nodes.new('ShaderNodeOutputMaterial'); b = nt.nodes.new('ShaderNodeBsdfPrincipled'); nt.links.new(b.outputs[0], out.inputs[0])
    t = nt.nodes.new('ShaderNodeTexImage'); old = bpy.data.images.get('v13_cheveux')
    if old: bpy.data.images.remove(old)
    im = bpy.data.images.load(K.T9D + '\\chr_fantassin_v13_cheveux.png'); im.name = 'v13_cheveux'; t.image = im
    at = nt.nodes.new('ShaderNodeAttribute'); at.attribute_name = 'Col'; mx = nt.nodes.new('ShaderNodeMix'); mx.data_type = 'RGBA'; mx.blend_type = 'MULTIPLY'; mx.inputs[0].default_value = 1.0
    nt.links.new(t.outputs[0], mx.inputs[6]); nt.links.new(at.outputs[0], mx.inputs[7]); nt.links.new(mx.outputs[2], b.inputs['Base Color'])
    b.inputs['Roughness'].default_value = 0.5; b.inputs['Specular IOR Level'].default_value = 0.3; b.inputs['Emission Strength'].default_value = 0.0
    m.use_backface_culling = False; o.data.materials.clear(); o.data.materials.append(m); return m
def controle(nom='Cheveux13'):
    """Part de l'oeil sain et de l'oeil consume cachee par les cheveux vus de face ; racines : distance de la premiere rangee a la tete."""
    o = bpy.data.objects[nom]; P = K.co(o) * 100; bv = BVHTree.FromPolygons([Vector(p) for p in P.tolist()], [tuple(p.vertices) for p in o.data.polygons]); out = {}
    for n in ('OEIL13_R', 'OEIL13_L'):
        e = bpy.data.objects[n]; c = np.array(e.location) * 100; sx, sz = e.scale[0] * 100 * 0.8, e.scale[2] * 100 * 0.45; h = 0; tot = 0
        for dx in np.linspace(-sx, sx, 9):
            for dz in np.linspace(-sz, sz, 5):
                tot += 1; h += bv.ray_cast(Vector((c[0] + dx, c[1] - 1.0, c[2] + dz)), Vector((0, -1, 0)), 30)[0] is not None
        out[n] = round(100 * h / tot, 1)
    return out
