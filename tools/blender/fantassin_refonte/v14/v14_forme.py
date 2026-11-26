"""Tete v14 : la tete v12 (H9_LO, oreilles, globes) recalee sur les 3 vues de la tete chauve. Tout est mesure en orthographique.
1. hauteurs (reperes de la ligne mediane), 2. traits de face (yeux, ailes du nez, commissures), 3. largeur par hauteur sur la silhouette
de face, 4. profondeur par hauteur sur les contours avant / arriere des deux profils (moyenne), detail du nez et des levres limite a
la ligne mediane, 5. oreilles posees sur leurs boites de reference, globes deplaces avec les paupieres. Source jamais modifiee."""
import bpy, json, numpy as np
import v14pc as K, v14_refs as R
SRC = dict(T13='H9_LO', OREILLE13_L='OREILLE10_L', OREILLE13_R='OREILLE10_R', OEIL13_L='OEIL9_L', OEIL13_R='OEIL9_R')
def sm(a, b, x): t = np.clip((np.asarray(x, 'f8') - a) / (b - a), 0, 1); return t * t * (3 - 2 * t)
def gauss(v, s):
    n = int(3 * s) + 1; k = np.exp(-0.5 * (np.arange(-n, n + 1) / s) ** 2); k /= k.sum(); return np.convolve(np.pad(v, n, mode='edge'), k, mode='valid')
def copies():
    for n, s in SRC.items():
        if n in bpy.data.objects: bpy.data.objects.remove(bpy.data.objects[n])
        o = bpy.data.objects[s].copy(); o.data = bpy.data.objects[s].data.copy(); o.name = n; bpy.context.scene.collection.objects.link(o)
        o.hide_render = False; o.hide_viewport = False
def reperes():
    """Indices des reperes sur H9_LO (sommet le plus proche du repere de la cage H9), cote +x ; miroir pour l'autre cote."""
    Rp = json.load(open(K.D9 + '\\reperes9.json')); H = K.co(bpy.data.objects['H9']) * 100; L = K.co(bpy.data.objects['H9_LO']) * 100; out = {}
    for k, i in Rp.items():
        p = H[i]; j = int(np.argmin(((L - p) ** 2).sum(1))); q = p * np.array([-1, 1, 1]); jm = int(np.argmin(((L - q) ** 2).sum(1))); out[k] = (j, jm)
    return out
ZG = np.arange(148.4, R.ZV + 0.001, 0.1)
ZBAS = 151.0                                  # en dessous (base du cou, epaules) : pas de recalage, pas de mesure
def bas(z): return sm(ZBAS - 1.2, ZBAS + 0.8, z)
_E = {}
def aretes():
    if 'e' not in _E:
        me = bpy.data.objects['H9_LO'].data; e = np.empty(len(me.edges) * 2, 'i4'); me.edges.foreach_get('vertices', e); _E['e'] = e.reshape(-1, 2)
    return _E['e']
def contours(P):
    """Demi-largeur, contour avant et arriere du maillage par hauteur : intersections exactes des aretes avec le plan z."""
    E = aretes(); za = P[E[:, 0], 2]; zb = P[E[:, 1], 2]; lo = np.minimum(za, zb); hi = np.maximum(za, zb)
    hw = np.full(len(ZG), np.nan); yf = hw.copy(); yb = hw.copy()
    for i, zz in enumerate(ZG):
        m = (lo <= zz) & (hi > zz)
        if m.sum() < 3: continue
        t = ((zz - za[m]) / (zb[m] - za[m]))[:, None]; q = P[E[m, 0]] * (1 - t) + P[E[m, 1]] * t
        hw[i] = np.abs(q[:, 0]).max(); yf[i] = q[:, 1].min(); yb[i] = q[:, 1].max()
    return hw, yf, yb
def fill(v):
    ok = ~np.isnan(v); return np.interp(np.arange(len(v)), np.nonzero(ok)[0], v[ok])
MEDIANE = ('vertex', 'nez_pointe', 'sous_nez', 'levre_haut', 'stomion', 'levre_bas', 'mentolabial', 'menton')
TRAITS = ('oeil_int', 'oeil_ext', 'paup_haut', 'paup_bas', 'aile_nez', 'commissure')
ANCRES = ('nez_pointe', 'stomion', 'menton')
TH = np.radians(np.arange(-40.0, 221.0, 2.0))
CF = (0.0, 167.0)                             # centre du crane vu de face (x, z)
CP = (-3.5, 166.5)                            # centre du crane vu de profil (y, z)
# bord de la machoire vu de face (silhouette interieure : le cou est aussi large que la machoire), lu sur l'agrandissement : (ecart a l'axe px, y px)
MACH = [(0, 496), (32, 485), (57, 468), (87, 450), (120, 423), (129, 400), (134, 380), (142, 300), (144, 262)]
def mach_cible(z):
    zz = np.array([float(R.z_de('face', y)) for _, y in MACH]); hh = np.array([d * R.ech('face') for d, _ in MACH]); return np.interp(z, zz, hh)
def zligne(y): return R.ZM + (y + 12.3) * 0.365              # bord inferieur de la mandibule vu de profil (menton -> gonion)
def w_mach(Q): return sm(-3.0, -4.6, Q[:, 1]) * sm(-0.6, 0.1, Q[:, 2] - zligne(Q[:, 1])) * sm(164.2, 162.0, Q[:, 2])
def mach_modele(D):
    w = w_mach(D) > 0.6; out = np.full(len(ZG), np.nan)
    for i, zz in enumerate(ZG):
        m = w & (np.abs(D[:, 2] - zz) < 0.12)
        if m.sum() > 2: out[i] = np.abs(D[m, 0]).max()
    return out
def lisser(P, n=30, lam=0.5, poids=None):
    """Lissage laplacien des joues et de la machoire (la v12 y avait une marche horizontale a hauteur de bouche)."""
    E = aretes(); w = poids if poids is not None else sm(2.0, 3.4, np.abs(P[:, 0])) * sm(155.8, 157.2, P[:, 2]) * sm(166.0, 164.0, P[:, 2]) * sm(-2.5, -4.5, P[:, 1])
    cnt = np.zeros(len(P)); np.add.at(cnt, E[:, 0], 1); np.add.at(cnt, E[:, 1], 1); P = P.copy()
    for _ in range(n):
        sv = np.zeros_like(P); np.add.at(sv, E[:, 0], P[E[:, 1]]); np.add.at(sv, E[:, 1], P[E[:, 0]]); P += (sv / np.maximum(cnt, 1)[:, None] - P) * (lam * w)[:, None]
    return P
def dense(P):
    E = aretes(); return np.vstack([P] + [P[E[:, 0]] * (1 - t) + P[E[:, 1]] * t for t in (0.25, 0.5, 0.75)])
def rayon_modele(Q2, c):
    d = Q2 - np.array(c); r = np.hypot(d[:, 0], d[:, 1]); t = np.arctan2(d[:, 1], d[:, 0]); out = np.full(len(TH), np.nan)
    for i, th in enumerate(TH):
        m = np.abs(np.angle(np.exp(1j * (t - th)))) < np.radians(2.5)
        if m.any(): out[i] = r[m].max()
    return out
def rayon_ref(v, c):
    """Rayon de la silhouette de reference depuis le centre c, par angle (0 = +x ou +y, 90 = haut)."""
    a, m = R.image(); out = np.full(len(TH), np.nan); rr = np.arange(0.5, 16.0, 0.02)
    for i, th in enumerate(TH):
        u = c[0] + rr * np.cos(th); z = c[1] + rr * np.sin(th)
        px = R.px_de_x(u) if v == 'face' else R.px_de_y(v, u); py = R.py_de(v, z)
        ok = (py >= 0) & (py < m.shape[0] - 1); ins = np.zeros(len(rr), bool); ins[ok] = m[py[ok].astype(int), np.clip(px[ok].astype(int), 0, m.shape[1] - 1)]
        k = np.nonzero(ins)[0]; out[i] = rr[k[-1]] + 0.02 if len(k) else np.nan          # dernier point dans la tete : les trous du masque ne comptent pas
    return out
def fen(th, a0, a1, b1, b0): d = np.degrees(th); return sm(a0, a1, d) * sm(b0, b1, d)
def recaler(passes=6, log=True):
    copies(); I = reperes(); o = bpy.data.objects['T13']; P = K.co(o) * 100
    oeil = {n: np.array(bpy.data.objects[n].location) * 100 for n in ('OEIL13_L', 'OEIL13_R')}
    def partout(f):
        nonlocal P
        P = f(P)
        for n in oeil: oeil[n] = f(oeil[n][None])[0]
    # ---- 1. hauteurs : ligne des yeux + reperes medians
    zy = 0.5 * (P[I['oeil_int'][0], 2] + P[I['oeil_ext'][0], 2]); ty = 0.5 * (R.z_cible('oeil_int') + R.z_cible('oeil_ext'))
    kn = [(P[I[k][0], 2], R.z_cible(k)) for k in MEDIANE] + [(zy, ty), (P[I['pogonion'][0], 2], R.z_cible('pogonion')), (148.0, 148.0), (153.0, 153.0), (178.5, 178.5)]
    kn.sort(); km = np.array([a for a, _ in kn]); kt = np.array([b for _, b in kn]); zf = np.arange(147.0, 179.0, 0.02); mp = gauss(np.interp(zf, km, kt) - zf, 12)
    partout(lambda Q: np.column_stack([Q[:, 0], Q[:, 1], Q[:, 2] + np.interp(Q[:, 2], zf, mp)]))
    P = lisser(P)
    rtf = rayon_ref('face', CF)
    rtf_m = np.interp(np.pi - TH, TH, rtf); rtf = 0.5 * (rtf + rtf_m)                        # moyenne des deux cotes
    rtp = 0.5 * (rayon_ref('droit', CP) + rayon_ref('gauche', CP))
    for it in range(passes):
        # ---- A. crane vu de face : echelle radiale (x, z) au-dessus des oreilles
        D = dense(P); k = rtf / rayon_modele(D[:, [0, 2]], CF); k = np.clip(gauss(fill(k), 3), 0.8, 1.3)
        def crane_f(Q):
            th = np.arctan2(Q[:, 2] - CF[1], Q[:, 0] - CF[0]); w = fen(th, 12, 32, 148, 168); s = 1 + (np.interp(th, TH, k) - 1) * w
            return np.column_stack([CF[0] + (Q[:, 0] - CF[0]) * s, Q[:, 1], CF[1] + (Q[:, 2] - CF[1]) * s])
        partout(crane_f)
        # ---- B. crane vu de profil : echelle radiale (y, z), de la nuque haute au front
        D = dense(P); k2 = rtp / rayon_modele(D[:, [1, 2]], CP); k2 = np.clip(gauss(fill(k2), 3), 0.8, 1.3)
        def crane_p(Q):
            th = np.arctan2(Q[:, 2] - CP[1], Q[:, 1] - CP[0]); th = np.where(th < -np.pi / 2, th + 2 * np.pi, th); w = fen(th, -30, -12, 140, 158); s = 1 + (np.interp(th, TH, k2) - 1) * w
            return np.column_stack([Q[:, 0], CP[0] + (Q[:, 1] - CP[0]) * s, CP[1] + (Q[:, 2] - CP[1]) * s])
        partout(crane_p)
        # ---- C. largeur par hauteur sous le crane : visage (jusqu'au menton) et cou separes
        hw, yf, yb = contours(P); tg = R.cible_face(ZG); r = tg / hw
        rh = r.copy(); rh[ZG < R.ZM + 0.8] = np.nan; rh = np.clip(gauss(fill(rh), 5), 0.75, 1.4)
        rn = r.copy(); rn[ZG > R.ZM - 0.4] = np.nan; rn = np.clip(gauss(fill(rn), 5), 0.75, 1.4); rn = 1 + (rn - 1) * bas(ZG)
        def largeur(Q):
            th = np.arctan2(Q[:, 2] - CF[1], np.abs(Q[:, 0])); w = 1 - fen(th, 12, 32, 148, 168); wn = sm(R.ZM + 0.3, R.ZM - 0.3, Q[:, 2])
            s = np.interp(Q[:, 2], ZG, rh) * (1 - wn) + np.interp(Q[:, 2], ZG, rn) * wn; return np.column_stack([Q[:, 0] * (1 + (s - 1) * w), Q[:, 1], Q[:, 2]])
        partout(largeur)
        # ---- C2. machoire et joue devant l'oreille : leur propre largeur (bord de mandibule lu sur la vue de face)
        hj = mach_modele(dense(P)); rj = mach_cible(ZG) / hj; rj[ZG < R.ZM + 0.5] = np.nan; rj[ZG > 164.5] = np.nan; rj = np.clip(gauss(fill(rj), 4), 0.6, 1.3)
        partout(lambda Q: np.column_stack([Q[:, 0] * (1 + (np.interp(Q[:, 2], ZG, rj) - 1) * w_mach(Q)), Q[:, 1], Q[:, 2]]))
        # ---- D. traits de face : fonctions radiales gaussiennes regularisees sur les ecarts residuels (x, z), avant du visage seulement
        src = []; dsp = []
        for kk in TRAITS:
            for sg, j in ((1, I[kk][0]), (-1, I[kk][1])):
                src.append(P[j, [0, 2]]); dsp.append([sg * R.x_cible(kk) - P[j, 0], R.z_cible(kk) - P[j, 2]])
        for kk in ANCRES: src.append(P[I[kk][0], [0, 2]]); dsp.append([0.0, R.z_cible(kk) - P[I[kk][0], 2]])
        src = np.array(src); dsp = np.array(dsp); sg2 = 2 * 1.3 ** 2
        A = np.exp(-((src[:, None] - src[None]) ** 2).sum(2) / sg2) + 0.08 * np.eye(len(src)); C = np.linalg.solve(A, dsp)
        def traits(Q):
            w = np.exp(-((Q[:, None, [0, 2]] - src[None]) ** 2).sum(2) / sg2) @ C; f = sm(-6.0, -9.5, Q[:, 1])
            return np.column_stack([Q[:, 0] + w[:, 0] * f, Q[:, 1], Q[:, 2] + w[:, 1] * f])
        partout(traits)
        # ---- E. profondeur par hauteur sous le crane : contours avant / arriere, moyenne des deux profils ; detail du nez et des levres sur la ligne mediane
        hw, yf, yb = contours(P); fd, bd = R.cible_profil('droit', ZG); fg, bg = R.cible_profil('gauche', ZG); ft = 0.5 * (fd + fg); bt = 0.5 * (bd + bg)
        dF = ft - yf; dF[(ZG < R.ZM + 0.35) & (ZG > R.ZM - 0.6)] = np.nan; dF = np.clip(fill(dF), -1.5, 1.5); dB = np.clip(fill(bt - yb), -1.5, 1.5)
        dF = gauss(dF, 1.2) * bas(ZG); dB = gauss(dB, 6) * bas(ZG); G = gauss(dF, 12); Dd = dF - G; yfm = fill(yf); ybm = fill(yb)
        def prof(Q):
            z = Q[:, 2]; a = np.clip((np.interp(z, ZG, ybm) - Q[:, 1]) / np.maximum(np.interp(z, ZG, ybm) - np.interp(z, ZG, yfm), 1e-3), 0, 1)
            th = np.arctan2(z - CP[1], Q[:, 1] - CP[0]); th = np.where(th < -np.pi / 2, th + 2 * np.pi, th); w = 1 - fen(th, -30, -12, 140, 158)
            wm = np.exp(-(Q[:, 0] / 2.0) ** 2) * sm(0.55, 0.85, a)
            return np.column_stack([Q[:, 0], Q[:, 1] + w * (a * (np.interp(z, ZG, G) + np.interp(z, ZG, Dd) * wm) + (1 - a) * np.interp(z, ZG, dB)), z])
        partout(prof)
    P = lisser(P, 4, 0.4)
    K.set_co(o, P / 100)
    for n in oeil: bpy.data.objects[n].location = (oeil[n] / 100).tolist()
    oreilles(P); o.data.update(); return mesurer() if log else None
# ---- oreilles : boite de reference (profil : y, z ; face : x du bord externe), attache = surface de la tete
OR = dict(y=(-3.55, -0.05), z=None, xe=None)
def oreilles(P, ecart=1.0):
    zt = R.ZV - 0.5 * (R.frac_f('oreille_haut') + R.frac_p('oreille_haut')) * R.HT; zb = R.ZV - 0.5 * (R.frac_f('oreille_bas') + R.frac_p('oreille_bas')) * R.HT
    ya = float(R.y_de('droit', R.REP_P['oreille_av'][0])); yr = float(R.y_de('droit', R.REP_P['oreille_ar'][0])); xe = R.x_cible('oreille_ext')
    for n, sg in (('OREILLE13_L', 1), ('OREILLE13_R', -1)):
        Q = K.co(bpy.data.objects[SRC[n]]) * 100; lo, hi = Q.min(0), Q.max(0); u = (Q[:, 1] - lo[1]) / (hi[1] - lo[1]); v = (Q[:, 2] - lo[2]) / (hi[2] - lo[2])
        ax = np.abs(Q[:, 0]); xi, xo = ax.min(), ax.max(); t = (ax - xi) / (xo - xi)
        y = ya + u * (yr - ya); z = zb + v * (zt - zb)
        # attache : surface de la tete a cet endroit (demi-largeur locale des sommets voisins de la tete)
        d = (P[:, 1][None] - y[:, None]) ** 2 + (P[:, 2][None] - z[:, None]) ** 2 + 1e3 * (np.sign(P[:, 0])[None] != sg)
        xs = np.abs(P[np.argmin(d, 1), 0]) - 0.12
        # pavillon decolle vers l'arriere et le haut, lobe pres de la tete (vue de face de la reference)
        cible = xs + (xe - xs.mean() + 0.0) * (0.30 + 0.70 * sm(0.0, 0.7, u)) * sm(-0.2, 0.45, v) * (1 - 0.5 * sm(0.70, 1.0, v)) * ecart
        x = xs + t * np.maximum(cible - xs, 0.3)
        K.set_co(bpy.data.objects[n], np.column_stack([sg * x, y, z]) / 100)
def mesurer():
    """Ecarts en % de la hauteur de tete (20,13 cm) : silhouette de face, contours des deux profils, reperes."""
    R.ORTHO = True
    try: return _mesurer()
    finally: R.ORTHO = False
def _mesurer():
    P = K.co(bpy.data.objects['T13']) * 100; I = reperes(); hw, yf, yb = contours(P); H = R.HT; out = {}
    tg = R.cible_face(ZG); e = np.abs(hw - tg)[(ZG < R.ZV - 0.3) & (ZG > ZBAS)]; e = e[~np.isnan(e)]; out['silhouette_face'] = (round(e.mean() / H * 100, 2), round(e.max() / H * 100, 2))
    for v in ('droit', 'gauche'):
        f, b = R.cible_profil(v, ZG); m = (ZG < R.ZV - 0.3) & (ZG > ZBAS) & (np.abs(ZG - R.ZM + 0.1) > 0.6)
        for nom, a, c in (('avant', yf, f), ('arriere', yb, b)):
            e = np.abs(a - c)[m]; e = e[~np.isnan(e)]; out['profil_%s_%s' % (v, nom)] = (round(e.mean() / H * 100, 2), round(np.percentile(e, 95) / H * 100, 2), round(e.max() / H * 100, 2))
    D = dense(P)
    for nom, v, c, cols, lim in (('crane_face', 'face', CF, [0, 2], (30, 150)), ('crane_droit', 'droit', CP, [1, 2], (-15, 142)), ('crane_gauche', 'gauche', CP, [1, 2], (-15, 142))):
        e = np.abs(rayon_ref(v, c) - rayon_modele(D[:, cols], c)); e = e[(np.degrees(TH) > lim[0]) & (np.degrees(TH) < lim[1])]; e = e[~np.isnan(e)]; out[nom] = (round(e.mean() / H * 100, 2), round(e.max() / H * 100, 2))
    e = np.abs(mach_modele(D) - mach_cible(ZG))[(ZG > R.ZM + 0.5) & (ZG < 162.0)]; e = e[~np.isnan(e)]; out['machoire_face'] = (round(e.mean() / H * 100, 2), round(e.max() / H * 100, 2))
    rep = {}
    for k in TRAITS + MEDIANE:
        p = P[I[k][0]]; rep[k] = (round(abs(abs(p[0]) - R.x_cible(k)) / H * 100, 2) if k in R.REP_F else None, round(abs(p[2] - R.z_cible(k)) / H * 100, 2))
        if k in R.REP_F: rep[k] += ('zF %.2f' % (abs(p[2] - (R.ZV - R.frac_f(k) * H)) / H * 100),)
        if k in R.REP_P: rep[k] += ('zP %.2f' % (abs(p[2] - (R.ZV - R.frac_p(k) * H)) / H * 100), 'yP %.2f' % (abs(p[1] - R.y_cible(k)) / H * 100))
    out['reperes'] = rep
    for n in ('OREILLE13_L',):
        Q = K.co(bpy.data.objects[n]) * 100; out['oreille'] = dict(x=(round(Q[:, 0].min(), 2), round(Q[:, 0].max(), 2)), y=(round(Q[:, 1].min(), 2), round(Q[:, 1].max(), 2)), z=(round(Q[:, 2].min(), 2), round(Q[:, 2].max(), 2)))
    return out
def avant():
    """Memes mesures sur la v12 non recalee (pour dire d'ou l'on part)."""
    copies(); return mesurer()
def superposition(out, noms=('T13', 'OREILLE13_L', 'OREILLE13_R', 'OEIL13_L', 'OEIL13_R')):
    T = []
    for v in ('face', 'droit', 'gauche'):
        m = K.img(R.rendu(v, noms, K.R9 + '\\_s_%s.png' % v))[..., :3]; r = R.decoupe(v); T.append(np.hstack([r, 0.5 * r + 0.5 * m, m]))
    K.save(np.vstack(T), out, quality=85); return out
