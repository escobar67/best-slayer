"""Fantassin v18 : assemblage des quatre planches (côté cloud, PIL) à partir des rendus `r18/pl_*.png` du PC.
python3 v18_planches_pil.py <dossier_rendus> <dossier_sortie>"""
import sys, os
from PIL import Image, ImageDraw, ImageFont
R, OUT = sys.argv[1], sys.argv[2]
REPO = os.path.abspath(os.path.join(os.path.dirname(__file__), '../../../..'))
SPLASH = os.path.join(REPO, 'design/art/concepts/fantassin_refs_2026-11-25/splash_art_final.png')
EQ = os.path.join(REPO, 'design/art/concepts/fantassin_refs_2026-11-26/planche_equipement.png')
F = ImageFont.truetype('/usr/share/fonts/truetype/dejavu/DejaVuSans.ttf', 22); FB = ImageFont.truetype('/usr/share/fonts/truetype/dejavu/DejaVuSans-Bold.ttf', 26)
BG = (24, 23, 30)
def im(n): return Image.open(os.path.join(R, 'pl_%s.png' % n)).convert('RGB')
def h(img, H): return img.resize((max(1, round(img.width * H / img.height)), H), Image.LANCZOS)
def rangee(imgs, H, gap=6):
    imgs = [h(i, H) for i in imgs]; W = sum(i.width for i in imgs) + gap * (len(imgs) - 1); out = Image.new('RGB', (W, H), BG); x = 0
    for i in imgs: out.paste(i, (x, 0)); x += i.width + gap
    return out
def legende(img, txts, top=True, size=34):
    out = Image.new('RGB', (img.width, img.height + size), BG); out.paste(img, (0, size if top else 0)); d = ImageDraw.Draw(out)
    for x, t in txts: d.text((x, 4 if top else img.height + 4), t, fill=(225, 225, 230), font=F)
    return out
def empile(rows, gap=10):
    W = max(r.width for r in rows); H = sum(r.height for r in rows) + gap * (len(rows) - 1); out = Image.new('RGB', (W, H), BG); y = 0
    for r in rows: out.paste(r, ((W - r.width) // 2, y)); y += r.height + gap
    return out
def titre(img, t):
    out = Image.new('RGB', (img.width, img.height + 44), BG); out.paste(img, (0, 44)); ImageDraw.Draw(out).text((12, 8), t, fill=(240, 240, 245), font=FB); return out
def etiquettes(imgs, noms, H):
    r = rangee(imgs, H); xs = []; x = 0
    for i in imgs: w = round(i.width * H / i.height); xs.append(x + 8); x += w + 6
    return legende(r, list(zip(xs, noms)))
sp = Image.open(SPLASH).convert('RGB'); eq = Image.open(EQ).convert('RGB')
# 1. corps entier
H = 1000; haut = etiquettes([sp] + [im('fin_' + v) for v in ('face', '34', 'profil', 'dos')], ['splash art', 'v18 face', 'v18 3/4', 'v18 profil', 'v18 dos'], H)
bas = h(eq, round(haut.width * eq.height / eq.width)) if False else eq.resize((haut.width, round(haut.width * eq.height / eq.width)), Image.LANCZOS)
p = titre(empile([haut, legende(bas, [(8, 'planche d\'équipement (référence) — gilet et épaulière v18 = bas-polys de jeu cuits ; cape, jupe, pantalon, bottes, bracelets = v17 ajustés au corps (non retravaillés)')])]),
          'Fantassin v18 — corps athlétique + gilet + épaulière (bas-poly cuit)')
p.save(os.path.join(OUT, 'fantassin-v18-corps-entier.jpg'), quality=86)
# 2. gilet
rg = eq.crop((365, 400, 565, 700)); H = 700
l1 = etiquettes([rg, im('g_hp_face'), im('g_hp_34'), im('g_hp_dos')], ['référence (planche)', 'haut-poly face', 'haut-poly 3/4', 'haut-poly dos'], H)
zr = eq.crop((430, 520, 530, 620))
l2 = etiquettes([zr, im('g_hp_zoom'), im('g_bp_zoom'), im('g_hp_zoom2')], ['réf. plastron (zoom)', 'haut-poly gros plan', 'bas-poly cuit, même cadrage', 'haut-poly : boucle, œillets, piqûres'], 600)
l3 = etiquettes([rg, im('g_bp_face')], ['référence', 'bas-poly de jeu (4 680 tris) + atlas 2048 cuit'], H)
titre(empile([l1, l2, l3]), 'Gilet v18 — haut-poly ≈ 309 000 tris (plaques, sangles, 43 rivets, 3 722 points de couture) -> bas-poly 4 680 tris').save(os.path.join(OUT, 'fantassin-v18-gilet.jpg'), quality=86)
# 3. épaulière
re_ = eq.crop((30, 395, 370, 665)); rs = sp.crop((520, 260, 880, 460)); H = 640
l1 = etiquettes([re_, im('e_hp_34c'), im('e_hp_face'), im('e_hp_profil')], ['référence (planche)', 'haut-poly 3/4 (porté)', 'haut-poly face (porté)', 'haut-poly profil (porté)'], H)
l2 = etiquettes([rs, im('e_hp_zoom'), im('e_bp_zoom'), im('e_bp_34c')], ['splash art', 'haut-poly gros plan', 'bas-poly cuit, même cadrage', 'bas-poly cuit 3/4 (porté)'], 600)
titre(empile([l1, l2]), 'Épaulière v18 — 5 dalles, haut-poly ≈ 170 000 tris -> bas-poly 1 766 tris + atlas 2048 cuit').save(os.path.join(OUT, 'fantassin-v18-epauliere.jpg'), quality=86)
# 4. anatomie
H = 1000; r1 = etiquettes([sp] + [im('nu_' + v) for v in ('face', '34', 'profil', 'dos')] + [im('nu_argile_face'), im('v17_argile_face')],
                          ['splash art', 'v18 face', 'v18 3/4', 'v18 profil', 'v18 dos', 'v18 argile', 'v17 argile (avant)'], H)
ba = sp.crop((230, 300, 400, 620)); r2 = etiquettes([ba, im('bras_v18'), im('bras_v17')], ['bras du splash (épée)', 'bras v18 (argile)', 'bras v17 (argile)'], 600)
txt = ['Mesures (cm, coupes perpendiculaires à l\'axe réel du membre, côté gauche) :  v17 -> v18',
       'biceps (prof. x larg., périmètre) : 15,2 x 12,3 (43,6) -> 10,8 x 10,6 (34,2)   |   splash ≈ 10 (unité œil-menton = 10,2 cm, ± 15 %)',
       'avant-bras haut : 9,9 x 11,7 (33,8) -> 8,4 x 10,1 (28,9)   |   bas d\'avant-bras : 6,3 x 6,5 -> 5,7 x 5,7   |   poignet 6,2 x 4,9 -> 5,8 x 4,5',
       'taille (larg. x prof.) : 30,5 x 21,7 -> 28,4 x 20,6   |   cuisse à 77 cm : 17,8 x 20,6 -> 16,7 x 18,0   |   mollet : 9,5 x 12,9 -> 9,1 x 11,2',
       'épaules : sortie latérale +1,0 cm (v17 +2,6) ; trapèzes -0,6 cm ; hauteur 174,3 cm, ≈ 8,3 têtes (tête v16 inchangée, même anneau de soudure)']
tb = Image.new('RGB', (r2.width + 40 + 1650, 600), BG); tb.paste(r2, (0, 0)); d = ImageDraw.Draw(tb)
for i, t in enumerate(txt): d.text((r2.width + 30, 40 + i * 44), t if len(t) < 120 else t, fill=(230, 230, 235), font=F)
titre(empile([r1, tb]), 'Anatomie v18 — athlète fin et nerveux (nageur / coureur), refaite depuis la base HBM, pas depuis le corps v17').save(os.path.join(OUT, 'fantassin-v18-anatomie.jpg'), quality=86)
print('ok')
