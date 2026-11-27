"""Fantassin v17 : rendus de contrôle et planches (références à côté, même hauteur)."""
import bpy, numpy as np
import v17pc as K
TETE = ('OEIL15_L', 'OEIL15_R', 'OREILLE15_L', 'OREILLE15_R')
def equip(): return tuple(o.name for o in bpy.data.objects if o.type == 'MESH' and o.name.startswith('E17_') and not o.name.endswith('_t'))
def vues(noms, pre, centre, hauteur, vues=('face', '34', 'profil', 'dos'), res=(420, 420), clay=False, engine=None):
    K.only(*noms); K.lumieres(); K.reglages(); out = []
    for v in vues:
        p = K.R + '\\%s_%s%s.png' % (pre, v, '_a' if clay else '')
        K.render(p, K.cam('C17_' + v, v, centre, hauteur), res, engine=engine or ('BLENDER_WORKBENCH' if clay else 'BLENDER_EEVEE_NEXT'), clay=clay)
        out.append(K.img(p)[..., :3].copy())
    return out
def bande(noms, pre, centre, hauteur, out, res=(420, 420), clay=False, refs=()):
    T = vues(noms, pre, centre, hauteur, res=res, clay=clay); R = [K.ajuste(r, res[1]) for r in refs]
    K.save(K.rangee(R + T, res[1]), out); return out

FINAL = ('Fantassin', 'Equipement', 'Vetements', 'Cape', 'Epauliere', 'Cheveux17') + TETE
EQ = {'epauliere': (30, 400, 370, 690), 'gilet': (370, 400, 575, 790), 'cape': (610, 400, 840, 850), 'jupe': (840, 420, 1090, 800),
      'bracelets': (1090, 450, 1270, 680), 'pantalon': (1280, 400, 1470, 800), 'bottes': (1490, 490, 1770, 775)}
def corps_entier(out, h=880):
    """Splash + planche d'équipement (à gauche) puis face / 3-4 / profil / dos, même hauteur."""
    T = vues(FINAL, 'fin', (0, 0, 0.87), 1.85, vues=('face', '34', 'profil', 'dos'), res=(h // 2, h))
    sp = ref('splash_art_final.png'); eq = ref(K.REF_EQ)
    haut = K.rangee([sp] + T, h); bas = K.ajuste(eq, int(haut.shape[1] * eq.shape[0] / eq.shape[1]))
    K.save(K.empile([haut, bas]), out); return out
def ref(nom, boite=None): return K.ref(nom, boite)
def details(out, h=420):
    """Une ligne par groupe : pièce de référence, puis rendu face / 3-4 / dos (ou profil) cadré sur la pièce."""
    eq = K.ref(K.REF_EQ); L = []
    for cle, (c, s, vv) in (('gilet', ((0.0, 0.0, 1.22), 0.62, ('face', '34', 'dos'))), ('epauliere', ((0.2, 0.0, 1.36), 0.42, ('face', '34c', 'profil'))),
                            ('jupe', ((0.0, 0.0, 0.85), 0.62, ('face', '34', 'dos'))), ('bottes', ((0.0, 0.0, 0.22), 0.52, ('face', '34', 'profil'))),
                            ('bracelets', ((-0.36, -0.04, 1.0), 0.40, ('face', '34', 'dos'))), ('cape', ((0.1, 0.1, 1.0), 1.1, ('dos', '34d', 'profil')))):
        x0, y0, x1, y1 = EQ[cle]; r = eq[y0:y1, x0:x1]; T = vues(FINAL, 'd_' + cle, c, s, vues=vv, res=(h, h)); L.append(K.rangee([r] + T, h))
    K.save(K.empile(L), out); return out
def anatomie(out, h=880):
    T = vues(('HBM17', 'NU17_TETE', 'Cheveux17') + TETE, 'nu', (0, 0, 0.87), 1.85, vues=('face', '34', 'profil', 'dos'), res=(h // 2, h))
    A = vues(('HBM17', 'NU17_TETE', 'Cheveux17') + TETE, 'nu', (0, 0, 0.87), 1.85, vues=('face', 'profil'), res=(h // 2, h), clay=True)
    K.save(K.rangee([ref('splash_art_final.png')] + T + A, h), out); return out
