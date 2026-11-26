"""Fantassin v18 : matières des HAUT-POLYS (Cycles), lues sur la planche d'équipement, cuites ensuite sur les bas-polys.
Le relief (craquelures, biseaux, rivets, coutures, éclats) est dans la GÉOMÉTRIE du haut-poly ; la matière ajoute :
- creux (occlusion locale 2 mm) -> lignes de craquelure CLAIRES (cuir sec craquelé : fibres grises visibles, comme sur la planche) ;
- arêtes (pointiness) -> usure claire ;
- grain CC0 (ambientCG Leather030 / Concrete034 / Rock035, projection en boîte, coordonnées objet) en relief fin (bump) ;
- taches bleutées / turquoise sombres (planche : reflets bleus dans le cuir).
"""
import bpy, os
import v18pc as K
from v17_matieres import _n, _l, _ramp, _mat, _mix, _bump

def _img(nt, chemin, loc, data=True, echelle=8.0, tc=None, mel=0.25):
    im = bpy.data.images.load(chemin, check_existing=True); im.colorspace_settings.name = 'Non-Color' if data else 'sRGB'
    t = _n(nt, 'ShaderNodeTexImage', loc, projection='BOX', projection_blend=mel); t.image = im
    mp = _n(nt, 'ShaderNodeMapping', (loc[0] - 200, loc[1])); mp.inputs['Scale'].default_value = (echelle, echelle, echelle)
    if tc is not None: _l(nt, tc, mp, 'Object', 'Vector')
    _l(nt, mp, t, 0, 'Vector'); return t
def _cc0(nom, suf): return K.CC0 + '\\%s\\%s_2K-JPG_%s.jpg' % (nom, nom, suf)
def _ao(nt, loc, dist):
    a = _n(nt, 'ShaderNodeAmbientOcclusion', loc, only_local=True, samples=16); a.inputs['Distance'].default_value = dist; return a
def _geo(nt, loc): return _n(nt, 'ShaderNodeNewGeometry', loc)

def cuir(nom='M18_CUIR', base=(0.0062, 0.0074, 0.0125), clair=(0.075, 0.082, 0.098), bleu=(0.006, 0.020, 0.036), grain=0.35):
    """Cuir noir bleuté très sombre (planche) : sRGB ≈ 0,14 / 0,15 / 0,18 en surface ; fissures et arêtes usées gris clair."""
    m, nt, bsdf, tc = _mat(nom)
    ao = _ao(nt, (-1100, 500), 0.0025); cav = _n(nt, 'ShaderNodeMapRange', (-900, 500), in_1=0.62, in_2=0.86, in_3=1.0, in_4=0.0); _l(nt, ao, cav, 'AO', 0)
    ge = _geo(nt, (-1100, 250)); arete = _n(nt, 'ShaderNodeMapRange', (-900, 250), in_1=0.53, in_2=0.60, in_3=0.0, in_4=1.0); _l(nt, ge, arete, 'Pointiness', 0)
    br = _n(nt, 'ShaderNodeTexNoise', (-1100, 0), in_Scale=9.0, in_Detail=5.0, in_Roughness=0.6); _l(nt, tc, br, 'Object', 'Vector')
    tache = _n(nt, 'ShaderNodeMapRange', (-900, 0), in_1=0.60, in_2=0.74, in_3=0.0, in_4=0.7); _l(nt, br, tache, 0, 0)
    br2 = _n(nt, 'ShaderNodeTexNoise', (-1100, -200), in_Scale=60.0, in_Detail=4.0); _l(nt, tc, br2, 'Object', 'Vector')
    var = _n(nt, 'ShaderNodeMapRange', (-900, -200), in_1=0.3, in_2=0.7, in_3=0.75, in_4=1.25); _l(nt, br2, var, 0, 0)
    c0 = _mix(nt, (-650, 0), base, bleu, tache)
    c1 = _mix(nt, (-450, 0), c0, (1, 1, 1), 1.0, 'MULTIPLY'); _l(nt, var, c1, 0, 7)
    c2 = _mix(nt, (-250, 0), c1, clair, cav)
    ar = _n(nt, 'ShaderNodeMath', (-450, 250), operation='MULTIPLY', in_1=0.7); _l(nt, arete, ar, 0, 0)
    c3 = _mix(nt, (-50, 0), c2, (clair[0] * 0.8, clair[1] * 0.8, clair[2] * 0.85), ar)
    at = _n(nt, 'ShaderNodeAttribute', (-450, 650), attribute_type='GEOMETRY', attribute_name='fis')
    fr = _n(nt, 'ShaderNodeMapRange', (-250, 650), in_1=0.35, in_2=0.95, in_3=0.0, in_4=0.55); _l(nt, at, fr, 'Fac', 0)
    c3 = _mix(nt, (100, 0), c3, (clair[0] * 1.1, clair[1] * 1.15, clair[2] * 1.25), fr)
    g = _img(nt, _cc0('Leather030', 'Displacement'), (-500, -500), True, 9.0, tc)
    bp = _bump(nt, (500, -300), g, grain, 0.0006)
    rg = _n(nt, 'ShaderNodeMapRange', (300, 100), in_1=0.0, in_2=1.0, in_3=0.62, in_4=0.42); _l(nt, arete, rg, 0, 0)
    _l(nt, c3, bsdf, 2, 'Base Color'); _l(nt, rg, bsdf, 0, 'Roughness'); _l(nt, bp, bsdf, 0, 'Normal')
    bsdf.inputs['Specular IOR Level'].default_value = 0.45; return m

def laiton(nom='M18_LAITON'):
    """Laiton vieilli : creux bruns oxydés, arêtes polies plus claires, rayures fines."""
    m, nt, bsdf, tc = _mat(nom)
    ao = _ao(nt, (-1000, 400), 0.004); cav = _n(nt, 'ShaderNodeMapRange', (-800, 400), in_1=0.5, in_2=0.95, in_3=1.0, in_4=0.0); _l(nt, ao, cav, 'AO', 0)
    ge = _geo(nt, (-1000, 150)); ar = _n(nt, 'ShaderNodeMapRange', (-800, 150), in_1=0.52, in_2=0.62, in_3=0.0, in_4=1.0); _l(nt, ge, ar, 'Pointiness', 0)
    br = _n(nt, 'ShaderNodeTexNoise', (-1000, -100), in_Scale=90.0, in_Detail=6.0); _l(nt, tc, br, 'Object', 'Vector')
    v = _n(nt, 'ShaderNodeMapRange', (-800, -100), in_1=0.35, in_2=0.65, in_3=0.8, in_4=1.15); _l(nt, br, v, 0, 0)
    c0 = _mix(nt, (-550, 0), (0.30, 0.20, 0.075), (1, 1, 1), 1.0, 'MULTIPLY'); _l(nt, v, c0, 0, 7)
    c1 = _mix(nt, (-350, 0), c0, (0.07, 0.05, 0.03), cav)
    c2 = _mix(nt, (-150, 0), c1, (0.55, 0.42, 0.20), ar)
    rg = _n(nt, 'ShaderNodeMapRange', (100, 200), in_1=0.0, in_2=1.0, in_3=0.42, in_4=0.85); _l(nt, cav, rg, 0, 0)
    sc = _n(nt, 'ShaderNodeTexNoise', (-500, -400), in_Scale=400.0, in_Detail=2.0, in_Distortion=3.0); _l(nt, tc, sc, 'Object', 'Vector')
    bp = _bump(nt, (300, -300), sc, 0.15, 0.0003)
    _l(nt, c2, bsdf, 2, 'Base Color'); bsdf.inputs['Metallic'].default_value = 1.0; _l(nt, rg, bsdf, 0, 'Roughness'); _l(nt, bp, bsdf, 0, 'Normal'); return m

def fil(nom='M18_FIL'):
    m, nt, bsdf, tc = _mat(nom); bsdf.inputs['Base Color'].default_value = (0.075, 0.072, 0.066, 1); bsdf.inputs['Roughness'].default_value = 0.85; return m

def pierre(nom='M18_PIERRE', base=(0.055, 0.064, 0.080), clair=(0.16, 0.17, 0.19), sombre=(0.018, 0.022, 0.03)):
    """Pierre grise bleutée SOMBRE (v17 trop claire) : fissures et creux sombres, arêtes cassées plus claires (éclats frais),
    grain et petits cratères (ambientCG Concrete034 en relief, Rock035 en variation de teinte)."""
    m, nt, bsdf, tc = _mat(nom)
    ao = _ao(nt, (-1100, 500), 0.004); cav = _n(nt, 'ShaderNodeMapRange', (-900, 500), in_1=0.45, in_2=0.95, in_3=1.0, in_4=0.0); _l(nt, ao, cav, 'AO', 0)
    ge = _geo(nt, (-1100, 250)); ar = _n(nt, 'ShaderNodeMapRange', (-900, 250), in_1=0.52, in_2=0.62, in_3=0.0, in_4=1.0); _l(nt, ge, ar, 'Pointiness', 0)
    rc = _img(nt, _cc0('Rock035', 'Color'), (-1100, 0), True, 3.0, tc)
    g = _n(nt, 'ShaderNodeRGBToBW', (-850, 0)); _l(nt, rc, g, 0, 0)
    v = _n(nt, 'ShaderNodeMapRange', (-650, 0), in_1=0.0, in_2=0.35, in_3=0.75, in_4=1.35); _l(nt, g, v, 0, 0)
    c0 = _mix(nt, (-450, 0), base, (1, 1, 1), 1.0, 'MULTIPLY'); _l(nt, v, c0, 0, 7)
    c1 = _mix(nt, (-250, 0), c0, sombre, cav)
    c2 = _mix(nt, (-50, 0), c1, clair, ar)
    d = _img(nt, _cc0('Concrete034', 'Displacement'), (-500, -500), True, 6.0, tc)
    bp = _bump(nt, (400, -300), d, 0.5, 0.0012)
    rg = _n(nt, 'ShaderNodeMapRange', (200, 150), in_1=0.0, in_2=1.0, in_3=0.82, in_4=0.6); _l(nt, ar, rg, 0, 0)
    at = _n(nt, 'ShaderNodeAttribute', (-300, 700), attribute_type='GEOMETRY', attribute_name='lum')
    fis = _n(nt, 'ShaderNodeAttribute', (-300, 900), attribute_type='GEOMETRY', attribute_name='fis')
    fr = _n(nt, 'ShaderNodeMapRange', (-100, 900), in_1=0.3, in_2=0.95, in_3=0.0, in_4=0.5); _l(nt, fis, fr, 'Fac', 0)
    c3 = _mix(nt, (150, 0), c2, (0.02, 0.025, 0.03), fr)                              # craquelures sombres
    c4 = _mix(nt, (350, 0), c3, (0.04, 0.45, 0.50), at)                               # cœur turquoise de la grande fissure
    em = _mix(nt, (350, -600), (0, 0, 0), (0.0, 0.85, 0.95), at)
    _l(nt, c4, bsdf, 2, 'Base Color'); _l(nt, rg, bsdf, 0, 'Roughness'); _l(nt, bp, bsdf, 0, 'Normal')
    _l(nt, em, bsdf, 2, 'Emission Color'); bsdf.inputs['Emission Strength'].default_value = 9.0; return m

def fissure(nom='M18_FISSURE', force=6.0):
    """Cœur de la grande fissure : turquoise émissif (planche : cyan saturé, halo)."""
    m, nt, bsdf, tc = _mat(nom); bsdf.inputs['Base Color'].default_value = (0.05, 0.55, 0.60, 1); bsdf.inputs['Roughness'].default_value = 0.4
    bsdf.inputs['Emission Color'].default_value = (0.08, 0.85, 0.90, 1); bsdf.inputs['Emission Strength'].default_value = force; return m

def tout(): return [f().name for f in (cuir, laiton, fil, pierre, fissure)]
