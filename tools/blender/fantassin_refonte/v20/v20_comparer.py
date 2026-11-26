"""Fantassin v20 (cloud) : comparaison par SUPERPOSITION rendu / planche pour chaque pièce, même vue, même cadrage.
python3 v20_comparer.py <dossier des rendus cmp_*> <dossier de sortie>
- masque de référence : recadrage de la planche, fond retiré, trous bouchés (v19_comparer.ref_mask) ;
- masque du rendu : alpha du rendu de silhouette ; recalage sur la boîte englobante (échelle isotrope = hauteur ; centre) ;
- IoU de silhouette ; planche : référence | rendu recalé | superposition (rouge = rendu, vert = référence).
"""
import sys, os, json, numpy as np, cv2
HERE = os.path.dirname(os.path.abspath(__file__)); sys.path.insert(0, os.path.join(HERE, '..', 'v19'))
import v19_comparer as C19
import v20_trace as TR
REPO = os.path.abspath(os.path.join(HERE, '../../../..'))
PL = cv2.imread(os.path.join(REPO, 'design/art/concepts/fantassin_refs_2026-11-26/planche_equipement.png'))
T19 = json.load(open(os.path.join(HERE, '..', 'v19', 'v19_trace.json'), encoding='utf-8'))
def crop(piece):
    if piece in ('gilet', 'epauliere'): return T19[piece]['recadrage_planche']
    return TR.CROPS[piece]
def un(piece, col, sil, out, E=3):
    x0, y0, x1, y1 = crop(piece); ref = PL[y0:y1, x0:x1].copy(); rm = C19.ref_mask(ref)
    s = cv2.imread(sil, cv2.IMREAD_UNCHANGED); sm = (s[..., 3] > 127).astype(np.uint8); c = cv2.imread(col)
    (c2, m2), M = C19.recaler([c, sm], rm, iso=True, interp=cv2.INTER_AREA); (c3, m3), _ = C19.recaler([c, sm], rm, iso=False, interp=cv2.INTER_AREA)
    res = dict(piece=piece, iou_iso=round(C19.iou(m2, rm), 3), iou_boite=round(C19.iou(m3, rm), 3))
    E = max(1, int(round(700 / max(ref.shape[:2])))) if E == 'auto' else E
    up = lambda a: cv2.resize(a, None, fx=E, fy=E, interpolation=cv2.INTER_CUBIC)
    R, C2 = up(ref), up(c2); RM, M2 = up(rm * 255), up(m2 * 255)
    cr, _ = cv2.findContours((M2 > 127).astype(np.uint8), cv2.RETR_EXTERNAL, cv2.CHAIN_APPROX_NONE); cg, _ = cv2.findContours((RM > 127).astype(np.uint8), cv2.RETR_EXTERNAL, cv2.CHAIN_APPROX_NONE)
    ov = cv2.addWeighted(R, 0.55, C2, 0.45, 0); cv2.drawContours(ov, cr, -1, (40, 40, 255), 2); cv2.drawContours(ov, cg, -1, (60, 230, 60), 2)
    vert = R.shape[1] < R.shape[0] * 1.6
    G = np.full((R.shape[0], 8, 3), 30, np.uint8) if vert else np.full((8, R.shape[1], 3), 30, np.uint8)
    pl = np.hstack([R, G, C2, G, ov]) if vert else np.vstack([R, G, C2, G, ov])
    bande = np.full((64, pl.shape[1], 3), 24, np.uint8)
    cv2.putText(bande, '%s | REFERENCE (planche) | RENDU v20 haut-poly (meme vue) | SUPERPOSITION rouge = rendu, vert = reference' % piece.upper(), (8, 24), 0, 0.5, (230, 230, 235), 1, cv2.LINE_AA)
    cv2.putText(bande, 'IoU silhouette %.3f (echelle isotrope) / %.3f (boite)' % (res['iou_iso'], res['iou_boite']), (8, 50), 0, 0.55, (120, 230, 255), 1, cv2.LINE_AA)
    pl = np.vstack([bande, pl]); cv2.imwrite(out, pl, [cv2.IMWRITE_JPEG_QUALITY, 88]); return res
def main(d, sortie):
    os.makedirs(sortie, exist_ok=True); out = []
    for piece in ('gilet', 'epauliere', 'cape', 'jupe', 'pantalon', 'botte_g', 'botte_d', 'brassard', 'bandage', 'epee', 'lames'):
        c, s = os.path.join(d, 'cmp_%s_col.png' % piece), os.path.join(d, 'cmp_%s_sil.png' % piece)
        if os.path.exists(c) and os.path.exists(s):
            out.append(un(piece, c, s, os.path.join(sortie, 'fantassin-v20-cmp-%s.jpg' % piece.replace('_', '-')), E=3 if piece not in ('epee', 'lames') else 2))
    print(json.dumps(out, ensure_ascii=False)); json.dump(out, open(os.path.join(sortie, 'fantassin-v20-iou.json'), 'w'), ensure_ascii=False, indent=1); return out
if __name__ == '__main__': main(sys.argv[1], sys.argv[2])
