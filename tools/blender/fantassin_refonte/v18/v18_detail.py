"""Fantassin v18 : fabrique de pièces DÉTAILLÉES (haut-poly) et de leur version de jeu (bas-poly).
Une pièce = un patron plat (contour + trous) en coordonnées (u, v) ->
  prisme d'épaisseur réelle (triangulation de Delaunay contrainte, bord rééchantillonné et usé) -> plaqué en 3D par une `Proj` ou
  une `Bande` (v18_forme) -> biseau des arêtes -> remaillage voxel (densité uniforme) -> relief : réseau de craquelures de Voronoï 3D
  (déformé par un bruit), cellules légèrement bombées, sillon de couture, éclats d'usure sur les arêtes -> réduction (collapse).
Le bas-poly part du MÊME patron (bord au pas de 1 à 2 cm, pas de trous, pas de biseau) : il épouse le haut-poly à < 1 mm près
(cuisson propre). Rivets, points de couture, boucles : objets séparés modélisés un par un (haut-poly), cuits sur le bas-poly.
"""
import bpy, bmesh, math, numpy as np
from mathutils import Vector, Matrix, noise
from mathutils.kdtree import KDTree
from mathutils.geometry import delaunay_2d_cdt
import v18pc as K

# ---------------------------------------------------------------- patron plat
def dans(P, poly):
    """Point dans polygone (parité), vectorisé."""
    x, y = P[:, 0], P[:, 1]; px, py = poly[:, 0], poly[:, 1]; n = len(poly); r = np.zeros(len(P), bool)
    for i in range(n):
        j = (i - 1) % n; c = ((py[i] > y) != (py[j] > y)) & (x < (px[j] - px[i]) * (y - py[i]) / (py[j] - py[i] + 1e-12) + px[i]); r ^= c
    return r
def reechantillonner(poly, pas, usure=0.0, seed=0):
    """Contour fermé rééchantillonné au pas donné ; usure > 0 : petites entailles / irrégularités (m) vers l'intérieur."""
    poly = np.asarray(poly, 'f8'); rng = np.random.default_rng(seed); out = []
    aire = 0.5 * np.sum(poly[:, 0] * np.roll(poly[:, 1], -1) - np.roll(poly[:, 0], -1) * poly[:, 1]); sg = 1 if aire > 0 else -1
    for i in range(len(poly)):
        a, b = poly[i], poly[(i + 1) % len(poly)]; L = np.linalg.norm(b - a); n = max(1, int(round(L / pas)))
        t = (b - a) / max(L, 1e-9); nin = sg * np.array([-t[1], t[0]])
        for k in range(n):
            p = a + (b - a) * k / n
            if usure and k > 0:
                p = p + nin * (usure * (0.35 * abs(rng.normal()) + (2.5 if rng.random() < 0.06 else 0.0)))
            out.append(p)
    return np.array(out)
def decaler(poly, d):
    """Contour décalé vers l'intérieur de d (bissectrices ; contours peu concaves)."""
    poly = np.asarray(poly, 'f8'); aire = 0.5 * np.sum(poly[:, 0] * np.roll(poly[:, 1], -1) - np.roll(poly[:, 0], -1) * poly[:, 1]); sg = 1 if aire > 0 else -1
    a = np.roll(poly, 1, 0); b = np.roll(poly, -1, 0); t1 = poly - a; t2 = b - poly
    t1 /= np.linalg.norm(t1, axis=1)[:, None]; t2 /= np.linalg.norm(t2, axis=1)[:, None]
    n1 = sg * np.stack([-t1[:, 1], t1[:, 0]], 1); n2 = sg * np.stack([-t2[:, 1], t2[:, 0]], 1); n = n1 + n2; n /= np.linalg.norm(n, axis=1)[:, None]
    c = np.clip(np.einsum('ij,ij->i', n, n1), 0.35, 1); return poly + n * (d / c)[:, None]
def cercle(c, r, n=12): return np.array([(c[0] + r * math.cos(2 * math.pi * k / n), c[1] + r * math.sin(2 * math.pi * k / n)) for k in range(n)])

def prisme(contour, ep, trous=(), pas_bord=0.003, pas_int=0.006, usure=0.0, seed=0, bombe=0.0):
    """Patron -> prisme plat. Renvoie V (u, v, h) et faces. trous : liste de contours fermés (perforations réelles).
    bombe : bombé du dessus (m) au centre (plaques moulées)."""
    C = reechantillonner(contour, pas_bord, usure, seed) if pas_bord else np.asarray(contour, 'f8')
    loops = [C] + [np.asarray(t, 'f8') for t in trous]
    lo, hi = C.min(0), C.max(0); gx, gy = np.meshgrid(np.arange(lo[0], hi[0], pas_int), np.arange(lo[1], hi[1], pas_int))
    G = np.stack([gx.ravel(), gy.ravel()], 1); rng = np.random.default_rng(seed + 7); G = G + rng.uniform(-0.25, 0.25, G.shape) * pas_int
    ok = dans(G, C)
    for t in loops[1:]: ok &= ~dans(G, decaler(t, -pas_int * 0.6)) if len(t) > 2 else True
    # pas de point de grille trop près du bord
    if ok.any():
        kd = KDTree(sum(len(l) for l in loops))
        i = 0
        for l in loops:
            for p in l: kd.insert((p[0], p[1], 0), i); i += 1
        kd.balance(); ok &= np.array([kd.find((g[0], g[1], 0))[2] > pas_int * 0.45 for g in G])
    V2 = [tuple(p) for l in loops for p in l] + [tuple(p) for p in G[ok]]; E = []; o = 0
    for l in loops:
        n = len(l); E += [(o + k, o + (k + 1) % n) for k in range(n)]; o += n
    vo, eo, fo, *_ = delaunay_2d_cdt([Vector(p) for p in V2], E, [], 0, 1e-7)
    V2 = np.array([tuple(v) for v in vo]); T = [tuple(f) for f in fo]
    cen = np.array([V2[list(f)].mean(0) for f in T]); keep = dans(cen, C)
    for t in loops[1:]: keep &= ~dans(cen, t)
    T = [f for f, k in zip(T, keep) if k]
    used = sorted({i for f in T for i in f}); rm = {a: b for b, a in enumerate(used)}; V2 = V2[used]; T = [tuple(rm[i] for i in f) for f in T]
    # orientation : dessus vers +h
    T = [f if ((V2[f[1]] - V2[f[0]])[0] * (V2[f[2]] - V2[f[0]])[1] - (V2[f[1]] - V2[f[0]])[1] * (V2[f[2]] - V2[f[0]])[0]) > 0 else f[::-1] for f in T]
    n = len(V2); hb = np.zeros(n)
    if bombe:
        kd = KDTree(len(C))
        for k, p in enumerate(C): kd.insert((p[0], p[1], 0), k)
        kd.balance(); dd = np.array([kd.find((p[0], p[1], 0))[2] for p in V2]); hb = bombe * np.clip(dd / max(dd.max(), 1e-6), 0, 1) ** 0.6
    V = np.vstack([np.column_stack([V2, ep + hb]), np.column_stack([V2, np.zeros(n)])])
    F = [list(f) for f in T] + [[i + n for i in f[::-1]] for f in T]
    cnt = {}
    for f in T:
        for k in range(3): e = tuple(sorted((f[k], f[(k + 1) % 3]))); cnt[e] = cnt.get(e, 0) + 1
    for f in T:
        for k in range(3):
            a, b = f[k], f[(k + 1) % 3]
            if cnt[tuple(sorted((a, b)))] == 1: F.append([b, a, a + n, b + n])
    return V, F

# ---------------------------------------------------------------- pièce haut-poly
def objet(nom, V, F, mat, coll='V18_HP'):
    o = K.mesh_obj(nom, V, F, mat, collection=coll, smooth=False); return o
def biseau(o, w, segs=2, angle=40):
    if w <= 0: return
    m = o.modifiers.new('biseau', 'BEVEL'); m.width = w; m.segments = segs; m.limit_method = 'ANGLE'; m.angle_limit = math.radians(angle)
    m.profile = 0.6; K.appliquer_mods(o)
def remailler(o, voxel):
    m = o.modifiers.new('rm', 'REMESH'); m.mode = 'VOXEL'; m.voxel_size = voxel; m.adaptivity = 0.0; m.use_smooth_shade = True; K.appliquer_mods(o)
def reduire(o, cible):
    t = K.tris(o)
    if t > cible:
        m = o.modifiers.new('dec', 'DECIMATE'); m.ratio = cible / t; m.use_collapse_triangulate = True; K.appliquer_mods(o)
    for p in o.data.polygons: p.use_smooth = True

def graines(lo, hi, cellule, seed):
    rng = np.random.default_rng(seed); ax = [np.arange(lo[i] - cellule, hi[i] + cellule, cellule) for i in range(3)]
    g = np.stack(np.meshgrid(*ax, indexing='ij'), -1).reshape(-1, 3); g = g + rng.uniform(-0.45, 0.45, g.shape) * cellule
    kd = KDTree(len(g))
    for i, p in enumerate(g): kd.insert(p, i)
    kd.balance(); return kd
def voronoi(P, kd, distord=0.0, freq=40.0):
    """Distance au bord de cellule (≈ (F2 - F1) / 2) et identifiant de cellule ; points déformés par un bruit (fissures sinueuses)."""
    e = np.zeros(len(P)); cid = np.zeros(len(P), int)
    for i, p in enumerate(P):
        q = Vector(p)
        if distord: q = q + noise.noise_vector(q * freq) * distord
        r = kd.find_n(q, 2); e[i] = 0.5 * (r[1][2] - r[0][2]); cid[i] = r[0][1]
    return e, cid

def relief(o, normale_ref, cellule=0.022, prof=0.0007, larg=0.0011, bombe=0.00018, cellule2=0.0, prof2=0.0, eclats=0.0,
           grain=0.0, seed=1, distord=0.004, sillons=None, sillon_prof=0.0003, sillon_larg=0.0012, extra=None):
    """Relief réel du haut-poly : craquelures (sillons aux bords de cellules), cellules bombées, craquelures fines locales,
    éclats d'usure sur les arêtes, sillons de couture (KDTree de points `sillons`). normale_ref(P) -> normale « dessus »."""
    o.data.update(); P = K.wco(o); Nv = K.normals(o); M = np.array(o.matrix_world)[:3, :3]; Nv = Nv @ M.T; Nv /= np.linalg.norm(Nv, axis=1)[:, None]
    Nr = normale_ref(P); dessus = np.clip((np.einsum('ij,ij->i', Nv, Nr) - 0.45) / 0.35, 0, 1)
    lo, hi = P.min(0), P.max(0); kd = graines(lo, hi, cellule, seed); e, cid = voronoi(P, kd, distord)
    d = -prof * (1 - np.clip(e / larg, 0, 1)) ** 1.5 + bombe * np.clip(e / (cellule * 0.3), 0, 1) ** 0.5
    # hauteur propre à chaque cellule (plaques de cuir craquelé légèrement décalées)
    hc = np.array([noise.noise(Vector((c * 0.137, c * 0.071, 3.3))) for c in cid]); d += 0.00005 * hc
    fis = 1 - np.clip(e / (larg * 0.9), 0, 1)
    if cellule2:
        kd2 = graines(lo, hi, cellule2, seed + 11); e2, _ = voronoi(P, kd2, distord * 0.5, 90.0)
        loc = np.clip(np.array([noise.noise(Vector(p) * 18.0 + Vector((5, 1, 2))) for p in P]) * 2.0, 0, 1)
        d += -prof2 * (1 - np.clip(e2 / (larg * 0.7), 0, 1)) ** 1.5 * loc
        fis = np.maximum(fis, 0.35 * loc * (1 - np.clip(e2 / (larg * 0.7), 0, 1)))
    if grain: d += grain * np.array([noise.noise(Vector(p) * 700.0) for p in P])
    if sillons is not None:
        ds = np.array([sillons.find(Vector(p))[2] for p in P]); d += -sillon_prof * (1 - np.clip(ds / sillon_larg, 0, 1)) ** 2
    if extra is not None: d += extra(P)
    D = d * dessus
    if eclats:
        bord = 1 - dessus; ec = np.clip(np.array([noise.noise(Vector(p) * 260.0 + Vector((9, 4, 1))) for p in P]) - 0.25, 0, 1) / 0.75
        D += -eclats * ec * bord
    P2 = P + Nv * D[:, None]; K.set_wco(o, P2)
    # masque des craquelures (attribut de couleur « fis », lu par la matière : lignes claires), interpolé par la réduction
    ca = o.data.color_attributes.get('fis') or o.data.color_attributes.new('fis', 'FLOAT_COLOR', 'POINT')
    f = np.clip(fis * dessus, 0, 1); col = np.column_stack([f, f, f, np.ones(len(f))]).astype('f4'); ca.data.foreach_set('color', col.ravel())
    return dict(sommets=len(P), dessus=float(dessus.mean()))

# ---------------------------------------------------------------- petites pièces modélisées une par une
def _place(V, c, n, t):
    n = np.asarray(n, 'f8'); n /= np.linalg.norm(n); t = np.asarray(t, 'f8'); t = t - n * (t @ n); t /= np.linalg.norm(t); s = np.cross(n, t)
    return np.asarray(c) + V[:, :1] * t + V[:, 1:2] * s + V[:, 2:3] * n
def dome(r, h, seg=14, anneaux=5, collerette=0.0):
    """Tête de rivet bombée (+ collerette / rondelle facultative) en repère local (z = normale). Renvoie V, F."""
    V = [(0, 0, h)]; F = []
    for a in range(1, anneaux + 1):
        th = (a / anneaux) * math.pi / 2; rr = r * math.sin(th); z = h * math.cos(th)
        for k in range(seg): V.append((rr * math.cos(2 * math.pi * k / seg), rr * math.sin(2 * math.pi * k / seg), z))
    for k in range(seg): F.append([0, 1 + k, 1 + (k + 1) % seg])
    for a in range(anneaux - 1):
        b0, b1 = 1 + a * seg, 1 + (a + 1) * seg
        for k in range(seg): k2 = (k + 1) % seg; F.append([b0 + k, b1 + k, b1 + k2, b0 + k2])
    base = 1 + (anneaux - 1) * seg; o = len(V)
    for k in range(seg): V.append((r * math.cos(2 * math.pi * k / seg), r * math.sin(2 * math.pi * k / seg), -0.0015))
    for k in range(seg): k2 = (k + 1) % seg; F.append([base + k, o + k, o + k2, base + k2])
    if collerette:
        R = r + collerette; o2 = len(V)
        for z in (0.0004, -0.0015):
            for k in range(seg): V.append((R * math.cos(2 * math.pi * k / seg), R * math.sin(2 * math.pi * k / seg), z))
        for k in range(seg):
            k2 = (k + 1) % seg; F.append([o2 + k, o2 + k2, o2 + seg + k2, o2 + seg + k])
        oc = len(V); V.append((0, 0, 0.0004)); F += [[oc, o2 + (k + 1) % seg, o2 + k] for k in range(seg)]
    return np.array(V, 'f8'), F
def point_couture(L=0.0028, w=0.0009, h=0.0006):
    """Point de couture : fil couché légèrement bombé (8 sommets : 12 triangles), enfoncé dans son trou aux deux bouts."""
    V = np.array([(-L / 2, -w / 2, -0.0004), (L / 2, -w / 2, -0.0004), (L / 2, w / 2, -0.0004), (-L / 2, w / 2, -0.0004),
                  (-L / 2 * 0.8, -w / 2, h * 0.7), (L / 2 * 0.8, -w / 2, h * 0.7), (L / 2 * 0.8, w / 2, h * 0.7), (-L / 2 * 0.8, w / 2, h * 0.7)])
    F = [[0, 3, 2, 1], [4, 5, 6, 7], [0, 1, 5, 4], [1, 2, 6, 5], [2, 3, 7, 6], [3, 0, 4, 7]]; return V, F
def semer(nom, proto, poses, mat, coll='V18_HP'):
    """Un objet contenant toutes les copies du prototype (V, F) aux poses (c, n, t)."""
    Vp, Fp = proto; V = []; F = []
    for c, n, t in poses:
        o = len(V) * 0; base = sum(len(x) for x in V); V.append(_place(Vp, c, n, t)); F += [[base + i for i in f] for f in Fp]
    if not V: return None
    o = K.mesh_obj(nom, np.vstack(V), F, mat, collection=coll, smooth=True); return o
def couture(ligne3d, normales, pas=0.0045, L=0.0028):
    """Poses des points de couture le long d'une polyligne 3D."""
    P = np.asarray(ligne3d); N = np.asarray(normales); s = np.r_[0, np.cumsum(np.linalg.norm(np.diff(P, axis=0), axis=1))]; poses = []
    for x in np.arange(pas / 2, s[-1] - pas / 2, pas):
        c = np.array([np.interp(x, s, P[:, j]) for j in range(3)]); n = np.array([np.interp(x, s, N[:, j]) for j in range(3)])
        c2 = np.array([np.interp(x + 0.001, s, P[:, j]) for j in range(3)]); poses.append((c, n, c2 - c))
    return poses

def boucle_hp(nom, c, n, t, w, h, barre, ep, mat, ardillon=True, coll='V18_HP', usure=0.0003, seed=3):
    """Boucle rectangulaire de laiton (haut-poly) : cadre à section arrondie (biseau 3 segments), coins légèrement arrondis,
    barre centrale, ardillon couché, petites piqûres d'usure. Repère : n normale, t = sens de la sangle."""
    W, H = w / 2, h / 2; ext = np.array([(-W, -H), (W, -H), (W, H), (-W, H)]); inn = decaler(ext, barre)
    V, F = prisme(ext, ep, trous=[inn[::-1]], pas_bord=0.004, pas_int=0.004)
    V = _place(V, c, n, t); o = objet(nom, V, F, mat, coll); biseau(o, min(barre, ep) * 0.38, 3, 30); remailler(o, 0.0007)
    nn = np.asarray(n) / np.linalg.norm(n)
    relief(o, lambda P: np.tile(nn, (len(P), 1)), cellule=0.006, prof=0.0, bombe=0.0, larg=0.001, grain=0.00008, eclats=usure, seed=seed)
    reduire(o, 6000)
    if ardillon:
        # ardillon : tige ronde qui part de la barre gauche, couchée sur la sangle, pointe sur la barre droite
        nn = np.asarray(n, 'f8'); tt = np.asarray(t, 'f8'); tt = tt - nn * (tt @ nn); tt /= np.linalg.norm(tt); ss_ = np.cross(nn, tt)
        a = np.asarray(c) - tt * (H - barre / 2) + nn * ep * 0.55; b = np.asarray(c) + tt * (H - barre / 2) + nn * ep * 0.9
        bm = bmesh.new(); bmesh.ops.create_cone(bm, cap_ends=True, segments=10, radius1=barre * 0.26, radius2=barre * 0.12, depth=1.0)
        me = bpy.data.meshes.new(nom + '_ard'); bm.to_mesh(me); bm.free(); K.remove(nom + '_ard'); ar = bpy.data.objects.new(nom + '_ard', me); K.coll(coll).objects.link(ar)
        L = np.linalg.norm(b - a); d = (b - a) / L
        ar.matrix_world = Matrix.Translation(Vector((a + b) / 2)) @ Vector(d).to_track_quat('Z', 'Y').to_matrix().to_4x4() @ Matrix.Diagonal((1, 1, L, 1))
        me.materials.append(bpy.data.materials[mat] if isinstance(mat, str) else mat)
        K.ctx_obj(ar); bpy.ops.object.transform_apply(location=True, rotation=True, scale=True)
        for p in me.polygons: p.use_smooth = True
    return o
