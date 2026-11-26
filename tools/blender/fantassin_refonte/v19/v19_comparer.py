"""Fantassin v19 (cloud) : comparaison par SUPERPOSITION rendu / référence, même cadrage, même échelle.
python3 v19_comparer.py <piece gilet|epauliere> <sil.png> <col.png> <sortie.jpg> [ids.png]
- masque de référence : recadrage de la planche, fond uni retiré (écart de couleur au fond), trous bouchés ;
- masque du rendu : alpha du rendu de silhouette (vue de la planche, orthographique) ;
- recalage : boîte englobante du rendu sur celle de la référence (échelle isotrope = hauteur ; centre) ; IoU de silhouette ;
  IoU par plaque : polygones relevés (v19_trace.json) contre le rendu des identifiants (une couleur par objet) si fourni ;
- boucle (gilet) : barycentre des pixels laiton du rendu vs centre relevé, en % de la largeur et de la hauteur de la pièce.
"""
import sys, os, json, numpy as np, cv2
HERE = os.path.dirname(os.path.abspath(__file__)); REPO = os.path.abspath(os.path.join(HERE, '../../../..'))
PL = os.path.join(REPO, 'design/art/concepts/fantassin_refs_2026-11-26/planche_equipement.png')
TR = json.load(open(os.path.join(HERE, 'v19_trace.json'), encoding='utf-8'))

def ref_mask(im, tol=9):
    f = im.astype(np.float32); h, w = f.shape[:2]
    bg = np.median(np.concatenate([f[:3].reshape(-1, 3), f[-3:].reshape(-1, 3), f[:, :3].reshape(-1, 3), f[:, -3:].reshape(-1, 3)]), 0)
    d = np.linalg.norm(cv2.GaussianBlur(f, (3, 3), 0) - bg, axis=2); fg = (d > tol).astype(np.uint8)
    fg = cv2.morphologyEx(fg, cv2.MORPH_CLOSE, np.ones((5, 5), np.uint8)); ff = (1 - fg).astype(np.uint8); m = np.zeros((h + 2, w + 2), np.uint8)
    for p in [(0, 0), (w - 1, 0), (0, h - 1), (w - 1, h - 1)]: cv2.floodFill(ff, m, p, 2)
    out = (ff != 2).astype(np.uint8); n, l, st, _ = cv2.connectedComponentsWithStats(out); k = 1 + np.argmax(st[1:, 4]); return (l == k).astype(np.uint8)
def bbox(m):
    ys, xs = np.nonzero(m); return xs.min(), ys.min(), xs.max() + 1, ys.max() + 1
def recaler(src, ref_m, iso=True, interp=cv2.INTER_NEAREST):
    """Transforme l'image source (rendu) pour que la boîte de son masque tombe sur celle de la référence."""
    sm = src[1]; x0, y0, x1, y1 = bbox(sm); X0, Y0, X1, Y1 = bbox(ref_m)
    sy = (Y1 - Y0) / (y1 - y0); sx = sy if iso else (X1 - X0) / (x1 - x0)
    cx, cy = (x0 + x1) / 2, (y0 + y1) / 2; CX, CY = (X0 + X1) / 2, (Y0 + Y1) / 2
    M = np.float32([[sx, 0, CX - sx * cx], [0, sy, CY - sy * cy]]); H, W = ref_m.shape
    return [cv2.warpAffine(a, M, (W, H), flags=interp) for a in src[:1]] + [cv2.warpAffine(sm, M, (W, H), flags=cv2.INTER_NEAREST)], M
def iou(a, b): a, b = a > 0, b > 0; return float((a & b).sum() / max((a | b).sum(), 1))

def main(piece, sil, col, out, ids=None, echelle=3):
    x0, y0, x1, y1 = TR[piece]['recadrage_planche']; pl = cv2.imread(PL); ref = pl[y0:y1, x0:x1].copy(); rm = ref_mask(ref)
    s = cv2.imread(sil, cv2.IMREAD_UNCHANGED); sm = (s[..., 3] > 127).astype(np.uint8); c = cv2.imread(col)
    (c2, m2), M = recaler([c, sm], rm, iso=True, interp=cv2.INTER_AREA); (c3, m3), _ = recaler([c, sm], rm, iso=False, interp=cv2.INTER_AREA)
    res = dict(piece=piece, iou_silhouette_iso=round(iou(m2, rm), 3), iou_silhouette_boite=round(iou(m3, rm), 3))
    if ids:
        I = cv2.imread(ids); I2 = cv2.warpAffine(I, M, (rm.shape[1], rm.shape[0]), flags=cv2.INTER_NEAREST)
        res['plaques'] = iou_plaques(piece, I2, m2, json.load(open(os.path.splitext(ids)[0] + '.json')))
        res['plaques_moyenne'] = round(float(np.mean(list(res['plaques'].values()))), 3)
    if piece == 'gilet':
        hsv = cv2.cvtColor(c2, cv2.COLOR_BGR2HSV); lai = (hsv[..., 0] > 12) & (hsv[..., 0] < 32) & (hsv[..., 1] > 90) & (hsv[..., 2] > 70) & (m2 > 0)
        X0, Y0, X1, Y1 = bbox(rm)
        if lai.sum() > 20:
            ys, xs = np.nonzero(lai); bc = (xs.mean(), ys.mean())
            r = TR['gilet']['boucle']['centre']; f = lambda v: round(float(v), 1)
            res['boucle'] = dict(rendu_pct=[f((bc[0] - X0) / (X1 - X0) * 100), f((bc[1] - Y0) / (Y1 - Y0) * 100)], ref_pct=[f((r[0] - X0) / (X1 - X0) * 100), f((r[1] - Y0) / (Y1 - Y0) * 100)])
    # planche : référence | rendu recalé | superposition (contour du rendu en rouge sur la référence, contour réf en vert sur le rendu)
    E = echelle; up = lambda a: cv2.resize(a, None, fx=E, fy=E, interpolation=cv2.INTER_CUBIC)
    R, C2 = up(ref), up(c2); RM, M2 = up(rm * 255), up(m2 * 255)
    cr, _ = cv2.findContours((M2 > 127).astype(np.uint8), cv2.RETR_EXTERNAL, cv2.CHAIN_APPROX_NONE); cg, _ = cv2.findContours((RM > 127).astype(np.uint8), cv2.RETR_EXTERNAL, cv2.CHAIN_APPROX_NONE)
    ov = cv2.addWeighted(R, 0.55, C2, 0.45, 0); cv2.drawContours(ov, cr, -1, (40, 40, 255), 2); cv2.drawContours(ov, cg, -1, (60, 230, 60), 2)
    if piece == 'gilet' and 'boucle' in res:
        X0, Y0, X1, Y1 = bbox(rm); rp = res['boucle']['ref_pct']; bp = res['boucle']['rendu_pct']
        for p, col_ in ((rp, (60, 230, 60)), (bp, (40, 40, 255))):
            q = (int((X0 + p[0] / 100 * (X1 - X0)) * E), int((Y0 + p[1] / 100 * (Y1 - Y0)) * E)); cv2.drawMarker(ov, q, col_, cv2.MARKER_CROSS, 26, 3)
    G = np.full((R.shape[0], 8, 3), 30, np.uint8); planche = np.hstack([R, G, C2, G, ov]); bande = np.full((70, planche.shape[1], 3), 24, np.uint8)
    txt1 = 'REFERENCE (planche)  |  RENDU v19 (meme vue, recale sur la boite)  |  SUPERPOSITION : rouge = rendu, vert = reference'
    txt2 = 'IoU silhouette %.3f (echelle isotrope)  /  %.3f (boite)' % (res['iou_silhouette_iso'], res['iou_silhouette_boite'])
    if 'plaques_moyenne' in res: txt2 += '   IoU plaques (moy.) %.3f' % res['plaques_moyenne']
    if 'boucle' in res: txt2 += '   boucle : ref %.1f / %.1f %%  rendu %.1f / %.1f %% (x / y)' % tuple(res['boucle']['ref_pct'] + res['boucle']['rendu_pct'])
    cv2.putText(bande, txt1, (10, 28), 0, 0.62, (230, 230, 235), 1, cv2.LINE_AA); cv2.putText(bande, txt2, (10, 58), 0, 0.62, (120, 230, 255), 1, cv2.LINE_AA)
    planche = np.vstack([bande, planche]); cv2.imwrite(out, planche, [cv2.IMWRITE_JPEG_QUALITY, 90]); print(json.dumps(res, ensure_ascii=False)); return res

def _srgb(c):
    c = np.asarray(c, float) / 255.0; c = np.where(c <= 0.0031308, 12.92 * c, 1.055 * np.power(c, 1 / 2.4) - 0.055); return c * 255
def iou_plaques(piece, I2, m2, leg):
    """IoU par plaque / dalle : pixels du rendu d'identifiants (couleur la plus proche de la légende) contre le polygone relevé,
    restreint de part et d'autre à ce qui est VISIBLE (on retire les pixels où le rendu montre une pièce posée au-dessus :
    bandoulières, boucle, rivets, plaques de couche supérieure)."""
    cle = 'pieces' if piece == 'gilet' else 'dalles'; noms = list(leg.keys())
    # le rendu d'identifiants sort désaturé par la gestion des couleurs : classement par TEINTE la plus proche
    def teinte(rgb):
        h = cv2.cvtColor(np.uint8(np.clip(rgb, 0, 255)).reshape(-1, 1, 3), cv2.COLOR_RGB2HSV_FULL)[:, 0, 0].astype(float); return h
    H = teinte(np.array([leg[n] for n in noms])); hp_ = teinte(I2[..., ::-1].reshape(-1, 3))
    d = np.abs(hp_[:, None] - H[None]); d = np.minimum(d, 256 - d); k = d.argmin(1); e = d.min(1)
    lab = np.where((e < 6) & (m2.ravel() > 0), k, -1).reshape(m2.shape)
    def piece_de(obj):
        for nom in TR[piece][cle]:
            if piece == 'gilet' and obj == 'G19_%s_F_HP' % nom: return nom
            if piece == 'epauliere' and obj == 'E19_DALLE_%s_HP' % nom: return nom
        return None
    couche = {nom: d['couche'] for nom, d in TR[piece][cle].items()}; out = {}
    for nom, d in TR[piece][cle].items():
        idx = [i for i, o in enumerate(noms) if piece_de(o) == nom]
        if not idx: continue
        dessus = [i for i, o in enumerate(noms) if (piece_de(o) is None and not o.startswith(('G19_BASE', 'G19_COL', 'E19_JOINT'))) or (piece_de(o) and couche[piece_de(o)] > couche[nom])]
        pm = np.zeros(m2.shape, np.uint8); cv2.fillPoly(pm, [np.array(d['contour'], np.int32)], 1)
        cache = np.isin(lab, dessus); rm = (lab == idx[0]) & ~cache; pv = (pm > 0) & ~cache
        out[nom] = round(iou(rm, pv), 3)
    return out

if __name__ == '__main__':
    a = sys.argv; main(a[1], a[2], a[3], a[4], a[5] if len(a) > 5 else None)
