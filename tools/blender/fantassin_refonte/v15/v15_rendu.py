"""Tete v14 : materiaux PBR (Principled, peau mate, ni contour ni cel-shading), lumieres neutres, vues et planches."""
import bpy, math, numpy as np
from mathutils import Vector
import v15pc as K, v15_refs as R
NOMS = ('T13', 'OEIL13_L', 'OEIL13_R', 'OREILLE13_R', 'OREILLE13_L')
def _img(p, nom, cs):
    old = bpy.data.images.get(nom)
    if old: bpy.data.images.remove(old)
    im = bpy.data.images.load(p); im.name = nom; im.colorspace_settings.name = cs; return im
def _mat(nom, base, emi=None, rug=0.86, force=2.2, orm=None, spec=0.12, etendre=False):
    m = bpy.data.materials.get(nom) or bpy.data.materials.new(nom); m.use_nodes = True; nt = m.node_tree; nt.nodes.clear()
    out = nt.nodes.new('ShaderNodeOutputMaterial'); b = nt.nodes.new('ShaderNodeBsdfPrincipled'); nt.links.new(b.outputs[0], out.inputs[0])
    def tex(f, cs):
        t = nt.nodes.new('ShaderNodeTexImage'); t.image = _img(K.T9D + '\\' + f, 'v15_' + f, cs)
        if etendre: t.extension = 'EXTEND'
        return t
    nt.links.new(tex(base, 'sRGB').outputs[0], b.inputs['Base Color']); b.inputs['Roughness'].default_value = rug; b.inputs['Specular IOR Level'].default_value = spec
    if orm:
        sp = nt.nodes.new('ShaderNodeSeparateColor'); nt.links.new(tex(orm, 'Non-Color').outputs[0], sp.inputs[0]); nt.links.new(sp.outputs[1], b.inputs['Roughness'])
    if emi: nt.links.new(tex(emi, 'sRGB').outputs[0], b.inputs['Emission Color']); b.inputs['Emission Strength'].default_value = force
    return m
def materiaux():
    def pose(n, m): o = bpy.data.objects[n]; o.data.materials.clear(); o.data.materials.append(m)
    pose('T13', _mat('M13_TETE', 'chr_fantassin_v15_tete_albedo.png', 'chr_fantassin_v15_tete_emission.png', orm='chr_fantassin_v15_tete_orm.png'))
    for n in ('OREILLE13_L', 'OREILLE13_R'): pose(n, _mat('M13_' + n, 'chr_fantassin_v15_%s.png' % n.lower(), 'chr_fantassin_v15_%s_emission.png' % n.lower(), rug=0.8))
    pose('OEIL13_R', _mat('M13_OEIL_R', 'chr_fantassin_v15_oeil13_r.png', 'chr_fantassin_v15_oeil13_r.png', rug=0.6, spec=0.05, force=0.12, etendre=True))   # reflet deja peint : pas de brillance (les grandes lumieres blanchissaient le globe)
    pose('OEIL13_L', _mat('M13_OEIL_L', 'chr_fantassin_v15_oeil13_l.png', 'chr_fantassin_v15_oeil13_l_emission.png', rug=0.6, spec=0.05, force=4.0, etendre=True))
def lumieres(force=1.8):
    for o in [x for x in bpy.data.objects if x.type == 'LIGHT']: bpy.data.objects.remove(o)
    def lum(nom, loc, e, taille, col=(1, 1, 1), spec=1.0):
        d = bpy.data.lights.new(nom, 'AREA'); d.energy = e * force; d.size = taille; d.color = col; d.specular_factor = spec
        o = bpy.data.objects.new(nom, d); bpy.context.scene.collection.objects.link(o); o.location = loc
        o.rotation_euler = (Vector((0, -0.03, 1.66)) - Vector(loc)).to_track_quat('-Z', 'Y').to_euler()
    # eclairage neutre et enveloppant (les references portent deja leur ombrage peint) : face, deux cotes, dos, dessus, dessous
    lum('LU13_face', (0.0, -2.0, 1.9), 16, 3.0); lum('LU13_g', (2.0, -0.3, 1.9), 12, 3.0, spec=0.3); lum('LU13_d', (-2.0, -0.3, 1.9), 12, 3.0, spec=0.3)
    lum('LU13_dos', (0.0, 2.0, 1.9), 12, 3.0, spec=0.3); lum('LU13_haut', (0.0, -0.2, 3.4), 14, 3.0, spec=0.3); lum('LU13_bas', (0.0, -1.0, 0.7), 5, 2.0, spec=0.0)
    w = bpy.context.scene.world or bpy.data.worlds.new('W13'); bpy.context.scene.world = w; w.use_nodes = True
    bg = next(n for n in w.node_tree.nodes if n.type == 'BACKGROUND'); bg.inputs[0].default_value = (0.125, 0.123, 0.127, 1); bg.inputs[1].default_value = 1.0
def reglages():
    s = bpy.context.scene; s.render.engine = 'BLENDER_EEVEE_NEXT'; s.eevee.taa_render_samples = 32
    s.view_settings.view_transform = 'Standard'; s.view_settings.look = 'None'
    try: s.eevee.use_raytracing = False; s.eevee.use_shadows = True
    except Exception: pass
VUES = {'face': (0, 0), '34': (-40, 5), '34c': (40, 5), 'profil': (-90, 0), 'profil_c': (90, 0), 'dos': (180, 0), 'dessus': (0, 89.9), '34dos': (-140, 8)}
def vue(v, out, noms=NOMS, res=(512, 724), centre=None, echelle=None):
    """Cadre des references : 724 px de haut = meme echelle que les vues de la tete chauve."""
    reglages(); c, sc, _ = R.cadre('face'); cen = centre or ((0, 0, c[2]) if v in ('face', 'dos') else (0, -0.04, c[2])); K.only(*[n for n in noms if n in bpy.data.objects])
    K.render(out, K.cam('C13r_' + v, VUES[v], cen, echelle or sc * res[1] / 724 * (724 / res[1])), res, engine='BLENDER_EEVEE_NEXT'); return out
def controle_tete(out, noms=NOMS):
    """References (face, profil droit, profil gauche) en haut ; dessous les memes cadres rendus ; puis 3/4 sain, 3/4 consume, dos."""
    reglages(); T = []; Rf = []
    for v in ('face', 'droit', 'gauche'):
        T.append(K.img(R.rendu(v, noms, K.R9 + '\\_c_%s.png' % v, engine='BLENDER_EEVEE_NEXT'))[..., :3]); Rf.append(R.decoupe(v))
    U = [K.img(vue(v, K.R9 + '\\_c_%s.png' % v, noms))[..., :3] for v in ('34', '34c', 'dos')]
    K.save(np.vstack([np.hstack(Rf), np.hstack(T), np.hstack(U)]), out, quality=88); return out

SIX = ('face', '34', 'profil', 'profil_c', 'dos', 'dessus')
def six(out, cheveux='Cheveux13', res=(512, 640), echelle=0.40, pre='_x', quality=88, cols=3):
    """Six vues avec cheveux, cadre large (40 cm de haut) : face, 3/4 sain, profil sain, profil consume, dos, dessus."""
    reglages(); n = NOMS + ((cheveux,) if cheveux else ()); T = []
    for v in SIX:
        cen = (0, 0.0, 1.668) if v != 'dessus' else (0, 0.0, 1.70); p = K.R9 + '\\%s_%s.png' % (pre, v)
        K.only(*[x for x in n if x in bpy.data.objects]); K.render(p, K.cam('C13x_' + v, VUES[v], cen, echelle), res, engine='BLENDER_EEVEE_NEXT'); T.append(K.img(p)[..., :3])
    rows = [np.hstack(T[i:i + cols]) for i in range(0, len(T), cols)]; K.save(np.vstack(rows), out, quality=quality); return out
def refs_cheveux(h=640):
    a = K.img(R.REFH)[..., :3]; return a

def bande_refs(w):
    """Les deux planches de reference, cote a cote, ramenees a la largeur w."""
    a = K.img(R.REF)[..., :3]; b = K.img(R.REFH)[..., :3]; ab = np.vstack([a, b]); k = w / ab.shape[1]
    yy = (np.arange(int(ab.shape[0] * k)) / k).astype('i4').clip(0, ab.shape[0] - 1); xx = (np.arange(w) / k).astype('i4').clip(0, ab.shape[1] - 1); return ab[yy][:, xx]
def planche13(out, cheveux='Cheveux13', quality=86):
    """Planche de livraison : references en haut (tete chauve 3 vues, cheveux 4 vues) ; dessous face, 3/4, profil sain, profil consume, dos, dessus."""
    six(K.R9 + '\\_six.jpg', cheveux, res=(440, 560), cols=6, pre='_l'); m = K.img(K.R9 + '\\_six.jpg')[..., :3]; r = bande_refs(m.shape[1])
    K.save(np.vstack([r, m]), out, quality=quality); return out
