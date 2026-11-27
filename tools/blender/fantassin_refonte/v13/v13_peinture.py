"""Tete v13 : couleur de base = les 3 vues de la tete chauve PROJETEES en orthographique (face, profil droit sain, profil gauche consume)
sur la tete recalee, les oreilles et les globes. Priorite a la vue de face pour tout ce qu'elle voit bien (aucun trait du visage n'est
melange entre deux vues), profils pour les cotes, test de visibilite par lancer de rayons (l'oreille ne s'imprime pas sur le crane),
raccords fondus, reste (dessus, arriere, dessous du menton) par diffusion. Emission = turquoise des references. Cuir chevelu brun
fonce sous les cheveux (masque fourni par v13_cheveux)."""
import bpy, numpy as np, math
from mathutils.bvhtree import BVHTree
from mathutils import Vector
import v13pc as K, v13_refs as R
def sm(a, b, x): t = np.clip((x - a) / (b - a), 0, 1); return t * t * (3 - 2 * t)
def box(a, r):
    if r < 1: return a
    for _ in range(3):
        for ax in (0, 1):
            c = np.cumsum(np.pad(a, [(r + 1, r) if i == ax else (0, 0) for i in range(a.ndim)], mode='edge'), axis=ax, dtype='f8')
            n = a.shape[ax]; a = ((np.take(c, np.arange(2 * r + 1, 2 * r + 1 + n), axis=ax) - np.take(c, np.arange(0, n), axis=ax)) / (2 * r + 1)).astype('f4')
    return a
def dilate(m, n=1):
    for _ in range(n):
        p = np.pad(m, 1); m = p[1:-1, 1:-1] | p[:-2, 1:-1] | p[2:, 1:-1] | p[1:-1, :-2] | p[1:-1, 2:]
    return m
def erode(m, n=1): return ~dilate(~m, n)
def samp(im, x, y):
    h, w = im.shape[:2]; x = np.clip(x, 0, w - 1.001); y = np.clip(y, 0, h - 1.001); x0 = x.astype('i4'); y0 = y.astype('i4')
    fx = (x - x0)[..., None]; fy = (y - y0)[..., None]
    return (im[y0, x0] * (1 - fx) + im[y0, x0 + 1] * fx) * (1 - fy) + (im[y0 + 1, x0] * (1 - fx) + im[y0 + 1, x0 + 1] * fx) * fy
def raster(o, S):
    """Par texel : position (cm), normale lissee, masque. Ligne 0 = haut de l'image (v = 1)."""
    me = o.data; me.calc_loop_triangles(); n = len(me.loop_triangles)
    lt = np.empty(n * 3, 'i4'); me.loop_triangles.foreach_get('loops', lt); lt = lt.reshape(-1, 3)
    vt = np.empty(n * 3, 'i4'); me.loop_triangles.foreach_get('vertices', vt); vt = vt.reshape(-1, 3)
    uv = np.empty(len(me.loops) * 2, 'f4'); me.uv_layers[0].data.foreach_get('uv', uv); uv = uv.reshape(-1, 2).astype('f8')
    M = np.array(o.matrix_world); P = (K.co(o) @ M[:3, :3].T + M[:3, 3]) * 100; N = np.empty(len(me.vertices) * 3, 'f4'); me.vertices.foreach_get('normal', N); N = N.reshape(-1, 3) @ np.linalg.inv(M[:3, :3]); N /= np.linalg.norm(N, axis=1, keepdims=True) + 1e-9
    pos = np.zeros((S, S, 3), 'f4'); nor = np.zeros((S, S, 3), 'f4'); msk = np.zeros((S, S), bool)
    for t in range(n):
        U = uv[lt[t]]; x = U[:, 0] * S; y = (1 - U[:, 1]) * S
        j0, j1 = max(int(x.min() - 1), 0), min(int(x.max() + 2), S); i0, i1 = max(int(y.min() - 1), 0), min(int(y.max() + 2), S)
        if j1 <= j0 or i1 <= i0: continue
        d = (y[1] - y[2]) * (x[0] - x[2]) + (x[2] - x[1]) * (y[0] - y[2])
        if abs(d) < 1e-12: continue
        jj, ii = np.meshgrid(np.arange(j0, j1) + 0.5, np.arange(i0, i1) + 0.5)
        a = ((y[1] - y[2]) * (jj - x[2]) + (x[2] - x[1]) * (ii - y[2])) / d; b = ((y[2] - y[0]) * (jj - x[2]) + (x[0] - x[2]) * (ii - y[2])) / d; c = 1 - a - b
        e = -0.02; m = (a >= e) & (b >= e) & (c >= e)
        if not m.any(): continue
        W = np.stack([a[m], b[m], c[m]], 1); sl = (slice(i0, i1), slice(j0, j1))
        pos[sl][m] = W @ P[vt[t]]; nor[sl][m] = W @ N[vt[t]]; msk[sl][m] = True
    nor /= np.linalg.norm(nor, axis=2, keepdims=True) + 1e-9; return pos, nor, msk
def pyramide(col, w):
    """Remplissage par diffusion : moyenne ponderee a toutes les echelles (push-pull)."""
    C = [col * w[..., None]]; W = [w]
    while C[-1].shape[0] > 1:
        c = C[-1]; ww = W[-1]; C.append((c[0::2, 0::2] + c[1::2, 0::2] + c[0::2, 1::2] + c[1::2, 1::2]) * 0.25); W.append((ww[0::2, 0::2] + ww[1::2, 0::2] + ww[0::2, 1::2] + ww[1::2, 1::2]) * 0.25)
    f = C[-1] / np.maximum(W[-1], 1e-9)[..., None]
    for l in range(len(C) - 2, -1, -1):
        up = np.repeat(np.repeat(f, 2, 0), 2, 1); up = box(up, 1) if up.shape[0] > 4 else up
        k = np.clip(W[l] * 4, 0, 1)[..., None]; f = up * (1 - k) + C[l] / np.maximum(W[l], 1e-9)[..., None] * k
    return f

OBJ = ('T13', 'OREILLE13_L', 'OREILLE13_R', 'OEIL13_L', 'OEIL13_R')
DIRS = dict(face=(0, -1, 0), droit=(-1, 0, 0), gauche=(1, 0, 0))
def arbre(noms=OBJ):
    V = []; F = []; n = 0
    for nm in noms:
        o = bpy.data.objects[nm]; M = np.array(o.matrix_world); P = K.co(o) @ M[:3, :3].T + M[:3, 3]; V += [tuple(p) for p in P.tolist()]
        F += [tuple(i + n for i in p.vertices) for p in o.data.polygons]; n += len(P)
    return BVHTree.FromPolygons(V, F)
def px_py(v, pos):
    X, Y, Z = pos[..., 0], pos[..., 1], pos[..., 2]
    return (R.px_de_x(X) if v == 'face' else R.px_de_y(v, Y)), R.py_de(v, Z)
def source():
    """Image (valeurs sRGB), masque de tete erode (pas de fond ni de lisere de contour dans la projection), emission."""
    a, m = R.image(); me = box(erode(m, 5).astype('f4'), 2); r, g, b = a[..., 0], a[..., 1], a[..., 2]
    emi = np.clip((np.minimum(g, b) - r - 0.30) / 0.30, 0, 1) ** 1.5; return a, me, emi
def projeter(nom, S, bvh, pas=2, seuil=(0.12, 0.38)):
    """Rend (couleur, emission, poids total, masque, pos, nor) pour l'objet : melange des 3 vues."""
    o = bpy.data.objects[nom]; pos, nor, msk = raster(o, S); a, me, emi = source(); W = {}; C = {}; Em = {}
    for v, d in DIRS.items():
        f = nor @ np.array(d, 'f4'); vis = np.zeros((S // pas, S // pas), 'f4'); sub = (msk & (f > 0.02))[::pas, ::pas]; ii, jj = np.nonzero(sub)
        Pp = pos[::pas, ::pas][sub] / 100; Nn = nor[::pas, ::pas][sub]; dv = Vector(d); r = np.ones(len(ii), 'f4')
        for k in range(len(ii)):
            p = Vector(Pp[k].tolist()) + Vector(Nn[k].tolist()) * 0.0015
            if bvh.ray_cast(p, dv, 0.8)[0] is not None: r[k] = 0
        vis[ii, jj] = r; vis = box(np.kron(vis, np.ones((pas, pas), 'f4')), 2)
        px, py = px_py(v, pos); ok = samp(me[..., None], px, py)[..., 0]
        W[v] = (f, vis * sm(0.85, 1.0, ok) * msk); C[v] = samp(a, px, py); Em[v] = samp(emi[..., None], px, py)[..., 0]
    ff, vf = W['face']; wf = sm(seuil[0], seuil[1], ff) * vf                                   # la face d'abord : traits jamais melanges
    wd = sm(0.06, 0.30, W['droit'][0]) * W['droit'][1] * (1 - wf); wg = sm(0.06, 0.30, W['gauche'][0]) * W['gauche'][1] * (1 - wf)
    # repli : ce qui est a peine vu (dessus du crane, bords) recoit quand meme une teinte, a poids faible
    bf = 0.03 * sm(0.02, 0.2, ff) * vf; bd = 0.03 * sm(0.02, 0.06, W['droit'][0]) * W['droit'][1]; bg = 0.03 * sm(0.02, 0.06, W['gauche'][0]) * W['gauche'][1]
    wf2, wd2, wg2 = wf + bf, wd + bd, wg + bg; tot = wf2 + wd2 + wg2; t = np.maximum(tot, 1e-6)[..., None]
    col = (C['face'] * wf2[..., None] + C['droit'] * wd2[..., None] + C['gauche'] * wg2[..., None]) / t
    em = (Em['face'] * wf2 + Em['droit'] * wd2 + Em['gauche'] * wg2) / t[..., 0]
    return col, em, np.clip(tot, 0, 1), msk, pos, nor, dict(face=wf, droit=wd, gauche=wg)
CUIR = np.array([0.070, 0.042, 0.036], 'f4')
def peindre(S=2048, cuir=None, sauver=True):
    """cuir : fonction (pos cm) -> masque 0..1 du cuir chevelu (v13_cheveux.cuir), ou None."""
    bvh = arbre(); col, em, tot, msk, pos, nor, w = projeter('T13', S, bvh)
    fill = pyramide(col, np.clip(tot * 6, 0, 1) * msk); k = np.clip(tot * 6, 0, 1)[..., None]; col = col * k + fill * (1 - k); em = em * np.clip(tot * 6, 0, 1)
    cons = (col[..., 2] > col[..., 0] + 0.02) & msk; cu = np.zeros((S, S), 'f4')
    if cuir is not None:
        cu[msk] = cuir(pos[msk]); cu = box(cu, 2)
        col = col * (1 - cu)[..., None] + CUIR * cu[..., None]; em = em * (1 - cu)
    m = msk.astype('f4'); alb = np.where(msk[..., None], col, pyramide(col, m))
    em3 = np.stack([em * 0.10, em * 0.95, em * 0.92], 2); rug = np.where(cons, 0.62, 0.86); rug = np.where(em > 0.5, 0.45, rug); rug = rug * (1 - cu) + 0.8 * cu
    orm = np.stack([np.ones_like(rug), rug, np.zeros_like(rug)], 2).astype('f4'); orm[~msk] = (1, 0.85, 0)
    nm = np.zeros((S, S, 3), 'f4') + np.array([0.5, 0.5, 1.0], 'f4')
    if sauver:
        for n, a in (('albedo', alb), ('emission', em3), ('orm', orm), ('normal', nm)): K.save(np.clip(a, 0, 1), K.T9D + '\\chr_fantassin_v13_tete_%s.png' % n)
    res = dict(S=S, texels=int(msk.sum()), couverture={v: round(float((x > 0.5).sum() / msk.sum()), 3) for v, x in w.items()}, diffusion=round(float(((tot < 0.15) & msk).sum() / msk.sum()), 3), consume=round(float(cons.sum() / msk.sum()), 3))
    for nom in ('OREILLE13_L', 'OREILLE13_R'):
        c2, e2, t2, m2, p2, n2, _ = projeter(nom, 512, bvh, pas=1); f2 = pyramide(c2, np.clip(t2 * 6, 0, 1) * m2); k2 = np.clip(t2 * 6, 0, 1)[..., None]; c2 = c2 * k2 + f2 * (1 - k2)
        c2 = np.where(m2[..., None], c2, pyramide(c2, m2.astype('f4'))); e2 = e2 * np.clip(t2 * 6, 0, 1)
        K.save(np.clip(c2, 0, 1), K.T9D + '\\chr_fantassin_v13_%s.png' % nom.lower()); K.save(np.clip(np.stack([e2 * 0.10, e2 * 0.95, e2 * 0.92], 2), 0, 1), K.T9D + '\\chr_fantassin_v13_%s_emission.png' % nom.lower())
    for nom in ('OEIL13_L', 'OEIL13_R'):
        # globe : UV = empreinte (x, z), avant et arriere confondus : la vue de face se lit directement, sans occultation par les paupieres
        o = bpy.data.objects[nom]; p2, n2, m2 = raster(o, 256); a, me, emi = source(); px, py = px_py('face', p2); c2 = samp(a, px, py)
        c2 = np.where(m2[..., None], c2, pyramide(c2, m2.astype('f4')))
        lum = np.maximum(c2[..., 1], c2[..., 2]); e = np.clip((lum - 0.35) / 0.40, 0, 1) * (c2[..., 2] > c2[..., 0] + 0.05)
        K.save(np.clip(c2, 0, 1), K.T9D + '\\chr_fantassin_v13_%s.png' % nom.lower()); K.save(np.clip(np.stack([e * 0.25, e, e * 0.97], 2), 0, 1), K.T9D + '\\chr_fantassin_v13_%s_emission.png' % nom.lower())
    return res
