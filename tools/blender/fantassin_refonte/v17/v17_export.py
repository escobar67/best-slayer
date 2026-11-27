"""Fantassin v17 : export GLB temporaire (hors `assets/`) selon le contrat de nœuds : `Fantassin_Rig` > `Fantassin` (corps + tête soudés),
`Cheveux`, `Equipement`, `Vetements`, `Cape` (os cape_*), `Epauliere` (os `epauliere`), yeux / oreilles sous l'os `Head`.
`Epee` et `Lames` : étape 2 (non modelées en v17). Les noms sont posés le temps de l'export puis rendus."""
import bpy, os
import v17pc as K
NOEUDS = {'Fantassin_Rig17': 'Fantassin_Rig', 'Cheveux17': 'Cheveux'}
def exporter(chemin=None):
    chemin = chemin or K.GLB + r'\chr_fantassin_v17_test.glb'
    gele = {}
    for src, dst in NOEUDS.items():
        o = bpy.data.objects.get(dst)
        if o is not None and o.name != src: gele[o.name] = o; o.name = dst + '_v5tmp'
        bpy.data.objects[src].name = dst
    noms = ['Fantassin_Rig', 'Fantassin', 'Cheveux', 'Equipement', 'Vetements', 'Cape', 'Epauliere', 'OEIL15_L', 'OEIL15_R', 'OREILLE15_L', 'OREILLE15_R']
    try:
        objs = [bpy.data.objects[n] for n in noms]
        for o in bpy.data.objects: o.select_set(False)
        for o in objs: o.hide_set(False); o.hide_viewport = False; o.select_set(True)
        bpy.context.view_layer.objects.active = objs[0]
        bpy.ops.export_scene.gltf(filepath=chemin, export_format='GLB', use_selection=True, export_apply=False, export_skins=True,
                                  export_all_influences=False, export_animations=False, export_yup=True, export_tangents=True,
                                  export_image_format='AUTO', export_materials='EXPORT')
    finally:
        for src, dst in NOEUDS.items(): bpy.data.objects[dst].name = src
        for n, o in gele.items(): o.name = n.replace('_v5tmp', '') if n.endswith('_v5tmp') else n
        for o in bpy.data.objects:
            if o.name.endswith('_v5tmp'): o.name = o.name[:-6]
    return chemin, round(os.path.getsize(chemin) / 1e6, 1)
def budget():
    n = {x: K.tris(bpy.data.objects[x]) for x in ('Fantassin', 'Equipement', 'Vetements', 'Cape', 'Epauliere', 'Cheveux17')}
    tete = K.tris(bpy.data.objects['T16']) + sum(K.tris(bpy.data.objects[x]) for x in ('OEIL15_L', 'OEIL15_R', 'OREILLE15_L', 'OREILLE15_R'))
    corps_habille = sum(v for k, v in n.items() if k not in ('Cheveux17',)) - K.tris(bpy.data.objects['T16'])
    return dict(n, tete_T16=K.tris(bpy.data.objects['T16']), tete_yeux_oreilles=tete, corps_habille_hors_tete=corps_habille)
