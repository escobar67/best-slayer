"""Fantassin v16 : rendus et planches. Corps entier (splash + vue A + face / 3-4 / profil / dos, même hauteur semelle -> haut des cheveux)
et gros plan buste / bras / cou (références à la même échelle, v15 avant, v16 après, v16 en argile)."""
import bpy, numpy as np
import v16pc as P16
import v15_assemblage as A
K = P16.K
TETE = ('OEIL15_L', 'OEIL15_R', 'OREILLE15_L', 'OREILLE15_R')
V15 = ('ASSEMBLAGE15',) + TETE + ('Cheveux15',)
V16 = ('ASSEMBLAGE16',) + TETE + ('Cheveux16',)
NOMS = {'v15': ('T15', 'CORPS15', 'Cheveux15'), 'v16': ('T16', 'CORPS16', 'Cheveux16')}
BUSTE = ((0, 0, 1.275), 1.10)          # centre (m), hauteur cadrée (m) : des mains (75 cm) au sommet des cheveux

def mesures(pre='v16'): return A.mesures(*NOMS[pre])
def _place(nom, boite, fig_px, sol_row, W, H):
    """Référence mise à l'échelle (figure semelle -> haut des cheveux = fig_px), semelle sur la ligne sol_row, centrée."""
    b, rsol, cx = A._ref(nom, boite, fig_px, H, W); can = np.full((H, W, 3), 0.16, 'f4'); dy = sol_row - rsol; dx = W // 2 - cx
    ys, xs = max(0, dy), max(0, dx); ye, xe = min(H, dy + b.shape[0]), min(W, dx + b.shape[1])
    if ye > ys and xe > xs: can[ys:ye, xs:xe] = b[ys - dy:ye - dy, xs - dx:xe - dx]
    return can
def _lignes(T, m, row, couleurs=True):
    for z, c in ((m['menton_z'], (0.95, 0.3, 0.2)), (m['sommet_z'], (0.2, 0.6, 1.0)), (A.CLAV, (0.9, 0.85, 0.2))):
        r = row(z)
        if 0 < r < T.shape[0] - 1: T[r - 1:r + 1, :, :] = c
def corps_entier(out, pre='v16', noms=V16, res=(520, 1040), lignes=True):
    P = A.corps_entier(noms, pre, ('face', '34', 'profil', 'dos'), res, clay=False); T = [K.img(p)[..., :3].copy() for p in P]; W, H = res
    m = mesures(pre); sol = m['sommet_z'] - m['hauteur_totale']; ppm = H / (A.CADRE[1] * 100)
    row = lambda z: int(round(H / 2 - (z - A.CADRE[0][2] * 100) * ppm)); rs, rh = row(sol), row(sol + m['avec_cheveux'])
    if lignes:
        for t in T: _lignes(t, m, row)
    refs = [_place(n, b, rs - rh, rs, W, H) for n, b in (('splash_art_final.png', None), A.REF_A)]
    K.save(np.hstack(refs + T), out, quality=88); return out, m
def _buste_vues(pre, noms, res, clay):
    A.RE.reglages() if hasattr(A, 'RE') else None; L = []
    for v in ('face', '34', 'profil', 'dos'):
        p = K.R9 + '\\%s_b_%s%s.png' % (pre, v, '_a' if clay else ''); K.only(*[n for n in noms if n in bpy.data.objects])
        K.render(p, K.cam('C16b_' + v, A.VUES[v], BUSTE[0], BUSTE[1]), res, engine='BLENDER_WORKBENCH' if clay else 'BLENDER_EEVEE_NEXT', clay=clay); L.append(K.img(p)[..., :3].copy())
    return L
def buste(out, res=(420, 420)):
    """Ligne 1 : vue A de référence + v15 (avant). Ligne 2 : splash + v16 (après). Ligne 3 : buste 4 vues de référence + v16 argile.
    Même échelle partout (références mises à la hauteur de la figure du modèle)."""
    W, H = res; ppm = H / (BUSTE[1] * 100); row = lambda z: int(round(H / 2 - (z - BUSTE[0][2] * 100) * ppm)); lignes = []
    for pre, noms, clay, ref in (('v15', V15, False, A.REF_A), ('v16', V16, False, ('splash_art_final.png', None)), ('v16', V16, True, None)):
        m = mesures(pre); sol = m['sommet_z'] - m['hauteur_totale']; fig = int(round(m['avec_cheveux'] * ppm)); T = _buste_vues(pre, noms, res, clay)
        for t in T: _lignes(t, m, row)
        if ref: R = _place(ref[0], ref[1], fig, row(sol), W, H)
        else:
            a = A._charger(K.REFS + '\\buste_4_vues_profils_dos.png'); a = a[:, :int(a.shape[1] * 0.25)]; tmp = K.R9 + '\\_ref_b.png'; K.save(a, tmp)
            k = H / a.shape[0]; R = A._charger(tmp, H, int(a.shape[1] * k)); R = np.pad(R, ((0, 0), (0, max(0, W - R.shape[1])), (0, 0)), constant_values=0.16)[:, :W]
        lignes.append(np.hstack([R] + T))
    K.save(np.vstack(lignes), out, quality=88); return out
