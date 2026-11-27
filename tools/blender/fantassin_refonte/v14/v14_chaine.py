"""Tete v14 : chaine complete (≈ 40 s, a lancer par K.bg). Depart : 14_modele.blend (copie de 13_modele.blend) + CORPS5 (objet `Fantassin`
de fantassin-v5\\05_modele.blend, lie une fois par `lier_corps`)."""
import bpy, numpy as np
import v14pc as K, v14_cou as CO, v14_cheveux as CH, v14_retouches as RT, v14_planche as PL, v14_rendu as RE
def lier_corps():
    if 'CORPS5' in bpy.data.objects: return
    with bpy.data.libraries.load(K.D9[:-2] + r'5\05_modele.blend') as (src, dst): dst.objects = ['Fantassin']
    o = dst.objects[0]; o.name = 'CORPS5'; bpy.context.scene.collection.objects.link(o)
    for m in o.modifiers: m.show_viewport = False; m.show_render = False          # pose de repos
def materiau_tete():
    m = bpy.data.materials.get('M14_TETE')
    if m: bpy.data.materials.remove(m)
    m = bpy.data.materials['M13_TETE'].copy(); m.name = 'M14_TETE'
    for n in m.node_tree.nodes:
        if n.type == 'TEX_IMAGE' and n.image:
            f = bpy.path.basename(n.image.filepath).replace('v13', 'v14'); cs = n.image.colorspace_settings.name; im = bpy.data.images.load(K.T9D + '\\' + f, check_existing=False); im.name = 'v14_' + f; im.colorspace_settings.name = cs; n.image = im
    o = bpy.data.objects['T14']; o.data.materials.clear(); o.data.materials.append(m)
def tout(sortie=None):
    lier_corps(); r = dict(corps=CO.corps(), tete=CO.tete(), soudure=CO.souder())
    alb, emi, p = CO.peau_cou(); r['peau'] = dict(texels=p['texels'], rapport=p['rapport'])
    K.save(np.clip(alb, 0, 1), K.T9D + '\\chr_fantassin_v14_tete_albedo.png'); K.save(np.clip(emi, 0, 1), K.T9D + '\\chr_fantassin_v14_tete_emission.png')
    materiau_tete(); r['assemblage'] = CO.assembler(); r['oeil'] = RT.oeil(); RE.lumieres()
    r['texture'] = CH.texture(); r['cheveux'] = CH.construire(); PL.normales(); r['controle'] = CH.controle()
    if sortie: PL.livraison(sortie)
    return r
