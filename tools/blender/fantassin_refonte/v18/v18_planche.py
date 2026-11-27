"""Fantassin v18 : rendus de contrôle (Cycles GPU) ; l'assemblage des planches (références à côté, même échelle, mesures écrites)
se fait ensuite avec PIL (script `v18_planches_pil.py`, côté cloud).
    import v18_planche as PL ; PL.corps() ; PL.pieces() ; PL.anatomie()
"""
import bpy
import v18pc as K
TETE = ('T16', 'OEIL15_L', 'OEIL15_R', 'OREILLE15_L', 'OREILLE15_R', 'Cheveux17')
FIN = ('HBM18',) + TETE + ('Equipement18', 'Vetements18', 'Cape18', 'Gilet18', 'Epauliere18')
def _r(nom, vue, c, s, res, clay=False):
    p = K.R + '\\pl_%s.png' % nom
    K.render(p, K.cam('C18_' + nom, vue, c, s), res, engine='BLENDER_WORKBENCH' if clay else 'CYCLES', clay=clay); return p
def reglages(samples=64):
    s = bpy.context.scene; s.cycles.device = 'GPU'; s.cycles.samples = samples; s.cycles.use_denoising = True
    s.view_settings.view_transform = 'AgX'; s.view_settings.exposure = -0.3; K.lumieres()
    w = s.world; bg = next(n for n in w.node_tree.nodes if n.type == 'BACKGROUND'); bg.inputs[0].default_value = (0.026, 0.025, 0.034, 1)
def corps():
    reglages(); K.only(*FIN)
    return [_r('fin_' + v, v, (0, 0, 0.87), 1.85, (500, 1000)) for v in ('face', '34', 'profil', 'dos')]
def pieces(hp_g, hp_e):
    reglages(); out = []
    K.only(*hp_g)
    for v in ('face', '34', 'dos'): out.append(_r('g_hp_' + v, v, (0, -0.02, 1.23), 0.62, (800, 800)))
    out.append(_r('g_hp_zoom', 'face', (0.02, -0.15, 1.19), 0.20, (800, 800)))
    out.append(_r('g_hp_zoom2', (-25, 10), (-0.05, -0.12, 1.33), 0.16, (800, 800)))
    K.only('Gilet18'); out.append(_r('g_bp_face', 'face', (0, -0.02, 1.23), 0.62, (800, 800))); out.append(_r('g_bp_zoom', 'face', (0.02, -0.15, 1.19), 0.20, (800, 800)))
    K.only(*hp_e); 
    for nom, v, c, s in (('e_hp_34c', '34c', (0.21, -0.02, 1.38), 0.52), ('e_hp_face', 'face', (0.18, -0.02, 1.36), 0.52), ('e_hp_profil', 'profil', (0.18, -0.02, 1.36), 0.52),
                         ('e_hp_zoom', (35, 30), (0.2, -0.05, 1.42), 0.17)):
        out.append(_r(nom, v, c, s, (800, 800)))
    K.only('Epauliere18'); out.append(_r('e_bp_34c', '34c', (0.21, -0.02, 1.38), 0.52, (800, 800))); out.append(_r('e_bp_zoom', (35, 30), (0.2, -0.05, 1.42), 0.17, (800, 800)))
    return out
def anatomie():
    reglages(); K.only('HBM18', *TETE); out = []
    for v in ('face', '34', 'profil', 'dos'): out.append(_r('nu_' + v, v, (0, 0, 0.87), 1.85, (500, 1000)))
    for v in ('face', 'profil'): out.append(_r('nu_argile_' + v, v, (0, 0, 0.87), 1.85, (500, 1000), clay=True))
    K.only('HBM17'); bpy.data.objects['HBM17'].location.x = 0
    out.append(_r('v17_argile_face', 'face', (0, 0, 0.87), 1.85, (500, 1000), clay=True))
    K.only('HBM18'); out.append(_r('bras_v18', (-90, 0), (-0.27, -0.01, 1.15), 0.55, (500, 600), clay=True))
    K.only('HBM17'); out.append(_r('bras_v17', (-90, 0), (-0.29, -0.01, 1.15), 0.55, (500, 600), clay=True))
    return out
