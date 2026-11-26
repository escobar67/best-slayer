"""Tete v9 : forme. Base = tete du Human Base Mesh d'origine (CORPS coupe a z > 1,435 m : H9_BASE, 3 909 sommets en quads,
jamais deformee). Reperes = indices de sommets (stables) + demi-largeurs de silhouette mesurees sur le maillage : la mesure
des ecarts avec l'illustration de face est automatique (mesurer()). Repere : Z haut, visage vers -Y, cote consume = +X.
Echelle de l'illustration (1199 x 1312) : ligne des yeux -> menton = 10,8 cm."""
import bpy, bmesh, numpy as np, json, os
import v11pc as K
MID, PY_YEUX, Z_YEUX = 633.0, 581.0, 167.6
S = 10.8 / 391.0
H_TETE = 19.5
# v11 : centre du crane et ligne d'implantation des cheveux (azimut depuis l'avant, elevation minimale en degres vue de C0) ;
# partagee par la nappe de cheveux (v11_cheveux) et par le cuir chevelu peint (v11_peinture)
C0 = np.array([0.0, -4.0, 170.0])
LIGNE = [(0, 16), (30, 16), (50, 8), (60, -4), (68, -16), (77, -22), (83, -17), (128, -17), (138, -30), (152, -44), (180, -48)]
def ligne(az):
    a = np.abs((np.asarray(az, 'f8') + 180.0) % 360.0 - 180.0); return np.interp(a, [x for x, _ in LIGNE], [e for _, e in LIGNE])
def px2cm(dx, py): return dx * S, Z_YEUX + (PY_YEUX - py) * S
def cm2px(x, z): return MID + x / S, PY_YEUX - (z - Z_YEUX) / S
# reperes de l'illustration : (demi-largeur px, y px), releves sur des agrandissements x3 avec grille de 20 px
ILLU = {'oeil_int': (72, 591), 'oeil_ext': (187, 577), 'paup_haut': (130, 566), 'paup_bas': (130, 595),
        'nasion': (0, 575), 'nez_pointe': (0, 695), 'sous_nez': (0, 745), 'aile_nez': (55, 722),
        'levre_haut': (0, 789), 'stomion': (0, 812), 'commissure': (92.5, 826), 'levre_bas': (0, 838),
        'mentolabial': (0, 867), 'menton': (0, 975),
        'oreille_ext': (304, 660), 'oreille_haut': (303, 603), 'oreille_bas': (245, 785)}
# silhouette du visage (hors oreilles) : (demi-largeur px, y px)
SILH = {'tempe': (246, 581), 'zygion': (226, 690), 'machoire_haut': (222, 800), 'gonion': (210, 862), 'machoire_mi': (131, 927),
        'machoire_bas': (74, 962)}
# pointes sur la base (cm) : x, z releves sur un rendu filaire de face ; le sommet retenu est le plus proche en (x, z)
PICKS = {'oeil_int': (1.757, 167.50), 'oeil_ext': (4.60, 167.67), 'paup_haut': (3.14, 167.90), 'paup_bas': (3.14, 167.40),
         'nasion': (0, 167.79), 'sous_nez': (0, 163.47), 'aile_nez': (1.97, 163.86), 'levre_haut': (0, 161.57),
         'stomion': (0, 160.86), 'commissure': (2.69, 160.76), 'levre_bas': (0, 160.17), 'mentolabial': (0, 159.64)}
REP = K.D9 + '\\reperes9.json'
def base(): return K.co(bpy.data.objects['H9_BASE']) * 100
def normales(o):
    N = np.empty(len(o.data.vertices) * 3, 'f4'); o.data.vertices.foreach_get('normal', N); return N.reshape(-1, 3)
def oreilles(P):
    """Masque des sommets du pavillon (sur la base)."""
    return (np.abs(P[:, 0]) > 7.0) & (P[:, 1] > -4.6) & (P[:, 1] < 4.5) & (P[:, 2] > 162.3) & (P[:, 2] < 170.2)
def trouver():
    """Indices des sommets-reperes sur H9_BASE (cote +X) ; ecrit reperes9.json."""
    o = bpy.data.objects['H9_BASE']; P = base(); N = normales(o); R = {}
    av = (N[:, 1] < 0.2) & (P[:, 1] < -11.5)
    for n, (x, z) in PICKS.items():
        d = np.hypot(P[:, 0] - x, P[:, 2] - z) + np.where(av, 0, 99); near = np.where(d < d.min() + 0.12)[0]
        R[n] = int(near[np.argmin(P[near, 1])])
    mid = np.abs(P[:, 0]) < 0.05
    c = np.where(mid & (P[:, 2] > 163.3) & (P[:, 2] < 166.5))[0]; R['nez_pointe'] = int(c[np.argmin(P[c, 1])])
    c = np.where(mid & (P[:, 1] < -9.2) & (P[:, 2] < 159.0))[0]; R['menton'] = int(c[np.argmin(P[c, 2])])
    c = np.where(mid & (P[:, 2] < 159.0) & (P[:, 2] > 155.5))[0]; R['pogonion'] = int(c[np.argmin(P[c, 1])])
    e = np.where(oreilles(P) & (P[:, 0] > 0))[0]
    R['oreille_ext'] = int(e[np.argmax(P[e, 0])]); R['oreille_haut'] = int(e[np.argmax(P[e, 2])]); R['oreille_bas'] = int(e[np.argmin(P[e, 2])])
    R['vertex'] = int(np.argmax(P[:, 2] - 3 * np.abs(P[:, 0])))
    json.dump(R, open(REP, 'w')); return {n: (i, P[i].round(2).tolist()) for n, i in R.items()}
def reperes(): return json.load(open(REP))
_E = {}
def aretes(o):
    if 'e' not in _E:
        E = np.empty(len(o.data.edges) * 2, 'i4'); o.data.edges.foreach_get('vertices', E); _E['e'] = E.reshape(-1, 2)
    return _E['e']
def demi_largeur(P, z, masque):
    """Demi-largeur (moyenne des deux cotes) de la coupe du maillage a la hauteur z, aretes dont les deux bouts sont dans masque."""
    E = aretes(bpy.data.objects['H9_BASE']); a, b = P[E[:, 0]], P[E[:, 1]]
    m = masque[E[:, 0]] & masque[E[:, 1]] & ((a[:, 2] - z) * (b[:, 2] - z) < 0)
    t = (z - a[m, 2]) / (b[m, 2] - a[m, 2]); x = a[m, 0] + t * (b[m, 0] - a[m, 0])
    return (x.max() - x.min()) / 2 if len(x) else 0.0
def visage(P0, n=''):
    """Sommets comptes dans la silhouette ; bas de machoire : avant du visage seulement (le cou, derriere, est plus large)."""
    m = ~oreilles(P0) & (P0[:, 1] < 6.0)
    return m & (P0[:, 1] < -5.0) & (P0[:, 2] > 154.0) if n in ('machoire_mi', 'machoire_bas') else m
def verticale(P):
    """Correspondance z cible (illustration) -> z source, par morceaux, sur les reperes medians."""
    R = reperes(); noms = ['menton', 'mentolabial', 'levre_bas', 'stomion', 'levre_haut', 'sous_nez', 'nez_pointe', 'nasion']
    zt = [px2cm(*ILLU[n])[1] for n in noms]; zs = [P[R[n], 2] for n in noms]
    zt = [zt[0] - 6.0] + zt + [zt[-1] + 6.0]; zs = [zs[0] - 6.0 * 1.08] + zs + [zs[-1] + 6.0 * 1.08]
    return np.array(zt), np.array(zs)
def paires(P0):
    """Reperes source (base) et cible (illustration), cm, (x, z)."""
    R = reperes(); A, B, N = [], [], []
    for n, (dx, py) in ILLU.items():
        if n.startswith('oreille'): continue
        s = P0[R[n]]; t = px2cm(dx, py)
        for sg in ((1, -1) if dx > 0 else (1,)): A.append((sg * abs(s[0]), s[2])); B.append((sg * t[0], t[1])); N.append(n)
    zt, zs = verticale(P0); vis = visage(P0)
    for n, (dx, py) in SILH.items():
        t = px2cm(dx, py); z0 = float(np.interp(t[1], zt, zs)); w = demi_largeur(P0, z0, visage(P0, n))
        for sg in (1, -1): A.append((sg * w, z0)); B.append((sg * t[0], t[1])); N.append(n)
    # crane : pas de repere sur l'illustration (cheveux) -> suit l'affinement du visage (similitude autour de la ligne des yeux)
    zy = float(np.interp(Z_YEUX, zt, zs)); kx = px2cm(*SILH['tempe'])[0] / demi_largeur(P0, zy, vis); kz = 0.93
    for z in (170.5, 172.5, 174.5, 176.5, 177.8):
        w = demi_largeur(P0, z, vis)
        for sg in (1, -1): A.append((sg * w, z)); B.append((sg * w * kx, Z_YEUX + (z - zy) * kz)); N.append('crane')
    zv = P0[R['vertex'], 2]; A.append((0, zv)); B.append((0, Z_YEUX + (zv - zy) * kz)); N.append('vertex')
    return np.array(A), np.array(B), N, (zy, kx, kz)
def tps(A, V, X, lam=1e-4):
    def U(r): return np.where(r > 1e-9, r * r * np.log(np.maximum(r, 1e-9)), 0.0)
    n = len(A); Kk = U(np.linalg.norm(A[:, None] - A[None], axis=2)) + lam * np.eye(n)
    Pm = np.hstack([np.ones((n, 1)), A]); M = np.zeros((n + 3, n + 3)); M[:n, :n] = Kk; M[:n, n:] = Pm; M[n:, :n] = Pm.T
    W = np.linalg.solve(M, np.vstack([V, np.zeros((3, V.shape[1]))]))
    return U(np.linalg.norm(X[:, None] - A[None], axis=2)) @ W[:n] + np.hstack([np.ones((len(X), 1)), X]) @ W[n:]
def sm(a, b, x): t = np.clip((x - a) / (b - a), 0, 1); return t * t * (3 - 2 * t)
def bosse(P, c, r):
    d = (P - np.array(c)) / np.array(r); return np.exp(-(d * d).sum(1))
def calage(P0):
    """Plaque mince 2D (x, z) base -> illustration, appliquee a toute la profondeur ; profondeur mise a l'echelle."""
    A, B, N, (zy, kx, kz) = paires(P0); D = tps(A, B - A, P0[:, [0, 2]]); Q = P0.copy(); Q[:, 0] += D[:, 0]; Q[:, 2] += D[:, 1]
    # derriere le visage (cou, nuque, crane arriere) : simple similitude, la plaque mince ne vaut que pour l'avant
    Sx = P0[:, 0] * kx; Sz = Z_YEUX + (P0[:, 2] - zy) * kz; w = sm(-2.0, -6.5, P0[:, 1]) * sm(150.0, 154.0, P0[:, 2])
    w = np.maximum(w, sm(166.0, 169.0, P0[:, 2])); Q[:, 0] = Sx + (Q[:, 0] - Sx) * w; Q[:, 2] = Sz + (Q[:, 2] - Sz) * w
    ky = 0.5 * (kx + kz); y0 = -1.0; Q[:, 1] = y0 + (Q[:, 1] - y0) * ky; return placer_oreilles(Q, P0)
def placer_oreilles(Q, P0, dz_max=1.2):
    """Pavillons : glisses vers le bas (lobe de l'illustration, borne a dz_max : le haut de l'oreille est cache par les cheveux
    sur le dessin) et cales en largeur, fondu doux sur 4 cm autour."""
    R = reperes(); e = oreilles(P0); Q = Q.copy()
    dz = max(px2cm(*ILLU['oreille_bas'])[1] - Q[R['oreille_bas'], 2], -dz_max); dx = px2cm(*ILLU['oreille_ext'])[0] - abs(Q[R['oreille_ext'], 0])
    for sg in (1, -1):
        ids = np.where(e & (sg * P0[:, 0] > 0))[0]; E0 = P0[ids]
        d = np.sqrt(((P0[:, None, :] - E0[None, ::4, :]) ** 2).sum(2)).min(1); w = sm(4.0, 0.0, d) ** 2 * (sg * P0[:, 0] > 0); w[ids] = 1
        Q[:, 2] += dz * w; ax = np.abs(Q[ids, 0]); xa = np.percentile(ax, 8); k = (px2cm(*ILLU['oreille_ext'])[0] - xa) / (ax.max() - xa)
        d = np.maximum(ax - xa, 0) * k; Q[ids, 0] = sg * np.where(ax > xa, xa + d, ax); Q[ids, 1] += 0.42 * d      # pavillon couche vers l'arriere
    return Q
def mesurer(P, P0=None, detail=False):
    """Ecarts de face en % de la hauteur de tete (19,5 cm) : reperes par sommet + demi-largeurs de silhouette aux hauteurs cibles."""
    R = reperes(); P0 = base() if P0 is None else P0; vis = visage(P0); out = {}
    for n, (dx, py) in ILLU.items():
        t = px2cm(dx, py); s = P[R[n]]; out[n] = float(np.hypot(abs(s[0]) - t[0], s[2] - t[1]) / H_TETE * 100)
    for n, (dx, py) in SILH.items():
        t = px2cm(dx, py); out[n] = float(abs(demi_largeur(P, t[1], visage(P0, n)) - t[0]) / H_TETE * 100)
    v = np.array(list(out.values())); r = dict(moy=round(float(v.mean()), 2), max=round(float(v.max()), 2), pire=max(out, key=out.get))
    if detail: r['d'] = {k: round(x, 2) for k, x in out.items()}
    return r
# ---------------------------------------------------------------- profil et plans du visage (deplacements en profondeur)
# avance par rapport au nasion (cm, + = vers l'avant), relevee sur le contour du profil droit sain (profils_px.json, 0,02125 cm/px)
PROFIL = {'pogonion': 0.77, 'mentolabial': 0.45, 'levre_bas': 0.80, 'stomion': 0.74, 'levre_haut': 1.08, 'sous_nez': 0.72,
          'nez_pointe': 2.15, 'nasion': 0.0}
LARGEUR = {'menton': 5.5, 'pogonion': 5.0, 'mentolabial': 4.2, 'levre_bas': 3.4, 'stomion': 3.4, 'levre_haut': 3.2, 'sous_nez': 2.4, 'nez_pointe': 1.3, 'nasion': 1.2}
def ecarts_profil(P):
    R = reperes(); y0 = P[R['nasion'], 1]; return {n: round(float((y0 - P[R[n], 1]) - t), 2) for n, t in PROFIL.items()}
def profil(Q, P0, gain=1.0):
    """Recale la ligne mediane (menton, levres, base du nez, pointe) en profondeur, fondu lateral propre a chaque hauteur."""
    R = reperes(); Q = Q.copy(); noms = list(PROFIL); y0 = Q[R['nasion'], 1]
    z = np.array([Q[R[n], 2] for n in noms]); d = np.array([(y0 - PROFIL[n]) - Q[R[n], 1] for n in noms]) * gain; l = np.array([LARGEUR[n] for n in noms])
    o = np.argsort(z); z, d, l = z[o], d[o], l[o]
    z = np.concatenate([[z[0] - 5.0, z[0] - 1.6], z, [z[-1] + 1.5]]); d = np.concatenate([[0, d[0]], d, [0]]); l = np.concatenate([[l[0], l[0]], l, [l[-1]]])
    dy = np.interp(Q[:, 2], z, d); lg = np.interp(Q[:, 2], z, l); av = sm(-3.0, -7.5, P0[:, 1]) * ~oreilles(P0)
    Q[:, 1] += dy * np.exp(-(Q[:, 0] / lg) ** 2) * av
    # dos du nez droit (legere bosse) : la ligne mediane entre nasion et pointe est ramenee sur la droite nasion -> pointe
    a, b = Q[R['nasion']], Q[R['nez_pointe']]; m = np.where((np.abs(P0[:, 0]) < 0.05) & (Q[:, 2] > b[2]) & (Q[:, 2] < a[2]) & (P0[:, 1] < -12.0))[0]
    if len(m) > 2:
        o = np.argsort(Q[m, 2]); zz = np.concatenate([[b[2]], Q[m[o], 2], [a[2]]]); t = (zz - b[2]) / (a[2] - b[2])
        cible = b[1] + (a[1] - b[1]) * t - 0.12 * np.sin(np.pi * t) ** 2; d2 = cible - np.concatenate([[b[1]], Q[m[o], 1], [a[1]]])
        Q[:, 1] += np.interp(Q[:, 2], zz, d2, left=0, right=0) * np.exp(-(Q[:, 0] / 0.9) ** 2) * av * gain
    return Q
def plans(Q, P0, k=1.0):
    """Plans anatomiques : positions dans le repere de l'illustration (demi-largeur px, y px) -> (x, z) cm ; deplacement surtout en y
    (ne touche pas le calage de face). Visage vers -Y : avancer = y negatif."""
    Q = Q.copy(); av = sm(-3.0, -6.5, P0[:, 1]) * ~oreilles(P0); X, Z = np.abs(Q[:, 0]), Q[:, 2]
    def g(dx, py, rx, rz): cx, cz = px2cm(dx, py); return np.exp(-((X - cx) / (rx * S)) ** 2 - ((Z - cz) / (rz * S)) ** 2) * av
    Q[:, 1] -= k * 0.45 * g(120, 540, 85, 22)            # arcade sourciliere en surplomb
    Q[:, 1] -= k * 0.30 * g(0, 545, 40, 26)              # glabelle
    Q[:, 1] -= k * 0.45 * g(205, 560, 45, 45)            # plan frontal large : la queue du sourcil reste de face
    Q[:, 1] += k * 0.30 * g(120, 562, 60, 9)             # sillon palpebral superieur (pli) sous l'arcade
    Q[:, 1] += k * 0.22 * g(125, 618, 60, 16)            # creux sous l'oeil (cerne)
    Q[:, 1] -= k * 0.35 * g(175, 668, 50, 22)            # os de la pommette
    Q[:, 1] += k * 0.38 * g(160, 780, 55, 70)            # joue creuse
    Q[:, 1] += k * 0.25 * g(92, 826, 16, 14)             # commissures rentrees
    Q[:, 1] += k * 0.18 * g(0, 766, 14, 14)              # philtrum
    Q[:, 1] += k * 0.30 * g(48, 640, 16, 55)             # flancs du nez : pont fin
    return Q
def cou(Q, P0):
    """Largeur du cou calee sur l'illustration par tranche de z (demi-largeurs relevees : y px 1000, 1060, 1120, 1180, 1240, 1290)."""
    C = [(1000, 203), (1060, 204), (1120, 212), (1180, 232), (1240, 262), (1290, 300)]; Q = Q.copy()
    zt = np.array([px2cm(0, y)[1] for y, _ in C])[::-1]; wt = np.array([w * S for _, w in C])[::-1]
    arr = (P0[:, 1] > -7.0)[..., None]; E = aretes(None) if 'e' in _E else aretes(bpy.data.objects['H9_BASE'])
    zc = np.arange(zt[0], zt[-1] + 0.01, 0.5); m = (P0[:, 1] > -7.0)
    wc = np.array([demi_largeur(Q, z, m) for z in zc]); k = np.interp(Q[:, 2], zt, wt) / np.maximum(np.interp(Q[:, 2], zc, wc), 1e-3)
    f = sm(zt[-1] + 1.2, zt[-1] - 0.5, Q[:, 2]) * sm(-10.0, -6.5, P0[:, 1]) * sm(zt[0] - 2.0, zt[0], Q[:, 2])
    Q[:, 0] *= 1 + (k - 1) * f; return Q
OEIL = dict(x=3.58, z=167.55, rx=1.75, ry=1.35, rz=1.35, marge=0.10)
_I = {}
def interieur(P0):
    """Sommets interieurs (sur la base) : orbite derriere les paupieres (remplissage depuis le fond de l'orbite, arrete par le bord
    des paupieres), sac de la bouche. Supprimes du bas-poly."""
    if 'r' in _I: return _I['r']
    N = normales(bpy.data.objects['H9_BASE']); ax = np.abs(P0[:, 0]); E = aretes(bpy.data.objects['H9_BASE'])
    thr = np.interp(ax, [1.5, 1.7, 3.1, 4.5, 5.0], [-12.2, -12.3, -12.7, -11.9, -11.6])
    zone = (ax > 1.2) & (ax < 5.6) & (P0[:, 2] > 166.0) & (P0[:, 2] < 169.3) & (P0[:, 1] < -8)
    ok = zone & (P0[:, 1] > thr + 0.1); io = ok & (P0[:, 1] > -10.6)
    for _ in range(60):
        n = io.copy(); n[E[:, 0]] |= io[E[:, 1]]; n[E[:, 1]] |= io[E[:, 0]]; n &= ok
        if n.sum() == io.sum(): break
        io = n
    mz = (ax < 2.5) & (P0[:, 2] > 159.3) & (P0[:, 2] < 163.0) & (P0[:, 1] < -5)
    _I['r'] = (io, mz & ((N[:, 1] > 0.3) | (P0[:, 1] > -11.0))); return _I['r']
def centre_oeil(Q):
    R = reperes(); return OEIL['x'], Q[R['paup_haut'], 1] + OEIL['marge'] + OEIL['ry'], OEIL['z']
def paupieres(Q, P0):
    """Les paupieres epousent le globe (ellipsoide) : la peau de la zone de l'oeil ne passe jamais derriere sa surface."""
    Q = Q.copy(); io, _ = interieur(P0); cx, cy, cz = centre_oeil(Q); ax = np.abs(Q[:, 0])
    q = 1 - ((ax - cx) / OEIL['rx']) ** 2 - ((Q[:, 2] - cz) / OEIL['rz']) ** 2; ys = cy - OEIL['ry'] * np.sqrt(np.maximum(q, 0)) - 0.05
    m = (q > 0) & ~io & (P0[:, 1] < -9.0) & (Q[:, 1] > ys); Q[m, 1] = ys[m]; return Q
# bords des paupieres du dessin : (demi-largeur px, y px), du coin externe au coin interne
PAUP_H = [(187, 577), (163, 568), (133, 565), (103, 568), (83, 578), (72, 591)]
PAUP_B = [(187, 577), (163, 588), (133, 595), (103, 597), (83, 596), (72, 591)]
def caler_paupieres(Q, P0):
    """Le bord libre des paupieres (sommets voisins de l'orbite supprimee) est pose sur les courbes du dessin, fondu sur 0,7 cm."""
    io, _ = interieur(P0); E = aretes(bpy.data.objects['H9_BASE']); R = reperes(); Q = Q.copy()
    bord = np.zeros(len(P0), bool); bord[E[:, 0]] |= io[E[:, 1]]; bord[E[:, 1]] |= io[E[:, 0]]; bord &= ~io
    zc = 0.5 * (P0[R['oeil_int'], 2] + P0[R['oeil_ext'], 2]); haut = P0[:, 2] > zc + 0.02 * 0
    ids = np.where(bord)[0]; ax = np.abs(Q[ids, 0])
    def courbe(C): xs = np.array([c[0] * S for c in C])[::-1]; zs = np.array([px2cm(*c)[1] for c in C])[::-1]; return np.interp(ax, xs, zs)
    zt = np.where(haut[ids], courbe(PAUP_H), courbe(PAUP_B)); dz = zt - Q[ids, 2]
    zone = np.where((np.abs(P0[:, 0]) > 0.8) & (np.abs(P0[:, 0]) < 6.5) & (P0[:, 2] > 165.0) & (P0[:, 2] < 170.5) & (P0[:, 1] < -9.0) & ~io)[0]
    D = np.sqrt(((Q[zone][:, None, :] - Q[ids][None]) ** 2).sum(2)); W = np.exp(-(D / 0.35) ** 2)
    d = (W * dz[None]).sum(1) / np.maximum(W.sum(1), 1e-9) * np.exp(-(D.min(1) / 0.7) ** 2); Q[zone, 2] += d
    Q[ids, 2] = zt; return Q
def dessous_menton(Q, P0, k=1.0):
    """Dessous du menton tendu (pas de pli mou) : le plancher de la bouche remonte entre le menton et le cou."""
    Q = Q.copy(); R = reperes(); m = Q[R['menton']]
    w = np.exp(-((np.abs(Q[:, 0])) / 4.2) ** 2 - ((Q[:, 1] - (m[1] + 3.2)) / 2.6) ** 2 - ((Q[:, 2] - (m[2] - 0.9)) / 1.4) ** 2)
    Q[:, 2] += k * 0.75 * w; return Q
def former(k_plans=1.0, k_profil=1.0, nom='H9'):
    P0 = base(); Q = calage(P0); Q = profil(Q, P0, k_profil); Q = plans(Q, P0, k_plans); Q = dessous_menton(Q, P0); Q = caler_paupieres(Q, P0); Q = paupieres(Q, P0)
    o = bpy.data.objects[nom]; K.set_co(o, Q / 100)
    for p in o.data.polygons: p.use_smooth = True
    return dict(face=mesurer(Q, P0), profil=ecarts_profil(Q))
def superposition(nom, out, lisse=False):
    o = bpy.data.objects[nom]
    for p in o.data.polygons: p.use_smooth = lisse
    c = ((599.5 - MID) * S / 100, 0, (Z_YEUX - (656 - PY_YEUX) * S) / 100); K.only(nom)
    K.render(K.R9 + '\\_sup.png', K.cam('C_illu', 'face', c, 1312 * S / 100), (1199, 1312))
    m = K.img(K.R9 + '\\_sup.png')[..., :3]; r = K.img(K.REFS + '\\tete_face_illustration.png')[..., :3]; K.save(r * 0.55 + m * 0.45, out)
    for p in o.data.polygons: p.use_smooth = True
    return out
