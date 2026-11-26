"""Fantassin v18 : habillage du corps athlétique avec le reste de l'équipement v17 (cape, jupe, pantalon, bottes, bracelets,
ceinture — pièces NON retravaillées dans cette passe) pour les rendus du corps entier et le GLB d'essai.
- `delta()` : déplacement corps v17 (héroïque) -> corps v18 (athlétique), connu sur chaque sommet d'origine du maillage HBM ;
  appliqué aux copies des objets finaux v17 par interpolation (8 voisins, inverse des distances) : les pièces suivent la peau.
- l'ancien gilet / plastron / bandoulières / col / dalles v17 sont retirés de la copie de `Equipement` (faces proches des pièces E17
  correspondantes) ; les nouvelles pièces v18 (Gilet18, Epauliere18) les remplacent.
"""
import bpy, numpy as np
from mathutils import Vector
from mathutils.kdtree import KDTree
from mathutils.bvhtree import BVHTree
import v18pc as K, v18_anatomie as AT, v17_anatomie as A

ANCIENS = ('E17_GILET', 'E17_COL', 'E17_PLAQUE', 'E17_BANDOULIERE', 'E17_BOUCLE_POITRINE', 'E17_DALLE', 'E17_EPAULIERE')
_D = {}
def delta():
    o = bpy.data.objects['HBM18']; P0 = np.array(o['P0']).reshape(-1, 3); AT.centres(P0)
    X17 = (P0 + A.champ(P0)) * A.SC; X18 = (P0 + AT.champ(P0)) * AT.SC; kd = KDTree(len(X17))
    for i, p in enumerate(X17): kd.insert(Vector(p), i)
    kd.balance(); _D['kd'] = kd; _D['d'] = X18 - X17; return float(np.abs(X18 - X17).max())
def deplacer(o, k=8):
    P = K.wco(o); kd, d = _D['kd'], _D['d']; out = np.zeros_like(P)
    for i, p in enumerate(P):
        r = kd.find_n(Vector(p), k); w = np.array([1 / max(x[2], 0.004) ** 2 for x in r]); idx = [x[1] for x in r]
        out[i] = (d[idx] * w[:, None]).sum(0) / w.sum()
    K.set_wco(o, P + out); return float(np.abs(out).max())
def copie(src, nom):
    K.remove(nom); s = bpy.data.objects[src]; o = s.copy(); o.data = s.data.copy(); o.name = nom; o.data.name = nom; K.coll('V18_FINAL').objects.link(o)
    return o
def retirer_anciens(o, seuil=0.004):
    V, F, off = [], [], 0
    for ob in bpy.data.objects:
        if ob.type == 'MESH' and ob.name.startswith(ANCIENS):
            P = K.wco(ob); V += list(map(tuple, P)); F += [tuple(i + off for i in p.vertices) for p in ob.data.polygons]; off += len(P)
    b = BVHTree.FromPolygons(V, F); import bmesh
    bm = bmesh.new(); bm.from_mesh(o.data); M = o.matrix_world; out = []
    for f in bm.faces:
        c = M @ f.calc_center_median(); h = b.find_nearest(c)
        if h[0] is not None and h[3] < seuil: out.append(f)
    bmesh.ops.delete(bm, geom=out, context='FACES'); bmesh.ops.delete(bm, geom=[v for v in bm.verts if not v.link_faces], context='VERTS')
    bm.to_mesh(o.data); bm.free(); o.data.update(); return len(out)
def tout():
    r = dict(dmax=delta())
    for src in ('Equipement', 'Vetements', 'Cape'):
        o = copie(src, src + '18')
        if src == 'Equipement': r['faces_retirees'] = retirer_anciens(o)
        r[src] = deplacer(o)
    for n in ('Gilet18', 'Epauliere18'): bpy.data.objects[n].hide_render = False
    return r
