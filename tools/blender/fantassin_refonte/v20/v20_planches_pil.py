"""Fantassin v20 (cloud) : planches finales.
python3 v20_planches_pil.py <rendus r20> <comparaisons (sortie de v20_comparer.py)> <sortie>
- corps entier (caméra de jeu : perspective 80°, 3,9 m, pivot 1,6 m, tangage -10°) : splash | face | 3/4 | profil | dos (bas-polys cuits) ;
- corps entier orthographique (haut-poly) : face | profil | dos ;
- équipement : une rangée par pièce = planche de comparaison (référence | rendu | superposition + IoU)."""
import sys, os, glob
from PIL import Image, ImageDraw, ImageFont
R, CMP, OUT = sys.argv[1:4]
REPO = os.path.abspath(os.path.join(os.path.dirname(__file__), '../../../..'))
SPLASH = os.path.join(REPO, 'design/art/concepts/fantassin_refs_2026-11-25/splash_art_final.png')
F = ImageFont.truetype('/usr/share/fonts/truetype/dejavu/DejaVuSans.ttf', 22); BG = (24, 23, 30)
def h(img, H): return img.resize((max(1, round(img.width * H / img.height)), H), Image.LANCZOS)
def rangee(imgs, H, gap=8):
    imgs = [h(i, H) for i in imgs]; out = Image.new('RGB', (sum(i.width for i in imgs) + gap * (len(imgs) - 1), H), BG); x = 0
    for i in imgs: out.paste(i, (x, 0)); x += i.width + gap
    return out
def titre(img, t):
    out = Image.new('RGB', (img.width, img.height + 36), BG); out.paste(img, (0, 36)); ImageDraw.Draw(out).text((10, 6), t, fill=(235, 235, 240), font=F); return out
def ouvre(n): return Image.open(os.path.join(R, n)).convert('RGB')
def recadre(img, marge=24):
    """Recadre autour du personnage (fond uni du rendu)."""
    import numpy as np
    a = np.asarray(img).astype(int); bg = a[2, 2]; m = (abs(a - bg).sum(2) > 18); ys, xs = m.nonzero()
    if len(xs) == 0: return img
    return img.crop((max(0, xs.min() - marge), max(0, ys.min() - marge), min(img.width, xs.max() + marge), min(img.height, ys.max() + marge)))
os.makedirs(OUT, exist_ok=True)
jeu = [recadre(ouvre('jeu_%s.png' % v)) for v in ('face', '34', 'profil', 'dos') if os.path.exists(os.path.join(R, 'jeu_%s.png' % v))]
if jeu:
    titre(rangee([Image.open(SPLASH).convert('RGB')] + jeu, 1100), 'SPLASH ART  |  v20 bas-polys cuits, caméra de jeu (perspective 80°, 3,9 m, tangage -10°) : face, 3/4, profil, dos').save(os.path.join(OUT, 'fantassin-v20-corps-entier.jpg'), quality=88)
bp = [ouvre('bp_%s.png' % v) for v in ('face', '34', 'profil', 'dos') if os.path.exists(os.path.join(R, 'bp_%s.png' % v))]
if bp: titre(rangee([Image.open(SPLASH).convert('RGB')] + bp, 1100), 'SPLASH ART  |  v20 BAS-POLYS CUITS (GLB d\'essai, orthographique) : face, 3/4, profil, dos').save(os.path.join(OUT, 'fantassin-v20-bas-poly.jpg'), quality=88)
hp = [ouvre('hp_%s.png' % v) for v in ('face', 'profil', 'dos') if os.path.exists(os.path.join(R, 'hp_%s.png' % v))]
if hp: titre(rangee(hp, 1100), 'v20 HAUT-POLY (orthographique) : face, profil, dos').save(os.path.join(OUT, 'fantassin-v20-haut-poly.jpg'), quality=88)
for p in sorted(glob.glob(os.path.join(CMP, 'fantassin-v20-cmp-*.jpg'))):
    Image.open(p).convert('RGB').save(os.path.join(OUT, os.path.basename(p)), quality=88)
print('ok')
