"""v16 : mesures au pixel, identiques pour la référence et le rendu (silhouette de face, même hauteur de figure).
Largeur horizontale des bras ligne par ligne (bras gauche / droit de l'image), en millièmes de la hauteur de la figure
(semelle -> haut des cheveux). Les bras de la vue A et du modèle ont presque le même angle (27° / 25° de la verticale)."""
import numpy as np
import v16pc as P16
K = P16.K

def silhouette(a, seuil=0.12):
    """Masque figure : écart à la couleur du coin (fond uni)."""
    return np.abs(a[..., :3] - a[4, 4, :3]).sum(2) > seuil
def segments(row):
    x = np.flatnonzero(np.diff(np.r_[0, row.astype(int), 0]))
    return [(int(x[i]), int(x[i + 1]) - 1) for i in range(0, len(x), 2) if x[i + 1] - x[i] > 2]
def profil_bras(a, pas=0.01, seuil=0.12):
    """[(fraction de hauteur depuis le haut, largeur bras gauche image, largeur bras droit image)] en millièmes de H.
    Une ligne compte quand le bras est séparé du torse (au moins 3 segments)."""
    m = silhouette(a, seuil); r = np.flatnonzero(m.any(1)); y0, y1 = r.min(), r.max(); H = float(y1 - y0); L = []
    for f in np.arange(0.0, 1.0, pas):
        y = int(y0 + f * H); s = segments(m[y])
        if len(s) >= 3: L.append((round(float(f), 3), round(1000 * (s[0][1] - s[0][0]) / H, 1), round(1000 * (s[-1][1] - s[-1][0]) / H, 1)))
    return L
def resume(L, bandes=(('haut du bras', 0.20, 0.34), ('avant-bras', 0.34, 0.45), ('poignet', 0.45, 0.52))):
    """Max (bras, avant-bras) et min (poignet) par bande de hauteur, pour chaque bras de l'image."""
    R = {}
    for nom, f0, f1 in bandes:
        v = [x for x in L if f0 <= x[0] < f1]
        if not v: R[nom] = None; continue
        g = [x[1] for x in v]; d = [x[2] for x in v]; op = min if nom == 'poignet' else max
        R[nom] = (op(g), op(d))
    return R
def ref_A():
    import v15_assemblage as A
    a = A._charger(K.REFS + '\\corps_T_et_A_face.png'); x0, y0, x1, y1 = A.REF_A[1]; return a[y0:y1, x0:x1]

def sections(nom, pas=(('biceps', 'haut', 0.58), ('deltoide', 'haut', 0.12), ('avant-bras', 'avant', 0.25), ('poignet', 'avant', 0.93))):
    """Largeur (vers l'extérieur, vue de face) et épaisseur (avant-arrière) de la peau des bras, en cm, aux niveaux donnés de l'os
    (t = 0 épaule / coude, 1 coude / poignet). Moyenne des deux bras."""
    import bpy, v16_corps as C
    o = bpy.data.objects[nom]; Q = P16.P(o); sk = P16.peau(o); S = Q[sk]; J = C.articulations(); R = {}
    for lib, seg, t0 in pas:
        L = []
        for s in (1, -1):
            e, c, w, _ = J[s]; a, b = (e, c) if seg == 'haut' else (c, w); u, f, l, Lg = C.repere(a, b, s)
            t = (S - a) @ u / Lg; off = S - a - np.outer(t * Lg, u); m = (np.abs(t - t0) < 0.025) & (np.linalg.norm(off, axis=1) < 10) & (S[:, 0] * s > 14)
            if m.sum() < 4: continue
            x = off[m] @ l; y = off[m] @ f; L.append((x.max() - x.min(), y.max() - y.min()))
        if L: L = np.array(L).mean(0); R[lib] = (round(float(L[0]), 1), round(float(L[1]), 1))
    return R
