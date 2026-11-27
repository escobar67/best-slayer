"""Fantassin v22 : IoU de silhouette de l'épée (rendu orthographique calé pixel pour pixel, alpha) contre le décalque de la planche
(`v22_epee_<vue>_sil.png`), + planche de comparaison référence | rendu | superposition (vert = planche seule, rouge = rendu seul).
    python3 v22_iou_epee.py <dossier rendus> <dossier décalque> <tag> <sortie.jpg>
"""
import sys, os, json, numpy as np
from PIL import Image, ImageDraw, ImageFont
REF = os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', '..', '..', '..', 'design', 'art', 'concepts', 'fantassin_refs_2026-11-27', 'epee_3_vues.png')
VUES = {'face': (0, 282), 'dos': (282, 560), 'profil': (560, 724)}
def iou(rd, tr, tag):
    out = {}; ref = Image.open(REF).convert('RGB'); lignes = []
    for v, (y0, y1) in VUES.items():
        A = np.array(Image.open(os.path.join(rd, 'epee_%s_%s.png' % (tag, v))).convert('RGBA'))
        R = np.array(Image.open(os.path.join(tr, 'v22_epee_%s_sil.png' % v))) > 127
        from scipy.ndimage import binary_fill_holes; R = binary_fill_holes(R)      # trous du masque (reflets sombres) bouchés
        if A.shape[0] != R.shape[0]:
            A = np.array(Image.fromarray(A).resize((R.shape[1], R.shape[0]), Image.LANCZOS))
        M = A[..., 3] > 127; i = (M & R).sum(); u = (M | R).sum(); out[v] = round(float(i / u), 3)
        cr = ref.crop((300, y0, 1875, y1)); fond = Image.new('RGB', cr.size, (37, 37, 43)); rend = Image.fromarray(A).convert('RGBA'); fond.paste(rend, (0, 0), rend)
        sup = np.zeros(R.shape + (3,), np.uint8); sup[R & ~M] = (40, 200, 60); sup[M & ~R] = (220, 50, 50); sup[M & R] = (150, 150, 150)
        lignes.append((v, cr, fond, Image.fromarray(sup)))
    return out, lignes
def planche(lignes, scores, sortie, titre):
    W = 1575; H = sum(3 * c.size[1] + 40 for _, c, _, _ in lignes) + 60; im = Image.new('RGB', (W, H), (20, 20, 24)); d = ImageDraw.Draw(im)
    try: f = ImageFont.truetype('DejaVuSans.ttf', 22)
    except Exception: f = ImageFont.load_default()
    d.text((10, 15), titre, fill=(230, 230, 230), font=f); y = 60
    for v, a, b, c in lignes:
        d.text((10, y + 2), '%s — planche | rendu | superposition (vert : planche seule, rouge : rendu seul)  IoU %.3f' % (v, scores[v]), fill=(200, 200, 200), font=f); y += 34
        for x in (a, b, c): im.paste(x, (0, y)); y += x.size[1]
        y += 6
    im.save(sortie, quality=90); return sortie
if __name__ == '__main__':
    rd, tr, tag, so = sys.argv[1:5]; s, l = iou(rd, tr, tag); print(s); planche(l, s, so, 'Épée v22 (%s) vs epee_3_vues.png — IoU face %.3f / dos %.3f / profil %.3f' % (tag, s['face'], s['dos'], s['profil']))
