"""Fantassin v17 : équipement modelé pièce par pièce sur l'anatomie (planche d'équipement 2026-11-26 + splash art).
Chaque fonction crée ses objets `E17_*` (matières `M17_*`) et renvoie leurs noms. `tout()` enchaîne.
Repère : mètres, -y avant, +x gauche du personnage (épaulière, cape, visage consumé) ; -x droite (épée, bras fissuré).
"""
import bpy, bmesh, math, numpy as np
from mathutils import Vector
import v17pc as K, v17_geo as G
from v17_anatomie import ss, bosse

def _pt(o, P): return P
def ang(P, c=(0, 0)):
    return np.degrees(np.arctan2(P[:, 0] - c[0], -(P[:, 1] - c[1]))) % 360          # 0 avant, 90 gauche, 180 dos, 270 droite

# ---------------------------------------------------------------- pantalon
def pantalon():
    """Pantalon noir ample à plis : coque des jambes (taille -> mi-mollet, dans la botte), aisance aux cuisses / genoux,
    plis horizontaux de bouffant aux genoux et au-dessus des bottes, plis de pince à la taille, entrejambe resserré."""
    def masque(P, N):
        x, y, z = P.T; return (z < 1.03) & (z > 0.37) & (np.abs(x) < 0.27)
    def decal(P, N):
        x, y, z = P.T; s = np.sign(x); inner = np.clip(-N[:, 0] * s, 0, 1) * ss(0.60, 0.72, z)
        d = 0.010 + 0.014 * bosse(z, 0.42, 0.52, 0.78, 0.98) + 0.012 * bosse(z, 0.44, 0.50, 0.56, 0.64) - 0.004 * ss(0.45, 0.38, z)
        d = d * (1 - 0.8 * inner)
        a = np.arctan2(x - 0.12 * s, y)
        plis = 0.0055 * np.sin(z * 130 + 2.0 * np.sin(a * 2 + s) + 1.3 * np.sin(z * 37)) * bosse(z, 0.44, 0.50, 0.62, 0.72)
        pince = 0.004 * np.sin(np.abs(x) * 160) * bosse(z, 0.78, 0.86, 0.98, 1.02) * ss(0.0, -0.06, y)
        return d + plis + pince
    o = G.coque('E17_PANTALON', masque, decal, 'M17_TISSU', ep=0.008); return [o.name]

def poche():
    """Poche-plaque de cuir sur la cuisse droite : plaque épaisse à biseau, rabat pointu, sangle horizontale + boucle laiton."""
    b = G.surf(('E17_PANTALON',), 0); axe = [(-0.125, 0.0, 0.70), (-0.13, 0.02, 0.44)]
    pl = G.grille('E17_POCHE', axe, list(range(-60, 1, 6)), lambda u: list(np.linspace(0.18 + 0.10 * (1 - abs(u + 30) / 30), 0.92, 8)),
                  0.004, 'M17_CUIR', b=b, ep=0.007, rmax=0.2)
    G._biseau(pl, 0.0025)
    s, C, N = G.ruban('E17_POCHE_SANGLE', [(-0.21, -0.03, 0.56), (-0.17, -0.10, 0.56), (-0.10, -0.12, 0.56), (-0.05, -0.08, 0.56)], 0.022, 0.004, 0.012, 'M17_CUIR', b=G.surf(('E17_PANTALON', 'E17_POCHE'), 0))
    i = len(C) // 2; bo = G.boucle('E17_POCHE_BOUCLE', C[i] + N[i] * 0.004, N[i], C[i + 1] - C[i], 0.032, 0.036, 0.0055, 0.004, 'M17_LAITON')
    return [pl.name, s.name, bo.name]

# ---------------------------------------------------------------- bottes
def lisser(o, masque, n=20, f=0.5):
    """Lissage laplacien des sommets masqués (efface orteils et creux : forme de forme de botte)."""
    P = K.wco(o); E = np.array([e.vertices[:] for e in o.data.edges])
    for _ in range(n):
        S = np.zeros_like(P); N = np.zeros(len(P)); np.add.at(S, E[:, 0], P[E[:, 1]]); np.add.at(S, E[:, 1], P[E[:, 0]])
        np.add.at(N, E[:, 0], 1); np.add.at(N, E[:, 1], 1); L = S / np.maximum(N, 1)[:, None]; P[masque] = P[masque] * (1 - f) + L[masque] * f
    K.set_wco(o, P); return P
def hors_peau(o, mini, b=None):
    """Repousse hors de la peau tout sommet à moins de `mini` de la surface réelle."""
    b = b or G.surf(); P = K.wco(o); Q, N, D = G.proche(b, P); dv = np.einsum('ij,ij->i', P - Q, N)
    m = dv < mini; P[m] = Q[m] + N[m] * mini; K.set_wco(o, P); return int(m.sum())
def decimer(o, ratio):
    m = o.modifiers.new('dec', 'DECIMATE'); m.ratio = ratio; m.use_collapse_triangulate = False; K.appliquer_mods(o)
def anneau_pts(c, r, n=24, pente=0.0, ph=0.0, ry=None):
    ry = ry or r; return [(c[0] + math.sin(t) * r, c[1] - math.cos(t) * ry, c[2] + pente * math.cos(t + ph)) for t in np.linspace(0, 2 * math.pi, n, endpoint=False)]
CHEV = {1: (0.172, 0.055, 0.095), -1: (-0.172, 0.055, 0.095)}
def bottes():
    """Bottes hautes : tige jusque sous le genou, forme de botte lissée (plus d'orteils), avant-pied carré, semelle crantée épaisse
    séparée, sangles croisées en anneaux, revers épais en haut de tige avec boucle laiton."""
    noms = []
    def masque(P, N):
        x, y, z = P.T; return (z < 0.45) & (np.abs(x) < 0.32)
    def decal(P, N):
        x, y, z = P.T; return 0.012 + 0.016 * ss(0.28, 0.44, z) + 0.006 * ss(0.12, 0.04, z)
    o = G.coque('E17_BOTTES', masque, decal, 'M17_CUIR', ep=0.0, bord=False)
    P = K.wco(o); pied = P[:, 2] < 0.16
    lisser(o, pied, 40, 0.6); hors_peau(o, 0.012)
    P = K.wco(o); x, y, z = P.T; s = np.sign(x)
    # avant-pied carré : dessus aplati, bout élargi
    av = ss(0.0, -0.06, y - 0.0) * ss(0.13, 0.07, z)
    P[:, 2] = np.where(av > 0, np.minimum(z, 0.035 + 0.075 - 0.03 * ss(-0.04, -0.16, y)) * av + z * (1 - av), z)
    P[:, 2] = np.maximum(P[:, 2], 0.036); K.set_wco(o, P); lisser(o, P[:, 2] < 0.14, 6, 0.4); hors_peau(o, 0.010)
    decimer(o, 0.32); G.replier(o, 0.008); [setattr(p, 'use_smooth', True) for p in o.data.polygons]; noms.append(o.name)
    P = K.wco(o)
    bb = G.surf(('E17_BOTTES',), 0)
    for cote, sg in (('G', 1), ('D', -1)):
        Q = P[(np.sign(P[:, 0]) == sg) & (P[:, 2] < 0.06)]
        cxy = Q[:, :2].mean(0); a = np.arctan2(Q[:, 1] - cxy[1], Q[:, 0] - cxy[0]); nA = 27; ring = []
        for k in range(nA):
            aa = -math.pi + 2 * math.pi * (k + 0.5) / nA; m = np.abs(np.angle(np.exp(1j * (a - aa)))) < math.pi / nA * 2.5
            ring.append((aa, (np.max(np.hypot(*(Q[m, :2] - cxy).T)) if m.any() else 0.05) + 0.010))
        rr = np.array([r for _, r in ring]); rr = (np.roll(rr, 1) + rr * 2 + np.roll(rr, -1)) / 4
        V = []; F = []
        for L, (zz, sc) in enumerate(((0.0, 1.0), (0.012, 1.0), (0.012, 1.0), (0.034, 0.99), (0.040, 0.975))):
            for k, (aa, _) in enumerate(ring):
                cran = -0.008 if (k % 3 != 0 and L in (0, 1)) else 0.0
                V.append((cxy[0] + math.cos(aa) * (rr[k] * sc + cran), cxy[1] + math.sin(aa) * (rr[k] * sc + cran), zz))
        for L in range(4):
            for k in range(nA):
                k2 = (k + 1) % nA; F.append([L * nA + k, L * nA + k2, (L + 1) * nA + k2, (L + 1) * nA + k])
        F.append(list(range(4 * nA, 5 * nA))); F.append(list(reversed(range(nA))))
        so = K.mesh_obj('E17_SEMELLE_' + cote, V, F, 'M17_SEMELLE', smooth=False); so.data.uv_layers.new(name='UVMap'); G._biseau(so, 0.002)
        noms.append(so.name)
        c = np.array(CHEV[sg]); bouts = []
        for j, (zc, r, pente, ph, w) in enumerate(((0.10, 0.075, -0.035, 0.0, 0.026), (0.115, 0.075, 0.035, 0.6 * sg, 0.024),
                                                    (0.25, 0.07, 0.02, 0.0, 0.028))):
            pts = anneau_pts((c[0], c[1] - 0.01, zc), r, 18, pente, ph)
            r_, C, N = G.ruban('E17_BOTTE_SANGLE_%s%d' % (cote, j), pts, w, 0.004, 0.003 + 0.0035 * j, 'M17_CUIR', b=bb, ferme=True, centre=(c[0], c[1] - 0.01, zc), rmax_c=0.13); noms.append(r_.name)
            bouts.append((C, N))
        C, N = bouts[2]; i = int(np.argmin(C[:, 1] - 0.5 * sg * C[:, 0]))
        bo = G.boucle('E17_BOTTE_BOUCLE_' + cote, C[i] + N[i] * 0.008, N[i], C[(i + 1) % len(C)] - C[i], 0.034, 0.038, 0.006, 0.004, 'M17_LAITON'); noms.append(bo.name)
        rv = G.grille('E17_BOTTE_REVERS_' + cote, [(c[0] * 0.96, 0.05, 0.37), (c[0] * 0.93, 0.045, 0.48)], list(range(0, 360, 18)),
                      list(np.linspace(0.30, 0.66, 3)), lambda u, v: 0.034 + 0.006 * v, 'M17_CUIR', b=G.surf(('HBM17',), 2), ep=0.008, ferme=True, rmax=0.15)
        noms.append(rv.name)
        Pr = K.wco(rv); i = int(np.argmin(Pr[:, 1] - 0.4 * sg * Pr[:, 0]))
        nrm = np.array([Pr[i, 0] - c[0] * 0.95, Pr[i, 1] - 0.05, 0]); nrm /= np.linalg.norm(nrm)
        bo2 = G.boucle('E17_BOTTE_BOUCLE_HAUT_' + cote, Pr[i] + nrm * 0.002, nrm, (0, 0, 1), 0.036, 0.040, 0.006, 0.004, 'M17_LAITON'); noms.append(bo2.name)
    return noms

# ---------------------------------------------------------------- gilet
def gilet():
    """Gilet de cuir sans manches : coque du torse (emmanchures dégagées, bretelles sur les trapèzes), col montant épais."""
    def masque(P, N):
        x, y, z = P.T; ax = np.abs(x); r = np.hypot(x, y + 0.01)
        xl = np.where(z < 1.25, 0.215, 0.215 - (0.215 - 0.135) * ss(1.25, 1.34, z))
        return (z > 0.95) & (z < 1.50) & (ax < xl) & ~((z > 1.41) & (r < 0.095))
    def decal(P, N):
        x, y, z = P.T; return 0.007 + 0.005 * bosse(z, 1.18, 1.26, 1.36, 1.42) * ss(-0.03, -0.08, y)
    o = G.coque('E17_GILET', masque, decal, 'M17_CUIR', ep=0.010, lisse=14, lisse_bord=10, mini=0.008); noms = [o.name]
    col = G.grille('E17_COL', [(0, -0.012, 1.405), (0, -0.018, 1.495)], list(range(0, 360, 15)), list(np.linspace(0, 1, 3)),
                   lambda u, v: 0.010 + 0.004 * v + 0.006 * (1 - v), 'M17_CUIR', b=G.surf(('CORPS17', 'E17_GILET'), 0), ep=0.007, ferme=True, rmax=0.14)
    G._biseau(col, 0.002); noms.append(col.name); return noms

def plastron():
    """Plastron : 4 bandes horizontales de plaques qui se recouvrent comme des tuiles (la bande du haut couvre celle du dessous),
    bord bas en chevron pointu au centre, deux demi-plaques par bande (couture centrale), rivets le long du bord haut ;
    deux bandes au dos. Plaques solides (6 mm) à chants biseautés."""
    b = G.surf(('E17_GILET',), 0); noms = []; ax = [(0, 0.0, 0.96), (0, -0.01, 1.42)]; H = 0.46
    rangs = [(1.00, 1.10, 0), (1.06, 1.17, 1), (1.13, 1.24, 2), (1.20, 1.31, 3)]
    for k, (z0, z1, c) in enumerate(rangs):
        lim = 66 - 3 * k
        for m, (u0, u1) in enumerate(((-lim, -1.5), (1.5, lim))):
            us = list(np.linspace(u0, u1, 6))
            def vs(u, z0=z0, z1=z1, k=k, lim=lim):
                f = 1 - min(abs(u) / lim, 1); pointe = (0.055 if k == 0 else 0.022) * f
                return list(np.linspace((z0 - pointe - 0.96) / H, (z1 - 0.96) / H, 3))
            nm = 'E17_PLAQUE_%d%d' % (k, m)
            pl = G.grille(nm, ax, us, vs, 0.003 + 0.0055 * c, 'M17_CUIR', b=b, ep=0.006, rmax=0.3); G._biseau(pl, 0.0025); noms.append(nm)
            for q, uu in enumerate(np.linspace(u0 + 6 * np.sign(u1), u1 - 6 * np.sign(u1), 3)):
                a = math.radians(uu); d = np.array([math.sin(a), -math.cos(a), 0]); cc = np.array([0, -0.005, z1 - 0.013])
                h = b.ray_cast(Vector(cc + d * 0.3), Vector(-d), 0.3)
                if h[0] is not None:
                    rv = G.rivet(nm + '_r%d' % q, np.array(h[0]) + np.array(h[1]) * (0.0055 * c + 0.0085), h[1], 0.0045, 0.004, 'M17_LAITON'); noms.append(rv.name)
    for k, (z0, z1) in enumerate(((1.00, 1.11), (1.08, 1.19))):
        for m, (u0, u1) in enumerate(((128, 178), (182, 232))):
            nm = 'E17_PLAQUE_DOS_%d%d' % (k, m)
            pl = G.grille(nm, ax, list(np.linspace(u0, u1, 5)), list(np.linspace((z0 - 0.96) / H, (z1 - 0.96) / H, 3)), 0.003 + 0.0055 * k,
                          'M17_CUIR', b=b, ep=0.006, rmax=0.3); G._biseau(pl, 0.0025); noms.append(nm)
    return noms

def bandoulieres():
    """Bandoulières croisées (épaule -> hanche opposée, devant et dos), grosse boucle laiton sur la poitrine côté épaulière,
    sangle de taille latérale."""
    noms = []; b = G.surf(tuple(n for n in bpy.data.objects.keys() if n.startswith(('E17_GILET', 'E17_PLAQUE', 'E17_COL')) and '_r' not in n[-3:]), 0)
    traces = {'E17_BANDOULIERE_G': [(-0.20, -0.06, 0.99), (-0.08, -0.13, 1.14), (0.05, -0.135, 1.28), (0.11, -0.08, 1.40), (0.12, 0.02, 1.44),
                                    (0.10, 0.10, 1.34), (0.0, 0.12, 1.18), (-0.14, 0.10, 1.02), (-0.19, 0.0, 0.98)],
              'E17_BANDOULIERE_D': [(0.20, -0.06, 0.99), (0.08, -0.13, 1.14), (-0.05, -0.135, 1.28), (-0.11, -0.08, 1.40), (-0.12, 0.02, 1.44),
                                    (-0.10, 0.10, 1.34), (0.0, 0.12, 1.18), (0.14, 0.10, 1.02), (0.19, 0.0, 0.98)]}
    res = {}
    for i, (nm, pts) in enumerate(traces.items()):
        o, C, N = G.ruban(nm, pts, 0.042, 0.0045, 0.004 + 0.005 * i, 'M17_CUIR', b=b, pas=0.03, centre=(0, -0.005, 1.2), rmax_c=0.32, zmax=1.37); noms.append(nm); res[nm] = (C, N)
    C, N = res['E17_BANDOULIERE_G']; i = int(np.argmin(np.abs(C[:, 2] - 1.29) + 5 * (C[:, 1] > -0.05)))
    bo = G.boucle('E17_BOUCLE_POITRINE', C[i] + N[i] * 0.006, N[i], C[i + 1] - C[i], 0.058, 0.064, 0.009, 0.006, 'M17_LAITON'); noms.append(bo.name)
    # rivets le long des bandoulières
    for nm, (C, N) in res.items():
        for q, k in enumerate(range(3, len(C) - 3, 5)):
            rv = G.rivet('%s_r%d' % (nm, q), C[k] + N[k] * 0.010, N[k], 0.0035, 0.003, 'M17_LAITON'); noms.append(rv.name)
    return noms

# ---------------------------------------------------------------- ceinture et jupe
def ceinture():
    """Ceinture large (6 cm, 8 mm) à grosse boucle, seconde ceinture fine en biais, languettes de cuir à plaques rivetées sur des
    lanières de drap déchirées à bord turquoise, sangle verticale avant à boucle et embout pointu."""
    noms = []; b = G.surf(('E17_GILET', 'E17_PANTALON', 'E17_POCHE'), 0); axe = [(0, 0.005, 0.90), (0, 0.005, 1.06)]
    ce = G.grille('E17_CEINTURE', axe, list(range(0, 360, 8)), list(np.linspace((0.955 - 0.9) / 0.16, (1.015 - 0.9) / 0.16, 3)), 0.010, 'M17_CUIR',
                  b=b, ep=0.008, ferme=True, rmax=0.3); G._biseau(ce, 0.002); noms.append(ce.name)
    P = K.wco(ce); i = int(np.argmin(P[:, 1] + 10 * np.abs(P[:, 0]))); c = np.array([0.0, P[:, 1].min(), 0.985])
    bo = G.boucle('E17_CEINTURE_BOUCLE', c - np.array([0, 0.004, 0]), (0, -1, 0), (1, 0, 0), 0.085, 0.072, 0.012, 0.008, 'M17_LAITON'); noms.append(bo.name)
    # seconde ceinture fine en biais
    pts = [(0.0 + 0.19 * math.sin(t), 0.005 - 0.16 * math.cos(t), 0.935 + 0.035 * math.sin(t)) for t in np.linspace(0, 2 * math.pi, 40, endpoint=False)]
    c2, C, N = G.ruban('E17_CEINTURE2', pts, 0.026, 0.006, 0.010, 'M17_CUIR', b=b, ferme=True, centre=(0, 0.005, 0.935)); noms.append(c2.name)
    # jupe : lanières de drap (dessous) puis languettes de cuir (dessus)
    rng = np.random.default_rng(17)
    def cone(u, v, dz0=0.0):
        z = 0.97 - v * 0.40; dz = 0.97 - z; a = math.radians(u)
        rx, ry = 0.200 + 0.05 * dz, 0.150 + 0.07 * dz; return 1.0 / math.sqrt((math.sin(a) / rx) ** 2 + (math.cos(a) / ry) ** 2)
    axj = [(0, 0.005, 0.97), (0, 0.005, 0.57)]; bj = G.surf(('E17_PANTALON', 'E17_POCHE', 'E17_GILET'), 0)
    for k, u0 in enumerate(range(-150, 180, 30)):
        if 60 < u0 < 120: continue                                                           # hanche gauche : la cape y tombe
        us = list(np.linspace(u0 - 18, u0 + 18, 6)); dents = rng.uniform(0.62, 1.0, len(us))
        long = 0.92 if abs(u0) < 40 else 0.78
        vs = lambda u, us=us, dents=dents, long=long: list(np.linspace(0.02, long * float(np.interp(u, us, dents)), 5))
        nm = 'E17_JUPE_DRAP_%d' % k
        G.grille(nm, axj, us, vs, 0.012, 'M17_CAPE', b=bj, ep=0.004, mat_dos='M17_DOUBLURE', cone=lambda u, v: cone(u, v) + 0.012, rmax=0.35); noms.append(nm)
    for k, u0 in enumerate(range(-135, 180, 45)):
        if 60 < u0 < 120: continue
        us = list(np.linspace(u0 - 17, u0 + 17, 5))
        vs = lambda u, u0=u0: list(np.linspace(0.0, 0.40 + 0.12 * (1 - min(abs(u - u0) / 17, 1)) + 0.08 * (abs(u0) < 50), 4))
        nm = 'E17_JUPE_CUIR_%d' % k
        jp = G.grille(nm, axj, us, vs, 0.022, 'M17_CUIR', b=bj, ep=0.006, cone=lambda u, v: cone(u, v) + 0.026, rmax=0.35); G._biseau(jp, 0.002); noms.append(nm)
        P = K.wco(jp); top = P[P[:, 2] > P[:, 2].max() - 0.003]
        for q in (0, -1):
            pp = top[np.argsort(np.arctan2(top[:, 0], -top[:, 1]))][q]; d = pp - np.array([0, 0.005, pp[2]]); d /= np.linalg.norm(d)
            rv = G.rivet(nm + '_r%d' % q, pp - np.array([0, 0, 0.06]) + d * 0.004, d, 0.0045, 0.004, 'M17_LAITON'); noms.append(rv.name)
    # sangle verticale avant + boucle + embout
    pts = [(0.0, -0.17, 0.95), (0.0, -0.185, 0.85), (0.0, -0.19, 0.72), (0.0, -0.19, 0.64)]
    sv, C, N = G.ruban('E17_SANGLE_AVANT', pts, 0.036, 0.006, 0.006, 'M17_CUIR', b=G.surf(tuple(n for n in noms if 'CUIR' in n or 'DRAP' in n), 0)); noms.append(sv.name)
    i = int(np.argmin(np.abs(C[:, 2] - 0.80)))
    bo = G.boucle('E17_SANGLE_AVANT_BOUCLE', C[i] + N[i] * 0.008, N[i], C[i + 1] - C[i], 0.046, 0.044, 0.007, 0.005, 'M17_LAITON'); noms.append(bo.name)
    e = C[-1]; n = N[-1]
    bm = bmesh.new(); vv = [bm.verts.new(p) for p in (e + np.array([-0.019, 0, 0.012]) + n * 0.008, e + np.array([0.019, 0, 0.012]) + n * 0.008,
                                                     e + np.array([0, 0, -0.028]) + n * 0.008, e + np.array([0, 0, 0.0]) + n * 0.016)]
    for f in ((0, 1, 3), (1, 2, 3), (2, 0, 3), (0, 2, 1)): bm.faces.new([vv[i] for i in f])
    me = bpy.data.meshes.new('E17_EMBOUT'); bm.to_mesh(me); bm.free(); K.remove('E17_EMBOUT'); ob = bpy.data.objects.new('E17_EMBOUT', me); K.coll().objects.link(ob)
    me.materials.append(bpy.data.materials['M17_LAITON']); noms.append('E17_EMBOUT')
    return noms

# ---------------------------------------------------------------- bras
COUDE = {1: (0.335, -0.01, 1.12), -1: (-0.335, -0.01, 1.12)}; POIGNET = {1: (0.415, -0.062, 0.885), -1: (-0.415, -0.062, 0.885)}
def bras():
    """Bracelet clouté sur l'avant-bras droit (3 plaques rivetées + 2 sangles), bandages de poignet (gauche et haut du bras droit),
    brassard sur le biceps droit."""
    noms = []; b = G.surf(); ax = [COUDE[-1], POIGNET[-1]]
    for k, (v0, v1) in enumerate(((0.50, 0.66), (0.66, 0.82), (0.82, 0.97))):
        nm = 'E17_BRACELET_%d' % k
        pl = G.grille(nm, ax, list(range(0, 360, 24)), list(np.linspace(v0, v1, 2)), 0.010 + 0.002 * k, 'M17_CUIR', b=b, ep=0.006, ferme=True, rmax=0.12)
        G._biseau(pl, 0.0015); noms.append(nm)
        for q, u in enumerate((-30, 30, 150, 210)):
            c, uu = G.axe_pt(G._axe(ax), (v0 + v1) / 2); e1, e2 = G.repere(uu); a = math.radians(u); d = e1 * math.cos(a) + e2 * math.sin(a)
            r = G.rayon(b, c, d, 0.12) or 0.04
            rv = G.rivet('%s_r%d' % (nm, q), c + d * (r + 0.016 + 0.002 * k), d, 0.004, 0.0035, 'M17_LAITON'); noms.append(rv.name)
    for k, v in enumerate((0.58, 0.88)):
        c, uu = G.axe_pt(G._axe(ax), v); pts = []
        e1, e2 = G.repere(uu)
        for a in np.linspace(0, 2 * math.pi, 16, endpoint=False):
            d = e1 * math.cos(a) + e2 * math.sin(a); r = G.rayon(b, c, d, 0.12) or 0.04; pts.append(c + d * (r + 0.02))
        o, C, N = G.ruban('E17_BRACELET_SANGLE_%d' % k, pts, 0.016, 0.004, 0.019 + 0.002 * k, 'M17_CUIR', b=G.surf(tuple(n for n in noms if n.startswith('E17_BRACELET_') and '_r' not in n), 0), ferme=True)
        noms.append(o.name)
    # bandages : spirale de bandes qui se chevauchent (relief réel)
    for nm, axb, (v0, v1), tours in (('E17_BANDAGE_G', [COUDE[1], POIGNET[1]], (0.72, 1.0), 4.5), ('E17_BANDAGE_D', [COUDE[-1], POIGNET[-1]], (0.18, 0.46), 4.0)):
        A_ = G._axe(axb); pts = []; n = int(tours * 14)
        for i in range(n + 1):
            t = i / n; v = v0 + (v1 - v0) * t; c, uu = G.axe_pt(A_, v); e1, e2 = G.repere(uu); a = 2 * math.pi * tours * t
            d = e1 * math.cos(a) + e2 * math.sin(a); r = G.rayon(b, c, d, 0.12) or 0.04; pts.append(c + d * (r + 0.006) + np.array(uu) * 0.012 * math.sin(a * 0.5))
        o, C, N = G.ruban(nm, pts, 0.030, 0.0025, 0.004, 'M17_BANDE', b=b, pas=0.018); noms.append(nm)
    # brassard du biceps droit
    axh = [(-0.20, -0.01, 1.40), COUDE[-1]]; c, uu = G.axe_pt(G._axe(axh), 0.62); e1, e2 = G.repere(uu); pts = []
    for a in np.linspace(0, 2 * math.pi, 28, endpoint=False):
        d = e1 * math.cos(a) + e2 * math.sin(a); r = G.rayon(b, c, d, 0.14) or 0.06; pts.append(c + d * (r + 0.004))
    o, C, N = G.ruban('E17_BRASSARD', pts, 0.030, 0.005, 0.004, 'M17_CUIR', b=b, ferme=True); noms.append(o.name)
    i = int(np.argmin(C[:, 1])); bo = G.boucle('E17_BRASSARD_BOUCLE', C[i] + N[i] * 0.006, N[i], C[(i + 1) % len(C)] - C[i], 0.03, 0.034, 0.005, 0.004, 'M17_LAITON'); noms.append(bo.name)
    return noms

# ---------------------------------------------------------------- épaulière
EP_C = np.array([0.215, 0.0, 1.345])
def _dome(nom, b, az, el, off, ep, nu=4, nv=4, rng=None, mat='M17_PIERRE', rmin=0.12):
    """Dalle sur un dôme centré sur l'articulation de l'épaule : az (0 = +x extérieur, 90 = dos, -90 = avant), el (0 = horizontal,
    90 = vertical). Rayon lu par lancer de rayon depuis l'extérieur (surface la plus externe) + off."""
    V = []; Vi = []
    for a in np.linspace(*az, nu):
        for e in np.linspace(*el, nv):
            A_, E_ = math.radians(a), math.radians(e); d = np.array([math.cos(E_) * math.cos(A_), math.cos(E_) * math.sin(A_), math.sin(E_)])
            h = b.ray_cast(Vector(EP_C + d * 0.3), Vector(-d), 0.3); r = (0.3 - h[3]) if h[0] is not None else 0.09
            r = max(r, rmin); o_ = off(a, e) if callable(off) else off; V.append(EP_C + d * (r + o_)); Vi.append(EP_C + d * (r + o_ - ep))
    V = np.array(V); Vi = np.array(Vi); idx = np.arange(nu * nv).reshape(nu, nv)
    bord = np.zeros(nu * nv, bool); bord[idx[0]] = bord[idx[-1]] = bord[idx[:, 0]] = bord[idx[:, -1]] = True
    if rng is not None:
        J = rng.normal(0, 0.006, V.shape) * bord[:, None]; V += J; Vi += J
    F = [[idx[i, j], idx[i, j + 1], idx[i + 1, j + 1], idx[i + 1, j]] for i in range(nu - 1) for j in range(nv - 1)]
    o = G._construire(nom, V, Vi, F, mat, ep)
    for p in o.data.polygons: p.use_smooth = False
    return o
def epauliere():
    """Épaulière gauche : dalles de pierre facettées (3,5 à 4,5 cm d'épaisseur) sur un dôme centré sur l'épaule ; elles se chevauchent
    (arrière-haut, avant-haut par-dessus, chape du sommet, dalle latérale basse sur le deltoïde), bords irréguliers taillés, chants
    biseautés ; sangle de cuir + boucle laiton sur le devant. Rigide (os `epauliere`)."""
    from mathutils.bvhtree import BVHTree
    noms = []; bb = BVHTree.FromPolygons(*_union(('HBM17', 'E17_GILET', 'E17_COL'))); rng = np.random.default_rng(5)
    for nm, az, el, off, ep in (('A', (22, 138), (2, 78), 0.030, 0.046), ('B', (-138, -22), (2, 78), 0.052, 0.050),
                                ('T', (-95, 95), (50, 89), 0.072, 0.044), ('C', (-62, 62), (-38, 18), 0.048, 0.042)):
        o = _dome('E17_DALLE_' + nm, bb, az, el, off, ep, rng=rng); G._biseau(o, 0.005); noms.append(o.name)
    bs = BVHTree.FromPolygons(*_union(tuple(noms))); s_pts = []
    for a in np.linspace(-120, -10, 12):
        A_, E_ = math.radians(a), math.radians(-6); d = np.array([math.cos(E_) * math.cos(A_), math.cos(E_) * math.sin(A_), math.sin(E_)])
        h = bs.ray_cast(Vector(EP_C + d * 0.4), Vector(-d), 0.4)
        if h[0] is not None: s_pts.append(tuple(h[0]))
    o, C, N = G.ruban('E17_EPAULIERE_SANGLE', s_pts, 0.032, 0.006, 0.004, 'M17_CUIR', b=bs, lissage=False); noms.append(o.name)
    i = len(C) // 2; bo = G.boucle('E17_EPAULIERE_BOUCLE', C[i] + N[i] * 0.008, N[i], C[i + 1] - C[i], 0.038, 0.042, 0.007, 0.005, 'M17_LAITON'); noms.append(bo.name)
    return noms
def _union(noms):
    V, F, off = [], [], 0; dg = bpy.context.evaluated_depsgraph_get()
    for n in noms:
        o = bpy.data.objects[n]; mr = next((m for m in o.modifiers if m.type == 'MULTIRES'), None)
        if mr: mr.levels = 2
        oe = o.evaluated_get(dg); me = oe.to_mesh(); M = o.matrix_world
        V += [tuple(M @ v.co) for v in me.vertices]; F += [tuple(i + off for i in p.vertices) for p in me.polygons]; off += len(me.vertices)
        oe.to_mesh_clear()
        if mr: mr.levels = 0
    return V, F

# ---------------------------------------------------------------- cape
def cape():
    """Cape portée sur l'épaule gauche : drap épais (5 mm) bleu-noir / doublure bordeaux, retombe derrière le bras gauche et sur le
    dos jusqu'au mollet, bord bas déchiqueté en longues pointes, trous, plis verticaux. Os de cape : cape_front_*, cape_back_*."""
    from mathutils.bvhtree import BVHTree
    sup = tuple(n for n in bpy.data.objects.keys() if n.startswith(('E17_GILET', 'E17_COL', 'E17_CEINTURE', 'E17_JUPE', 'E17_PANTALON', 'E17_PLAQUE_DOS', 'E17_BANDOULIERE')) and not n[-3:-1] == '_r')
    bb = BVHTree.FromPolygons(*_union(sup)); rng = np.random.default_rng(23)
    ax = [(0.03, 0.03, 1.47), (0.06, 0.06, 0.40)]; us = list(np.linspace(35, 205, 36))
    dents = np.clip(rng.uniform(0.55, 1.0, len(us)) ** 0.6, 0, 1); dents[::3] *= 0.85
    def haut(u): return 0.05 if u > 105 else 0.05 + 0.27 * ss(105, 45, u)                   # bord supérieur : sur l'épaule au dos, descend vers l'avant
    def bas(u):
        base = 0.80 + 0.12 * ss(60, 160, u) - 0.15 * ss(170, 205, u); return base * (0.80 + 0.20 * float(np.interp(u, us, dents)))
    vs = lambda u: list(np.linspace(haut(u), bas(u), 15))
    def cone(u, v):
        z = 1.47 - v * 1.07; a = math.radians(u); r0 = 0.20 + 0.14 * ss(1.40, 0.55, z)
        return r0 * (1.0 + 0.12 * math.cos(2 * a)) + 0.006 * math.sin(u * 0.35)
    plis = lambda u, v: 0.016 + (0.016 * math.sin(math.radians(u) * 7 + v * 2.5) + 0.006 * math.sin(math.radians(u) * 19 + 1.3)) * ss(0.12, 0.6, v)
    trous = lambda u, v: any(((u - uc) / ru) ** 2 + ((v - vc) / rv) ** 2 < 1 for uc, vc, ru, rv in ((92, 0.60, 5, 0.03), (148, 0.47, 6, 0.04), (126, 0.80, 4.5, 0.05), (178, 0.70, 7, 0.035), (60, 0.72, 4, 0.04)))
    o = G.grille('E17_CAPE', ax, us, vs, plis, 'M17_CAPE', b=bb, ep=0.005, mat_dos='M17_DOUBLURE', cone=cone, rmax=0.45, trous=trous)
    for p in o.data.polygons: p.use_smooth = True
    return [o.name]

def tout():
    n = []
    for f in (pantalon, poche, bottes, gilet, plastron, bandoulieres, ceinture, bras, epauliere, cape): n += f()
    return n
