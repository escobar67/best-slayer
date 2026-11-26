"""Fantassin v17 : primitives de modélisation de l'équipement, posé SUR l'anatomie (jamais de peau texturée en trompe-l'œil).
- `surf(noms)`   : BVH monde de maillages évalués (HBM17 au niveau multires 2 = vraie surface de peau).
- `coque()`      : vêtement près du corps tiré des faces de la peau, reposé sur la surface + décalage, bord replié (épaisseur réelle).
- `tube()`       : nappe paramétrée (u = angle autour d'un axe, v = abscisse le long de l'axe) dont le rayon est lu par lancer de rayon
                   depuis l'axe vers la surface ; option `solide` : deux faces + chants (épaisseur réelle), bords libres découpés.
- `ruban()`      : sangle à section rectangulaire suivant un tracé posé sur une surface.
- `boucle()`, `rivet()`, `boite()` : pièces de laiton / cuir rigides.
Repère : mètres, -y avant, +x gauche du personnage.
"""
import bpy, bmesh, math, numpy as np
from mathutils import Vector, Matrix
from mathutils.bvhtree import BVHTree
import v17pc as K

_SURF = {}
def surf(noms=('HBM17',), niveau=2, neuf=False):
    """BVH (et sommets / faces) de la réunion des maillages évalués, repère monde."""
    cle = (tuple(noms), niveau)
    if cle in _SURF and not neuf and tuple(noms) == ('HBM17',): return _SURF[cle][0]
    V, F, off = [], [], 0; dg = bpy.context.evaluated_depsgraph_get()
    for n in noms:
        o = bpy.data.objects[n]; mr = next((m for m in o.modifiers if m.type == 'MULTIRES'), None)
        if mr: mr.levels = niveau
        hv = o.hide_viewport; o.hide_viewport = False; dg.update(); oe = o.evaluated_get(dg); me = oe.to_mesh()
        M = np.array(o.matrix_world); a = np.empty(len(me.vertices) * 3, 'f4'); me.vertices.foreach_get('co', a)
        P = a.reshape(-1, 3) @ M[:3, :3].T + M[:3, 3]; V.extend(map(tuple, P)); F.extend([tuple(i + off for i in p.vertices) for p in me.polygons])
        off += len(me.vertices); oe.to_mesh_clear(); o.hide_viewport = hv
        if mr: mr.levels = 0
    b = BVHTree.FromPolygons(V, F); _SURF[cle] = (b, np.array(V)); return b
def oublier(): _SURF.clear()
def proche(b, P):
    """Point le plus proche et normale (orientée vers l'extérieur du corps : la normale de face)."""
    Q = np.zeros((len(P), 3)); N = np.zeros((len(P), 3)); D = np.zeros(len(P))
    for i, p in enumerate(P):
        h = b.find_nearest(Vector(p))
        if h[0] is None: Q[i] = p; N[i] = (0, 0, 1); D[i] = 9; continue
        Q[i] = h[0]; N[i] = h[1]; D[i] = h[3]
    return Q, N, D

# ---------------------------------------------------------------- coque près du corps
def coque(nom, masque, decal, mat, ep=0.006, src='HBM17', b=None, bord=True, lisse=0, lisse_bord=0, mini=None):
    """Faces de `src` (maillage de base) dont tous les sommets satisfont `masque(P, N)` ; chaque sommet est reposé sur la surface
    de peau réelle `b` + decal(P, N) le long de la normale. `ep` : chant replié vers l'intérieur sur les bords libres."""
    b = b or surf(); s = bpy.data.objects[src]; P0 = K.wco(s); N0 = K.normals(s); keep = masque(P0, N0)
    o = K.copie(src, nom); [o.modifiers.remove(m) for m in list(o.modifiers)]
    for k in list(o.keys()): del o[k]
    bm = bmesh.new(); bm.from_mesh(o.data); bm.faces.ensure_lookup_table()
    bmesh.ops.delete(bm, geom=[f for f in bm.faces if not all(keep[v.index] for v in f.verts)], context='FACES')
    bm.to_mesh(o.data); bm.free(); o.data.update()
    P = K.wco(o); Q, N, _ = proche(b, P); d = decal(P, N); P = Q + N * d[:, None]; K.set_wco(o, P)
    if lisse or lisse_bord:
        E = np.array([e.vertices[:] for e in o.data.edges]); bm = bmesh.new(); bm.from_mesh(o.data)
        bd = np.array([v.is_boundary for v in bm.verts]); EB = np.array([[e.verts[0].index, e.verts[1].index] for e in bm.edges if e.is_boundary]).reshape(-1, 2); bm.free()
        for _ in range(lisse):
            P = _lap(P, E, ~bd, 0.5)
        for _ in range(lisse_bord):
            P = _lap(P, EB, bd, 0.5)
        K.set_wco(o, P)
        Q, N, D = proche(b, P); dv = np.einsum('ij,ij->i', P - Q, N); m_ = mini if mini is not None else d.min()
        lo = dv < m_; P[lo] = Q[lo] + N[lo] * m_; K.set_wco(o, P)
    o.data.materials.clear(); o.data.materials.append(bpy.data.materials[mat] if isinstance(mat, str) else mat)
    if bord and ep > 0: replier(o, ep)
    for p in o.data.polygons: p.use_smooth = True
    return o
def _lap(P, E, m, f):
    S = np.zeros_like(P); N = np.zeros(len(P)); np.add.at(S, E[:, 0], P[E[:, 1]]); np.add.at(S, E[:, 1], P[E[:, 0]])
    np.add.at(N, E[:, 0], 1); np.add.at(N, E[:, 1], 1); L = S / np.maximum(N, 1)[:, None]; P = P.copy(); ok = m & (N > 0)
    P[ok] = P[ok] * (1 - f) + L[ok] * f; return P
def replier(o, ep):
    """Épaisseur réelle sur les bords libres : extrusion des arêtes de bord vers l'intérieur (contre la normale)."""
    o.data.update(); Pn = K.normals(o); bm = bmesh.new(); bm.from_mesh(o.data); bm.verts.ensure_lookup_table()
    E = [e for e in bm.edges if e.is_boundary]
    if not E: bm.free(); return 0
    r = bmesh.ops.extrude_edge_only(bm, edges=E); nv = [x for x in r['geom'] if isinstance(x, bmesh.types.BMVert)]
    for v in nv:
        src = [e.other_vert(v) for e in v.link_edges if e.other_vert(v) not in nv]
        n = Vector(Pn[src[0].index]) if src and src[0].index < len(Pn) else v.normal
        v.co = v.co - n * ep
    bmesh.ops.recalc_face_normals(bm, faces=bm.faces[:]); bm.to_mesh(o.data); bm.free(); o.data.update(); return len(E)

# ---------------------------------------------------------------- nappes autour d'un axe
def _axe(pts):
    A = np.asarray(pts, 'f8'); L = np.r_[0, np.cumsum(np.linalg.norm(np.diff(A, axis=0), axis=1))]; return A, L / L[-1]
def axe_pt(axe, t):
    A, s = axe; t = float(np.clip(t, 0, 1)); i = min(int(np.searchsorted(s, t, 'right')) - 1, len(A) - 2)
    f = (t - s[i]) / max(s[i + 1] - s[i], 1e-9); c = A[i] * (1 - f) + A[i + 1] * f; u = A[i + 1] - A[i]; return c, u / np.linalg.norm(u)
def repere(u, ref=(0, -1, 0)):
    """e1 = direction 'avant' projetée, e2 = u x e1 (angle 0 = avant, 90° = gauche du personnage si u monte)."""
    u = Vector(u); r = Vector(ref)
    if abs(u.dot(r)) > 0.95: r = Vector((1, 0, 0))
    e1 = (r - u * u.dot(r)).normalized(); e2 = u.cross(e1).normalized()
    if e2.x < 0 and abs(u.z) > 0.7: e2 = -e2
    return np.array(e1), np.array(e2)
def rayon(b, c, d, rmax=0.6, rmin=0.0):
    """Distance depuis le point d'axe c jusqu'à la DERNIÈRE paroi traversée dans la direction d (extérieur du membre)."""
    o = Vector(c) + Vector(d) * rmax; h = b.ray_cast(o, -Vector(d), rmax)
    if h[0] is None: return None
    return max(rmax - h[3], rmin)
def grille(nom, axe, us, vs, off, mat, b=None, ep=0.0, mat_dos=None, rmin=0.0, cone=None, ferme=False, trous=None, ref=(0, -1, 0), rmax=0.3):
    """Nappe (u = angle en degrés, v = abscisse 0..1 sur l'axe). us : liste d'angles ; vs : fonction(u) -> liste d'abscisses,
    ou liste. off(u, v) -> décalage au-dessus de la surface (m). cone(u, v) -> rayon minimal (vêtement qui pend librement).
    ep > 0 : nappe solide (dessus + dessous + chants). trous(u, v) -> True pour retirer la case."""
    b = b or surf(); ax = _axe(axe) if not isinstance(axe, tuple) else axe; nu = len(us)
    V = []; Vin = []
    for i, ua in enumerate(us):
        vl = vs(ua) if callable(vs) else vs
        for j, v in enumerate(vl):
            c, u = axe_pt(ax, v); e1, e2 = repere(u, ref); a = math.radians(ua); d = e1 * math.cos(a) + e2 * math.sin(a)
            r = rayon(b, c, d, rmax=rmax, rmin=rmin); r = (r if r is not None else (cone(ua, v) if cone else 0.1))
            if cone: r = max(r, cone(ua, v))
            o_ = off(ua, v) if callable(off) else off; V.append(c + d * (r + o_)); Vin.append(c + d * (r + o_ - ep))
    nv = len(vs(us[0]) if callable(vs) else vs); F = []
    for i in range(nu - (0 if ferme else 1)):
        i2 = (i + 1) % nu
        for j in range(nv - 1):
            if trous and trous((us[i] + us[i2 if i2 else i] ) / 2, j / (nv - 1)): continue
            F.append([i * nv + j, i2 * nv + j, i2 * nv + j + 1, i * nv + j + 1])
    return _construire(nom, np.array(V), np.array(Vin), F, mat, ep, mat_dos)
def _construire(nom, V, Vin, F, mat, ep, mat_dos=None):
    """Maillage d'une nappe ; si ep > 0 : copie intérieure retournée + chants sur tous les bords libres."""
    n = len(V); Fs = [list(f) for f in F]; mats = [0] * len(Fs)
    if ep > 0:
        Fs += [list(reversed([i + n for i in f])) for f in F]; mats += [1 if mat_dos else 0] * len(F)
        cnt = {}
        for f in F:
            for k in range(len(f)):
                e = (f[k], f[(k + 1) % len(f)]); cnt[tuple(sorted(e))] = cnt.get(tuple(sorted(e)), 0) + 1
        for f in F:
            for k in range(len(f)):
                a_, b_ = f[k], f[(k + 1) % len(f)]
                if cnt[tuple(sorted((a_, b_)))] == 1: Fs.append([b_, a_, a_ + n, b_ + n]); mats.append(0)
        V = np.vstack([V, Vin])
    used = sorted({i for f in Fs for i in f}); remap = {o: k for k, o in enumerate(used)}
    o = K.mesh_obj(nom, V[used], [[remap[i] for i in f] for f in Fs], None)
    for m in (mat, mat_dos):
        if m: o.data.materials.append(bpy.data.materials[m] if isinstance(m, str) else m)
    if mat_dos: o.data.polygons.foreach_set('material_index', mats)
    uv_grille(o); return o
def uv_grille(o):
    o.data.uv_layers.new(name='UVMap') if not o.data.uv_layers else None

# ---------------------------------------------------------------- sangles
def lisse(pts, pas=0.02):
    """Rééchantillonne un tracé (Catmull-Rom) au pas donné."""
    P = [Vector(p) for p in pts]; P = [P[0]] + P + [P[-1]]; out = []
    for i in range(1, len(P) - 2):
        p0, p1, p2, p3 = P[i - 1], P[i], P[i + 1], P[i + 2]; n = max(2, int((p2 - p1).length / pas))
        for k in range(n):
            t = k / n; t2, t3 = t * t, t * t * t
            out.append(0.5 * ((2 * p1) + (-p0 + p2) * t + (2 * p0 - 5 * p1 + 4 * p2 - p3) * t2 + (-p0 + 3 * p1 - 3 * p2 + p3) * t3))
    out.append(P[-2]); return np.array([tuple(p) for p in out])
def ruban(nom, pts, larg, ep, off, mat, b=None, pas=0.02, ferme=False, lissage=True, centre=None, rmax_c=0.3, zmax=None):
    """Sangle : tracé reposé sur la surface b (point le plus proche) + off, section larg x ep (vraie épaisseur)."""
    b = b or surf(); C = lisse(pts, pas) if lissage else np.asarray(pts, 'f8')
    if ferme: C = C[:-1]
    Q, N, _ = proche(b, C)
    if centre is not None:                                   # projection radiale depuis l'axe (anneaux réguliers autour d'un membre)
        c0 = np.asarray(centre, 'f8'); rm = rmax_c
        for i, p in enumerate(C):
            if zmax is not None and p[2] > zmax: continue
            d = p - c0; d[2] = 0; d /= max(np.linalg.norm(d), 1e-9); o_ = Vector(c0 + np.array([0, 0, p[2] - c0[2]]) + d * rm)
            h = b.ray_cast(o_, -Vector(d), rm)
            if h[0] is not None: Q[i] = h[0]; N[i] = d * 0.7 + np.array(h[1]) * 0.3; N[i] /= np.linalg.norm(N[i])
    C = Q + N * off; n = len(C); V = []
    for i in range(n):
        t = C[(i + 1) % n] - C[i - 1] if ferme else C[min(i + 1, n - 1)] - C[max(i - 1, 0)]; t /= np.linalg.norm(t)
        s = np.cross(t, N[i]); s /= np.linalg.norm(s); nn = np.cross(s, t)
        for a_, h_ in ((-1, 0), (1, 0), (1, 1), (-1, 1)): V.append(C[i] + s * a_ * larg / 2 + nn * h_ * ep)
    F = []
    for i in range(n - (0 if ferme else 1)):
        a_, b_ = 4 * i, 4 * ((i + 1) % n)
        for k in range(4): F.append([a_ + k, a_ + (k + 1) % 4, b_ + (k + 1) % 4, b_ + k])
    if not ferme: F.append([3, 2, 1, 0]); F.append([4 * (n - 1) + k for k in range(4)])
    o = K.mesh_obj(nom, V, F, mat); o.data.uv_layers.new(name='UVMap'); return o, C, N

# ---------------------------------------------------------------- pièces rigides
def repere_local(c, n, t):
    n = Vector(n).normalized(); t = Vector(t); t = (t - n * t.dot(n)).normalized(); s = n.cross(t)
    M = Matrix((t, s, n)).transposed(); return M.to_4x4() @ Matrix.Identity(4) if False else Matrix.Translation(Vector(c)) @ M.to_4x4()
def boite(nom, c, n, t, dx, dy, dz, mat, biseau=0.0015):
    bm = bmesh.new(); bmesh.ops.create_cube(bm, size=1.0)
    for v in bm.verts: v.co = Vector((v.co.x * dx, v.co.y * dy, (v.co.z + 0.5) * dz))
    me = bpy.data.meshes.new(nom); bm.to_mesh(me); bm.free(); K.remove(nom); o = bpy.data.objects.new(nom, me); K.coll().objects.link(o)
    o.matrix_world = repere_local(c, n, t); me.materials.append(bpy.data.materials[mat] if isinstance(mat, str) else mat)
    if biseau: _biseau(o, biseau)
    return o
def boucle(nom, c, n, t, w, h, barre, ep, mat, ardillon=True):
    """Boucle rectangulaire en laiton : cadre (trou réel) + barre centrale + ardillon."""
    bm = bmesh.new(); W, H = w / 2, h / 2; Wi, Hi = W - barre, H - barre
    out = [(-W, -H), (W, -H), (W, H), (-W, H)]; inn = [(-Wi, -Hi), (Wi, -Hi), (Wi, Hi), (-Wi, Hi)]
    vs = []
    for z in (0, ep):
        vs.append([bm.verts.new((x, y, z)) for x, y in out]); vs.append([bm.verts.new((x, y, z)) for x, y in inn])
    o0, i0, o1, i1 = vs
    for k in range(4):
        k2 = (k + 1) % 4
        bm.faces.new((o1[k], o1[k2], i1[k2], i1[k])); bm.faces.new((o0[k2], o0[k], i0[k], i0[k2]))
        bm.faces.new((o0[k], o0[k2], o1[k2], o1[k])); bm.faces.new((i0[k2], i0[k], i1[k], i1[k2]))
    me = bpy.data.meshes.new(nom); bm.to_mesh(me); bm.free(); K.remove(nom); o = bpy.data.objects.new(nom, me); K.coll().objects.link(o)
    o.matrix_world = repere_local(c, n, t); me.materials.append(bpy.data.materials[mat] if isinstance(mat, str) else mat)
    _biseau(o, min(barre, ep) * 0.3)
    if ardillon:
        a = boite(nom + '_ard', Vector(c) + Vector(n) * ep * 0.5, n, t, w * 0.9, barre * 0.45, ep * 0.6, mat, 0)
        K.ctx_obj(o); a.select_set(True); bpy.ops.object.join()
    return o
def rivet(nom, c, n, r, h, mat, cotes=6):
    bm = bmesh.new(); top = [];
    bas = [bm.verts.new((r * math.cos(2 * math.pi * k / cotes), r * math.sin(2 * math.pi * k / cotes), -h * 0.3)) for k in range(cotes)]
    mid = [bm.verts.new((r * math.cos(2 * math.pi * k / cotes), r * math.sin(2 * math.pi * k / cotes), h * 0.45)) for k in range(cotes)]
    som = bm.verts.new((0, 0, h))
    for k in range(cotes):
        k2 = (k + 1) % cotes; bm.faces.new((bas[k], bas[k2], mid[k2], mid[k])); bm.faces.new((mid[k], mid[k2], som))
    me = bpy.data.meshes.new(nom); bm.to_mesh(me); bm.free(); K.remove(nom); o = bpy.data.objects.new(nom, me); K.coll().objects.link(o)
    o.matrix_world = repere_local(c, n, (1, 0, 0) if abs(n[0]) < 0.9 else (0, 1, 0)); me.materials.append(bpy.data.materials[mat] if isinstance(mat, str) else mat)
    for p in me.polygons: p.use_smooth = True
    return o
def _biseau(o, w, segs=1):
    if w <= 0: return
    m = o.modifiers.new('biseau', 'BEVEL'); m.width = w; m.segments = segs; m.limit_method = 'ANGLE'; m.angle_limit = math.radians(40)
    m.harden_normals = False; K.appliquer_mods(o)
def epaissir(o, ep, decal=-1.0, mat_off=0, rim=True):
    m = o.modifiers.new('ep', 'SOLIDIFY'); m.thickness = ep; m.offset = decal; m.use_rim = rim; m.material_offset = mat_off
    m.use_even_offset = True; K.appliquer_mods(o)
def fusion(noms, nom):
    """Joint des pièces en un objet (pièce séparée du contrat GLB : un objet par groupe)."""
    noms = [n for n in noms if n in bpy.data.objects]
    if len(noms) == 1:
        o = bpy.data.objects[noms[0]]; o.name = nom; return o
    return K.joindre(noms, nom)

def dedans(b, P, dirs=((0.2, -0.97, -0.12), (-0.25, 0.95, -0.15))):
    """Test de parité (lancer de rayon) : True si le point est à l'intérieur du volume b pour TOUTES les directions (presque
    horizontales vers l'avant et l'arrière : le maillage de peau est ouvert au cou, un rayon vers le haut sortirait par là)."""
    out = np.ones(len(P), bool)
    for d in dirs:
        d = Vector(d).normalized()
        for i, p in enumerate(P):
            if not out[i]: continue
            c = 0; o = Vector(p)
            for _ in range(24):
                h = b.ray_cast(o, d, 3.0)
                if h[0] is None: break
                c += 1; o = h[0] + d * 1e-4
            out[i] = c % 2 == 1
    return out
def sortir(o, b, marge=0.003, lissage=3):
    """Tout sommet dans le corps ou à moins de `marge` de la peau est reposé à `marge` au-dessus, le long de la normale de peau ;
    ses voisins suivent en fondu (lissage) pour éviter les pointes. Renvoie (avant, après)."""
    P = K.wco(o); Q, N, D = proche(b, P); s = np.einsum('ij,ij->i', P - Q, N); ins = dedans(b, P) | (s < marge)
    av = int(ins.sum())
    if av == 0: return 0, 0
    T = P.copy(); T[ins] = Q[ins] + N[ins] * marge; dP = T - P
    E = np.array([e.vertices[:] for e in o.data.edges])
    for _ in range(lissage):
        S = np.zeros_like(dP); C = np.zeros(len(P)); np.add.at(S, E[:, 0], dP[E[:, 1]]); np.add.at(S, E[:, 1], dP[E[:, 0]])
        np.add.at(C, E[:, 0], 1); np.add.at(C, E[:, 1], 1); L = S / np.maximum(C, 1)[:, None]
        dP = np.where(ins[:, None], dP, 0.5 * L + 0.5 * dP)
    K.set_wco(o, P + dP); P2 = K.wco(o); Q, N, D = proche(b, P2); s = np.einsum('ij,ij->i', P2 - Q, N)
    return av, int((dedans(b, P2) | (s < -0.001)).sum())
