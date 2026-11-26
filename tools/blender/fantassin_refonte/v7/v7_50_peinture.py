"""Peinture de la tete v7 : les trois references de Juan David (face, profil gauche consume, profil droit sain) sont
projetees sur le bas-poly par les memes transformations que le calage (reperes), avec test de visibilite, masques
cheveux / fond, raccord par l'orientation de la surface, bouchage par diffusion, cuir chevelu peint, puis :
emission (fissures turquoise des references), relief fin (pores, ecailles, fissures) fondu dans la normale cuite, ORM."""
import bpy, json, numpy as np
import v7pc as K, v7_calage as C, v7_reperes as R, v7lib as L

def box(a, r):
    """Flou boite separable (rayon r px), applique 3 fois : proche d'un flou gaussien."""
    if r < 1: return a
    for _ in range(3):
        for ax in (0, 1):
            c = np.cumsum(np.pad(a, [(r + 1, r) if i == ax else (0, 0) for i in range(a.ndim)], mode='edge'), axis=ax, dtype='f8')
            n = a.shape[ax]; hi = np.take(c, np.arange(2 * r + 1, 2 * r + 1 + n), axis=ax); lo = np.take(c, np.arange(0, n), axis=ax)
            a = ((hi - lo) / (2 * r + 1)).astype('f4')
    return a
def samp(im, x, y):
    h, w = im.shape[:2]; x = np.clip(x, 0, w - 1.001); y = np.clip(y, 0, h - 1.001); x0 = x.astype('i4'); y0 = y.astype('i4')
    fx = (x - x0)[..., None]; fy = (y - y0)[..., None]
    return (im[y0, x0] * (1 - fx) + im[y0, x0 + 1] * fx) * (1 - fy) + (im[y0 + 1, x0] * (1 - fx) + im[y0 + 1, x0 + 1] * fx) * fy
def dilate(m, n=1):
    for _ in range(n):
        p = np.pad(m, 1); m = p[1:-1, 1:-1] | p[:-2, 1:-1] | p[2:, 1:-1] | p[1:-1, :-2] | p[1:-1, 2:]
    return m
def lin(c): return np.where(c <= 0.04045, c / 12.92, ((c + 0.055) / 1.055) ** 2.4)
def bruit(S, cell, seed):
    rng = np.random.default_rng(seed); n = S // cell + 2; g = rng.random((n, n)).astype('f4')
    y, x = np.mgrid[0:S, 0:S].astype('f4') / cell; return samp(g[..., None], x, y)[..., 0]

SEUIL_CHEVEUX = 0.30
_M = R.FACE_MID
PROTEGE = {'face': [(_M - 150, _M - 12, 186, 226), (_M + 12, _M + 150, 186, 226), (_M - 134, _M - 36, 224, 262), (_M + 36, _M + 134, 224, 262),
                    (_M - 52, _M + 52, 310, 348), (_M - 72, _M + 72, 385, 415), (_M - 105, _M + 105, 500, 560)],
           'droit': [(800, 1030, 505, 625), (1000, 1090, 760, 830), (940, 1090, 870, 915), (600, 1010, 1060, 1312)],
           'gauche': [(225, 470, 470, 600), (190, 280, 720, 800), (215, 330, 840, 880), (330, 760, 1010, 1199)]}
def refs():
    """Images de reference (sRGB 0-1, lignes de haut en bas) + masques : 1 = pixel de peau utilisable."""
    out = {}
    for v, f in (('face', 'tete_face_et_details.png'), ('droit', 'tete_profil_droit_sain.png'), ('gauche', 'tete_profil_gauche_consume.png')):
        a = K.img(K.REFS + '\\' + f)[:, :, :3]
        if v == 'face': a = a[:560, :590]
        h, w = a.shape[:2]; yy, xx = np.mgrid[0:h, 0:w]
        bg = np.median(np.vstack([a[:8].reshape(-1, 3), a[:, :8].reshape(-1, 3)]), axis=0)
        fond = np.abs(a - bg).max(2) < 0.055
        sg = a                                                           # K.img rend les valeurs du fichier (sRGB)
        lum = sg.mean(2); brun = (lum < SEUIL_CHEVEUX) & (sg[:, :, 0] - sg[:, :, 2] > 0.03)
        # zones protegees (sourcils, yeux, narines, bouche) : le brun fonce y est du visage, pas une meche
        garde = np.zeros((h, w), bool)
        for x0, x1, y0, y1 in PROTEGE[v]: garde |= (xx >= x0) & (xx <= x1) & (yy >= y0) & (yy <= y1)
        chev = dilate(brun & ~garde, 6)
        out[v] = (a, ~(dilate(fond, 2) | chev))
    return out

def transfos():
    """(x, y, z) du modele en cm -> pixel de chaque reference : les memes similitudes que la mesure du calage."""
    o = bpy.data.objects['T7']; lm = json.load(open(L.W7 + '\\reperes_pc.json')); M = C.pos_reperes(o, lm); T = {}
    T['face'] = lambda P: (R.FACE_MID + P[..., 0] / C.S_FACE, C.PY_YEUX - (P[..., 2] - C.Z_YEUX) / C.S_FACE)
    for cote, ref, vue in (('D', R.PROFIL_D, 'droit'), ('G', R.PROFIL_G, 'gauche')):
        noms = [n for n in ref if n in M]
        A = np.array([C.profil_cm(ref[n], cote) for n in noms]); B = np.array([[-M[n][1], M[n][2]] for n in noms])
        g, _ = C.similitude(B, A, w=C.poids_profil(noms)); sg = 1 if cote == 'D' else -1
        def f(P, g=g, sg=sg):
            q = g(np.stack([-P[..., 1].ravel(), P[..., 2].ravel()], 1)); return (sg * q[:, 0]).reshape(P.shape[:-1]), (-q[:, 1]).reshape(P.shape[:-1])
        T[vue] = f
    return T

def cuir_chevelu(P, S):
    """Masque 0-1 du cuir chevelu (sous les cheveux) : au-dessus d'une ligne d'implantation, hors oreilles."""
    y, z, ax = P[..., 1], P[..., 2], np.abs(P[..., 0])
    zh = np.interp(y, [-14.5, -10.5, -8.2, -6.6, -5.0, -1.0, 2.0, 5.0, 9.5], [173.4, 173.2, 171.5, 167.6, 167.0, 164.6, 160.2, 158.2, 157.6])
    zh = zh - np.clip((ax - 3.0) / 4.0, 0, 1) * np.clip((-y - 9.0) / 3.0, 0, 1) * 1.2      # golfes : implantation plus basse aux tempes
    # oreille : exclue par une enveloppe douce (ellipsoide autour du pavillon)
    eo = ((y + 3.4) / 3.4) ** 2 + ((z - 166.3) / 4.2) ** 2 + (np.clip(7.4 - ax, 0, 9) / 1.3) ** 2
    m = np.clip((z - zh + (bruit(S, 24, 5) - 0.5) * 1.0) / 0.5 + 0.5, 0, 1) * np.clip((eo - 1.0) / 0.5, 0, 1); return box(m, 3)

def peindre(S=2048, puissance=6.0):
    pos = np.load(K.D7 + '\\bakes7\\b7_pos.npy') * 100.0; nor = np.load(K.D7 + '\\bakes7\\b7_nobj.npy')
    nb = np.load(K.D7 + '\\bakes7\\b7_normal.npy'); ao = np.load(K.D7 + '\\bakes7\\b7_ao.npy')[..., 0]
    isl = np.abs(nor).sum(2) > 0.2; nor = nor / np.maximum(np.linalg.norm(nor, axis=2, keepdims=True), 1e-6)
    RF = refs(); T = transfos(); acc = np.zeros((S, S, 3), 'f4'); wt = np.zeros((S, S), 'f4'); stat = {}
    for v, cam_dir, prof in (('face', (0, -1, 0), lambda P: P[..., 1]), ('droit', (-1, 0, 0), lambda P: P[..., 0]), ('gauche', (1, 0, 0), lambda P: -P[..., 0])):
        im, ok = RF[v]; h, w = im.shape[:2]; px, py = T[v](pos); d = prof(pos)
        dans = isl & (px >= 1) & (px < w - 2) & (py >= 1) & (py < h - 2) & (pos[..., 2] > 151.0)
        # tampon de profondeur a la resolution de la reference
        zb = np.full((h, w), 1e9, 'f4'); ix = np.clip(px.astype('i4'), 0, w - 1); iy = np.clip(py.astype('i4'), 0, h - 1)
        np.minimum.at(zb, (iy[dans], ix[dans]), d[dans])
        p = np.pad(zb, 1, constant_values=1e9); zb = np.minimum.reduce([p[1:-1, 1:-1], p[:-2, 1:-1], p[2:, 1:-1], p[1:-1, :-2], p[1:-1, 2:]])
        vis = d < zb[iy, ix] + 0.5
        cosv = np.clip(nor @ np.array(cam_dir, 'f4'), 0, 1)
        valide = samp(ok[..., None].astype('f4'), px, py)[..., 0] > 0.99
        wv = (cosv ** puissance) * dans * vis * valide * (1.6 if v == 'face' else 1.0)
        acc += samp(im, px, py) * wv[..., None]; wt += wv; stat[v] = float((wv > 0.05).sum() / isl.sum())
    col = acc / np.maximum(wt, 1e-6)[..., None]; plein = wt > 0.02
    # --- bouchage par diffusion (pyramide) des zones sans reference (sous les meches, dessus du crane)
    c = np.where(plein[..., None], col, 0).astype('f4'); m = plein.astype('f4'); pyr = []
    while c.shape[0] > 4:
        pyr.append((c, m)); h = c.shape[0] // 2
        c2 = (c * m[..., None]).reshape(h, 2, h, 2, 3).sum((1, 3)); m2 = m.reshape(h, 2, h, 2).sum((1, 3))
        c = c2 / np.maximum(m2, 1e-6)[..., None]; m = (m2 > 0).astype('f4')
    for c0, m0 in pyr[::-1]:
        up = box(np.repeat(np.repeat(c, 2, 0), 2, 1), 1); c = np.where(m0[..., None] > 0, c0, up)
    trou = isl & ~plein; a_ = np.clip((box(plein.astype('f4'), 5) - 0.55) / 0.4, 0, 1)[..., None] * plein[..., None]
    col = col * a_ + box(c, 6) * (1 - a_)
    # grain sur les zones bouchees pour qu'elles ne soient pas lisses
    g = (bruit(S, 3, 1) - 0.5) * 0.05 + (bruit(S, 9, 2) - 0.5) * 0.04; col = np.clip(col + (g * trou)[..., None], 0, 1)
    # --- emission : turquoise lumineux des references
    r_, g_, b_ = col[..., 0], col[..., 1], col[..., 2]; cyan = np.minimum(g_, b_) - r_
    E = np.clip((cyan - 0.22) / 0.30, 0, 1) * np.clip((np.minimum(g_, b_) - 0.45) / 0.25, 0, 1) * plein
    # --- cuir chevelu
    cc = cuir_chevelu(pos, S) * isl; brun = np.array([0.105, 0.066, 0.058], 'f4') * (0.8 + 0.5 * bruit(S, 5, 8))[..., None]
    alb = col * (1 - cc[..., None]) + brun * cc[..., None]; E = E * (1 - cc)
    consume = np.clip((box(col[..., 2] - col[..., 0], 4) - 0.0) / 0.05, 0, 1) * (1 - cc)
    # --- relief fin a partir de la peinture : pores et grain (peau), ecailles et fissures creusees (cote consume)
    lum = alb.mean(2); hp = lum - box(lum, 3); hp2 = lum - box(lum, 12)
    conf = np.clip((box(plein.astype('f4'), 6) - 0.8) / 0.2, 0, 1)                 # pas de relief sur les raccords de bouchage
    hgt = (hp * (0.9 + 3.0 * consume) + hp2 * (0.10 + 1.6 * consume)) * conf - E * 0.12 + (bruit(S, 2, 3) - 0.5) * 0.012 * (1 - consume) * (1 - cc)
    hgt = np.where(isl, hgt, 0)
    k = 9.0; dx = (np.roll(hgt, -1, 1) - np.roll(hgt, 1, 1)) * k; dy = (np.roll(hgt, 1, 0) - np.roll(hgt, -1, 0)) * k
    n0 = nb * 2 - 1; nx = n0[..., 0] - dx; ny = n0[..., 1] - dy; nz = n0[..., 2]
    ln = np.sqrt(nx * nx + ny * ny + nz * nz); nrm = np.stack([nx / ln, ny / ln, nz / ln], 2) * 0.5 + 0.5
    nrm = np.where(isl[..., None], nrm, [0.5, 0.5, 1.0])
    # --- albedo : la lueur passe dans l'emission ; ORM
    alb = alb * (1 - 0.55 * E[..., None])
    rough = 0.52 + 0.30 * consume + 0.25 * cc - 0.10 * np.clip(hp * 8, -1, 1); orm = np.stack([ao, np.clip(rough, 0.2, 1), np.zeros_like(ao)], 2)
    emi = E[..., None] * np.array([0.10, 1.0, 0.86], 'f4')
    # marge : etale les bords de l'ilot dans le vide (pas de lisere aux coutures)
    def marge(a):
        m = isl.copy(); a = a.copy()
        for _ in range(12):
            p = np.pad(a * m[..., None], ((1, 1), (1, 1), (0, 0))); pm = np.pad(m.astype('f4'), 1)
            s = p[:-2, 1:-1] + p[2:, 1:-1] + p[1:-1, :-2] + p[1:-1, 2:]; sm = pm[:-2, 1:-1] + pm[2:, 1:-1] + pm[1:-1, :-2] + pm[1:-1, 2:]
            new = (~m) & (sm > 0); a[new] = s[new] / sm[new][:, None]; m = m | new
        return a
    for nom, a in (('albedo', marge(alb)), ('normal', marge(nrm)), ('orm', marge(orm)), ('emission', emi)):
        K.save(a, K.T7D + '\\chr_fantassin_v7_tete_%s.png' % nom)
    stat.update(trou=float(trou.sum() / isl.sum()), emission=float((E > 0.3).sum() / isl.sum()), consume=float((consume > 0.5).sum() / isl.sum()))
    return stat
