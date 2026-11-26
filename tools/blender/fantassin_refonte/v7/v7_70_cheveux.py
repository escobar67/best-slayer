"""Cheveux de la tete v7 : meches guides en courbes de cheveux natives (objet CURVES 'HAIR7'), converties en cartes de
section lenticulaire (3 sommets en travers, centre bombe) a pointe effilee ; 4 couches ; texture procedurale de brins
(degrade racine-pointe, alpha doux, pointes qui s'effilochent). Budget : <= 3 500 triangles."""
import bpy, bmesh, math, numpy as np
from mathutils import Vector
from mathutils.bvhtree import BVHTree
import v7pc as K

C0 = np.array([0.0, -0.020, 1.690])                     # centre du crane (m)
UW = np.array([0.18, 0.42, 1.0]); UW /= np.linalg.norm(UW)   # epi (sommet arriere, cote consume)

def _bvh():
    o = bpy.data.objects['T7_LO']; P = K.co(o)
    return BVHTree.FromPolygons([Vector(p) for p in P], [tuple(p.vertices) for p in o.data.polygons])
def _rayon(t, u):
    h = t.ray_cast(Vector(C0 + u * 0.5), Vector(-u))
    return (np.array(h[0]) - C0) @ u if h[0] is not None else None
def _implante(p):
    """Vrai si le point du crane (m) est au-dessus de la ligne d'implantation (meme regle que le cuir chevelu peint)."""
    y, z, ax = p[1] * 100, p[2] * 100, abs(p[0]) * 100
    zh = np.interp(y, [-14.5, -10.5, -8.2, -6.6, -5.0, -1.0, 2.0, 5.0, 9.5], [173.4, 173.2, 171.5, 167.6, 167.0, 164.6, 160.2, 158.2, 157.6])
    return z > zh + 0.4
def _tan(u, v):
    v = v - u * (v @ u); n = np.linalg.norm(v); return v / n if n > 1e-9 else v

# couche : (nombre, segments, longueur cm (min, max), largeur cm (min, max), hauteur sur le crane cm (base, bosse), retroussis cm, filtre)
COUCHES = [
    dict(nom='dessous', n=30, seg=4, L=(5.0, 7.0), W=(3.6, 4.6), h=(0.8, 1.0), flip=0.8, zone='tout'),
    dict(nom='milieu', n=42, seg=5, L=(6.0, 9.0), W=(2.6, 3.6), h=(1.3, 1.3), flip=1.7, zone='tout'),
    dict(nom='dessus', n=48, seg=6, L=(7.5, 11.0), W=(2.4, 3.4), h=(1.9, 1.8), flip=2.2, zone='haut'),
    dict(nom='frange', n=22, seg=6, L=(4.5, 6.8), W=(1.0, 1.7), h=(1.3, 0.5), flip=0.5, zone='frange'),
    dict(nom='fins', n=44, seg=4, L=(5.0, 8.5), W=(1.0, 1.6), h=(1.6, 1.6), flip=2.4, zone='tout'),
]
def _dir(phi, theta):
    p, t = math.radians(phi), math.radians(theta); return np.array([math.sin(p) * math.cos(t), -math.cos(p) * math.cos(t), math.sin(t)])

def _flux(u, zone, rng):
    """Direction tangente de la meche au point de direction u (depuis le centre du crane)."""
    g = _tan(u, u - UW) + 0.55 * np.cross(UW, u)                       # s'eloigne de l'epi en tournant
    cote = 1.0 - abs(u[2])                                             # 0 au sommet, 1 a l'equateur
    g = g + _tan(u, np.array([0, 0, -1.0])) * (0.25 + 0.9 * cote)      # la gravite reprend sur les cotes et la nuque
    g = g + _tan(u, np.array([0, 1.0, 0])) * 0.7 * min(1.0, abs(u[0]) * 1.4) * (1 if u[1] < 0.3 else 0)   # tempes : balayees vers l'arriere
    if zone == 'frange' or (u[1] < -0.45 and u[2] > 0.25):
        g = _tan(u, np.array([-0.85, -0.35, -0.55])) + 0.25 * g        # frange : balayee vers le cote sain (-X), en travers du front
    g = g + _tan(u, rng.normal(size=3)) * 0.28
    return _tan(u, g)

def guides(seed=7):
    """Lignes centrales des meches : liste de dict(pts (n x 3, m), nrm (n x 3), w (n), couche)."""
    rng = np.random.default_rng(seed); t = _bvh(); out = []; gold = (1 + 5 ** 0.5) / 2
    for ci, c in enumerate(COUCHES):
        cand = []; N = 900
        for i in range(N):
            z = 1 - 1.75 * (i + 0.5) / N; r = math.sqrt(max(0, 1 - z * z)); a = 2 * math.pi * i / gold + ci
            u = np.array([r * math.cos(a), r * math.sin(a), z]); r0 = _rayon(t, u)
            if r0 is None: continue
            p = C0 + u * r0
            if not _implante(p): continue
            if c['zone'] == 'haut' and u[2] < 0.05: continue
            if c['zone'] == 'frange': continue
            cand.append(u)
        cibles = {}
        if c['zone'] == 'frange':
            # frange dirigee : racine sur le devant du crane, pointe vers le sourcil du cote sain (-X) ; cote consume : pointe plus haute
            cand = []
            for q in range(c['n']):
                ph0 = -30 + 75 * (q + rng.uniform(0.1, 0.9)) / c['n']; th0 = rng.uniform(30, 48)
                ph1 = max(-62.0, ph0 - rng.uniform(18, 46)); th1 = rng.uniform(3, 11) if ph1 < 8 else rng.uniform(14, 20)
                cibles[len(cand)] = _dir(ph1, th1); cand.append(_dir(ph0, th0))
        idx = rng.permutation(len(cand))[:c['n']] if len(cand) > c['n'] else range(len(cand))
        for i in idx:
            u = cand[i].copy(); L = rng.uniform(*c['L']) * 0.01; W = rng.uniform(*c['W']) * 0.01
            nuque = u[2] < -0.05 and u[1] > 0.2
            if nuque: L *= 0.62                                         # nuque plus courte
            h0, hb = c['h'][0] * 0.01, rng.uniform(0.7, 1.3) * c['h'][1] * 0.01; flip = rng.uniform(0.5, 1.2) * c['flip'] * 0.01
            r = 0.09; n = c['seg'] * 3 + 1; pts = []; nrm = []; ws = []; g = _flux(u, c['zone'], rng); sens = rng.choice([-1, 1]); ph = rng.uniform(0, 6.28)
            amp = rng.uniform(0.18, 0.36)
            u0 = u.copy(); cible = cibles.get(int(i))
            for k in range(n):
                s = k / (n - 1)
                if cible is not None:
                    u = u0 * (1 - s) + cible * s; lat0 = np.cross(u, cible - u0); lat0 /= max(np.linalg.norm(lat0), 1e-9)
                    u = u + lat0 * sens * 0.035 * math.sin(2 * math.pi * 0.9 * s + ph) * (0.3 + s); u[2] = max(u[2], 0.03); u /= np.linalg.norm(u)
                rr = _rayon(t, u); r = rr if (rr is not None and rr < 0.125) else r
                lift = max(0.0, (s - 0.45) / 0.55); h = h0 + hb * s + flip * lift ** 1.8
                p = C0 + u * (r + h)
                if c['zone'] != 'frange': p = p + np.array([0, 0, 1.0]) * flip * 0.5 * lift ** 2      # pointes relevees
                pts.append(p); nrm.append(u.copy())
                ws.append(W * (0.45 + 0.55 * min(1.0, s / 0.22)) * max(0.0, 1 - s) ** 0.9)
                # pas suivant : le flux, plus une ondulation laterale (courbe en S)
                g = _tan(u, 0.75 * g + 0.25 * _flux(u, c['zone'], rng)); lat = np.cross(u, g)
                d = g + lat * sens * (amp * 3.2 * math.cos(2 * math.pi * 0.95 * s + ph) + 4.5 * lift ** 1.5)      # S puis crochet en pointe
                if cible is not None: continue
                un = u + _tan(u, d) * (L / (n - 1)) / max(r, 0.05); un /= np.linalg.norm(un)
                rn = _rayon(t, un)
                zmin = 1.688 if c['zone'] == 'frange' else 1.60                   # la frange s'arrete au sourcil
                if rn is not None and rn < 0.125 and (C0 + un * r)[2] > zmin: u = un
            Q = np.array(pts)
            if ((Q[:, 1] < -0.075) & (Q[:, 2] < 1.682) & (np.abs(Q[:, 0]) < 0.062)).any(): continue      # aucune meche devant le visage sous les sourcils
            out.append(dict(pts=np.array(pts), nrm=np.array(nrm), w=np.array(ws), couche=ci, seg=c['seg'], tw=rng.uniform(-0.25, 0.25), var=int(rng.integers(0, 4))))
    return out

def courbes(G, nom='HAIR7'):
    """Objet de courbes de cheveux natif (CURVES) portant les guides."""
    if nom in bpy.data.objects: bpy.data.objects.remove(bpy.data.objects[nom])
    hc = bpy.data.hair_curves.new(nom); hc.add_curves([len(g['pts']) for g in G])
    P = np.vstack([g['pts'] for g in G]).astype('f4'); hc.attributes['position'].data.foreach_set('vector', P.ravel())
    r = hc.attributes.new('radius', 'FLOAT', 'POINT'); r.data.foreach_set('value', np.concatenate([g['w'] / 2 for g in G]).astype('f4'))
    o = bpy.data.objects.new(nom, hc); bpy.context.scene.collection.objects.link(o); return o

def cartes(G, src='HAIR7', nom='Cheveux7'):
    """Convertit les courbes natives en cartes lenticulaires : 3 sommets en travers (centre bombe), pointe en un sommet."""
    hc = bpy.data.objects[src].data; n = len(hc.points); P = np.empty(n * 3, 'f4'); hc.attributes['position'].data.foreach_get('vector', P)
    P = P.reshape(-1, 3).astype('f8'); off = 0
    if nom in bpy.data.objects: bpy.data.objects.remove(bpy.data.objects[nom])
    bm = bmesh.new(); uvl = bm.loops.layers.uv.new('UVMap'); col = bm.loops.layers.color.new('couche')
    for g in G:
        m = len(g['pts']); pts = P[off:off + m]; off += m; seg = g['seg']; idx = np.linspace(0, m - 1, seg + 1).round().astype(int)
        rows = []
        for j, i in enumerate(idx):
            s = i / (m - 1); p = pts[i]; tg = pts[min(i + 1, m - 1)] - pts[max(i - 1, 0)]; tg /= np.linalg.norm(tg)
            nr = g['nrm'][i]; nr = nr - tg * (nr @ tg); nr /= np.linalg.norm(nr); sd = np.cross(tg, nr)
            a = g['tw'] * (0.4 + 1.2 * s); sd, nr = sd * math.cos(a) + nr * math.sin(a), nr * math.cos(a) - sd * math.sin(a)
            w = g['w'][i]
            if j == seg: rows.append([bm.verts.new(p)]); continue
            rows.append([bm.verts.new(p - sd * w / 2), bm.verts.new(p + nr * w * 0.20), bm.verts.new(p + sd * w / 2)])
        u0 = g['var'] / 4.0; du = 0.25; vr = 0.30 if g['couche'] == 3 else 0.0
        def uv(f, cs):
            for l, c in zip(f.loops, cs): l[uvl].uv = (u0 + du * (0.04 + 0.92 * c[0]), c[1]); l[col] = (g['couche'] / 4.0, 0, 0, 1)
        for j in range(seg):
            v0, v1 = vr + (1 - vr) * j / seg, vr + (1 - vr) * (j + 1) / seg; a, b = rows[j], rows[j + 1]
            if len(b) == 3:
                uv(bm.faces.new([a[0], a[1], b[1], b[0]]), [(0, v0), (0.5, v0), (0.5, v1), (0, v1)])
                uv(bm.faces.new([a[1], a[2], b[2], b[1]]), [(0.5, v0), (1, v0), (1, v1), (0.5, v1)])
            else:
                uv(bm.faces.new([a[0], a[1], b[0]]), [(0, v0), (0.5, v0), (0.5, v1)])
                uv(bm.faces.new([a[1], a[2], b[0]]), [(0.5, v0), (1, v0), (0.5, v1)])
    me = bpy.data.meshes.new(nom); bm.normal_update(); bm.to_mesh(me); bm.free()
    for p in me.polygons: p.use_smooth = True
    # normales adoucies : melange de la normale de la carte et de la direction radiale (ombrage de masse, pas de ruban plat)
    V = np.empty(len(me.vertices) * 3, 'f4'); me.vertices.foreach_get('co', V); V = V.reshape(-1, 3)
    N = np.empty(len(me.vertices) * 3, 'f4'); me.vertices.foreach_get('normal', N); N = N.reshape(-1, 3)
    Rd = V - C0; Rd /= np.linalg.norm(Rd, axis=1, keepdims=True); N = N * np.sign((N * Rd).sum(1, keepdims=True) + 1e-9)
    Nn = 0.55 * Rd + 0.45 * N; Nn /= np.linalg.norm(Nn, axis=1, keepdims=True); me.normals_split_custom_set_from_vertices(Nn.tolist())
    o = bpy.data.objects.new(nom, me); bpy.context.scene.collection.objects.link(o)
    return dict(meches=len(G), tris=sum(len(p.vertices) - 2 for p in me.polygons), sommets=len(me.vertices))

def texture(W=1024, H=1024, seed=3):
    """Atlas de 4 meches (colonnes) : forme de meche effilee a bords effiloches, brins fins, degrade racine -> pointe,
    bords sombres et reflet au milieu (volume), alpha doux. Valeurs de couleur en sRGB."""
    rng = np.random.default_rng(seed); img = np.zeros((H, W, 4), 'f4'); cw = W // 4
    v = np.linspace(0, 1, H)[:, None]
    for k in range(4):
        x = np.linspace(0, 1, cw)[None, :]; nb = 60
        pos = np.sort(rng.uniform(0.02, 0.98, nb)); amp = rng.uniform(0.25, 1.0, nb); ph = rng.uniform(0, 6.28, nb)
        bordure = np.abs(pos - 0.5) * 2                                          # 0 au centre, 1 au bord
        lon = np.clip(1.0 - 0.55 * bordure ** 1.5 * rng.uniform(0.5, 1.3, nb) - rng.uniform(0, 0.08, nb), 0.25, 1)   # les brins du bord s'arretent plus tot
        lumi = np.zeros((H, cw), 'f4'); alpha = np.zeros((H, cw), 'f4')
        for b in range(nb):
            cx = pos[b] + 0.010 * np.sin(v * 7 + ph[b]) * v
            cx = 0.5 + (cx - 0.5) * (1 - 0.45 * v ** 1.8)                         # convergence vers la pointe
            d = np.abs(x - cx); wd = 0.026 * (1 - 0.5 * v)
            a = np.clip(1 - d / wd, 0, 1) ** 0.7 * np.clip((lon[b] - v) / 0.07, 0, 1)
            lumi = np.maximum(lumi, a * amp[b]); alpha = np.maximum(alpha, a)
        bord = np.clip((1 - np.abs(2 * x - 1)) / 0.22, 0, 1)
        corps = np.clip((0.62 - v) / 0.25, 0, 1) * np.clip((1 - np.abs(2 * x - 1)) / 0.12, 0, 1)   # corps plein vers la racine
        al = np.clip(np.maximum(alpha * 1.7 * (0.35 + 0.65 * bord), corps), 0, 1)
        rond = 0.55 + 0.45 * (1 - np.abs(2 * x - 1) ** 2)                         # bords sombres : la meche parait bombee
        reflet = 1 + 0.55 * np.exp(-((v - 0.42 - 0.08 * np.sin(x * 9 + k)) / 0.13) ** 2)
        racine = np.array([0.065, 0.042, 0.040]); milieu = np.array([0.185, 0.122, 0.112]); pointe = np.array([0.255, 0.178, 0.160])
        t1 = np.clip(v / 0.45, 0, 1)[..., None]; t2 = np.clip((v - 0.45) / 0.55, 0, 1)[..., None]
        c = (racine * (1 - t1) + milieu * t1) * (1 - t2) + pointe * t2
        c = c * ((0.45 + 0.85 * lumi) * rond * reflet)[..., None]
        img[:, k * cw:(k + 1) * cw, :3] = np.clip(c, 0, 1); img[:, k * cw:(k + 1) * cw, 3] = al
    img = img[::-1]                                                       # v = 0 (racine) en bas de l'image
    p = K.T7D + '\\chr_fantassin_v7_cheveux.png'; K.save(img, p); return p

def materiau(o):
    m = bpy.data.materials.get('M7_CHEVEUX') or bpy.data.materials.new('M7_CHEVEUX'); m.use_nodes = True; nt = m.node_tree; nt.nodes.clear()
    out = nt.nodes.new('ShaderNodeOutputMaterial'); b = nt.nodes.new('ShaderNodeBsdfPrincipled'); nt.links.new(b.outputs[0], out.inputs[0])
    t = nt.nodes.new('ShaderNodeTexImage'); old = bpy.data.images.get('v7_cheveux')
    if old: bpy.data.images.remove(old)
    im = bpy.data.images.load(K.T7D + '\\chr_fantassin_v7_cheveux.png'); im.name = 'v7_cheveux'; t.image = im
    nt.links.new(t.outputs['Color'], b.inputs['Base Color']); nt.links.new(t.outputs['Alpha'], b.inputs['Alpha'])
    b.inputs['Roughness'].default_value = 0.62; b.inputs['Specular IOR Level'].default_value = 0.06; m.use_backface_culling = False
    try: m.surface_render_method = 'DITHERED'
    except Exception: m.blend_method = 'HASHED'
    o.data.materials.clear(); o.data.materials.append(m)

def tout(seed=7):
    G = guides(seed); courbes(G); st = cartes(G); texture(); materiau(bpy.data.objects['Cheveux7']); return st
