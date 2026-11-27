"""Fantassin v19 : bas-polys, cuisson haut-poly -> bas-poly et GLB d'ESSAI (hors `assets/`), en réutilisant v18_cuisson / v18_glb.
    import v19_cuisson as CU
    CU.bas()                                   # bas-polys gilet (GV19_*) et épaulière (EV19_*), collection V19_BP
    CU.preparer('gilet'); CU.preparer('epauliere')
    for c in CU.CARTES: CU.cuire('gilet', c)   # UNE carte par appel MCP (la cuisson ne passe pas par le minuteur K.bg)
    CU.orm('gilet'); CU.final('gilet') ; idem épaulière
    CU.glb()                                   # GLB d'essai : Gilet / Epauliere v19 à la place des v18 ; budget du corps habillé
Atlas 2048 (4096 seulement si le détail le demande : à signaler, le contrat dit 2048).
"""
import bpy, numpy as np
import v19pc as K, v18_cuisson as C18, v18_glb as G18L, v18_detail as DT
import v19_gilet as GI, v19_epauliere as EP

C18.K = K
C18.OBJ = {'gilet': 'Gilet19', 'epauliere': 'Epauliere19'}
C18.nomim = lambda at, c: 'chr_fantassin_v19_%s_%s' % (at, c)
CARTES = C18.CARTES

def bas():
    for o in list(bpy.data.collections['V19_BP'].objects): bpy.data.objects.remove(o)
    r = dict(gilet=GI.construire(6))
    noms = []
    for nom, dl in EP.ETAT['dalles'].items(): noms.append(dl.bas().name)
    for n in [x for x in EP.ETAT['hp'] if x.startswith(('E19_LAITON', 'E19_SANGLE', 'E19_JOINT'))]:
        o = bpy.data.objects[n]; c = o.copy(); c.data = o.data.copy(); c.name = n.replace('_HP', '_BP'); K.coll('V19_BP').objects.link(c)
        for cl in list(c.users_collection):
            if cl.name != 'V19_BP': cl.objects.unlink(c)
        if K.tris(c) > 120: DT.reduire(c, 120 if 'JOINT' in n else 60)
        noms.append(c.name)
    EP.ETAT['bp'] = noms; r['epauliere'] = dict(bp=len(noms), tris=sum(K.tris(bpy.data.objects[n]) for n in noms)); return r

def hp(atlas):
    pre = 'G19_' if atlas == 'gilet' else 'E19_'
    return [o.name for o in bpy.data.collections['V19_HP'].objects if o.name.startswith(pre) and o.type == 'MESH']
def preparer(atlas, budget=None):
    bp = GI.ETAT['bp'] if atlas == 'gilet' else EP.ETAT['bp']; r = C18.preparer(atlas, bp)
    o = bpy.data.objects[C18.OBJ[atlas]]
    for cl in list(o.users_collection): cl.objects.unlink(o)
    K.coll('V19_FINAL').objects.link(o); return r
def cuire(atlas, carte, taille=2048):
    return C18.cuire(atlas, hp(atlas), carte, taille=taille, extr=0.010, dist=0.03)
def orm(atlas, taille=2048): return C18.orm(atlas, taille)
def final(atlas): return C18.final(atlas, emission_force=6.0)
