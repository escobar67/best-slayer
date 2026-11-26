"""Contours de profil des references : pour chaque ligne, pixel de peau le plus en avant (silhouette du visage sur le
fond gris). Limite aux lignes ou le visage, et non une meche, fait la silhouette. Ecrit contours.json dans .scratch."""
import sys, json, numpy as np
from PIL import Image
sys.path.insert(0, __file__.rsplit('/', 1)[0]); import v7lib as L
def contour(path, cote, y0, y1):
    a = np.asarray(Image.open(path).convert('RGB')).astype(int)
    bg = np.median(a[y0:y1, -40:] if cote == 'D' else a[y0:y1, :40], axis=(0, 1))
    out = []
    for y in range(y0, y1, 2):
        m = np.abs(a[y] - bg).sum(1) > 45
        # lisse : au moins 6 pixels consecutifs pour ecarter les cheveux isoles
        k = np.convolve(m.astype(int), np.ones(6, int), 'same') >= 6
        xs = np.where(k)[0]
        if len(xs): out.append((int(xs.max() if cote == 'D' else xs.min()), y))
    return out
if __name__ == '__main__':
    d = {'D': contour(L.REFS + '/tete_profil_droit_sain.png', 'D', 575, 1112),
         'G': contour(L.REFS + '/tete_profil_gauche_consume.png', 'G', 585, 1056)}
    json.dump(d, open(L.W7 + '/contours.json', 'w'))
    from PIL import ImageDraw
    for c, f in (('D', 'tete_profil_droit_sain.png'), ('G', 'tete_profil_gauche_consume.png')):
        im = Image.open(L.REFS + '/' + f).convert('RGB'); dr = ImageDraw.Draw(im)
        dr.line(d[c], fill=(255, 255, 0), width=3); im.resize((600, int(600 * im.height / im.width))).save(L.W7 + f'/r/contour_{c}.jpg')
