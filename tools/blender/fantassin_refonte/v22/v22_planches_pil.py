"""Fantassin v22 : planches de contrôle JPG (cloud, PIL) à partir des rendus `r22` (GLB d'essai importés dans Blender, Cycles).
    python3 v22_planches_pil.py <r22> <sortie> [décalque épée]
Planches : bottes (planche + splash | v21 | v22), poing (v21 | v22, 3 angles), bras (splash | v22 3 vues), épée (IoU, 3/4 hp vs planche 3/4),
corps entier caméra de jeu (v22 face / 3/4 / dos).
"""
import sys, os, json
from PIL import Image, ImageDraw, ImageFont
RACINE = os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', '..', '..', '..')
REF = os.path.join(RACINE, 'design', 'art', 'concepts')
def F(t=22):
    try: return ImageFont.truetype('DejaVuSans.ttf', t)
    except Exception: return ImageFont.load_default()
def hauteur(im, h): w = int(im.size[0] * h / im.size[1]); return im.resize((w, h), Image.LANCZOS)
def ligne(images, titres, h, titre, sortie, fond=(20, 20, 24)):
    ims = [hauteur(i.convert('RGB'), h) for i in images]; W = sum(i.size[0] for i in ims) + 10 * (len(ims) + 1); H = h + 110
    out = Image.new('RGB', (W, H), fond); d = ImageDraw.Draw(out); d.text((10, 10), titre, fill=(235, 235, 235), font=F(24)); x = 10
    for i, t in zip(ims, titres):
        out.paste(i, (x, 80)); d.text((x, 50), t, fill=(200, 200, 200), font=F(20)); x += i.size[0] + 10
    out.save(sortie, quality=90); return sortie
def grille(rangs, h, titre, sortie):
    parts = [ligne(r[0], r[1], h, r[2] if len(r) > 2 else '', '/tmp/_r%d.jpg' % k) for k, r in enumerate(rangs)]
    ims = [Image.open(p) for p in parts]; W = max(i.size[0] for i in ims); H = sum(i.size[1] for i in ims) + 60
    out = Image.new('RGB', (W, H), (20, 20, 24)); ImageDraw.Draw(out).text((10, 15), titre, fill=(240, 240, 240), font=F(28)); y = 60
    for i in ims: out.paste(i, (0, y)); y += i.size[1]
    out.save(sortie, quality=90); return sortie
def main(r, so):
    os.makedirs(so, exist_ok=True); R = lambda n: Image.open(os.path.join(r, n)); out = []
    pl = Image.open(os.path.join(REF, 'fantassin_refs_2026-11-26', 'planche_equipement.png')).crop((1490, 480, 1730, 770))
    sp = Image.open(os.path.join(REF, 'fantassin_refs_2026-11-25', 'splash_art_final.png'))
    if os.path.exists(os.path.join(r, 'v22_bottes_34.png')):
        out.append(grille([([pl, sp.crop((300, 1120, 800, 1440))], ['planche équipement', 'splash art'], 'Références'),
                           ([R('v21_bottes_%s.png' % v) for v in ('face', '34', 'profil') if os.path.exists(os.path.join(r, 'v21_bottes_%s.png' % v))],
                            ['v21 %s' % v for v in ('face', '3/4', 'profil')], 'AVANT (v21, GLB)'),
                           ([R('v22_bottes_%s.png' % v) for v in ('face', '34', 'profil')], ['v22 face', 'v22 3/4', 'v22 profil'], 'APRÈS (v22, GLB)')],
                          420, 'Fantassin v22 — bottes : bout arrondi / facetté, cheville resserrée, semelle crénelée suivant le pied', os.path.join(so, 'fantassin-v22-bottes-avant-apres.jpg')))
    out.append(grille([([R('v21_poing_%s.png' % v) for v in ('ext', 'face', 'dessus')], ['v21 extérieur', 'v21 face', 'v21 dessus'], 'AVANT (v21)'),
                       ([R('v22_poing_%s.png' % v) for v in ('ext', 'face', 'dessus')], ['v22 extérieur', 'v22 face', 'v22 dessus'], 'APRÈS (v22) : doigts enroulés, pouce par-dessus, garde au-dessus du poing')],
                      520, 'Fantassin v22 — prise de l\'épée (rendus du GLB d\'essai)', os.path.join(so, 'fantassin-v22-poing-3-angles.jpg')))
    out.append(ligne([sp.crop((230, 320, 420, 720)), sp.crop((380, 40, 580, 300))] + [R('v22_bras_%s.png' % v) for v in ('face', 'ext', 'dos')],
                     ['splash : bras', 'splash : visage (langage)', 'v22 face', 'v22 extérieur', 'v22 dos'], 700,
                     'Fantassin v22 — bras droit infesté (atlas peau 2048) vs splash art', os.path.join(so, 'fantassin-v22-bras-vs-splash.jpg')))
    out.append(ligne([R('v22_jeu_%s.png' % v) for v in ('face', '34', 'dos')], ['face', '3/4', 'dos'], 1000,
                     'Fantassin v22 — corps entier, caméra de jeu (FOV 80°, 3,9 m, -10°), GLB d\'essai', os.path.join(so, 'fantassin-v22-corps-camera-jeu.jpg')))
    # recadrage sur le personnage (même caméra)
    cr = [R('v22_jeu_%s.png' % v).crop((290, 450, 460, 760)) for v in ('face', '34', 'dos')]
    out.append(ligne(cr, ['face (recadré)', '3/4 (recadré)', 'dos (recadré)'], 900, 'Fantassin v22 — caméra de jeu, recadrage x3 (pas de nouveau rendu)', os.path.join(so, 'fantassin-v22-corps-camera-jeu-zoom.jpg')))
    if os.path.exists(os.path.join(r, 'epee_hp_34.png')):
        q = Image.open(os.path.join(REF, 'fantassin_refs_2026-11-27', 'epee_3q_gros_plans.png'))
        out.append(ligne([q, R('epee_hp_34.png')] + ([R('epee_bp_34.png')] if os.path.exists(os.path.join(r, 'epee_bp_34.png')) else []),
                         ['planche 3/4 + gros plans', 'v22 haut-poly 3/4', 'v22 bas-poly cuit 3/4'], 640, 'Fantassin v22 — épée 3/4', os.path.join(so, 'fantassin-v22-epee-34.jpg')))
    return out
if __name__ == '__main__':
    print(main(sys.argv[1], sys.argv[2]))
