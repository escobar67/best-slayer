"""Fantassin v19 : rendus de contrôle par SUPERPOSITION avec la référence.
- `silhouette(noms, nom, vue, centre, echelle)` : rendu orthographique transparent (alpha = silhouette) au point de vue de la planche ;
- `couleur(...)` : même cadrage, Cycles, matières de travail ; les comparaisons (IoU, contour sur la référence, position de la boucle)
  sont calculées dans le cloud par `v19_planches_pil.py` après recadrage sur la boîte englobante.
Vue de la planche : gilet = face, très légèrement de dessous (élévation -6°) ; épaulière = face de l'épaule gauche, un peu de dessus.
"""
import bpy, math
import v19pc as K

VUE_GILET = (0, -6)
VUE_EP = (0, 35)
EXPO = -1.1
def isoler(noms):
    K.only(*noms)
def reglages(samples=48):
    s = bpy.context.scene; s.render.engine = 'CYCLES'; s.cycles.device = 'GPU'; s.cycles.samples = samples; s.cycles.use_denoising = True
    s.view_settings.view_transform = 'AgX'; s.view_settings.look = 'None'; s.view_settings.exposure = EXPO; K.lumieres()
    w = s.world; bg = next(n for n in w.node_tree.nodes if n.type == 'BACKGROUND'); bg.inputs[0].default_value = (0.026, 0.025, 0.034, 1)
def silhouette(noms, nom, vue, centre, echelle, res=(800, 800)):
    isoler(noms); c = K.cam('C19_' + nom, vue, centre, echelle); s = bpy.context.scene
    old = s.render.engine; p = K.R + '\\sil_%s.png' % nom
    K.render(p, c, res, engine='BLENDER_WORKBENCH', clay=True, transparent=True); return p
def couleur(noms, nom, vue, centre, echelle, res=(800, 800), samples=48, transparent=False):
    reglages(samples); isoler(noms); c = K.cam('C19_' + nom, vue, centre, echelle); p = K.R + '\\col_%s.png' % nom
    K.render(p, c, res, engine='CYCLES', transparent=transparent); return p
def argile(noms, nom, vue, centre, echelle, res=(800, 800)):
    isoler(noms); c = K.cam('C19_' + nom, vue, centre, echelle); p = K.R + '\\arg_%s.png' % nom
    K.render(p, c, res, engine='BLENDER_WORKBENCH', clay=True); return p
def hp(prefixe):
    return [o.name for o in bpy.data.collections['V19_HP'].objects if o.name.startswith(prefixe)]

def halo(on=True, seuil=2.0, taille=7, melange=0.0):
    """Halo des fissures (compositeur : éclat « Fog Glow ») pour les planches ; n'affecte ni la géométrie ni la cuisson."""
    s = bpy.context.scene; s.use_nodes = on; s.render.use_compositing = on
    if not on: return
    nt = s.node_tree; nt.nodes.clear(); rl = nt.nodes.new('CompositorNodeRLayers'); g = nt.nodes.new('CompositorNodeGlare')
    o = nt.nodes.new('CompositorNodeComposite')
    try: g.glare_type = 'FOG_GLOW'
    except Exception: pass
    try: g.threshold = seuil; g.size = taille; g.mix = melange
    except Exception:
        for k, v in (('Threshold', seuil), ('Size', taille / 9)):
            if k in g.inputs: g.inputs[k].default_value = v
    nt.links.new(rl.outputs['Image'], g.inputs['Image']); nt.links.new(g.outputs['Image'], o.inputs['Image'])

def identifiants(noms, nom, vue, centre, echelle, res=(800, 800), cle=None):
    """Rendu d'identifiants (une couleur plate par objet) + légende JSON {nom de pièce relevée: [r, g, b]}."""
    import json, colorsys
    isoler(noms); s = bpy.context.scene; s.render.engine = 'BLENDER_WORKBENCH'; sh = s.display.shading
    sh.light = 'FLAT'; sh.color_type = 'OBJECT'; sh.show_cavity = False; sh.show_shadows = False; sh.show_specular_highlight = False
    vs = s.view_settings; old = vs.view_transform; vs.view_transform = 'Standard'; leg = {}
    noms = [n for n in noms if not n.endswith(('_D_HP', 'RIVETS_HP', 'PIQURES_HP'))]; isoler(noms)
    for i, n in enumerate(sorted(noms)):
        h = i / len(noms); r, g, b = colorsys.hsv_to_rgb(h, 0.85, 0.95); bpy.data.objects[n].color = (r, g, b, 1)
        k = cle(n) if cle else n
        if k: leg[k] = [int(round(r * 255)), int(round(g * 255)), int(round(b * 255))]
    c = K.cam('C19_' + nom, vue, centre, echelle); s.camera = c; s.render.resolution_x, s.render.resolution_y = res; s.render.film_transparent = True
    p = K.R + '\\ids_%s.png' % nom; s.render.filepath = p; s.render.image_settings.file_format = 'PNG'; bpy.ops.render.render(write_still=True)
    vs.view_transform = old; json.dump(leg, open(K.R + '\\ids_%s.json' % nom, 'w')); return p
