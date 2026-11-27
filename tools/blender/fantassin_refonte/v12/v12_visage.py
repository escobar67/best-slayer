"""Tete v12 : corrections du visage demandees sur la v9 (meme tete, memes reperes, moitie consumee inchangee).
1. machoire : angle mandibulaire net sous le tragus, bord droit jusqu'au menton, joue plane (ni creux ni gonflement) ;
2. dessous du menton et de la machoire : plancher continu ;  4. arcades aplaties, orbites peu profondes ;  5. plans moderes.
Repere : cm, Z haut, visage vers -Y."""
import bpy, numpy as np
from mathutils.bvhtree import BVHTree
from mathutils import Vector
import v12pc as K, v12_forme as F
sm = F.sm
# bord inferieur de la mandibule (cote +X) : gonion sous le tragus -> menton. y, demi-largeur, z.
# Largeurs et hauteurs = silhouette de face de l'illustration (gonion, machoire_mi, machoire_bas) ; profondeurs = droite de profil.
BY = np.array([-11.7, -10.6, -8.4, -4.2]); BX = np.array([0.0, 2.55, 3.95, 5.90]); BZ = np.array([156.80, 157.05, 158.00, 159.70])      # v12 : menton plus large, gonion plus bas et plus large
Z_HAUT = 163.6
def xb(y): return np.interp(y, BY, BX)
def zb(y): return np.interp(y, BY, BZ)
RECUL_OEIL = 0.05
def plans(Q, P0, k=1.0):
    """Plans du visage, relief modere : arcades presque plates, orbite peu profonde, pas de joue creuse."""
    Q = Q.copy(); av = sm(-3.0, -6.5, P0[:, 1]) * ~F.oreilles(P0); X, Z = np.abs(Q[:, 0]), Q[:, 2]; S = F.S
    def g(dx, py, rx, rz): cx, cz = F.px2cm(dx, py); return np.exp(-((X - cx) / (rx * S)) ** 2 - ((Z - cz) / (rz * S)) ** 2) * av
    Q[:, 1] += k * 0.10 * g(120, 540, 85, 22)            # arcade : v12, reculee (plus de surplomb au-dessus de l'oeil)
    Q[:, 1] -= k * 0.08 * g(0, 545, 40, 26)              # glabelle
    Q[:, 1] -= k * 0.22 * g(205, 560, 45, 45)            # plan frontal lateral : la queue du sourcil reste de face
    Q[:, 1] += k * RECUL_OEIL * g(125, 582, 85, 26)       # globe et paupieres recules (v12 : moins, l'arcade ne surplombe plus)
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

# ---------------------------------------------------------------- v12 : glabelle / racine du nez, crane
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
# ---------------------------------------------------------------- v12 : machoire carree (silhouette de face imposee)
# demi-largeur de face voulue par hauteur : cotes presque verticaux de la pommette au gonion, angle net, droite jusqu'au menton large
CARRE = [(156.9, 2.30), (157.05, 2.55), (158.0, 3.95), (159.7, 5.90), (161.5, 6.10), (163.6, 6.20)]
def enveloppe(Q, P0, zs):
    ore = F.oreilles(P0); ax = np.abs(Q[:, 0]); m = ~ore & (Q[:, 1] < -2.4) & (Q[:, 1] > -12.5) & (Q[:, 2] >= zb(Q[:, 1]) - 0.12); e = []
    for z in zs:
        k = m & (np.abs(Q[:, 2] - z) < 0.35); e.append(ax[k].max() if k.any() else np.nan)
    return np.array(e)
def carrer(Q, P0, k=1.0, it=2, lis=4):
    """La machoire v10 / v11 restait ovale de face (5,0 cm au gonion pour 5,8 sur le dessin). On pousse lateralement le bas du visage
    jusqu'a la silhouette CARRE : champ lisse dx = D(z) * poids(|x| / enveloppe) : seuls les sommets lateraux bougent (bouche, nez et
    menton median intacts), le plancher sous la mandibule suit le bord, fondu vers l'arriere (cou), le bas et la pommette."""
    Q = Q.copy(); ore = F.oreilles(P0); zs = np.arange(156.9, 166.01, 0.3); tz = np.array([c[0] for c in CARRE]); tw = np.array([c[1] for c in CARRE])
    zb0 = zb(Q[:, 1]); bord = (np.abs(Q[:, 2] - zb0) < 0.28) & (np.abs(Q[:, 0]) > np.maximum(xb(Q[:, 1]), 0.3) - 0.7) & (Q[:, 1] > -11.2) & (Q[:, 1] < -3.9) & ~ore
    for _ in range(it):
        e = enveloppe(Q, P0, zs); ok = ~np.isnan(e); e = np.interp(zs, zs[ok], e[ok]); e = np.convolve(np.pad(e, 1, 'edge'), [0.25, 0.5, 0.25], 'valid')
        D = np.interp(zs, tz, tw) - e; ev = np.interp(Q[:, 2], zs, e); d = np.interp(Q[:, 2], zs, D)
        ax = np.abs(Q[:, 0]); sg = np.sign(Q[:, 0]); y, z = Q[:, 1], Q[:, 2]
        w = sm(0.45, 0.97, ax / np.maximum(ev, 0.5)) * sm(-1.4, -2.8, y) * sm(165.4, 163.6, z) * sm(154.8, 156.9, z) * ~ore
        Q[:, 0] = sg * (ax + k * d * w)
    y, z = Q[:, 1], Q[:, 2]; ax = np.abs(Q[:, 0])
    zone = (sm(-10.5, -9.0, y) * sm(-1.5, -3.0, y) * sm(165.0, 163.6, z) * sm(155.0, 156.5, z) * sm(2.6, 3.6, ax) * ~ore).astype('f8'); zone[bord] *= 0.12
    return lisser(Q, zone, lis, 0.45)
def former(k_plans=1.0, nom='H9', jaw=True):
    P0 = F.base(); Q = F.calage(P0); Q = F.profil(Q, P0, 1.0); Q = plans(Q, P0, k_plans); Q = F.dessous_menton(Q, P0, 0.5)
    if jaw:
        Q = machoire(Q, P0); Q = carrer(Q, P0)
        w = (sm(3.4, 2.2, np.abs(Q[:, 0])) * sm(-9.3, -10.2, Q[:, 1]) * sm(155.9, 156.4, Q[:, 2]) * sm(157.9, 157.3, Q[:, 2])).astype('f8'); Q = lisser(Q, w, 5, 0.5)   # v12 : crans du bas du menton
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
