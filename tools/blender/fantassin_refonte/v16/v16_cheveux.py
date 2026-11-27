"""Fantassin v16 : chevelure raccourcie (nuque et côtés au niveau de la base du crâne / haut du cou), oreilles dégagées.
Constat v15 : point le plus bas des cheveux 153,3 cm, soit 0,7 cm au-dessus du menton (152,6) : les mèches de nuque touchent le col du gilet.
Méthode : chaque mèche (île de Cheveux15, tube fermé) est raccourcie le long de son axe racine -> pointe (compression seulement le long de
l'axe : épaisseur, effilement de la pointe et crochet conservés ; la racine, enfouie dans le crâne, ne bouge pas). Le facteur est le plus
grand qui met le point le plus bas de la mèche au-dessus d'une ligne de coupe qui dépend de l'angle autour de la tête (nuque basse,
côtés au-dessus du lobe, avant inchangé), plus un décalage propre à chaque mèche pour une nuque étagée. Dessus, frange, couleur : inchangés."""
import bpy, bmesh, math, numpy as np
from mathutils import Vector
from mathutils.bvhtree import BVHTree
import v16pc as P16
CO = P16.CO
CRANE = np.array([0.0, -1.5, 164.0])      # centre du crâne (cm, repère v15/v16)
COUPE = dict(cote=160.0, nuque=155.6, avant=157.6, etage=1.1, cy=-2.0, kmin=0.22)

def _bvh(nom):
    o = bpy.data.objects[nom]; bm = bmesh.new(); bm.from_mesh(o.data); M = np.array(o.matrix_world)
    for v in bm.verts: v.co = Vector((np.array(v.co) @ M[:3, :3].T + M[:3, 3]) * 100)
    bmesh.ops.triangulate(bm, faces=bm.faces); bm.normal_update(); t = BVHTree.FromBMesh(bm); return t, bm
def zlim(p, i):
    c = COUPE; d = np.array([p[0], p[1] - c['cy']]); yh = d[1] / (np.linalg.norm(d) + 1e-9)
    b = CO.sm(-0.2, 0.7, yh); f = CO.sm(0.2, 0.7, -yh)
    return c['cote'] - (c['cote'] - c['nuque']) * b - (c['cote'] - c['avant']) * f + c['etage'] * 0.5 * (1 + math.sin(i * 2.31 + 0.7))
def raccourcir(src='Cheveux15', nom='Cheveux16', tete='T16'):
    o = P16.copie(src, nom); Q = P16.P(o); lab, n = P16.iles(o); bv, bm = _bvh(tete); R = dict(meches=n, raccourcies=0, k_min=1.0)
    for i in range(n):
        idx = np.flatnonzero(lab == i); X = Q[idx]
        # extrémités = les deux sommets les plus éloignés ; la racine est celle qui est la plus proche du centre du crâne
        a = X[int(np.argmax(np.linalg.norm(X - X.mean(0), axis=1)))]; b = X[int(np.argmax(np.linalg.norm(X - a, axis=1)))]
        r, tip = (a, b) if np.linalg.norm(a - CRANE) < np.linalg.norm(b - CRANE) else (b, a); d = (tip - r) / (np.linalg.norm(tip - r) + 1e-9)
        s = np.maximum((X - r) @ d, 0); zl = zlim(tip, i)
        if X[:, 2].min() >= zl: continue
        f = lambda k: (X - ((1 - k) * s)[:, None] * d)[:, 2].min()
        lo, hi = COUPE['kmin'], 1.0
        if f(lo) < zl: k = lo
        else:
            for _ in range(30):
                m = 0.5 * (lo + hi)
                if f(m) >= zl: lo = m
                else: hi = m
            k = lo
        Q[idx] = X - ((1 - k) * s)[:, None] * d; R['raccourcies'] += 1; R['k_min'] = min(R['k_min'], round(k, 3))
    bm.free(); P16.pose(o, Q); R['z_min'] = round(float(Q[:, 2].min()), 2); R['tris'] = P16.tris(o); return R
def degager(nom='Cheveux16', corps='CORPS16', marge=0.3):
    """Pointes entrées dans les vêtements / l'épaulière (pas la peau) : repoussées à leur surface + marge."""
    c = bpy.data.objects[corps]; bm = bmesh.new(); bm.from_mesh(c.data); lab, k = CO.peau(bm); bm.faces.ensure_lookup_table()
    for v in bm.verts: v.co = v.co * 100
    bmesh.ops.triangulate(bm, faces=bm.faces); bm.normal_update(); bv = BVHTree.FromBMesh(bm); peau = [lab[f.verts[0].index] == k for f in bm.faces]
    o = bpy.data.objects[nom]; P = P16.P(o); n = 0; dm = 0.0
    for i, p in enumerate(P):
        loc, nr, fi, d = bv.find_nearest(Vector(p))
        if loc is None or d > 1.2 or peau[fi]: continue          # bord libre du col : un point loin au-dessus serait "derrière" sa normale
        sd = (Vector(p) - loc).dot(nr)
        if sd < marge: q = loc + nr * marge; dm = max(dm, (q - Vector(p)).length); P[i] = np.array(q); n += 1
    bm.free(); P16.pose(o, P); return dict(repousses=n, max_cm=round(dm, 2))
def mesures(nom='Cheveux16', menton=152.62):
    """Point le plus bas (cm) : global, nuque (y > 0), côtés (|x| > 6), par rapport au menton et au haut du col."""
    P = P16.P(bpy.data.objects[nom]); r = lambda x: round(float(x), 2)
    nq = P[P[:, 1] > 0]; co = P[np.abs(P[:, 0]) > 6]
    return dict(z_min=r(P[:, 2].min()), sous_menton=r(menton - P[:, 2].min()), nuque_min=r(nq[:, 2].min()), cotes_min=r(co[:, 2].min()),
                largeur=r(P[:, 0].max() - P[:, 0].min()), sommet=r(P[:, 2].max()))
