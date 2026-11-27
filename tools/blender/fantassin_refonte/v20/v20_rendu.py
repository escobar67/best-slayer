"""Fantassin v20 : rendus de contrôle (Cycles GPU, éclairage de planche v18) et rendus de silhouette pour les superpositions.
    import v20_rendu as RD ; RD.vue(noms, 'face', centre, echelle, (800, 800), 'nom')   -> chemin PNG dans r20\\
"""
import bpy, numpy as np
import v20pc as K, v18_planche as PL
def vue(noms, v, c, s, res=(800, 800), nom='x', samples=48, argile=False, ortho=True, transparent=False):
    PL.reglages(samples); K.only(*noms); p = K.R + '\\%s.png' % nom
    cam = K.cam('C20_' + nom[:40], v, c, s, ortho=ortho)
    return K.render(p, cam, res, engine='BLENDER_WORKBENCH' if argile else 'CYCLES', clay=argile, transparent=transparent)
def silhouette(noms, v, c, s, res, nom):
    """Rendu alpha (Workbench, fond transparent) pour l'IoU."""
    K.only(*noms); p = K.R + '\\%s.png' % nom; cam = K.cam('C20_' + nom[:40], v, c, s)
    return K.render(p, cam, res, engine='BLENDER_WORKBENCH', clay=True, transparent=True)
REMPLACES = {'G19_COL_HP'}
def gilet_hp():
    return [o.name for o in bpy.data.collections['V19_HP'].objects if o.name.startswith(('G19_', 'G20_')) and o.name not in REMPLACES and o.type == 'MESH']
def epauliere_hp():
    noms = [o.name for o in bpy.data.collections['V19_HP'].objects if o.name.startswith(('E19_', 'E20_')) and o.type == 'MESH']
    out = []
    for n in noms:
        if n.startswith('E19_') and n.replace('E19_', 'E20_') in noms: continue       # remplacé par la v20
        out.append(n)
    return out
