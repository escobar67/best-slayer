"""Tete v11 : corrections du visage demandees sur la v9 (meme tete, memes reperes, moitie consumee inchangee).
1. machoire : angle mandibulaire net sous le tragus, bord droit jusqu'au menton, joue plane (ni creux ni gonflement) ;
2. dessous du menton et de la machoire : plancher continu ;  4. arcades aplaties, orbites peu profondes ;  5. plans moderes.
Repere : cm, Z haut, visage vers -Y."""
import bpy, numpy as np
from mathutils.bvhtree import BVHTree
from mathutils import Vector
import v11pc as K, v11_forme as F
sm = F.sm
# bord inferieur de la mandibule (cote +X) : gonion sous le tragus -> menton. y, demi-largeur, z.
# Largeurs et hauteurs = silhouette de face de l'illustration (gonion, machoire_mi, machoire_bas) ; profondeurs = droite de profil.
BY = np.array([-11.7, -10.6, -8.4, -4.2]); BX = np.array([0.0, 2.04, 3.62, 5.80]); BZ = np.array([156.80, 157.08, 158.04, 159.90])
Z_HAUT = 163.6
def xb(y): return np.interp(y, BY, BX)
def zb(y): return np.interp(y, BY, BZ)
RECUL_OEIL = 0.05
def plans(Q, P0, k=1.0):
    """Plans du visage, relief modere : arcades presque plates, orbite peu profonde, pas de joue creuse."""
    Q = Q.copy(); av = sm(-3.0, -6.5, P0[:, 1]) * ~F.oreilles(P0); X, Z = np.abs(Q[:, 0]), Q[:, 2]; S = F.S
    def g(dx, py, rx, rz): cx, cz = F.px2cm(dx, py); return np.exp(-((X - cx) / (rx * S)) ** 2 - ((Z - cz) / (rz * S)) ** 2) * av
    Q[:, 1] += k * 0.10 * g(120, 540, 85, 22)            # arcade : v11, reculee (plus de surplomb au-dessus de l'oeil)
    Q[:, 1] -= k * 0.08 * g(0, 545, 40, 26)              # glabelle
    Q[:, 1] -= k * 0.22 * g(205, 560, 45, 45)            # plan frontal lateral : la queue du sourcil reste de face
    Q[:, 1] += k * RECUL_OEIL * g(125, 582, 85, 26)       # globe et paupieres recules (v11 : moins, l'arcade ne surplombe plus)
    Q[:, 1] += k * 0.05 * g(125, 618, 60, 16)            # cerne tres leger
    Q[:, 1] -= k * 0.22 * g(178, 672, 55, 24)            # os de la pommette
    Q[:, 1] -= k * 0.10 * g(110, 700, 50, 40)            # joue pleine devant (pas de creux)
    Q[:, 1] += k * 0.22 * g(92, 826, 16, 14)             # commissures rentrees
    Q[:, 1] += k * 0.16 * g(0, 766, 12, 16)              # philtrum
    Q[:, 1] -= k * 0.10 * g(20, 770, 9, 18)              # cretes du philtrum
    Q[:, 1] += k * 0.28 * g(48, 640, 16, 55)             # flancs du nez : pont fin
    Q[:, 1] -= k * 0.14 * g(0, 925, 45, 28)              # boule du menton
    Q[:, 1] -= k * 0.08 * g(0, 800, 40, 9)               # levre haute
    return Q
def _bvh(Q):
    me = bpy.data.objects['H9_BASE'].data; return BVHTree.FromPolygons([Vector(q) for q in Q.tolist()], [tuple(p.vertices) for p in me.polygons])
def _lat(bvh, y, z, sg=1):
    h = bvh.ray_cast(Vector((sg * 25.0, y, z)), Vector((-sg, 0, 0)), 30.0); return abs(h[0].x) if h[0] is not None else 0.0
def lisser(Q, w, it=3, f=0.4):
    E = F.aretes(bpy.data.objects['H9_BASE']); n = len(Q); Q = Q.copy()
    for _ in range(it):
        s = np.zeros_like(Q); c = np.zeros(n)
        np.add.at(s, E[:, 0], Q[E[:, 1]]); np.add.at(s, E[:, 1], Q[E[:, 0]]); np.add.at(c, E[:, 0], 1); np.add.at(c, E[:, 1], 1)
        Q += (s / np.maximum(c, 1)[:, None] - Q) * (w * f)[:, None]
    return Q
def machoire(Q, P0, creux=1.0, pas=0.5, ramus=0.45):
    """Joue = surface reglee entre la pommette (Z_HAUT) et le bord de la mandibule ; bord pose sur la ligne BY/BX/BZ ;
    dessous : plancher qui rentre franchement sous le bord (angle net), raccorde au cou."""
    Q = Q.copy(); ore = F.oreilles(P0); bvh = _bvh(Q); ax = np.abs(Q[:, 0]); sg = np.sign(Q[:, 0]) + (Q[:, 0] == 0); y, z = Q[:, 1], Q[:, 2]
    ys = np.arange(-12.0, -2.0, pas); zs = np.arange(155.5, 164.6, pas)
    A = np.array([[0.5 * (_lat(bvh, yy, zz, 1) + _lat(bvh, yy, zz, -1)) for zz in zs] for yy in ys])
    def cur(yv, zv):
        i = np.clip((yv - ys[0]) / pas, 0, len(ys) - 1.001); j = np.clip((zv - zs[0]) / pas, 0, len(zs) - 1.001); i0 = i.astype(int); j0 = j.astype(int); fi = i - i0; fj = j - j0
        return (A[i0, j0] * (1 - fi) + A[i0 + 1, j0] * fi) * (1 - fj) + (A[i0, j0 + 1] * (1 - fi) + A[i0 + 1, j0 + 1] * fi) * fj
    # --- 1. joue plane : entre le bord (largeur xb) et Z_HAUT (largeur actuelle), interpolation lineaire en z
    zbv = zb(y); t = np.clip((z - zbv) / (Z_HAUT - zbv), 0, 1); c = cur(y, z); cible = xb(y) + (cur(y, np.full_like(y, Z_HAUT)) - xb(y)) * t
    lat = (ax > c - 0.5) & ~ore & (z >= zbv - 0.05) & (z < Z_HAUT + 1.0)
    w = sm(-11.0, -8.8, y) * sm(-3.0, -4.0, y) * sm(Z_HAUT + 1.0, Z_HAUT - 0.6, z) * lat
    ax1 = ax + (cible - c) * w
    # --- 2. dessous : le plancher remonte vers le bord et rentre sous lui
    zm = np.interp(y, [-12.5, -10.5, -8.4, -7.3, -6.7, -6.4], [157.0, 156.8, 156.0, 153.7, 151.0, 149.0]); xbv = np.maximum(xb(y), 0.3)
    dans = (ax < xbv + 0.4) & (z < zbv + 0.05) & (y > -12.0) & (y < -3.4) & ~ore
    zf = zm + (zbv - 0.30 - zm) * np.clip(ax / xbv, 0, 1) ** 1.6; d = zf - z
    wz = dans * sm(2.6, 0.7, d) * (d > 0) * sm(-3.4, -5.0, y) * sm(-12.0, -11.0, y); z1 = z + d * wz
    dd = np.maximum(zbv - z1, 0); rentre = creux * (1 - np.exp(-dd / 0.45)) * sm(3.6, 1.8, dd)
    wx = dans * (dd > 0.02) * sm(-3.2, -3.9, y) * sm(-12.0, -10.8, y); ax2 = np.where(wx > 0, np.minimum(ax1, xbv - rentre * wx + (1 - wx) * 9), ax1)
    # --- 3. bord : la boucle la plus proche de la ligne est posee dessus
    pres = (np.abs(z - zbv) < 0.28) & (ax > xbv - 0.7) & (y > -11.2) & (y < -3.9) & ~ore
    ax2 = np.where(pres, xbv, ax2); z1 = np.where(pres, zbv, z1)
    # --- 4. branche montante : leger sillon derriere l'angle (entre la mandibule et le cou), l'angle se lit de profil
    ram = sm(-4.3, -3.5, y) * sm(-0.8, -2.6, y) * sm(155.5, 158.0, z) * sm(162.3, 160.8, z) * ~ore * (ax > 3.0); ax2 = ax2 - ramus * ram
    Q[:, 0] = sg * ax2; Q[:, 2] = z1
    zone = (sm(-12.5, -11.0, y) * sm(-2.5, -4.0, y) * sm(Z_HAUT + 1.5, Z_HAUT, z) * sm(152.5, 155.0, z) * ~ore).astype('f8'); zone[pres] *= 0.15
    return lisser(Q, zone, 3, 0.35)

# ---------------------------------------------------------------- v11 : glabelle / racine du nez, crane
GLAB = dict(z0=166.3, z1=171.8, creux=0.26, lx=1.6, lis=0.55, it=6)
def glabelle(Q, P0, g=None):
    """Retour v10 : barre saillante au-dessus du nez. La ligne mediane entre le front (z1) et le dos du nez (z0) est ramenee sur
    une droite, avec un angle nasofrontal a peine marque (creux cm au nasion) ; fondu lateral lx ; puis lissage de la zone
    arcades + glabelle + racine du nez (les bords libres des paupieres sont recales ensuite par caler_paupieres)."""
    g = g or GLAB; R = F.reperes(); Q = Q.copy(); av = sm(-3.0, -6.5, P0[:, 1]) * ~F.oreilles(P0)
    mid = np.where((np.abs(P0[:, 0]) < 0.05) & (P0[:, 1] < -9.0) & (Q[:, 2] > g['z0'] - 1.0) & (Q[:, 2] < g['z1'] + 1.0))[0]
    o = np.argsort(Q[mid, 2]); zz = Q[mid[o], 2]; yy = Q[mid[o], 1]; y0 = np.interp(g['z0'], zz, yy); y1 = np.interp(g['z1'], zz, yy)
    t = (zz - g['z0']) / (g['z1'] - g['z0']); zn = Q[R['nasion'], 2]; cible = y0 + (y1 - y0) * t + g['creux'] * np.exp(-((zz - zn) / 0.9) ** 2)
    d = (cible - yy) * sm(0.0, 0.12, t) * sm(1.0, 0.85, t); dy = np.interp(Q[:, 2], zz, d, left=0, right=0)
    Q[:, 1] += dy * np.exp(-(Q[:, 0] / g['lx']) ** 2) * av
    ax = np.abs(Q[:, 0]); z = Q[:, 2]
    w = sm(6.4, 4.8, ax) * sm(168.5, 169.1, z) * sm(172.2, 171.2, z) + sm(1.9, 1.2, ax) * sm(166.0, 166.8, z) * sm(169.1, 168.5, z)
    return lisser(Q, np.clip(w, 0, 1) * av, g['it'], g['lis'])
CRANE = dict(zc=173.2, k=0.84)
def crane(Q, P0, c=None):
    """Dome du crane un peu aplati (pas de ballon sous les cheveux) : au-dessus de zc les hauteurs sont comprimees."""
    c = c or CRANE; Q = Q.copy(); d = np.maximum(Q[:, 2] - c['zc'], 0); Q[:, 2] -= d * (1 - c['k']); return Q
def former(k_plans=1.0, nom='H9', jaw=True):
    P0 = F.base(); Q = F.calage(P0); Q = F.profil(Q, P0, 1.0); Q = plans(Q, P0, k_plans); Q = F.dessous_menton(Q, P0, 0.5)
    if jaw: Q = machoire(Q, P0)
    Q = glabelle(Q, P0); Q = crane(Q, P0)
    w = (sm(1.8, 0.4, np.abs(Q[:, 0])) * sm(156.3, 155.0, Q[:, 2]) * (Q[:, 1] < -2.0)).astype('f8'); Q = lisser(Q, w, 6, 0.5)      # pli de la ligne mediane du cou
    Q = F.caler_paupieres(Q, P0); Q = F.paupieres(Q, P0)
    o = bpy.data.objects[nom]; K.set_co(o, Q / 100)
    for p in o.data.polygons: p.use_smooth = True
    return dict(face=F.mesurer(Q, P0, True), profil=F.ecarts_profil(Q))
def argile(out, nom='H9', extra=()):
    K.VUES.update({'bas': (-40, -35), '34s': (-40, 5), '34c': (40, 5), 'dessous': (0, -60)})
    ps = [K.vue([nom, *extra], K.R9 + '\\_a_%s.png' % v, v, 512, cadre=((0, -0.03, 1.63), 0.30)) for v in ('face', '34s', 'droit', 'bas', 'dessous')]
    return K.grille(ps, out)
