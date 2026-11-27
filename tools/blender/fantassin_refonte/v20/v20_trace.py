"""Fantassin v20 (cloud) : DÉCALQUE automatique de la planche d'équipement -> v20_trace.json + masques PNG.
Pour chaque pièce : recadrage (coordonnées de la planche), contour de silhouette (fond uni retiré, polygone simplifié à 0,8 px :
les dents des bords déchirés sont gardées), trous (fond visible à l'intérieur : trous de la cape), régions par couleur :
lueur turquoise (émission), doublure bordeaux, laiton, pierre grise. Les masques de lueur sont enregistrés tels quels
(`v20_masque_<piece>_<region>.png`, recadrage) et projetés ensuite sur le haut-poly dans Blender (attribut `lum`).
    python3 v20_trace.py
"""
import os, json, numpy as np, cv2
HERE = os.path.dirname(os.path.abspath(__file__)); REPO = os.path.abspath(os.path.join(HERE, '../../../..'))
PL = cv2.imread(os.path.join(REPO, 'design/art/concepts/fantassin_refs_2026-11-26/planche_equipement.png'))
BG = np.array([51, 42, 43], np.float32)
CROPS = dict(epee=(30, 75, 1110, 310), lames=(1115, 35, 1770, 370), cape=(575, 380, 850, 860), jupe=(842, 392, 1092, 845),
             brassard=(1095, 455, 1190, 665), bandage=(1190, 525, 1268, 650), pantalon=(1268, 392, 1488, 842),
             botte_g=(1490, 490, 1625, 842), botte_d=(1620, 490, 1760, 842))

def masque(c, tol=10):
    f = cv2.GaussianBlur(c.astype(np.float32), (3, 3), 0); d = np.linalg.norm(f - BG, axis=2); fg = (d > tol).astype(np.uint8)
    fg = cv2.morphologyEx(fg, cv2.MORPH_OPEN, np.ones((2, 2), np.uint8)); n, l, st, _ = cv2.connectedComponentsWithStats(fg)
    keep = np.zeros_like(fg)
    for k in range(1, n):
        if st[k, 4] > 0.02 * fg.sum(): keep[l == k] = 1
    return keep
def contours(m, eps=0.8, aire=30):
    cs, hi = cv2.findContours(m, cv2.RETR_CCOMP, cv2.CHAIN_APPROX_NONE); ext, trous = [], []
    if hi is None: return ext, trous
    for c, h in zip(cs, hi[0]):
        if cv2.contourArea(c) < aire: continue
        p = cv2.approxPolyDP(c, eps, True)[:, 0, :].tolist()
        (trous if h[3] >= 0 else ext).append(p)
    return ext, trous
def regions(c):
    hsv = cv2.cvtColor(c, cv2.COLOR_BGR2HSV); H, S, V = [hsv[..., i].astype(int) for i in range(3)]
    return dict(lueur=((H > 78) & (H < 102) & (S > 110) & (V > 150)),
                bordeaux=(((H > 160) | (H < 10)) & (S > 35) & (V > 45)),
                laiton=((H > 12) & (H < 32) & (S > 70) & (V > 70)),
                pierre=((S < 40) & (V > 95)))

def main():
    out = dict(planche='design/art/concepts/fantassin_refs_2026-11-26/planche_equipement.png', pieces={})
    for nom, (x0, y0, x1, y1) in CROPS.items():
        c = PL[y0:y1, x0:x1]; m = masque(c); ext, trous = contours(m); R = regions(c); d = dict(recadrage=[x0, y0, x1, y1])
        d['silhouette'] = [[[p[0] + x0, p[1] + y0] for p in e] for e in ext]
        d['trous'] = [[[p[0] + x0, p[1] + y0] for p in t] for t in trous]
        for k, r in R.items():
            r = (r & (m > 0)).astype(np.uint8)
            if k == 'bordeaux': r = cv2.morphologyEx(r, cv2.MORPH_CLOSE, np.ones((7, 7), np.uint8))
            d['px_' + k] = int(r.sum())
            if r.sum() > 40:
                cv2.imwrite(os.path.join(HERE, 'v20_masque_%s_%s.png' % (nom, k)), r * 255)
                e2, _ = contours(r, 1.0, 60); d[k] = [[[p[0] + x0, p[1] + y0] for p in e] for e in e2]
        out['pieces'][nom] = d
    json.dump(out, open(os.path.join(HERE, 'v20_trace.json'), 'w'), ensure_ascii=False)
    for n, d in out['pieces'].items():
        print(n, 'sil', [len(s) for s in d['silhouette']], 'trous', len(d['trous']), {k: d[k] for k in d if k.startswith('px_')})
if __name__ == '__main__': main()
