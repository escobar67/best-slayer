"""Fantassin v22 : DÉCALQUE de l'épée sur `fantassin_refs_2026-11-27/epee_3_vues.png` (cloud, PIL + OpenCV).
Sorties (dossier donné) : `v22_epee_trace.json` (contours en pixels de l'image d'origine 2172 x 724) et masques PNG
`v22_epee_{face,dos}_{sil,lueur,pierre}.png` recadrés sur chaque vue. Vue 1 = face (lignes 7-274), vue 2 = dos (289-546),
vue 3 = profil (579-680). Pointe à gauche (x = 307), pommeau à droite (x = 1866).
    python3 v22_trace_epee.py <sortie>
"""
import sys, os, json, numpy as np, cv2
from PIL import Image
REF = os.path.join(os.path.dirname(__file__), '..', '..', '..', '..', 'design', 'art', 'concepts', 'fantassin_refs_2026-11-27', 'epee_3_vues.png')
VUES = {'face': (0, 282), 'dos': (282, 560), 'profil': (560, 724)}
X0, X1 = 300, 1875

def classes(im):
    r, g, b = [im[..., i].astype(int) for i in range(3)]; mx = im.max(2).astype(int); mn = im.min(2).astype(int); sat = (mx - mn) / (mx + 1)
    sil = np.abs(im.astype(int) - np.array([37, 37, 43])).sum(2) > 40
    lueur = (g > 120) & (b > 120) & (g - r > 50) & sil
    laiton = (r > g) & (g > b) & (r - b > 35) & (r > 90) & sil
    pierre = (sat < 0.16) & (mx > 80) & sil & ~laiton
    return sil, lueur, laiton, pierre

def nettoyer(m, k=3):
    m = m.astype(np.uint8); m = cv2.morphologyEx(m, cv2.MORPH_CLOSE, np.ones((k, k), np.uint8)); return m

def contours(m, aire_min=40, eps=1.2):
    cs, h = cv2.findContours(m.astype(np.uint8), cv2.RETR_CCOMP, cv2.CHAIN_APPROX_NONE); out = []
    for c in cs:
        if cv2.contourArea(c) < aire_min: continue
        a = cv2.approxPolyDP(c, eps, True)[:, 0, :]; out.append(a.tolist())
    return out

def main(sortie):
    os.makedirs(sortie, exist_ok=True); im = np.array(Image.open(REF).convert('RGB')); J = {'ref': 'epee_3_vues.png', 'taille': im.shape[:2][::-1], 'vues': {}}
    for v, (y0, y1) in VUES.items():
        sub = im[y0:y1, X0:X1]; sil, lueur, laiton, pierre = classes(sub)
        sil = nettoyer(sil, 5); sil = cv2.morphologyEx(sil, cv2.MORPH_OPEN, np.ones((3, 3), np.uint8))
        n, lab, st, _ = cv2.connectedComponentsWithStats(sil); k = 1 + int(np.argmax(st[1:, cv2.CC_STAT_AREA])); sil = (lab == k).astype(np.uint8)
        # lueur : on garde le cœur lumineux élargi (halo compris), sans les points isolés
        lu = cv2.morphologyEx(lueur.astype(np.uint8), cv2.MORPH_OPEN, np.ones((2, 2), np.uint8)) & sil
        # pierre : grandes plages grises (plaques du talon de lame), trous des fissures sombres fermés
        pi = cv2.morphologyEx(pierre.astype(np.uint8), cv2.MORPH_CLOSE, np.ones((7, 7), np.uint8)) & sil
        pi = cv2.morphologyEx(pi, cv2.MORPH_OPEN, np.ones((5, 5), np.uint8))
        la = cv2.morphologyEx(laiton.astype(np.uint8), cv2.MORPH_CLOSE, np.ones((5, 5), np.uint8)) & sil
        for nom, m in (('sil', sil), ('lueur', lu), ('pierre', pi), ('laiton', la)):
            Image.fromarray((m * 255).astype(np.uint8)).save(os.path.join(sortie, 'v22_epee_%s_%s.png' % (v, nom)))
        cols = np.nonzero(sil.any(0))[0]; haut = []; bas = []
        for x in cols:
            ys = np.nonzero(sil[:, x])[0]; haut.append(int(ys.min())); bas.append(int(ys.max()))
        J['vues'][v] = dict(origine=[X0, y0], sil=contours(sil, 400, 1.0), pierre=contours(pi, 300, 1.5),
                            enveloppe=dict(x=cols.tolist(), haut=haut, bas=bas), lueur_px=int(lu.sum()), pierre_px=int(pi.sum()), laiton_px=int(la.sum()))
    json.dump(J, open(os.path.join(sortie, 'v22_epee_trace.json'), 'w'))
    return {v: (len(J['vues'][v]['sil']), len(J['vues'][v]['pierre']), J['vues'][v]['lueur_px']) for v in J['vues']}

if __name__ == '__main__':
    print(main(sys.argv[1] if len(sys.argv) > 1 else '.'))

# ------------------------------------------------------------------ relevé manuel (pixels de l'image d'origine) + lueur filtrée
# Plaques de pierre RELEVÉES À LA MAIN sur les agrandissements (face : y image ; dos : y image de la vue 2, retournée autour de
# l'axe de la lame : v = y - 420). Axe de la poignée : y = 139,5 (face), 420 (dos).
AXE = {'face': 139.5, 'dos': 420.0}
PLAQUES = {
    'face': {'FA1': [(1048, 113), (1150, 62), (1176, 63), (1216, 140), (1186, 152), (1140, 148), (1095, 138)],
             'FA2': [(1170, 62), (1250, 60), (1400, 128), (1312, 152), (1216, 148), (1190, 100)],
             'FB': [(1185, 222), (1212, 166), (1216, 150), (1400, 137), (1480, 150), (1480, 212), (1300, 216)],
             'FC': [(1355, 100), (1390, 41), (1435, 39), (1480, 75), (1480, 96)]},
    'dos': {'DA': [(1185, 339), (1280, 347), (1480, 352), (1480, 390), (1410, 420), (1210, 412), (1207, 362)],
            'DB': [(1047, 445), (1087, 417), (1170, 407), (1300, 410), (1410, 425), (1350, 465), (1250, 500), (1170, 500), (1110, 470)],
            'DC': [(1355, 462), (1390, 455), (1480, 463), (1478, 497), (1395, 505)]}}
# fourreau de pierre (talon de lame) sous les plaques, en (x, v) : v vers l'arête A (haut de la vue de face)
FOURREAU = [(1112, 76), (1490, 74), (1490, -76), (1176, -80), (1135, -40)]
# garde, contre-garde, collier, viroles, poignée, pommeau : (x0, x1) le long de l'axe, demi-hauteur v, demi-épaisseur w (pixels)
GARDE = dict(barre=(1503, 1547, 133, 40), chapeau_h=(1494, 1556, (87, 133), 48), chapeau_b=(1494, 1556, (-66, -133), 48),
             equerre_b=(1494, 1505, (-100, -133), 48), traverse=(1410, 1505, (-19.5, 30.5), (21, 35)),
             contre=(1479, 1557, 102, 34), collier=(1557, 1586, 53, 34), virole1=(1589, 1612, 33), bague=(1612, 1640, 27),
             poignee=(1640, 1818, 23), virole2=(1814, 1826, 25.5), pommeau=(1826, 1866, 34))
RIVETS_PX = dict(barre=[(1525, 22), (1525, 118), (1525, 148), (1543, 217), (1543, 247), (1525, 265)], trous=[(1525, 93), (1525, 193)],
                 traverse=[(1431, 133), (1491, 133)], bout=[(1513, 26), (1542, 26), (1513, 0), (1542, 0), (1513, -26), (1542, -26)])

def lueur_filtree(sortie):
    """Lueur centrale (éclair) : pixels turquoise à plus de 6 px du bord de la silhouette (on retire les reflets d'arête), puis
    noyau (attribut `lum` = 1) + halo flou (rayon ~5 px)."""
    for v in ('face', 'dos'):
        sil = np.array(Image.open(os.path.join(sortie, 'v22_epee_%s_sil.png' % v))) > 127
        lu = np.array(Image.open(os.path.join(sortie, 'v22_epee_%s_lueur.png' % v))) > 127
        d = cv2.distanceTransform(sil.astype(np.uint8), cv2.DIST_L2, 5); lu &= d > 6
        n, lab, st, _ = cv2.connectedComponentsWithStats(lu.astype(np.uint8)); keep = np.zeros_like(lu)
        k0 = 1 + int(np.argmax(st[1:, cv2.CC_STAT_AREA])); zone = cv2.dilate((lab == k0).astype(np.uint8), np.ones((17, 17), np.uint8)) > 0
        for k in range(1, n):
            if st[k, cv2.CC_STAT_AREA] >= 12 and (zone & (lab == k)).any(): keep |= lab == k     # éclair + ses branches seulement
        core = cv2.dilate(keep.astype(np.uint8), np.ones((2, 2), np.uint8)).astype('f4')
        halo = cv2.GaussianBlur(core, (0, 0), 4.0); halo = np.clip(halo / max(halo.max(), 1e-6) * 2.2, 0, 1)
        f = np.maximum(core, halo * 0.75)
        Image.fromarray((f * 255).astype(np.uint8)).save(os.path.join(sortie, 'v22_epee_%s_lum.png' % v))
        Image.fromarray((core * 255).astype(np.uint8)).save(os.path.join(sortie, 'v22_epee_%s_coeur.png' % v))

def contour_lame(J):
    """Contour de la lame en (x, v) : enveloppe de la silhouette de face (haut / bas par colonne) jusqu'à x = 1140, puis talon droit
    jusqu'à la garde (caché par la pierre) ; simplifié à 1 px près (les cassures de facettes du dessin sont gardées)."""
    E = J['vues']['face']['enveloppe']; x = np.array(E['x']) + X0; h = AXE['face'] - (np.array(E['haut']) + VUES['face'][0])
    b = AXE['face'] - (np.array(E['bas']) + VUES['face'][0]); k = (x >= 307) & (x <= 1140) & (h - b > 0)
    x, h, b = x[k], h[k], b[k]
    pts = [(x[0], (h[0] + b[0]) / 2)] + [(xi, hi) for xi, hi in zip(x[1::3], h[1::3])] + [(1490.0, 72.0), (1490.0, -76.0)] + \
          [(xi, bi) for xi, bi in zip(x[1::3][::-1], b[1::3][::-1])]
    P = np.array(pts, 'f4').reshape(-1, 1, 2); A = cv2.approxPolyDP(P, 1.0, True)[:, 0, :]
    return [(round(float(a), 1), round(float(c), 1)) for a, c in A]

def decalque(sortie):
    J = json.load(open(os.path.join(sortie, 'v22_epee_trace.json'))); lueur_filtree(sortie)
    D = dict(Es=0.031 / 46.0, axe=AXE, lame=contour_lame(J), plaques=PLAQUES, fourreau=FOURREAU, garde=GARDE, rivets=RIVETS_PX,
             recadrage={v: [X0, VUES[v][0], X1, VUES[v][1]] for v in VUES},
             profil=dict(x=J['vues']['profil']['enveloppe']['x'], haut=J['vues']['profil']['enveloppe']['haut'], bas=J['vues']['profil']['enveloppe']['bas']))
    json.dump(D, open(os.path.join(sortie, 'v22_epee_decalque.json'), 'w')); return len(D['lame'])

if __name__ == '__main__' and len(sys.argv) > 2 and sys.argv[2] == 'decalque':
    print(decalque(sys.argv[1]))
