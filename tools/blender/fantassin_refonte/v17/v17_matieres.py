"""Fantassin v17 : matières procédurales PBR (Cycles), lues sur la planche d'équipement du 2026-11-26, puis cuites en atlas 2048
(albédo, normale, ORM, émission) par `v17_cuisson`. Coordonnées objet (pièces en repère monde) : motif continu d'une pièce à l'autre.
Pas de toon, pas de contour : microrelief visible (cellules « écailles » du cuir et de la pierre, trame du tissu, coutures).
"""
import bpy

def _n(nt, t, loc=(0, 0), **kw):
    n = nt.nodes.new(t); n.location = loc
    for k, v in kw.items():
        if k.startswith('in_'):
            key = k[3:]; key = int(key) if key.isdigit() else key.replace('_', ' '); n.inputs[key].default_value = v
        else: setattr(n, k, v)
    return n
def _l(nt, a, b, oa=0, ib=0):
    if a.bl_idname == 'ShaderNodeMix' and getattr(a, 'data_type', '') == 'RGBA' and oa == 0: oa = 2
    nt.links.new(a.outputs[oa], b.inputs[ib])
def _ramp(nt, loc, stops):
    r = _n(nt, 'ShaderNodeValToRGB', loc); el = r.color_ramp.elements
    while len(el) > len(stops): el.remove(el[-1])
    while len(el) < len(stops): el.new(0.5)
    for e, (p, c) in zip(el, stops): e.position = p; e.color = c if len(c) == 4 else (*c, 1)
    return r
def _mat(nom):
    m = bpy.data.materials.get(nom) or bpy.data.materials.new(nom); m.use_nodes = True; nt = m.node_tree; nt.nodes.clear()
    out = _n(nt, 'ShaderNodeOutputMaterial', (1200, 0)); bsdf = _n(nt, 'ShaderNodeBsdfPrincipled', (900, 0)); _l(nt, bsdf, out)
    tc = _n(nt, 'ShaderNodeTexCoord', (-1400, 0)); return m, nt, bsdf, tc
def _cellules(nt, tc, echelle, loc, rnd=1.0):
    """Cellules irrégulières (écailles) : distance au bord + couleur de cellule."""
    vor = _n(nt, 'ShaderNodeTexVoronoi', loc, feature='DISTANCE_TO_EDGE', in_Scale=echelle, in_Randomness=rnd); _l(nt, tc, vor, 'Object', 'Vector')
    vc = _n(nt, 'ShaderNodeTexVoronoi', (loc[0], loc[1] - 220), in_Scale=echelle, in_Randomness=rnd); _l(nt, tc, vc, 'Object', 'Vector')
    return vor, vc
def _bruit(nt, tc, echelle, loc, det=6.0, rough=0.6):
    n = _n(nt, 'ShaderNodeTexNoise', loc, in_Scale=echelle, in_Detail=det, in_Roughness=rough); _l(nt, tc, n, 'Object', 'Vector'); return n
def _fissures(nt, tc, echelle, largeur, loc, masque=None, w=0.0):
    """Lignes fines lumineuses : |bruit - 0,5| < largeur (fissures turquoise)."""
    n = _n(nt, 'ShaderNodeTexNoise', loc, in_Scale=echelle, in_Detail=3.0, in_Roughness=0.55, in_Distortion=0.4); _l(nt, tc, n, 'Object', 'Vector')
    if w: n.inputs['W'].default_value = w; n.noise_dimensions = '4D'
    a = _n(nt, 'ShaderNodeMath', (loc[0] + 200, loc[1]), operation='SUBTRACT', in_1=0.5); _l(nt, n, a, 0, 0)
    ab = _n(nt, 'ShaderNodeMath', (loc[0] + 380, loc[1]), operation='ABSOLUTE'); _l(nt, a, ab)
    ln = _n(nt, 'ShaderNodeMapRange', (loc[0] + 560, loc[1]), in_1=largeur, in_2=0.0, in_3=0.0, in_4=1.0); _l(nt, ab, ln, 0, 0)
    if masque is not None:
        mm = _n(nt, 'ShaderNodeMath', (loc[0] + 740, loc[1]), operation='MULTIPLY'); _l(nt, ln, mm, 0, 0); _l(nt, masque, mm, 0, 1); return mm
    return ln
def _mix(nt, loc, a, b, f, blend='MIX'):
    m = _n(nt, 'ShaderNodeMix', loc, data_type='RGBA', blend_type=blend)
    for x, i in ((a, 6), (b, 7)):
        if isinstance(x, tuple): m.inputs[i].default_value = (*x, 1) if len(x) == 3 else x
        else: _l(nt, x, m, 0, i)
    if isinstance(f, (int, float)): m.inputs[0].default_value = f
    else: _l(nt, f, m, 0, 0)
    return m
def _bump(nt, loc, h, force, dist=0.002, normal=None):
    b = _n(nt, 'ShaderNodeBump', loc, in_Strength=force, in_Distance=dist); _l(nt, h, b, 0, 'Height')
    if normal is not None: _l(nt, normal, b, 'Normal', 'Normal')
    return b

def cuir(nom='M17_CUIR', base=(0.020, 0.023, 0.030), bord=(0.036, 0.038, 0.044), echelle=30.0, rouille=0.30):
    """Cuir noir bleuté usé à écailles : cellules irrégulières, sillons, usure claire sur les crêtes, traces brun-rouille."""
    m, nt, bsdf, tc = _mat(nom)
    vor, vc = _cellules(nt, tc, echelle, (-1100, 300))
    sil = _n(nt, 'ShaderNodeMapRange', (-850, 300), in_1=0.0, in_2=0.05, in_3=0.0, in_4=1.0); _l(nt, vor, sil, 'Distance', 0)
    var = _n(nt, 'ShaderNodeMapRange', (-850, 80), in_1=0.0, in_2=1.0, in_3=0.85, in_4=1.15); _l(nt, vc, var, 'Color', 0)
    c0 = _mix(nt, (-600, 300), bord, base, sil)
    c1 = _mix(nt, (-400, 300), c0, (1, 1, 1), 1.0, 'MULTIPLY'); _l(nt, var, c1, 0, 7)
    br = _bruit(nt, tc, 9.0, (-1100, -250)); usure = _n(nt, 'ShaderNodeMapRange', (-850, -250), in_1=0.55, in_2=0.75, in_3=0.0, in_4=rouille); _l(nt, br, usure, 0, 0)
    c2 = _mix(nt, (-200, 300), c1, (0.075, 0.045, 0.03), usure)
    fin = _bruit(nt, tc, 260.0, (-1100, -500), det=4)
    rg = _n(nt, 'ShaderNodeMapRange', (-600, -400), in_1=0.3, in_2=0.7, in_3=0.62, in_4=0.85); _l(nt, fin, rg, 0, 0)
    h = _n(nt, 'ShaderNodeMath', (-400, -100), operation='MULTIPLY_ADD', in_1=0.25); _l(nt, fin, h, 0, 0); _l(nt, sil, h, 0, 2)
    bp = _bump(nt, (600, -250), h, 0.22, 0.0008)
    _l(nt, c2, bsdf, 2, 'Base Color'); _l(nt, rg, bsdf, 0, 'Roughness'); _l(nt, bp, bsdf, 0, 'Normal')
    bsdf.inputs['Specular IOR Level'].default_value = 0.22; return m

def tissu(nom='M17_TISSU', base=(0.018, 0.019, 0.023), echelle_trame=900.0):
    """Toile noire épaisse : trame croisée fine, chiné, poussière claire dans les creux."""
    m, nt, bsdf, tc = _mat(nom)
    w1 = _n(nt, 'ShaderNodeTexWave', (-1100, 200), wave_type='BANDS', bands_direction='X', in_Scale=echelle_trame * 0.35, in_Distortion=1.5); _l(nt, tc, w1, 'Object', 'Vector')
    w2 = _n(nt, 'ShaderNodeTexWave', (-1100, 0), wave_type='BANDS', bands_direction='Z', in_Scale=echelle_trame * 0.35, in_Distortion=1.5); _l(nt, tc, w2, 'Object', 'Vector')
    tr = _n(nt, 'ShaderNodeMath', (-850, 100), operation='MULTIPLY'); _l(nt, w1, tr, 1, 0); _l(nt, w2, tr, 1, 1)
    br = _bruit(nt, tc, 14.0, (-1100, -250)); ch = _n(nt, 'ShaderNodeMapRange', (-850, -250), in_1=0.3, in_2=0.75, in_3=0.75, in_4=1.5); _l(nt, br, ch, 0, 0)
    c = _mix(nt, (-500, 200), base, (1, 1, 1), 1.0, 'MULTIPLY'); _l(nt, ch, c, 0, 7)
    gr = _bruit(nt, tc, 70.0, (-1100, -500), det=3); pous = _n(nt, 'ShaderNodeMapRange', (-850, -500), in_1=0.62, in_2=0.78, in_3=0.0, in_4=0.35); _l(nt, gr, pous, 0, 0)
    c2 = _mix(nt, (-250, 200), c, (0.07, 0.065, 0.06), pous)
    h = _n(nt, 'ShaderNodeMath', (-500, -100), operation='MULTIPLY_ADD', in_1=0.4); _l(nt, tr, h, 0, 0); _l(nt, gr, h, 0, 2)
    bp = _bump(nt, (600, -250), h, 0.10, 0.0004)
    _l(nt, c2, bsdf, 2, 'Base Color'); bsdf.inputs['Roughness'].default_value = 0.88; _l(nt, bp, bsdf, 0, 'Normal')
    bsdf.inputs['Specular IOR Level'].default_value = 0.15; bsdf.inputs['Sheen Weight'].default_value = 0.04; return m

def cape(nom='M17_CAPE', z_bas=0.55, z_haut=0.95):
    """Drap bleu-noir marbré de bleu-vert vers le bas, écailles discrètes, fissures turquoise émissives dans la moitié basse."""
    m, nt, bsdf, tc = _mat(nom)
    sep = _n(nt, 'ShaderNodeSeparateXYZ', (-1200, -700)); _l(nt, tc, sep, 'Object', 0)
    bas = _n(nt, 'ShaderNodeMapRange', (-1000, -700), in_1=z_haut, in_2=z_bas, in_3=0.0, in_4=1.0); _l(nt, sep, bas, 2, 0)
    br = _bruit(nt, tc, 4.5, (-1200, 300), det=8, rough=0.65)
    mb = _n(nt, 'ShaderNodeMath', (-900, 300), operation='MULTIPLY_ADD', in_1=0.55); _l(nt, br, mb, 0, 0); _l(nt, bas, mb, 0, 2)
    tache = _n(nt, 'ShaderNodeMapRange', (-700, 300), in_1=0.80, in_2=1.20, in_3=0.0, in_4=0.8); _l(nt, mb, tache, 0, 0)
    c0 = _mix(nt, (-450, 300), (0.007, 0.011, 0.017), (0.012, 0.055, 0.068), tache)
    vor, vc = _cellules(nt, tc, 70.0, (-1200, 0))
    sil = _n(nt, 'ShaderNodeMapRange', (-900, 0), in_1=0.0, in_2=0.08, in_3=0.75, in_4=1.0); _l(nt, vor, sil, 'Distance', 0)
    c1 = _mix(nt, (-250, 300), c0, (1, 1, 1), 1.0, 'MULTIPLY'); _l(nt, sil, c1, 0, 7)
    fis = _fissures(nt, tc, 1.4, 0.0035, (-1200, -350), masque=bas)
    em = _n(nt, 'ShaderNodeMix', (300, -400), data_type='RGBA'); em.inputs[6].default_value = (0, 0, 0, 1); em.inputs[7].default_value = (0.15, 0.95, 0.9, 1); _l(nt, fis, em, 0, 0)
    c2 = _mix(nt, (0, 300), c1, (0.25, 0.95, 0.9), fis)
    h = _n(nt, 'ShaderNodeMath', (-500, -100), operation='MULTIPLY_ADD', in_1=0.3); _l(nt, sil, h, 0, 0); _l(nt, br, h, 0, 2)
    bp = _bump(nt, (600, -250), h, 0.12, 0.0008)
    _l(nt, c2, bsdf, 2, 'Base Color'); bsdf.inputs['Roughness'].default_value = 0.82; _l(nt, bp, bsdf, 0, 'Normal')
    _l(nt, em, bsdf, 2, 'Emission Color'); bsdf.inputs['Emission Strength'].default_value = 3.0; bsdf.inputs['Sheen Weight'].default_value = 0.04
    bsdf.inputs['Specular IOR Level'].default_value = 0.18; return m

def doublure(nom='M17_DOUBLURE'):
    m, nt, bsdf, tc = _mat(nom); br = _bruit(nt, tc, 6.0, (-1000, 200), det=8)
    v = _n(nt, 'ShaderNodeMapRange', (-750, 200), in_1=0.3, in_2=0.75, in_3=0.0, in_4=1.0); _l(nt, br, v, 0, 0)
    c = _mix(nt, (-450, 200), (0.10, 0.022, 0.035), (0.24, 0.06, 0.08), v)
    w1 = _n(nt, 'ShaderNodeTexWave', (-1000, -150), wave_type='BANDS', bands_direction='Z', in_Scale=700.0, in_Distortion=2.0); _l(nt, tc, w1, 'Object', 'Vector')
    bp = _bump(nt, (600, -250), w1, 0.2, 0.001)
    _l(nt, c, bsdf, 2, 'Base Color'); bsdf.inputs['Roughness'].default_value = 0.85; _l(nt, bp, bsdf, 0, 'Normal'); bsdf.inputs['Sheen Weight'].default_value = 0.05
    bsdf.inputs['Specular IOR Level'].default_value = 0.2; return m

def pierre(nom='M17_PIERRE'):
    """Dalles de pierre gris clair (splash) à petites écailles craquelées, éclats sombres, points de rouille, grandes fissures turquoise."""
    m, nt, bsdf, tc = _mat(nom)
    vor, vc = _cellules(nt, tc, 9.0, (-1200, 300))
    sil = _n(nt, 'ShaderNodeMapRange', (-950, 300), in_1=0.0, in_2=0.025, in_3=0.0, in_4=1.0); _l(nt, vor, sil, 'Distance', 0)
    var = _n(nt, 'ShaderNodeMapRange', (-950, 80), in_1=0.0, in_2=1.0, in_3=0.90, in_4=1.08); _l(nt, vc, var, 'Color', 0)
    br = _bruit(nt, tc, 7.0, (-1200, -150), det=10, rough=0.7)
    t = _n(nt, 'ShaderNodeMapRange', (-950, -150), in_1=0.3, in_2=0.7, in_3=0.0, in_4=1.0); _l(nt, br, t, 0, 0)
    c0 = _mix(nt, (-700, 300), (0.075, 0.078, 0.085), (0.15, 0.15, 0.16), t)
    c1 = _mix(nt, (-500, 300), (0.05, 0.055, 0.06), c0, sil)
    c2 = _mix(nt, (-300, 300), c1, (1, 1, 1), 1.0, 'MULTIPLY'); _l(nt, var, c2, 0, 7)
    ro = _bruit(nt, tc, 22.0, (-1200, -400), det=6); rm = _n(nt, 'ShaderNodeMapRange', (-950, -400), in_1=0.64, in_2=0.72, in_3=0.0, in_4=0.8); _l(nt, ro, rm, 0, 0)
    c3 = _mix(nt, (-100, 300), c2, (0.20, 0.09, 0.04), rm)
    fis = _fissures(nt, tc, 1.1, 0.0040, (-1200, -650))
    c4 = _mix(nt, (100, 300), c3, (0.3, 0.95, 0.9), fis)
    em = _n(nt, 'ShaderNodeMix', (300, -500), data_type='RGBA'); em.inputs[6].default_value = (0, 0, 0, 1); em.inputs[7].default_value = (0.12, 1.0, 0.92, 1); _l(nt, fis, em, 0, 0)
    inv = _n(nt, 'ShaderNodeMath', (-300, -100), operation='SUBTRACT', in_0=1.0); _l(nt, fis, inv, 0, 1)
    h = _n(nt, 'ShaderNodeMath', (-100, -100), operation='MULTIPLY'); _l(nt, sil, h, 0, 0); _l(nt, inv, h, 0, 1)
    h2 = _n(nt, 'ShaderNodeMath', (100, -100), operation='MULTIPLY_ADD', in_1=0.35); _l(nt, br, h2, 0, 0); _l(nt, h, h2, 0, 2)
    bp = _bump(nt, (600, -250), h2, 0.35, 0.0015)
    rg = _n(nt, 'ShaderNodeMapRange', (300, 0), in_1=0.0, in_2=1.0, in_3=0.92, in_4=0.7); _l(nt, t, rg, 0, 0)
    _l(nt, c4, bsdf, 2, 'Base Color'); _l(nt, rg, bsdf, 0, 'Roughness'); _l(nt, bp, bsdf, 0, 'Normal')
    _l(nt, em, bsdf, 2, 'Emission Color'); bsdf.inputs['Emission Strength'].default_value = 4.0; return m

def laiton(nom='M17_LAITON'):
    m, nt, bsdf, tc = _mat(nom); br = _bruit(nt, tc, 40.0, (-1000, 200), det=6)
    v = _n(nt, 'ShaderNodeMapRange', (-750, 200), in_1=0.45, in_2=0.7, in_3=0.0, in_4=1.0); _l(nt, br, v, 0, 0)
    c = _mix(nt, (-450, 200), (0.55, 0.42, 0.20), (0.20, 0.15, 0.08), v)
    r = _n(nt, 'ShaderNodeMapRange', (-450, -50), in_1=0.0, in_2=1.0, in_3=0.32, in_4=0.7); _l(nt, v, r, 0, 0)
    fin = _bruit(nt, tc, 300.0, (-1000, -250), det=3); bp = _bump(nt, (600, -250), fin, 0.15, 0.0005)
    _l(nt, c, bsdf, 2, 'Base Color'); bsdf.inputs['Metallic'].default_value = 1.0; _l(nt, r, bsdf, 0, 'Roughness'); _l(nt, bp, bsdf, 0, 'Normal')
    return m

def bande(nom='M17_BANDE'):
    """Bandages de lin gris-beige sale : fils, taches."""
    m, nt, bsdf, tc = _mat(nom)
    w = _n(nt, 'ShaderNodeTexWave', (-1000, 0), wave_type='BANDS', bands_direction='Z', in_Scale=380.0, in_Distortion=3.0, in_Detail=4.0); _l(nt, tc, w, 'Object', 'Vector')
    br = _bruit(nt, tc, 18.0, (-1000, 250)); v = _n(nt, 'ShaderNodeMapRange', (-750, 250), in_1=0.35, in_2=0.7, in_3=0.0, in_4=1.0); _l(nt, br, v, 0, 0)
    c = _mix(nt, (-450, 200), (0.36, 0.33, 0.28), (0.17, 0.15, 0.12), v)
    bp = _bump(nt, (600, -250), w, 0.15, 0.0005)
    _l(nt, c, bsdf, 2, 'Base Color'); bsdf.inputs['Roughness'].default_value = 0.92; _l(nt, bp, bsdf, 0, 'Normal'); return m

def semelle(nom='M17_SEMELLE'):
    m, nt, bsdf, tc = _mat(nom); br = _bruit(nt, tc, 60.0, (-1000, 0), det=8)
    c = _mix(nt, (-450, 200), (0.018, 0.018, 0.02), (0.06, 0.055, 0.05), 0.0); _l(nt, br, c, 0, 0); c.inputs[0].default_value = 0.3
    bp = _bump(nt, (600, -250), br, 0.4, 0.002)
    _l(nt, c, bsdf, 2, 'Base Color'); bsdf.inputs['Roughness'].default_value = 0.9; _l(nt, bp, bsdf, 0, 'Normal'); return m

def tout():
    return [f().name for f in (cuir, tissu, cape, doublure, pierre, laiton, bande, semelle)]

def peau(nom='M17_PEAU', base=(0.150, 0.085, 0.060)):
    """Peau saine (teinte lue au cou de la tête v15/v16 : sRGB 0,52 / 0,40 / 0,35) avec rougeurs et marbrures légères ;
    côté consumé : réseau de fissures turquoise émissives sur tout le bras DROIT (comme le splash : bras de l'épée), halo de peau
    bleu-gris autour des fissures ; le côté gauche du cou prolonge la peau consumée du visage (écailles sombres + fissures)."""
    m, nt, bsdf, tc = _mat(nom)
    sep = _n(nt, 'ShaderNodeSeparateXYZ', (-1400, -900)); _l(nt, tc, sep, 'Object', 0)
    bx = _n(nt, 'ShaderNodeMapRange', (-1200, -800), in_1=-0.185, in_2=-0.215, in_3=0.0, in_4=1.0); _l(nt, sep, bx, 0, 0)
    bz = _n(nt, 'ShaderNodeMapRange', (-1200, -650), in_1=0.80, in_2=0.86, in_3=0.0, in_4=1.0); _l(nt, sep, bz, 2, 0)
    ex = _n(nt, 'ShaderNodeMapRange', (-1200, -1450), in_1=-0.12, in_2=-0.16, in_3=0.0, in_4=1.0); _l(nt, sep, ex, 0, 0)
    ez = _n(nt, 'ShaderNodeMapRange', (-1200, -1600), in_1=1.20, in_2=1.28, in_3=0.0, in_4=1.0); _l(nt, sep, ez, 2, 0)
    b1 = _n(nt, 'ShaderNodeMath', (-1050, -750), operation='MULTIPLY'); _l(nt, bx, b1, 0, 0); _l(nt, bz, b1, 0, 1)
    b2_ = _n(nt, 'ShaderNodeMath', (-1050, -1500), operation='MULTIPLY'); _l(nt, ex, b2_, 0, 0); _l(nt, ez, b2_, 0, 1)
    bras = _n(nt, 'ShaderNodeMath', (-950, -900), operation='MAXIMUM'); _l(nt, b1, bras, 0, 0); _l(nt, b2_, bras, 0, 1)
    cou = _n(nt, 'ShaderNodeMapRange', (-1200, -1100), in_1=0.0, in_2=0.035, in_3=0.0, in_4=1.0); _l(nt, sep, cou, 0, 0)
    couz = _n(nt, 'ShaderNodeMapRange', (-1200, -1300), in_1=1.40, in_2=1.48, in_3=0.0, in_4=1.0); _l(nt, sep, couz, 2, 0)
    mcou = _n(nt, 'ShaderNodeMath', (-1000, -1200), operation='MULTIPLY'); _l(nt, cou, mcou, 0, 0); _l(nt, couz, mcou, 0, 1)
    masque = _n(nt, 'ShaderNodeMath', (-850, -1000), operation='MAXIMUM'); _l(nt, bras, masque, 0, 0); _l(nt, mcou, masque, 0, 1)
    # fissures : bords de cellules de Voronoï déformées par un bruit (réseau de veines qui se ramifient)
    br = _bruit(nt, tc, 6.0, (-1400, -500), det=4)
    mixc = _n(nt, 'ShaderNodeMix', (-1200, -500), data_type='VECTOR', in_0=0.25); _l(nt, tc, mixc, 'Object', 4); _l(nt, br, mixc, 1, 5)
    vor = _n(nt, 'ShaderNodeTexVoronoi', (-1000, -500), feature='DISTANCE_TO_EDGE', in_Scale=13.0); nt.links.new(mixc.outputs[1], vor.inputs['Vector'])
    ligne = _n(nt, 'ShaderNodeMapRange', (-800, -500), in_1=0.004, in_2=0.020, in_3=1.0, in_4=0.0); _l(nt, vor, ligne, 'Distance', 0)
    halo = _n(nt, 'ShaderNodeMapRange', (-800, -700), in_1=0.0, in_2=0.075, in_3=1.0, in_4=0.0); _l(nt, vor, halo, 'Distance', 0)
    fl = _n(nt, 'ShaderNodeMath', (-600, -500), operation='MULTIPLY'); _l(nt, ligne, fl, 0, 0); _l(nt, masque, fl, 0, 1)
    hl = _n(nt, 'ShaderNodeMath', (-600, -700), operation='MULTIPLY'); _l(nt, halo, hl, 0, 0); _l(nt, masque, hl, 0, 1)
    # peau saine
    b2 = _bruit(nt, tc, 18.0, (-1400, 300), det=6); v = _n(nt, 'ShaderNodeMapRange', (-1150, 300), in_1=0.3, in_2=0.7, in_3=0.0, in_4=1.0); _l(nt, b2, v, 0, 0)
    c0 = _mix(nt, (-900, 300), base, (base[0] * 1.12, base[1] * 0.9, base[2] * 0.85), v)
    b3 = _bruit(nt, tc, 120.0, (-1400, 50), det=3); v3 = _n(nt, 'ShaderNodeMapRange', (-1150, 50), in_1=0.35, in_2=0.65, in_3=0.92, in_4=1.06); _l(nt, b3, v3, 0, 0)
    c1 = _mix(nt, (-700, 300), c0, (1, 1, 1), 1.0, 'MULTIPLY'); _l(nt, v3, c1, 0, 7)
    c2 = _mix(nt, (-450, 300), c1, (0.018, 0.035, 0.05), hl)               # halo bleu-gris sombre
    c3 = _mix(nt, (-250, 300), c2, (0.10, 0.75, 0.75), fl)                  # fissure
    em = _n(nt, 'ShaderNodeMix', (300, -400), data_type='RGBA'); em.inputs[6].default_value = (0, 0, 0, 1); em.inputs[7].default_value = (0.1, 0.95, 0.88, 1); _l(nt, fl, em, 0, 0)
    inv = _n(nt, 'ShaderNodeMath', (-400, -200), operation='MULTIPLY', in_1=-1.0); _l(nt, fl, inv, 0, 0)
    h = _n(nt, 'ShaderNodeMath', (-200, -200), operation='MULTIPLY_ADD', in_1=0.15); _l(nt, b3, h, 0, 0); _l(nt, inv, h, 0, 2)
    bp = _bump(nt, (600, -250), h, 0.25, 0.0015)
    rg = _n(nt, 'ShaderNodeMapRange', (300, 0), in_1=0.0, in_2=1.0, in_3=0.5, in_4=0.38); _l(nt, hl, rg, 0, 0)
    _l(nt, c3, bsdf, 2, 'Base Color'); _l(nt, rg, bsdf, 0, 'Roughness'); _l(nt, bp, bsdf, 0, 'Normal')
    _l(nt, em, bsdf, 2, 'Emission Color'); bsdf.inputs['Emission Strength'].default_value = 3.0
    bsdf.inputs['Specular IOR Level'].default_value = 0.4; return m
