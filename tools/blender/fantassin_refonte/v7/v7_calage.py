"""Calage de la tete v7 sur les trois references (face, profil droit sain, profil gauche consume).
- reperes materiels : suivis par coordonnees barycentriques sur la topologie de base ;
- cibles : face = echelle + translation fixes (ligne des yeux et menton de la base) ; profils = similitude
  (echelle, rotation, translation) ajustee aux moindres carres, la profondeur cible vient des profils ;
- deformation : interpolation a base radiale (noyau r, terme affine) composante par composante, symetrique ;
- mesure : ecart de chaque repere apres le meilleur ajustement de la vue, en % de la hauteur de tete."""
import bpy, sys, json, numpy as np
from mathutils import Vector
from mathutils.bvhtree import BVHTree
sys.path.insert(0, __file__.rsplit('/', 1)[0]); import v7lib as L, v7_reperes as R

CM = 0.01
# Echelle de la reference de face : on conserve l'ecart pupillaire de la base (6,4 cm) et la ligne des yeux.
# Caler sur la hauteur yeux-menton de la base (11,7 cm) donnait un ecart pupillaire de 7,2 cm et un visage 20 % trop
# haut par rapport a la profondeur oreille-nez des deux profils : c'est le visage qui est court, pas les yeux ecartes.
Z_YEUX, PY_YEUX = 167.67, 241.0
S_FACE = 3.2 / 84.0                                            # cm / px sur la reference de face

def face_px_vers_cm(dx, py): return dx * S_FACE, Z_YEUX + (PY_YEUX - py) * S_FACE
def face_cm_vers_px(x, z): return R.FACE_MID + x / S_FACE, PY_YEUX - (z - Z_YEUX) / S_FACE

def bvh(o):
    P = L.co(o); polys = [tuple(p.vertices) for p in o.data.polygons]
    return BVHTree.FromPolygons([Vector(p) for p in P], polys), P, polys

def bary(P, poly, pt):
    """Poids de pt sur le polygone (moindres carres contraints a somme 1)."""
    V = P[list(poly)]; A = np.vstack([V.T, np.ones(len(poly))]); b = np.append(pt, 1.0)
    w = np.linalg.lstsq(A, b, rcond=None)[0]; return w.tolist()

def poser_reperes(o):
    """Repere -> (polygone, poids) sur la base. Les reperes 'X' (silhouette) ne sont pas materiels."""
    t, P, polys = bvh(o); out = {}
    for n, sp in R.BASE.items():
        if sp[0] == 'F': hit = t.ray_cast(Vector((sp[1] * CM, -1.0, sp[2] * CM)), Vector((0, 1, 0)))
        elif sp[0] == 'S': hit = t.ray_cast(Vector((-1.0, sp[1] * CM, sp[2] * CM)), Vector((1, 0, 0)))
        elif sp[0] == 'B': hit = t.ray_cast(Vector((sp[1] * CM, sp[2] * CM, 1.0)), Vector((0, 0, 1)))
        else: continue
        loc, nor, idx, d = hit
        out[n] = (idx, bary(P, polys[idx], np.array(loc)))
    return out

def pos_reperes(o, lm):
    P = L.co(o); polys = o.data.polygons; out = {}
    for n, (idx, w) in lm.items(): out[n] = (P[list(polys[idx].vertices)] * np.array(w)[:, None]).sum(0) / CM
    for n, sp in R.BASE.items():
        if sp[0] == 'X': out[n] = silhouette(P, sp[1] if n not in CIBLE_Z else CIBLE_Z[n])
    return out  # cm, cote -X

CIBLE_Z = {n: face_px_vers_cm(*R.FACE[n])[1] for n in ('zygion',)}

def silhouette(P, z_cm, bande=0.35):
    """Point de silhouette de face (x minimal) dans une bande de z, hors oreille et cou arriere."""
    m = (np.abs(P[:, 2] / CM - z_cm) < bande) & (P[:, 1] / CM < -6.0) & (P[:, 0] < 0)
    i = np.where(m)[0][np.argmin(P[m, 0])]; return P[i] / CM

def similitude(A, B, rot=True, w=None):
    """Transformation A -> B aux moindres carres ponderes (2D). Renvoie f(pts) et (echelle, angle en degres)."""
    A, B = np.asarray(A, float), np.asarray(B, float); w = np.ones(len(A)) if w is None else np.asarray(w, float)
    ca, cb = (A * w[:, None]).sum(0) / w.sum(), (B * w[:, None]).sum(0) / w.sum(); A0, B0 = A - ca, B - cb
    if rot:
        H = (A0 * w[:, None]).T @ B0; U, S, Vt = np.linalg.svd(H); d = np.sign(np.linalg.det(Vt.T @ U.T))
        Rm = Vt.T @ np.diag([1, d]) @ U.T; s = (S * [1, d]).sum() / (w[:, None] * A0 ** 2).sum()
    else:
        Rm = np.eye(2); s = (w[:, None] * A0 * B0).sum() / (w[:, None] * A0 ** 2).sum()
    return (lambda X: (np.asarray(X, float) - ca) @ Rm.T * s + cb), (s, np.degrees(np.arctan2(Rm[1, 0], Rm[0, 0])))

def poids_profil(noms): return np.array([1.0 if n in R.SAGITTAL else 0.6 for n in noms])

def profil_cm(px, cote):
    """Pixels de profil -> (profondeur d = -y vers l'avant, hauteur) orientes comme le modele, avant similitude."""
    x, y = px; return (x, -y) if cote == 'D' else (-x, -y)

def hauteur_tete(o):
    P = L.co(o); return (P[:, 2].max() - P[(np.abs(P[:, 0]) < 0.02) & (P[:, 1] < -0.10), 2].min()) / CM

def mesurer(o, lm, detail=False):
    """Ecarts par vue en % de la hauteur de tete. Face : echelle + translation ; profils : similitude complete."""
    M = pos_reperes(o, lm); H = hauteur_tete(o); res = {}
    # face
    noms = [n for n in R.FACE if n in M]
    A = np.array([[-R.FACE[n][0], -R.FACE[n][1]] for n in noms]); B = np.array([[M[n][0], M[n][2]] for n in noms])
    # reperes medians et pairs : la symetrie est ajoutee pour bloquer la translation en x
    A2 = np.vstack([A, A * [-1, 1]]); B2 = np.vstack([B, B * [-1, 1]])
    f, (s, a) = similitude(A2, B2, rot=False); res['_sim_F'] = (s, a); e = np.linalg.norm(f(A) - B, axis=1) / H * 100
    res['face'] = {n: v for n, v in zip(noms, e) if n not in ('gonion', 'zygion')}
    res['face_hors_plan'] = {n: v for n, v in zip(noms, e) if n in ('gonion', 'zygion')}
    for cote, ref in (('D', R.PROFIL_D), ('G', R.PROFIL_G)):
        noms = [n for n in ref if n in M]
        A = np.array([profil_cm(ref[n], cote) for n in noms]); B = np.array([[-M[n][1], M[n][2]] for n in noms])
        f, (s, a) = similitude(A, B, w=poids_profil(noms)); e = np.linalg.norm(f(A) - B, axis=1) / H * 100
        res['profil_' + cote] = {n: v for n, v in zip(noms, e) if n in R.SAGITTAL}
        res['profil_' + cote + '_hors_plan'] = {n: v for n, v in zip(noms, e) if n not in R.SAGITTAL}; res['_sim_' + cote] = (s, a)
    if detail: return res
    return {k: (float(np.mean(list(v.values()))), float(np.max(list(v.values())))) for k, v in res.items() if k[0] != '_'}

def cibles(o, lm, poids_D=0.6):
    """Cibles 3D (cm, cote -X) : x et z de la face, profondeur des profils (z des profils pour l'oreille et le gonion)."""
    M = pos_reperes(o, lm); T = {n: [None, None, None] for n in M}
    for n, (dx, py) in R.FACE.items():
        if n in M and n != 'zygion': x, z = face_px_vers_cm(dx, py); T[n][0] = -x; T[n][2] = z
    acc = {}
    for cote, ref, w in (('D', R.PROFIL_D, poids_D), ('G', R.PROFIL_G, 1 - poids_D)):
        noms = [n for n in ref if n in M]
        A = np.array([profil_cm(ref[n], cote) for n in noms]); B = np.array([[-M[n][1], M[n][2]] for n in noms])
        f, _ = similitude(A, B, w=poids_profil(noms)); Fm = f(A)
        for n, p in zip(noms, Fm): acc.setdefault(n, []).append((w, p))
    for n, l in acc.items():
        ws = sum(w for w, _ in l); p = sum(w * p for w, p in l) / ws
        T[n][1] = -p[0]
        if T[n][2] is None: T[n][2] = p[1]
    return M, T

def ancres(o, k=60):
    """Sommets fixes : crane arriere et sommet, cou."""
    P = L.co(o) / CM
    m = (P[:, 2] < 150.0) | (P[:, 1] > 2.0) | ((P[:, 2] > 175.0) & (P[:, 1] > -8))
    idx = np.where(m)[0]; sel = [idx[0]]; d = np.linalg.norm(P[idx] - P[sel[0]], axis=1)
    for _ in range(k - 1):
        j = int(np.argmax(d)); sel.append(idx[j]); d = np.minimum(d, np.linalg.norm(P[idx] - P[idx[j]], axis=1))
    return P[sel]

def rbf(C, V, X, lam=1e-6):
    """Interpole V (n) aux centres C (n x 3), evalue en X. Noyau r + affine."""
    n = len(C); K = np.linalg.norm(C[:, None] - C[None], axis=2) - lam * np.eye(n); Pm = np.hstack([np.ones((n, 1)), C])  # noyau r cond. negatif : lissage = -lam
    A = np.block([[K, Pm], [Pm.T, np.zeros((4, 4))]]); w = np.linalg.solve(A, np.append(V, np.zeros(4)))
    Kx = np.linalg.norm(X[:, None] - C[None], axis=2)
    return Kx @ w[:n] + np.hstack([np.ones((len(X), 1)), X]) @ w[n:]

def deformer(o, lm, gain=1.0, poids_D=0.6, lam=1e-6):
    M, T = cibles(o, lm, poids_D); P = L.co(o) / CM; An = ancres(o); D = np.zeros_like(P)
    for ax in range(3):
        C, V = [], []
        for n, t in T.items():
            if t[ax] is None: continue
            m = M[n]; d = (t[ax] - m[ax]) * gain
            median = abs(m[0]) < 0.05
            if ax == 0 and median: d = 0.0
            C.append(m); V.append(d)
            if not median: C.append(m * [-1, 1, 1]); V.append(-d if ax == 0 else d)
        C = np.vstack([np.array(C), An]); V = np.append(V, np.zeros(len(An)))
        D[:, ax] = rbf(C, V, P, lam)
    # symetrie exacte du champ
    L.set_co(o, (P + D) * CM)
    return M, T

# Rayon (cm) du deplacement local de chaque repere : l'equivalent d'une brosse « grab » de sculpture a la bonne taille.
RAYON = {'oeil_ext': 0.9, 'oeil_int': 0.7, 'paup_haut': 0.7, 'paup_bas': 0.7, 'sourcil_int': 1.2, 'sourcil_pic': 1.4,
         'sourcil_ext': 1.3, 'nasion': 1.3, 'arete_nez': 1.3, 'dos_nez': 1.3, 'nez_pointe': 1.5, 'sous_nez': 1.0,
         'aile_nez': 1.0, 'levre_haut': 1.0, 'stomion': 0.9, 'levre_bas': 1.0, 'commissure': 1.0, 'mentolabial': 1.2,
         'pogonion': 1.8, 'menton': 2.0, 'gonion': 2.5, 'machoire_mi': 2.2, 'machoire_bas': 1.8, 'tragus': 2.5,
         'oreille_haut': 2.5, 'oreille_bas': 2.5, 'zygion': 2.5}

def deformer_local(o, lm, gain=0.8, poids_D=0.6, amort=0.05):
    """Deplacements gaussiens ancres sur les reperes, resolus ensemble (moindres carres amortis), symetriques."""
    M, T = cibles(o, lm, poids_D); P = L.co(o) / CM; D = np.zeros_like(P)
    for ax in range(3):
        C, V, Rr = [], [], []
        for n, t in T.items():
            if t[ax] is None: continue
            m = M[n]; d = (t[ax] - m[ax]) * gain; median = abs(m[0]) < 0.05
            if ax == 0 and median: continue
            C.append(m); V.append(d); Rr.append(RAYON[n])
            if not median: C.append(m * [-1, 1, 1]); V.append(-d if ax == 0 else d); Rr.append(RAYON[n])
        C, V, Rr = np.array(C), np.array(V), np.array(Rr)
        G = np.exp(-(np.linalg.norm(C[:, None] - C[None], axis=2) / Rr[None]) ** 2)
        a = np.linalg.solve(G.T @ G + amort * np.eye(len(C)), G.T @ V)
        D[:, ax] = np.exp(-(np.linalg.norm(P[:, None] - C[None], axis=2) / Rr[None]) ** 2) @ a
    L.set_co(o, (P + D) * CM)

# ---------------------------------------------------------------- profil dense (silhouette du plan median)
def enveloppe_modele(o, pas=0.1, niveaux=2):
    """Silhouette de profil du modele subdivise : z (cm) -> profondeur d = -y du premier point touche par un rayon
    lance de l'avant dans le plan median."""
    m = next((x for x in o.modifiers if x.type == 'SUBSURF'), None); cree = m is None
    if cree: m = o.modifiers.new('tmp_s', 'SUBSURF')
    m.levels = niveaux
    dg = bpy.context.evaluated_depsgraph_get(); dg.update(); oe = o.evaluated_get(dg); me = oe.to_mesh()
    a = np.empty(len(me.vertices) * 3, 'f4'); me.vertices.foreach_get('co', a)
    t = BVHTree.FromPolygons([Vector(p) for p in a.reshape(-1, 3)], [tuple(p.vertices) for p in me.polygons])
    oe.to_mesh_clear()
    if cree: o.modifiers.remove(m)
    zs = np.arange(150.0, 172.0, pas); d = np.full(len(zs), np.nan)
    for i, z in enumerate(zs):
        h = t.ray_cast(Vector((0.0004, -1.0, z * CM)), Vector((0, 1, 0)))
        if h[0] is not None: d[i] = -h[0].y / CM
    return zs, d

def enveloppe_ref(o, lm, cote, zs):
    """Contour de la reference ramene dans le repere du modele par la similitude des reperes, reechantillonne en z."""
    ct = json.load(open(L.W7 + '/contours.json'))[cote]; ref = R.PROFIL_D if cote == 'D' else R.PROFIL_G
    M = pos_reperes(o, lm); noms = [n for n in ref if n in M]
    A = np.array([profil_cm(ref[n], cote) for n in noms]); B = np.array([[-M[n][1], M[n][2]] for n in noms])
    f, _ = similitude(A, B, w=poids_profil(noms)); Q = f(np.array([profil_cm(p, cote) for p in ct]))
    pas = zs[1] - zs[0]; d = np.full(len(zs), np.nan); idx = np.round((Q[:, 1] - zs[0]) / pas).astype(int)
    for i, v in zip(idx, Q[:, 0]):
        if 0 <= i < len(zs) and (np.isnan(d[i]) or v > d[i]): d[i] = v
    # bouche les trous par interpolation a l'interieur de l'etendue couverte
    ok = ~np.isnan(d); lo, hi = np.where(ok)[0][[0, -1]]; d[lo:hi + 1] = np.interp(zs[lo:hi + 1], zs[ok], d[ok])
    return d

def ecart_profil(o, lm):
    """Distance moyenne et maximale entre silhouettes de profil (modele / reference), en % de la hauteur de tete."""
    zs, dm = enveloppe_modele(o); H = hauteur_tete(o); out = {}
    for c in 'DG':
        dr = enveloppe_ref(o, lm, c, zs); ok = ~np.isnan(dr) & ~np.isnan(dm); e = np.abs(dr - dm)[ok] / H * 100
        out[c] = (float(e.mean()), float(e.max()))
    return out

def profil_dense(o, lm, gain=0.6, sigma=1.3, poids_D=0.6, borne=0.5, lissage=3):
    zs, dm = enveloppe_modele(o); acc = np.zeros(len(zs)); wt = np.zeros(len(zs))
    for c, w in (('D', poids_D), ('G', 1 - poids_D)):
        dr = enveloppe_ref(o, lm, c, zs); ok = ~np.isnan(dr) & ~np.isnan(dm)
        acc[ok] += w * (dr - dm)[ok]; wt[ok] += w
    dl = np.where(wt > 0, acc / np.maximum(wt, 1e-9), 0.0)
    k = np.exp(-(np.arange(-3 * lissage, 3 * lissage + 1) / lissage) ** 2); k /= k.sum()
    dl = np.clip(np.convolve(dl, k, 'same'), -borne, borne) * gain
    P = L.co(o) / CM
    masque = np.exp(-(P[:, 0] / sigma) ** 2) * np.clip((-P[:, 1] - 9.5) / 2.0, 0, 1)
    P[:, 1] -= np.interp(P[:, 2], zs, dl) * masque
    L.set_co(o, P * CM)
