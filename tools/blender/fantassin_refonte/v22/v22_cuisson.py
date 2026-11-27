"""Fantassin v22 : cuisson haut-poly -> bas-poly (Cycles GPU) d'atlas 2048 en réutilisant v18_cuisson / v20_cuisson.
Atlas : `epee` (nouvelle épée seule, objet `Epee22` ; les lames dorsales gardent l'atlas `armes` v20), `cuir` (Equipement22 :
bottes refaites + jupe, brassard, bandage, poche v20 recuites telles quelles). UNE carte par appel MCP.
    import v22_cuisson as CU ; CU.preparer('epee', bp, hp) ; CU.cuire('epee', 'albedo') ... ; CU.orm('epee') ; CU.final('epee')
"""
import bpy, numpy as np
import v22pc as K, v18_cuisson as C18, v17_cuisson as C17, v20_cuisson as C20

C18.K = K
OBJ = {'epee': 'Epee22', 'cuir': 'Equipement22', 'bottes': 'Bottes22'}
LISTES = {}
CAGE = {'epee': (0.007, 0.02), 'cuir': (0.022, 0.055), 'bottes': (0.022, 0.055)}
def _maj():
    C18.OBJ = OBJ; C18.nomim = lambda at, c: 'chr_fantassin_v22_%s_%s' % (at, c)
def preparer(atlas, bp, hp, marge=0.004, angle=66.0):
    _maj(); LISTES[atlas] = (list(bp), list(hp)); r = C18.preparer(atlas, bp, marge=marge, angle=angle); o = bpy.data.objects[OBJ[atlas]]
    for cl in list(o.users_collection): cl.objects.unlink(o)
    K.coll('V22_FINAL').objects.link(o); return r
def cuire(atlas, carte, taille=2048):
    _maj(); bp, hp = LISTES[atlas]; H = [bpy.data.objects[n] for n in hp]; muet = carte != 'ao'
    K.only(*(hp + [OBJ[atlas]]))
    _CY = C17._cycles; C17._cycles = (lambda samples=8: _CY(1 if carte in ('albedo', 'emission', 'metal', 'rough', 'normal') else samples))
    C20._ao_noeuds(H, muet); ex, di = CAGE.get(atlas, (0.010, 0.03))
    try: return C18.cuire(atlas, hp, carte, taille=taille, extr=ex, dist=di)
    finally: C20._ao_noeuds(H, False); C17._cycles = _CY
def assombrir(atlas, taille=2048, k=0.45):
    _maj(); a = bpy.data.images[C18.nomim(atlas, 'albedo')]; o = bpy.data.images[C18.nomim(atlas, 'ao')]
    A = np.array(a.pixels[:]).reshape(taille, taille, 4); O = np.array(o.pixels[:]).reshape(taille, taille, 4)[..., :1]
    A[..., :3] *= (1 - k + k * O); a.pixels.foreach_set(A.astype('f4').ravel()); a.save(); return float(A[..., :3].mean())
def orm(atlas, taille=2048): _maj(); return C18.orm(atlas, taille)
def final(atlas, emission_force=6.0):
    _maj(); nom = C18.final(atlas, emission_force=emission_force); m = bpy.data.materials[nom]; m.name = 'M22F_' + atlas.upper(); return m.name
