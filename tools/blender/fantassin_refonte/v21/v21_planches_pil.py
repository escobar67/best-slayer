"""Fantassin v21 (cloud) : planches avant / après du cou, à partir des rendus des GLB d'essai (`v21_rendu.tout`).
python3 v21_planches_pil.py <rendus r21> <sortie> [mesures.json]
- fantassin-v21-cou-gros-plans.jpg : références (buste 4 vues) puis v20 (avant) et v21 (après) : face, 3/4, profil, dos ;
- fantassin-v21-cou-camera-jeu.jpg : caméra de jeu (80°, 3,9 m, -10°), tête recadrée : v20 / v21 + corps entier v21 ;
- fantassin-v21-cou-argile.jpg : peau seule (argile) v20 / v21, face / profil, grille 1 cm (rouge = 5 cm en hauteur)."""
import sys, os, json
from PIL import Image, ImageDraw, ImageFont
R, OUT = sys.argv[1:3]; MES = json.load(open(sys.argv[3])) if len(sys.argv) > 3 else None
REPO = os.path.abspath(os.path.join(os.path.dirname(__file__), '../../../..'))
BUSTE = os.path.join(REPO, 'design/art/concepts/fantassin_refs_2026-11-25/buste_4_vues_profils_dos.png')
SPLASH = os.path.join(REPO, 'design/art/concepts/fantassin_refs_2026-11-25/splash_art_final.png')
F = ImageFont.truetype('/usr/share/fonts/truetype/dejavu/DejaVuSans.ttf', 24); BG = (24, 23, 30)
VUES = ('face', '34', 'profil', 'dos')
def h(img, H): return img.resize((max(1, round(img.width * H / img.height)), H), Image.LANCZOS)
def rangee(imgs, H, gap=8):
    imgs = [h(i, H) for i in imgs]; out = Image.new('RGB', (sum(i.width for i in imgs) + gap * (len(imgs) - 1), H), BG); x = 0
    for i in imgs: out.paste(i, (x, 0)); x += i.width + gap
    return out
def titre(img, t):
    out = Image.new('RGB', (img.width, img.height + 40), BG); out.paste(img, (0, 40)); ImageDraw.Draw(out).text((10, 7), t, fill=(235, 235, 240), font=F); return out
def pile(imgs, gap=10):
    W = max(i.width for i in imgs); out = Image.new('RGB', (W, sum(i.height for i in imgs) + gap * (len(imgs) - 1)), BG); y = 0
    for i in imgs: out.paste(i, (0, y)); y += i.height + gap
    return out
def recadre(img, marge=30):
    import numpy as np
    a = np.asarray(img).astype(int); bg = a[2, 2]; m = (abs(a - bg).sum(2) > 18); ys, xs = m.nonzero()
    if len(xs) == 0: return img
    return img.crop((max(0, xs.min() - marge), max(0, ys.min() - marge), min(img.width, xs.max() + marge), min(img.height, ys.max() + marge)))
def ouvre(n):
    p = os.path.join(R, n); return Image.open(p).convert('RGB') if os.path.exists(p) else None
os.makedirs(OUT, exist_ok=True)
L = []
L.append(titre(rangee([Image.open(BUSTE).convert('RGB')], 520), 'RÉFÉRENCE : buste 4 vues (cou ≈ 12-13 cm sous l\'oreille, trapèzes qui montent vers le col)'))
for tag, t in (('v20', 'AVANT v20 (GLB d\'essai) : tête sans texture peinte, cou évasé, écharpe noire'), ('v21', 'APRÈS v21 (GLB d\'essai) : tête peinte, cou affiné et continu, écharpe recuite')):
    ims = [ouvre('%s_gp_%s.png' % (tag, v)) for v in VUES]
    if all(ims): L.append(titre(rangee(ims, 520), t + '  —  face, 3/4, profil, dos'))
pile(L).save(os.path.join(OUT, 'fantassin-v21-cou-gros-plans.jpg'), quality=88)
L = []
for tag, t in (('v20', 'AVANT v20'), ('v21', 'APRÈS v21')):
    ims = [ouvre('%s_jeuzoom_%s.png' % (tag, v)) for v in VUES]
    if all(ims): L.append(titre(rangee(ims, 560), t + '  —  caméra de jeu (FOV 80°, 3,9 m, tangage -10°), tête agrandie : face, 3/4, profil, dos'))
c = [ouvre('v20_jeu_face.png'), ouvre('v21_jeu_face.png')]
if all(c): c = [recadre(x) for x in c]; L.append(titre(rangee([Image.open(SPLASH).convert('RGB')] + c, 760), 'SPLASH  |  caméra de jeu, corps entier (recadré) : v20  |  v21'))
pile(L).save(os.path.join(OUT, 'fantassin-v21-cou-camera-jeu.jpg'), quality=88)
L = []
for tag, t in (('v20', 'AVANT v20'), ('v21', 'APRÈS v21')):
    ims = [ouvre('%s_argile_%s.png' % (tag, v)) for v in ('face', 'profil', 'dos')]
    if all(ims): L.append(titre(rangee(ims, 560), t + '  —  peau seule (argile, orthographique), grille 1 cm, rouge = 5 cm'))
if MES:
    txt = ' ; '.join('%s : %s' % (k, v) for k, v in MES.items()); L.append(titre(Image.new('RGB', (1700, 10), BG), txt[:150]))
if L: pile(L).save(os.path.join(OUT, 'fantassin-v21-cou-argile.jpg'), quality=88)
print('ok')
