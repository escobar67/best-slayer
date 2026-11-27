"""Fantassin v22 : INFESTATION du bras droit (côté épée, comme splash_art_final.png / corps_T_et_A_face.png) peinte sur l'atlas de
peau 2048 (copie v22 des cartes M21_PEAU -> matière M22_PEAU, emplacement 0 de Fantassin21 ; tête / cou : emplacement 1 M15_TETE et
zone x > -0,15 m exclus).
Méthode : chaque texel du bras est relié à sa position 3D (rastérisation des triangles en UV), puis réseau de fissures calculé EN 3D
dans le repère « bras redressé » (cellules allongées le long du bras) : Worley F2-F1 sur 3 échelles avec gauchissement
(grandes veines larges 4-7 mm, branches 2 mm, radicelles 1 mm près des grandes veines), halo bleu-gris autour, cœurs turquoise
émissifs par plages (forts sur l'épaule / le biceps, moyens sur l'avant-bras, la main), sillon dans la normale.
Les anciens filets fins v18 du bras (émission + trait clair de l'albédo) sont effacés (remplissage par flou pondéré) avant.
    import v22_bras as BR ; BR.copier() ; BR.rasteriser() ; BR.peindre() ; BR.enregistrer()
"""
import bpy, math, os, numpy as np
from mathutils import noise, Vector
import v22pc as K

T = 2048
NOMS = ('albedo', 'orm', 'normal', 'emission')
ETAT = {}
TURQ = np.array([0.0, 0.80, 0.72])
CHAINE = [np.array(p) for p in ((-0.150, -0.004, 1.418), (-0.191, 0.0, 1.405), (-0.319, -0.012, 1.118), (-0.401, -0.064, 0.884), (-0.441, -0.108, 0.804), (-0.46, -0.13, 0.76))]
def ss(a, b, x): t = np.clip((x - a) / (b - a), 0, 1); return t * t * (3 - 2 * t)
def _px(im): return np.array(im.pixels[:], 'f4').reshape(T, T, im.channels)
def copier():
    """Images v21 -> copies v22 (tex22) ; matière M22_PEAU (copie de M21_PEAU) branchée sur l'emplacement 0 de Fantassin21."""
    src = bpy.data.materials['M21_PEAU']; m = bpy.data.materials.get('M22_PEAU') or src.copy(); m.name = 'M22_PEAU'
    for n in m.node_tree.nodes:
        if n.type == 'TEX_IMAGE' and 'v21_peau' in n.image.name:
            k = n.image.name.split('_')[-1]; nom = 'chr_fantassin_v22_peau_%s' % k; old = n.image
            im = bpy.data.images.get(nom) or bpy.data.images.new(nom, T, T, alpha=True, float_buffer=False, is_data=old.colorspace_settings.name == 'Non-Color')
            im.colorspace_settings.name = old.colorspace_settings.name; im.pixels.foreach_set(np.array(old.pixels[:], 'f4'))
            im.filepath_raw = os.path.join(K.TX, nom + '.png'); im.file_format = 'PNG'; im.save(); n.image = im
    o = bpy.data.objects['Fantassin21']; o.data.materials[0] = m; return m.name
def _img(k): return bpy.data.images['chr_fantassin_v22_peau_%s' % k]
def remettre():
    """Repart des cartes v21 (avant toute peinture v22)."""
    for k in NOMS: _img(k).pixels.foreach_set(np.array(bpy.data.images['chr_fantassin_v21_peau_%s' % k].pixels[:], 'f4'))
def rasteriser(marge=3):
    """Carte position 3D (repos) + masque des texels du bras droit (emplacement 0)."""
    o = bpy.data.objects['Fantassin21']; me = o.data; me.calc_loop_triangles(); uv = me.uv_layers.active.data
    Mw = np.array(o.matrix_world); co = np.array([v.co for v in me.vertices]) @ Mw[:3, :3].T + Mw[:3, 3]
    P = np.zeros((T, T, 3), 'f4'); ok = np.zeros((T, T), bool)
    for lt in me.loop_triangles:
        if lt.material_index != 0: continue
        V = co[list(lt.vertices)]
        if V[:, 0].max() > -0.07 or V[:, 2].min() > 1.56 or V[:, 2].max() < 0.66: continue
        U = np.array([uv[l].uv for l in lt.loops]) * T - 0.5
        x0, y0 = np.floor(U.min(0)).astype(int); x1, y1 = np.ceil(U.max(0)).astype(int)
        xs, ys = np.meshgrid(np.arange(max(x0, 0), min(x1, T - 1) + 1), np.arange(max(y0, 0), min(y1, T - 1) + 1)); q = np.stack([xs.ravel(), ys.ravel()], 1).astype('f8')
        a, b, c = U; m = np.array([[b[0] - a[0], c[0] - a[0]], [b[1] - a[1], c[1] - a[1]]]); det = np.linalg.det(m)
        if abs(det) < 1e-9: continue
        l = np.linalg.solve(m, (q - a).T).T; w = np.column_stack([1 - l.sum(1), l]); k = (w > -0.02).all(1)
        if not k.any(): continue
        qq = q[k].astype(int); P[qq[:, 1], qq[:, 0]] = w[k] @ V; ok[qq[:, 1], qq[:, 0]] = True
    inside = ok.copy()
    for _ in range(marge):            # marge de couture : prolonge la position aux texels voisins
        n = ~ok; acc = np.zeros_like(P); cnt = np.zeros((T, T))
        for dy, dx in ((0, 1), (0, -1), (1, 0), (-1, 0)):
            s = np.roll(np.roll(ok, dy, 0), dx, 1); acc += np.roll(np.roll(P, dy, 0), dx, 1) * s[..., None]; cnt += s
        f = n & (cnt > 0); P[f] = acc[f] / cnt[f][:, None]; ok |= f
    ETAT.update(P=P, ok=ok, inside=inside); return dict(texels=int(inside.sum()), avec_marge=int(ok.sum()))
def _redresse(Q):
    """Coordonnées « bras redressé » : abscisse curviligne s le long de l'épaule -> coude -> poignet -> main, et décalage radial
    exprimé dans un repère continu ; d = distance à l'axe."""
    best = np.full(len(Q), 1e9); S = np.zeros(len(Q)); R = np.zeros((len(Q), 3)); acc = 0.0
    for a, b in zip(CHAINE[:-1], CHAINE[1:]):
        ab = b - a; L = np.linalg.norm(ab); u = ab / L; t = np.clip((Q - a) @ u, 0, L); pr = a + np.outer(t, u); d = np.linalg.norm(Q - pr, axis=1)
        k = d < best; best[k] = d[k]; S[k] = acc + t[k]; R[k] = (Q - pr)[k]; acc += L
    return S, R, best
def _worley(Q, cell, seed):
    X = Q / cell; B = np.floor(X).astype(np.int64); F1 = np.full(len(Q), 9.0); F2 = np.full(len(Q), 9.0)
    for dx in (-1, 0, 1):
        for dy in (-1, 0, 1):
            for dz in (-1, 0, 1):
                C = B + np.array([dx, dy, dz]); h = (C[:, 0] * 73856093) ^ (C[:, 1] * 19349663) ^ (C[:, 2] * 83492791) ^ (seed * 2654435761)
                J = np.stack([((h * m + 12345) >> 7) & 0xFFFF for m in (1103515245, 22695477, 134775813)], 1) / 65535.0
                d = np.linalg.norm(X - (C + 0.1 + 0.8 * J), axis=1); F2 = np.where(d < F1, F1, np.minimum(F2, d)); F1 = np.minimum(F1, d)
    return (F2 - F1) * 0.5 * cell        # ≈ distance au bord de cellule (m)
def _bruit(Q, f, dec=(0, 0, 0)): return np.array([noise.noise(Vector(q) * f + Vector(dec)) for q in Q])
def _gauchir(Q, f, a):
    return Q + np.array([tuple(noise.noise_vector(Vector(q) * f)) for q in Q]) * a
def _flou(A, m, r):
    """Moyenne locale de A pondérée par m (boîte (2r+1)^2, sommes cumulées)."""
    def box(X):
        c = np.cumsum(np.cumsum(np.pad(X, ((r + 1, r), (r + 1, r)) + ((0, 0),) * (X.ndim - 2)), 0), 1)
        return c[2 * r + 1:, 2 * r + 1:] - c[:-2 * r - 1, 2 * r + 1:] - c[2 * r + 1:, :-2 * r - 1] + c[:-2 * r - 1, :-2 * r - 1]
    num = box(A * m[..., None]); den = box(m.astype('f8'))[..., None]; return num / np.maximum(den, 1e-6)
def peindre():
    P, ok = ETAT['P'], ETAT['ok']; idx = np.nonzero(ok); Q = P[idx].astype('f8')
    S, R, d = _redresse(Q)
    # repère continu : axe x du bras « déroulé » = composante radiale avant / arrière et haut / bas
    ex = np.array([0, -1.0, 0]); ez = np.array([0, 0, 1.0]); Qs = np.column_stack([R @ ex, R @ ez + R @ np.array([-1.0, 0, 0]) * 0.0, S * 0.55])
    Qs[:, 1] = np.linalg.norm(R - np.outer(R @ ex, ex), axis=1) * np.sign(R @ np.array([-0.7, 0, 0.7]) + 1e-9)
    Qs[:, 2] *= 0.75                                  # cellules ~ 2,4 fois plus longues que larges le long du bras
    e1 = _worley(_gauchir(_gauchir(Qs, 9.0, 0.014), 28.0, 0.005), 0.055, 3); e2 = _worley(_gauchir(Qs, 30.0, 0.005), 0.022, 7); e3 = _worley(_gauchir(Qs, 80.0, 0.0018), 0.009, 11)
    n1 = _bruit(Qs, 30.0); n2 = _bruit(Qs, 16.0, (4, 1, 2)); n3 = _bruit(Qs, 6.0, (2, 7, 3)); n4 = _bruit(Qs, 11.0, (9, 3, 5))
    w1 = 0.0024 + 0.0022 * (0.5 + 0.5 * n1); w2 = 0.0010 + 0.0005 * (0.5 + 0.5 * n2); w3 = 0.00050
    p2 = ss(-0.05, 0.30, n2)                           # branches présentes sur ~ la moitié du bras
    c1 = 1 - ss(0.0, 1.0, e1 / w1); c2 = (1 - ss(0.0, 1.0, e2 / w2)) * p2; c3 = (1 - ss(0.0, 1.0, e3 / w3)) * (1 - ss(0.003, 0.012, e1)) * p2
    coeur = np.clip(np.maximum.reduce([c1, 0.9 * c2, 0.65 * c3]), 0, 1)
    halo = np.maximum.reduce([np.exp(-e1 / 0.0045), 0.55 * np.exp(-e2 / 0.0025) * p2])
    # épaule : le réseau monte sur le deltoïde et le trapèze jusqu'à x = -0,10 m (le cou, |x| < 0,07, n'est jamais touché)
    epaule = ss(1.30, 1.36, Q[:, 2]); dmax = 0.085 + 0.05 * epaule
    zone = (1.0 - 0.30 * ss(0.30, 0.42, S)) * (1 - ss(-0.115, -0.098, Q[:, 0])) * (1 - ss(dmax - 0.012, dmax + 0.008, d)) * np.maximum(ss(-0.06, 0.0, S), epaule)
    # plages lumineuses : par endroits seulement (bruit basse fréquence), surtout épaule / biceps ; ailleurs veines sombres
    plage = ss(0.0, 0.40, n3 + 0.15 * n4) * (1.0 - 0.55 * ss(0.28, 0.40, S))
    glow = zone * plage * np.maximum(c1, 0.7 * c2)
    ETAT.update(idx=idx, coeur=coeur, halo=halo, zone=zone, glow=glow, S=S, plage=plage, X=Q[:, 0], Z=Q[:, 2]); return dict(texels=len(Q), coeur_moy=float((coeur * zone).mean()), zone_moy=float(zone.mean()))
def appliquer():
    idx, coeur, halo, zone, glow = ETAT['idx'], ETAT['coeur'], ETAT['halo'], ETAT['zone'], ETAT['glow']; plage_halo = ETAT['plage']
    A = _px(_img('albedo')); E = _px(_img('emission')); Nn = _px(_img('normal'))
    # 1) effacer les anciens filets fins du bras (émission v18 + trait clair de l'albédo)
    bras = np.zeros((T, T), bool); bras[idx] = (zone > 0.02) | ((ETAT['X'] < -0.095) & (ETAT['Z'] > 1.25))
    vieux = bras & (E[..., :3].max(2) > 0.03)
    for _ in range(2): vieux |= np.roll(vieux, 1, 0) | np.roll(vieux, -1, 0) | np.roll(vieux, 1, 1) | np.roll(vieux, -1, 1)
    vieux &= bras; propre = ETAT['ok'] & ~vieux
    for r in (4, 8, 16):
        F = _flou(A[..., :3].astype('f8'), propre, r); k = vieux & ~propre; A[..., :3][k] = F[k]; propre = propre | (vieux & (F.sum(2) > 0))
    E[..., :3][bras] *= 0.0
    # 2) nouveau réseau
    z = zone; a = A[idx][:, :3].astype('f8')
    gris = np.array([0.075, 0.10, 0.135]); marine = np.array([0.006, 0.022, 0.040]); tendon = np.array([0.0, 0.20, 0.22])
    a = a * (1 - 0.45 * (halo * z)[:, None]) + gris * (0.45 * halo * z)[:, None]
    g = np.clip(glow / np.maximum(coeur, 1e-3), 0, 1)[:, None]; cz = (coeur * z)[:, None]; a = a * (1 - cz) + (marine * (1 - g) + tendon * g) * cz
    A[..., :3][idx] = a.astype('f4')
    em = TURQ[None] * (np.clip(coeur ** 1.2 * glow * 1.3, 0, 1) + 0.22 * halo * zone * plage_halo)[:, None]
    E[..., :3][idx] = np.maximum(E[..., :3][idx], em.astype('f4'))
    # 3) sillon dans la normale (pente du champ h = -1,1 mm x cœur, en texels, rapportée à la taille réelle du texel)
    H = np.zeros((T, T)); H[idx] = -0.0011 * coeur * z; P = ETAT['P']
    du = np.linalg.norm(np.roll(P, -1, 1) - np.roll(P, 1, 1), axis=2) / 2; dv = np.linalg.norm(np.roll(P, -1, 0) - np.roll(P, 1, 0), axis=2) / 2
    gx = (np.roll(H, -1, 1) - np.roll(H, 1, 1)) / 2 / np.maximum(du, 1e-5); gy = (np.roll(H, -1, 0) - np.roll(H, 1, 0)) / 2 / np.maximum(dv, 1e-5)
    k = bras & (du < 0.01) & (dv < 0.01); n = Nn[..., :3] * 2 - 1
    n[..., 0][k] -= np.clip(gx[k], -1.5, 1.5) * 0.8; n[..., 1][k] -= np.clip(gy[k], -1.5, 1.5) * 0.8; n /= np.linalg.norm(n, axis=2, keepdims=True)
    Nn[..., :3] = n * 0.5 + 0.5
    for nom, X in (('albedo', A), ('emission', E), ('normal', Nn)):
        im = _img(nom); im.pixels.foreach_set(np.clip(X, 0, 1).astype('f4').ravel()); im.save()
    return dict(vieux_texels=int(vieux.sum()), bras_texels=int(bras.sum()), emission_moy=float(em.mean()))
