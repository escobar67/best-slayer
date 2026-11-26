"""Tete v8 : recalage de la forme sur l'illustration de face (tete_face_illustration.png, 1199 x 1312 px).
Repere : Z haut, visage vers -Y, cote consume = +X. Champ de deplacement 2D (x, z) par plaque mince (TPS) entre
reperes releves sur grille : SRC = modele v7 bas-poly (cm), ILLU = pixels de l'illustration. Applique a toute la
profondeur (la tete entiere s'affine), puis retouches de profil (y) : nez, levres, cou."""
import bpy, bmesh, numpy as np, json, os
import v8pc as K
MID, PY_YEUX, Z_YEUX = 632.0, 581.0, 167.6
S = 10.8 / 391.0                                   # cm / px : ligne des yeux -> menton (391 px) = 10,8 cm du modele
def px2cm(dx, py): return dx * S, Z_YEUX + (PY_YEUX - py) * S
def cm2px(x, z): return MID + x / S, PY_YEUX - (z - Z_YEUX) / S
# nom: (demi-largeur px moyenne des deux cotes, y px)
ILLU = {'oeil_int': (79, 590), 'oeil_ext': (190, 580), 'paup_haut': (134, 566), 'paup_bas': (134, 596),
        'nasion': (0, 575), 'nez_pointe': (0, 692), 'sous_nez': (0, 737), 'aile_nez': (56, 720),
        'levre_haut': (0, 785), 'stomion': (0, 812), 'commissure': (91, 822), 'levre_bas': (0, 840),
        'mentolabial': (0, 865), 'menton': (0, 972),
        'gonion': (207, 865), 'machoire_mi': (152, 915), 'machoire_bas': (80, 958), 'lobe': (227, 790), 'machoire_haut': (217, 820), 'zygion': (225, 690),
        'tempe': (236, 581), 'oreille_ext': (322, 660), 'oreille_haut': (300, 605), 'oreille_bas': (262, 790),
        'cou_haut': (203, 1000), 'cou_mi': (206, 1100), 'cou_bas': (232, 1160), 'cou_pied': (262, 1200)}
# memes reperes sur le bas-poly v7 (cm, demi-espace |x|, z), releves sur grille de 0,5 cm
SRC = {'oeil_int': (1.75, 167.5), 'oeil_ext': (4.55, 167.7), 'paup_haut': (3.3, 168.05), 'paup_bas': (3.3, 167.2),
       'nasion': (0, 168.0), 'nez_pointe': (0, 165.0), 'sous_nez': (0, 164.1), 'aile_nez': (1.65, 164.3),
       'levre_haut': (0, 162.35), 'stomion': (0, 161.65), 'commissure': (2.6, 161.5), 'levre_bas': (0, 160.55),
       'mentolabial': (0, 160.0), 'menton': (0, 156.8),
       'gonion': (5.1, 160.0), 'machoire_mi': (4.1, 158.3), 'machoire_bas': (2.3, 157.15), 'lobe': (6.5, 163.0), 'machoire_haut': (6.35, 161.5), 'zygion': (6.9, 165.5),
       'tempe': (7.0, 168.0), 'oreille_ext': (8.2, 167.0), 'oreille_haut': (7.9, 168.5), 'oreille_bas': (7.2, 163.2),
       'cou_haut': (5.0, 155.8), 'cou_mi': (5.0, 153.0), 'cou_bas': (5.3, 151.3), 'cou_pied': (6.0, 150.2)}
# ancres du crane (pas de repere sur l'illustration : cheveux) : le crane suit l'affinement du visage
ANCRES = {'vertex': ((0, 176.3), (0, 176.3)), 'crane_haut': ((5.0, 175.0), (4.65, 175.0)), 'crane_large': ((7.4, 172.0), (6.85, 172.0)),
          'front': ((0, 171.5), (0, 171.5)), 'front_cote': ((5.0, 170.5), (4.7, 170.5))}
def paires():
    A, B, N = [], [], []
    for n, (dx, py) in ILLU.items():
        s = SRC[n]; t = px2cm(dx, py)
        for sg in ((1, -1) if s[0] > 0 else (1,)):
            A.append((sg * s[0], s[1])); B.append((sg * t[0], t[1])); N.append(n)
    for n, (s, t) in ANCRES.items():
        for sg in ((1, -1) if s[0] > 0 else (1,)):
            A.append((sg * s[0], s[1])); B.append((sg * t[0], t[1])); N.append(n)
    return np.array(A), np.array(B), N
def tps(A, V, X, lam=1e-4):
    def U(r): return np.where(r > 1e-9, r * r * np.log(np.maximum(r, 1e-9)), 0.0)
    n = len(A); Kk = U(np.linalg.norm(A[:, None] - A[None], axis=2)) + lam * np.eye(n)
    Pm = np.hstack([np.ones((n, 1)), A]); M = np.zeros((n + 3, n + 3)); M[:n, :n] = Kk; M[:n, n:] = Pm; M[n:, :n] = Pm.T
    W = np.linalg.solve(M, np.vstack([V, np.zeros((3, V.shape[1]))]))
    return U(np.linalg.norm(X[:, None] - A[None], axis=2)) @ W[:n] + np.hstack([np.ones((len(X), 1)), X]) @ W[n:]
def sm(a, b, x): t = np.clip((x - a) / (b - a), 0, 1); return t * t * (3 - 2 * t)
def bosse(P, c, r):
    """Poids gaussien anisotrope autour de c (cm), rayons r (cm)."""
    d = (P - np.array(c)) / np.array(r); return np.exp(-(d * d).sum(1))
def preparer():
    """T8_BASE = bas-poly v7 nettoye (trous bouches), jamais deforme. A lancer une fois."""
    o = bpy.data.objects['T8']; b = bpy.data.objects.get('T8_BASE')
    if b: return b
    bm = bmesh.new(); bm.from_mesh(o.data)
    bmesh.ops.holes_fill(bm, edges=[e for e in bm.edges if e.is_boundary and max(v.co.z for v in e.verts) > 1.50], sides=8)
    bmesh.ops.triangulate(bm, faces=[f for f in bm.faces if len(f.verts) > 4])
    bmesh.ops.recalc_face_normals(bm, faces=bm.faces[:]); bm.to_mesh(o.data); bm.free(); o.data.update()
    b = o.copy(); b.data = o.data.copy(); b.name = 'T8_BASE'; bpy.context.scene.collection.objects.link(b); b.hide_render = b.hide_viewport = True
    return b
def base(): return K.co(preparer())
# cou de l'illustration : (z cm, demi-largeur cm), releve sur grille (y px 1000, 1100, 1160, 1200, 1250, 1290)
COU = [(157.5, None), (156.0, 5.8), (153.3, 5.9), (151.6, 6.6), (150.5, 7.4), (149.1, 8.4), (148.0, 9.3)]   # + 0,2 : compense le lissage
Z_COUPE = 148.3
def cou(P):
    """Largeur du cou calee sur l'illustration : mesure la demi-largeur par tranche de z, puis mise a l'echelle en x."""
    P = P.copy(); zs = np.array([c[0] for c in COU[1:]])[::-1]; wt = np.array([c[1] for c in COU[1:]])[::-1]
    arr = P[:, 1] > -7.5
    zc = np.arange(146.0, 158.01, 0.5); wc = np.array([np.abs(P[arr & (np.abs(P[:, 2] - z) < 0.5), 0]).max() for z in zc])
    w = np.interp(P[:, 2], zc, wc); t = np.interp(P[:, 2], zs, wt); k = t / np.maximum(w, 1e-3)
    m = sm(158.5, 156.0, P[:, 2]) * sm(-10.5, -7.0, P[:, 1]); P[:, 0] *= 1 + (k - 1) * m; return P
def profil(P):
    """Retouches en profondeur (cm). P en cm, renvoie P modifie. Visage vers -Y."""
    P = P.copy(); ax = np.abs(P[:, 0])
    # nez : pointe abaissee et dos droit -> on avance la base (columelle) et on recule un peu la pointe
    w = bosse(P, (0, -14.3, 163.6), (1.6, 1.6, 0.7)); P[:, 1] -= 0.45 * w            # sous-nez en avant : nez moins retrousse
    w = bosse(P, (0, -15.6, 164.7), (1.2, 1.0, 0.6)); P[:, 1] += 0.25 * w; P[:, 2] -= 0.15 * w
    w = bosse(P, (0, -14.0, 166.6), (0.9, 1.2, 1.0)); P[:, 1] -= 0.25 * w            # dos du nez plus droit (comble le creux)
    nz = np.exp(-(P[:, 0] / 0.9) ** 2) * (P[:, 1] < -11.0)
    P[:, 1] -= 0.28 * nz * np.exp(-((P[:, 2] - 166.3) / 1.1) ** 2)                   # dos du nez droit
    w = bosse(P, (0, -15.8, 164.8), (1.0, 0.9, 0.7)); P[:, 1] += 0.10 * w; P[:, 2] += 0.12 * w   # pointe abaissee
    # levres moins en avant, plus fines
    w = bosse(P, (0, -14.0, 161.2), (2.6, 1.6, 1.0)); P[:, 1] += 0.60 * w
    # menton ferme : pogonion en avant
    w = bosse(P, (0, -13.2, 158.2), (2.0, 1.6, 1.2)); P[:, 1] -= 0.30 * w
    k = sm(160.6, 157.0, P[:, 2]) * sm(-5.0, -8.0, P[:, 1]); P[:, 0] *= 1 - 0.0 * k                 # (affinage en V retire : il sortait la machoire de la cible)
    # joues creuses
    for sg in (-1, 1):
        w = bosse(P, (sg * 4.6, -9.5, 162.3), (1.5, 2.6, 1.7)); P[:, 0] -= sg * 0.38 * w
        w = bosse(P, (sg * 4.4, -11.2, 165.2), (1.4, 1.5, 0.8)); P[:, 1] -= 0.25 * w; P[:, 0] += sg * 0.12 * w   # pommette saillante
        w = bosse(P, (sg * 3.6, -12.6, 169.0), (2.2, 1.2, 0.5)); P[:, 1] -= 0.30 * w; P[:, 2] -= 0.12 * w        # arcade en surplomb, froncee
    w = bosse(P, (0, -13.0, 168.6), (1.0, 1.2, 0.6)); P[:, 1] -= 0.15 * w
    # oreille : hauteur de l'illustration (haut au niveau de la paupiere basse, bas au niveau de la bouche)
    w = sm(6.7, 7.3, ax) * (P[:, 1] > -6.5) * (P[:, 1] < 3.5) * sm(160.5, 161.5, P[:, 2]) * sm(169.8, 168.6, P[:, 2])
    P[:, 2] += w * (161.8 + (P[:, 2] - 162.1) * 0.877 - P[:, 2])
    # cou plus muscle : plus epais d'avant en arriere sous la machoire
    k = sm(157.0, 154.0, P[:, 2]) ; cy = 0.5
    P[:, 1] = cy + (P[:, 1] - cy) * (1 + 0.10 * k)
    for sg in (-1, 1):                                                               # sterno-cleido : bourrelet oblique
        t = np.clip((156.5 - P[:, 2]) / 8.0, 0, 1); cx = sg * (4.6 - 3.2 * t); cyy = -1.0 - 5.5 * t
        d = ((P[:, 0] - cx) / 1.1) ** 2 + ((P[:, 1] - cyy) / 1.4) ** 2
        w = np.exp(-d) * sm(157.5, 155.5, P[:, 2]) * (P[:, 1] < 3)
        n = np.stack([P[:, 0] - 0, P[:, 1] - 0.5], 1); n /= np.linalg.norm(n, axis=1)[:, None] + 1e-9
        P[:, 0] += 0.30 * w * n[:, 0]; P[:, 1] += 0.30 * w * n[:, 1]
    return P
def appliquer(gain=1.0, retouches=True, couper=True):
    """Reconstruit T8 depuis T8_BASE : TPS de face, retouches de profil, cou, coupe plane du bas."""
    b = preparer(); o = bpy.data.objects['T8']; old = o.data; o.data = b.data.copy(); bpy.data.meshes.remove(old)
    P = K.co(o) * 100; A, B, N = paires()
    D = tps(A, (B - A) * gain, P[:, [0, 2]]); Q = P.copy(); Q[:, 0] += D[:, 0]; Q[:, 2] += D[:, 1]
    far = sm(9.5, 13.0, np.abs(P[:, 0]))[:, None]; Q = Q * (1 - far) + P * far            # epaules : hors du champ
    if retouches: Q = cou(profil(Q))
    K.set_co(o, Q / 100)
    if couper:
        bm = bmesh.new(); bm.from_mesh(o.data)
        bmesh.ops.bisect_plane(bm, geom=bm.verts[:] + bm.edges[:] + bm.faces[:], plane_co=(0, 0, Z_COUPE / 100), plane_no=(0, 0, 1), clear_inner=True)
        bmesh.ops.triangulate(bm, faces=[f for f in bm.faces if len(f.verts) > 4]); bm.to_mesh(o.data); bm.free(); o.data.update()
    bm = bmesh.new(); bm.from_mesh(o.data); vs = []
    for v in bm.verts:                                                                # lissage des facettes de la decimation, hors yeux, nez, bouche, oreilles, bord
        x, y, z = abs(v.co.x) * 100, v.co.y * 100, v.co.z * 100
        fin = (y < -9.5 and ((166.0 < z < 169.6 and x < 6.0) or (159.8 < z < 166.0 and x < 3.2))) or (x > 6.0 and 160.5 < z < 168.2 and -6.0 < y < 2.5) or v.is_boundary
        if not fin: vs.append(v)
    for _ in range(1): bmesh.ops.smooth_vert(bm, verts=vs, factor=0.5, use_axis_x=True, use_axis_y=True, use_axis_z=True)
    bm.to_mesh(o.data); bm.free(); o.data.update()
    for pl in o.data.polygons: pl.use_smooth = True
    return len(o.data.vertices), sum(len(pl.vertices) - 2 for pl in o.data.polygons)
def yeux(x=3.70, y=-11.05, z=167.6, d=2.75):
    for n, sg in (('OEIL8_L', 1), ('OEIL8_R', -1)):
        e = bpy.data.objects[n]; e.location = (sg * x / 100, y / 100, z / 100); k = d / 2.44; e.scale = (k, k, k)
def cadre_illu(): return ((MID * 0 + (599.5 - MID) * S) / 100, 0, (Z_YEUX - (656 - PY_YEUX) * S) / 100), 1312 * S / 100
def rendu_illu(noms, out, engine='BLENDER_WORKBENCH', clay=True, k=1.0):
    """Rendu orthographique de face dans le cadre exact de l'illustration (1199 x 1312)."""
    c, sc = cadre_illu(); K.only(*noms); cam = K.cam('C_illu', 'face', c, sc)
    K.render(out, cam, (int(1199 * k), int(1312 * k)), engine=engine, clay=clay); return out
def superposition(noms, out, **kw):
    m = K.img(rendu_illu(noms, K.R8 + '\\_sup.png', **kw))[..., :3]; r = K.img(K.REFS + '\\tete_face_illustration.png')[..., :3]
    K.save(np.hstack([r * 0.5 + m * 0.5, m]), out); return out
