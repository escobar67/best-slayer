"""Passes de sculpt multiresolution de la tete v7 (bpy.ops.sculpt.brush_stroke, PC avec interface).
Les traits partent des reperes materiels du calage : la forme sculptee reste sur les positions mesurees."""
import bpy, json, numpy as np
import v7pc as K, v7_calage as C, v7lib as L

def reperes(o):
    lm = json.load(open(L.W7 + '\\reperes_pc.json')); M = C.pos_reperes(o, lm)
    return {n: np.array(v) * 0.01 for n, v in M.items()}
def P(M, n, dx=0, dy=0, dz=0): return tuple(M[n] + np.array([dx, dy, dz]) * 0.001)      # decalages en mm
def mix(M, a, b, t, dx=0, dy=0, dz=0): return tuple(M[a] * (1 - t) + M[b] * t + np.array([dx, dy, dz]) * 0.001)

def multires(o, niveaux=3):
    for m in list(o.modifiers):
        if m.type in ('SUBSURF', 'MULTIRES'): o.modifiers.remove(m)
    m = o.modifiers.new('Multires', 'MULTIRES'); bpy.context.view_layer.objects.active = o
    for _ in range(niveaux): bpy.ops.object.multires_subdivide(modifier='Multires', mode='CATMULL_CLARK')
    return m

def passe1(o, k=1.0):
    """Formes moyennes : bouche fine fermee, arete du nez nette, sourcils fronces, paupieres, joues creuses, menton."""
    M = reperes(o); S = K.stroke; K.sculpt_on(o.name, 3, sym=True)
    # --- bouche : ligne de fermeture, vermillon fin, coins tombants, sillon mentolabial
    S('Crease', [P(M, 'commissure', dx=-1.5, dz=-0.6), mix(M, 'commissure', 'stomion', 0.5, dz=0.5), P(M, 'stomion')], 0.0032, 0.55 * k, note='ligne des levres')
    S('Inflate', [mix(M, 'commissure', 'levre_haut', 0.45, dz=-0.5), mix(M, 'stomion', 'levre_haut', 0.55)], 0.0038, 0.2 * k, note='levre haute')
    S('Inflate', [mix(M, 'commissure', 'levre_bas', 0.5, dz=0.3), mix(M, 'stomion', 'levre_bas', 0.6)], 0.0048, 0.22 * k, note='levre basse')
    S('Draw', [mix(M, 'commissure', 'mentolabial', 0.7), P(M, 'mentolabial')], 0.0060, 0.22 * k, mode='INVERT', note='sillon mentolabial')
    S('Crease', [P(M, 'commissure', dx=-0.5), P(M, 'commissure', dx=-2.5, dz=-2.5)], 0.0025, 0.35 * k, view='3qr', note='coin de bouche tombant')
    S('Crease', [P(M, 'sous_nez', dz=-1.0), P(M, 'levre_haut', dz=1.0)], 0.0028, 0.22 * k, note='philtrum')
    # --- nez : arete nette et droite, sillon de l'aile
    S('Pinch', [P(M, 'nasion', dz=-3), P(M, 'arete_nez'), P(M, 'dos_nez'), P(M, 'nez_pointe', dz=3)], 0.0085, 0.6 * k, note='arete du nez')
    S('Crease', [P(M, 'aile_nez', dx=-1.5, dy=4, dz=6), P(M, 'aile_nez', dx=-3.5, dy=3, dz=1), P(M, 'aile_nez', dx=-3.0, dy=2, dz=-3)], 0.0028, 0.45 * k, view='3qr', note='sillon alaire')
    # --- sourcils fronces : bourrelet de l'arcade, rides du lion
    S('Draw', [P(M, 'sourcil_int', dz=0.5), mix(M, 'sourcil_int', 'sourcil_pic', 0.6), P(M, 'sourcil_pic')], 0.0075, 0.13 * k, note='arcade')
    S('Grab', [P(M, 'sourcil_int'), P(M, 'sourcil_int', dx=0.8, dz=-1.6)], 0.011, 0.6 * k, note='tete du sourcil tiree vers le bas')
    S('Crease', [P(M, 'sourcil_int', dx=4.5, dz=-4.5), P(M, 'sourcil_int', dx=3.5, dz=5)], 0.0026, 0.4 * k, note='ride du lion')
    # --- paupieres : pli de la paupiere haute lourde, poche et cerne
    S('Crease', [P(M, 'oeil_int', dx=-1, dz=4), P(M, 'paup_haut', dz=4.2), P(M, 'oeil_ext', dx=-1, dz=3.2)], 0.0028, 0.45 * k, note='pli paupiere haute')
    S('Draw', [P(M, 'oeil_int', dx=-2, dz=-6.5), P(M, 'paup_bas', dz=-6.5), P(M, 'oeil_ext', dz=-5)], 0.0045, 0.2 * k, mode='INVERT', note='cerne')
    # --- joues creuses, pommette, machoire en V, menton ferme
    S('Draw', [mix(M, 'zygion', 'commissure', 0.25, dz=-14), mix(M, 'zygion', 'commissure', 0.62, dz=-8)], 0.018, 0.11 * k, mode='INVERT', view='3qr', note='creux de joue')
    S('Draw', [mix(M, 'zygion', 'oeil_ext', 0.35, dz=-9), mix(M, 'zygion', 'aile_nez', 0.55, dz=4)], 0.010, 0.08 * k, view='3qr', note='pommette')
    S('Inflate', [P(M, 'pogonion', dx=-6), P(M, 'pogonion')], 0.011, 0.22 * k, note='menton')
    S('Pinch', [P(M, 'gonion', dz=-2), P(M, 'machoire_mi'), P(M, 'machoire_bas')], 0.010, 0.45 * k, view='3qr', note='arete de machoire')
    K.sculpt_off(); return K.save_log()

def _ss(a, b, x): t = np.clip((x - a) / (b - a), 0, 1); return t * t * (3 - 2 * t)
def crane_compact(o, kz=0.30, ky=0.14, kx=0.06, kmenton=0.10):
    """Champ lisse sur la cage (appoint, hors pinceau) : le crane de la base depasse la masse de cheveux des references
    (profils : sommet des cheveux a ~10 cm de la ligne des yeux). Abaisse le dessus, rentre l'arriere, resserre le menton."""
    P = K.co(o) * 100; t = _ss(170.5, 173.0, P[:, 2])
    P[:, 2] -= t * (P[:, 2] - 170.5) * kz; P[:, 0] *= 1 - kx * t
    s = _ss(-2.0, 4.0, P[:, 1]); P[:, 1] -= s * (P[:, 1] + 2.0) * ky
    m = _ss(160.5, 158.5, P[:, 2]) * _ss(-9.0, -11.0, P[:, 1]) * _ss(155.0, 156.5, P[:, 2]); P[:, 0] *= 1 - kmenton * m
    K.set_co(o, P * 0.01)

def passe2(o, k=1.0):
    """Nez : dos droit, pointe moins saillante et arrondie (les profils montrent un nez droit, pas retrousse)."""
    M = reperes(o); S = K.stroke; K.sculpt_on(o.name, 3, sym=True)
    S('Grab', [P(M, 'nez_pointe'), P(M, 'nez_pointe', dy=1.6, dz=-0.8)], 0.0075, 1.0 * k, view='right', note='pointe du nez reculee')
    S('Grab', [P(M, 'dos_nez'), P(M, 'dos_nez', dy=-1.1)], 0.011, 1.0 * k, view='right', note='dos du nez droit')
    for _ in range(2): S('Smooth', [P(M, 'nez_pointe', dz=2.5), P(M, 'nez_pointe', dz=-2.5)], 0.007, 0.5 * k, note='pointe arrondie')
    S('Grab', [P(M, 'paup_haut'), P(M, 'paup_haut', dz=-1.0)], 0.007, 1.0 * k, note='paupiere haute lourde')
    K.sculpt_off(); return K.save_log()

def oreilles_rentrees(o, k=0.30):
    """Champ lisse (appoint) : de face, les oreilles de la base depassent celles de la reference ; on les rabat vers le crane."""
    P = K.co(o) * 100; ax = np.abs(P[:, 0])
    m = _ss(6.2, 7.6, ax) * _ss(-7.5, -5.5, P[:, 1]) * _ss(1.0, -1.0, P[:, 1]) * _ss(161.5, 163.0, P[:, 2]) * _ss(171.0, 169.5, P[:, 2])
    P[:, 0] -= np.sign(P[:, 0]) * (ax - 6.2) * k * m; K.set_co(o, P * 0.01)

def mesure_apres(o):
    """Ecarts des reperes apres sculpt : copie de la cage avec la forme sculptee reportee sur la base (memes polygones)."""
    c = o.copy(); c.data = o.data.copy(); bpy.context.scene.collection.objects.link(c)
    for x in bpy.context.view_layer.objects: x.select_set(False)
    c.select_set(True); bpy.context.view_layer.objects.active = c
    bpy.ops.object.multires_base_apply(modifier='Multires'); c.modifiers.clear()
    lm = json.load(open(L.W7 + '\\reperes_pc.json')); r = dict(resume=C.mesurer(c, lm), detail=C.mesurer(c, lm, True), profil_dense=C.ecart_profil(c, lm))
    bpy.data.objects.remove(c); return r
