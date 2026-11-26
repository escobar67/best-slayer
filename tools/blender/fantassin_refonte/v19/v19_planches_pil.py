"""Fantassin v19 (cloud) : planches finales. python3 v19_planches_pil.py <rendus r19> <dossier tmp des comparaisons> <sortie>
- gilet / épaulière : comparaison par superposition (v19_comparer) + gros plans : référence agrandie | haut-poly | bas-poly cuit ;
- corps entier : splash art | face | 3/4 | profil | dos."""
import sys, os, json
from PIL import Image, ImageDraw, ImageFont
R, TMP, OUT = sys.argv[1:4]
REPO = os.path.abspath(os.path.join(os.path.dirname(__file__), '../../../..'))
PL = os.path.join(REPO, 'design/art/concepts/fantassin_refs_2026-11-26/planche_equipement.png')
SPLASH = os.path.join(REPO, 'design/art/concepts/fantassin_refs_2026-11-25/splash_art_final.png')
F = ImageFont.truetype('/usr/share/fonts/truetype/dejavu/DejaVuSans.ttf', 22); BG = (24, 23, 30)
def h(img, H): return img.resize((max(1, round(img.width * H / img.height)), H), Image.LANCZOS)
def rangee(imgs, H, gap=8):
    imgs = [h(i, H) for i in imgs]; out = Image.new('RGB', (sum(i.width for i in imgs) + gap * (len(imgs) - 1), H), BG); x = 0
    for i in imgs: out.paste(i, (x, 0)); x += i.width + gap
    return out
def titre(img, t):
    out = Image.new('RGB', (img.width, img.height + 36), BG); out.paste(img, (0, 36)); ImageDraw.Draw(out).text((10, 6), t, fill=(235, 235, 240), font=F); return out
def empile(rows, gap=10):
    W = max(r.width for r in rows); out = Image.new('RGB', (W, sum(r.height for r in rows) + gap * (len(rows) - 1)), BG); y = 0
    for r in rows: out.paste(r, (0, y)); y += r.height + gap
    return out
pl = Image.open(PL).convert('RGB')
def piece(nom, cmp, boite_zoom, zhp, zbp, sortie, W=2400):
    c = Image.open(os.path.join(TMP, cmp)).convert('RGB'); c = c.resize((W, round(c.height * W / c.width)), Image.LANCZOS)
    z = rangee([pl.crop(boite_zoom), Image.open(os.path.join(R, zhp)).convert('RGB'), Image.open(os.path.join(R, zbp)).convert('RGB')], 760)
    z = titre(z, 'GROS PLAN : référence agrandie  |  haut-poly v19 (relief réel, rivets, piqûres)  |  bas-poly de jeu cuit (atlas 2048)')
    z = z.resize((W, round(z.height * W / z.width)), Image.LANCZOS); empile([c, z]).save(os.path.join(OUT, sortie), quality=88)
piece('gilet', 'cmp_g7.jpg', (400, 470, 520, 600), 'z_g_hp.png', 'z_g_bp.png', 'fantassin-v19-gilet.jpg')
piece('epauliere', 'cmp_e6.jpg', (100, 395, 300, 560), 'z_e_hp.png', 'z_e_bp.png', 'fantassin-v19-epauliere.jpg')
vues = [Image.open(os.path.join(R, 'fin_%s.png' % v)).convert('RGB') for v in ('face', '34', 'profil', 'dos')]
c = titre(rangee([Image.open(SPLASH).convert('RGB')] + vues, 1100), 'SPLASH ART  |  v19 : face, 3/4, profil, dos (gilet et épaulière v19 cuits ; le reste = v17/v18 non retouché)')
c.save(os.path.join(OUT, 'fantassin-v19-corps-entier.jpg'), quality=88)
print('ok')
