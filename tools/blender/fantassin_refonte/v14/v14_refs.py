"""Tete v14 : references du 2026-11-26 (tete chauve en 3 vues) lues en orthographique. Chaque vue a sa propre echelle, normalisee sur
sommet du crane -> menton (20,13 cm sur le modele, conserves). Pixels = image d'origine 2172 x 724."""
import bpy, numpy as np
import v14pc as K
REF = K.D9 + r'\refs\tete_chauve_3vues.png'
REFH = K.D9 + r'\refs\cheveux_4vues.png'
ZV, ZM, YN = 176.97, 156.84, -13.03          # sommet, menton, profondeur du nasion du modele (cm) : conserves
HT = ZV - ZM
MID = 387.0
VUE = dict(face=dict(x0=188, x1=585, yv=27, ym=496), droit=dict(x0=824, x1=1287, yv=22, ym=487, xn=1242, sg=-1),
           gauche=dict(x0=1554, x1=2024, yv=21, ym=487, xn=1600, sg=1))
def ech(v): d = VUE[v]; return HT / (d['ym'] - d['yv'])
ORTHO = False          # True : lecture orthographique pure (mesures). False : hauteurs recalees par vue sur les reperes (calage, projection)
def z_o(v, py): return ZV - (np.asarray(py, 'f8') - VUE[v]['yv']) * ech(v)
def py_o(v, z): return VUE[v]['yv'] + (ZV - np.asarray(z, 'f8')) / ech(v)
_N = {}
def noeuds(v):
    """(z du modele, y px de la vue) aux reperes : les vues ne s'accordent pas en hauteur (jusqu'a 2,5 % au milieu du visage) ; la
    geometrie est a la moyenne, et chaque vue est lue / projetee a travers ses propres reperes pour que ses traits tombent sur ceux du modele."""
    if v not in _N:
        d = VUE[v]
        if v == 'face': kn = [(z_cible(k), REP_F[k][1]) for k in ('oeil_int', 'oeil_ext', 'paup_haut', 'paup_bas', 'nez_pointe', 'aile_nez', 'sous_nez', 'levre_haut', 'stomion', 'levre_bas', 'mentolabial')]
        else: kn = [(z_cible(k), REP_P[k][1] + d['yv'] - 22) for k in ('nez_pointe', 'sous_nez', 'levre_haut', 'stomion', 'levre_bas', 'mentolabial', 'pogonion')] + [(0.5 * (z_cible('oeil_int') + z_cible('oeil_ext')), 262 + d['yv'] - 22)]
        kn += [(ZV, d['yv']), (ZM, d['ym']), (ZV + 5, d['yv'] - 5 / ech(v)), (ZM - 12, d['ym'] + 12 / ech(v))]; kn.sort()
        _N[v] = (np.array([a for a, _ in kn]), np.array([b for _, b in kn], 'f8'))
    return _N[v]
def z_de(v, py):
    if ORTHO: return z_o(v, py)
    z, p = noeuds(v); return np.interp(np.asarray(py, 'f8'), p[::-1], z[::-1])
def py_de(v, z):
    if ORTHO: return py_o(v, z)
    zz, p = noeuds(v); return np.interp(np.asarray(z, 'f8'), zz, p)
def x_de(px): return (np.asarray(px, 'f8') - MID) * ech('face')
def px_de_x(x): return MID + np.asarray(x, 'f8') / ech('face')
def y_de(v, px): d = VUE[v]; return YN + d['sg'] * (np.asarray(px, 'f8') - d['xn']) * ech(v)
def px_de_y(v, y): d = VUE[v]; return d['xn'] + d['sg'] * (np.asarray(y, 'f8') - YN) / ech(v)
_C = {}
def image():
    if 'a' not in _C:
        a = K.img(REF)[..., :3]; bg = np.median(a[:30].reshape(-1, 3), 0); m = np.abs(a - bg).sum(2) > 0.10
        p = np.pad(m, 1); e = p[1:-1, 1:-1] & p[:-2, 1:-1] & p[2:, 1:-1] & p[1:-1, :-2] & p[1:-1, 2:]          # erosion
        p = np.pad(e, 1); m = p[1:-1, 1:-1] | p[:-2, 1:-1] | p[2:, 1:-1] | p[1:-1, :-2] | p[1:-1, 2:]          # dilatation
        _C['a'] = a; _C['m'] = m; _C['bg'] = bg
    return _C['a'], _C['m']
def bords(v):
    """Par ligne de l'image : premiere et derniere colonne de la tete dans la vue (nan si vide)."""
    a, m = image(); d = VUE[v]; sub = m[:, d['x0'] - 4:d['x1'] + 5]; h = sub.shape[0]
    has = sub.any(1); lo = np.where(has, sub.argmax(1), np.nan) + d['x0'] - 4; hi = np.where(has, sub.shape[1] - 1 - sub[:, ::-1].argmax(1), np.nan) + d['x0'] - 4
    return lo, hi
OREILLE_PY = (246, 386)                       # lignes de la vue de face ou la silhouette est l'oreille, pas le crane
def cible_face(zg):
    """Demi-largeur cible (cm) par hauteur z (moyenne des deux cotes) ; nan dans les lignes des oreilles."""
    lo, hi = bords('face'); py = np.arange(len(lo)); z = z_de('face', py); hw = ((MID - lo) + (hi - MID)) * 0.5 * ech('face')
    ok = ~np.isnan(hw) & ((py < OREILLE_PY[0]) | (py > OREILLE_PY[1]))
    out = np.interp(zg, z[ok][::-1], hw[ok][::-1], left=np.nan, right=np.nan)
    zo = (zg < z_de('face', OREILLE_PY[0])) & (zg > z_de('face', OREILLE_PY[1])); out[zo] = np.nan; return out
def cible_profil(v, zg):
    """Contour avant et arriere (y cm) par hauteur z, pour un profil."""
    lo, hi = bords(v); py = np.arange(len(lo)); z = z_de(v, py); ok = ~np.isnan(lo)
    a, b = (hi, lo) if v == 'droit' else (lo, hi)
    f = np.interp(zg, z[ok][::-1], y_de(v, a[ok])[::-1], left=np.nan, right=np.nan); bk = np.interp(zg, z[ok][::-1], y_de(v, b[ok])[::-1], left=np.nan, right=np.nan)
    return f, bk
# ---- reperes lus a la main sur des agrandissements quadrilles (px d'origine). Face : (ecart a l'axe, y)
REP_F = dict(oeil_int=(40, 266), oeil_ext=(116, 256), paup_haut=(78, 249), paup_bas=(78, 275), nez_pointe=(0, 328), sous_nez=(0, 358),
             aile_nez=(32, 345), levre_haut=(0, 386), stomion=(0, 406), commissure=(57, 407), levre_bas=(0, 419), mentolabial=(0, 436),
             menton=(0, 496), vertex=(0, 27), gonion=(120, 423), oreille_ext=(197, 290), oreille_haut=(187, 257), oreille_bas=(150, 376))
# profil droit (x, y) ; le profil gauche est son miroir (x -> 2842 - x), verifie sur nez, nasion, levres, menton
REP_P = dict(nasion=(1242, 262), nez_pointe=(1287, 332), sous_nez=(1253, 362), levre_haut=(1258, 385), stomion=(1247, 400),
             levre_bas=(1250, 409), mentolabial=(1240, 428), pogonion=(1242, 462), menton=(1225, 487), gonion=(1035, 418),
             oreille_av=(1024, 300), oreille_ar=(942, 290), oreille_haut=(985, 238), oreille_bas=(1005, 368))
def frac_f(k): return (REP_F[k][1] - VUE['face']['yv']) / (VUE['face']['ym'] - VUE['face']['yv'])
def frac_p(k): return (REP_P[k][1] - VUE['droit']['yv']) / (VUE['droit']['ym'] - VUE['droit']['yv'])
# les deux vues ne s'accordent pas en hauteur au milieu du visage (jusqu'a 2,5 %) : cible = moyenne ; reperes vus de face seulement : + demi-ecart local
DEMI = dict(oeil_int=0.0075, oeil_ext=0.0075, paup_haut=0.0075, paup_bas=0.0075, aile_nez=0.012, commissure=0.002)
def z_cible(k):
    if k in REP_P and k in REP_F: f = 0.5 * (frac_f(k) + frac_p(k))
    elif k in REP_F: f = frac_f(k) + DEMI.get(k, 0.0)
    else: f = frac_p(k)
    return ZV - f * HT
def x_cible(k): return REP_F[k][0] * ech('face')
def y_cible(k): return float(y_de('droit', REP_P[k][0]))
# ---- cadres de rendu identiques aux vues de reference (512 x 724 px d'origine)
def cadre(v):
    d = VUE[v]; s = ech(v) / 100; cx = MID if v == 'face' else 0.5 * (d['x0'] + d['x1']); zc = (ZV / 100) - (362 - d['yv']) * s
    if v == 'face': return (0, 0, zc), 724 * s, int(cx)
    return (0, float(y_de(v, cx)) / 100, zc), 724 * s, int(cx)
def rendu(v, noms, out, engine='BLENDER_WORKBENCH', clay=True, k=1.0):
    c, sc, cx = cadre(v); K.only(*noms); az = {'face': (0, 0), 'droit': (-90, 0), 'gauche': (90, 0)}[v]
    K.render(out, K.cam('C13_' + v, az, c, sc), (int(512 * k), int(724 * k)), engine=engine, clay=clay); return out
def decoupe(v):
    a, m = image(); c, sc, cx = cadre(v); return a[:, cx - 256:cx + 256]
