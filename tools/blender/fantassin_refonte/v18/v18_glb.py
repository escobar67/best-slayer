"""Fantassin v18 : GLB d'ESSAI (hors `assets/`, pas intégré au jeu) pour vérifier le contrat technique avec les nouvelles pièces.
- rig : copie du rig v17 (`Fantassin_Rig18`), os des bras recalés sur le corps athlétique (épaules 1,6 cm plus étroites) ;
- `Fantassin` = corps athlétique soudé à la tête T16 (même anneau), peau entièrement couverte retirée, poids par chaleur des os ;
- `Gilet` (NOUVEAU nœud) : bas-poly v18 cuit, poids transférés depuis le corps ; `Epauliere` : bas-poly v18 cuit, 100 % os `epauliere` ;
- `Equipement`, `Vetements`, `Cape` : objets v17 déformés sur le nouveau corps (poids v17 gardés), cheveux / yeux / oreilles sous `Head`.
La peau garde sa matière procédurale (pas d'atlas peau v18 cuit dans cette passe) : seule sa couleur de base part dans le GLB.
"""
import bpy, os, subprocess, numpy as np
from mathutils import Vector
import v18pc as K, v17_rig as RG, v17_anatomie as A

GODOT = r"C:\Program Files\Godot\Godot_v4.7.2-stable_win64.exe"
EPAULE = 0.016
def cibles18():
    T = RG.cibles.__wrapped__() if hasattr(RG.cibles, '__wrapped__') else _c17()
    for s, c in ((1, 'Left'), (-1, 'Right')):
        for b in ('Arm', 'ForeArm', 'Hand'):
            n = 'mixamorig:%s%s' % (c, b); T[n] = T[n] - Vector((s * EPAULE, 0, 0))
    return T
_c17 = RG.cibles
def rig():
    RG.cibles = cibles18
    try: n = RG.recaler('Fantassin_Rig', 'Fantassin_Rig18')
    finally: RG.cibles = _c17
    return n
def corps():
    o = K.copie('CORPS18', 'Fantassin18', 'V18_FINAL')
    eq = ['Gilet18', 'Equipement18', 'Vetements18']
    r = A.peau_cachee('Fantassin18', equip=eq, zmax=1.47); RG.corps(rig='Fantassin_Rig18', nom='Fantassin18'); return r
def poids():
    rg = bpy.data.objects['Fantassin_Rig18']; out = {}
    out['gilet'] = RG.transferer('Gilet18', source='Fantassin18', rig='Fantassin_Rig18')
    for n in ('Equipement18', 'Vetements18', 'Cape18'): RG._armature(bpy.data.objects[n], rg)
    o = bpy.data.objects['Epauliere18']; o.vertex_groups.clear(); g = o.vertex_groups.new(name='epauliere'); g.add(list(range(len(o.data.vertices))), 1.0, 'REPLACE'); RG._armature(o, rg)
    for n in ('Cheveux17', 'OEIL15_L', 'OEIL15_R', 'OREILLE15_L', 'OREILLE15_R'):
        x = bpy.data.objects[n]; mw = x.matrix_world.copy(); x.parent = rg; x.parent_type = 'BONE'; x.parent_bone = 'mixamorig:Head'; x.matrix_world = mw
    out['controle'] = RG.controle(('Fantassin18', 'Gilet18', 'Epauliere18', 'Equipement18', 'Vetements18', 'Cape18')); return out
NOMS = {'Fantassin_Rig18': 'Fantassin_Rig', 'Fantassin18': 'Fantassin', 'Cheveux17': 'Cheveux', 'Gilet18': 'Gilet', 'Epauliere18': 'Epauliere',
        'Equipement18': 'Equipement', 'Vetements18': 'Vetements', 'Cape18': 'Cape'}
def exporter(chemin=None):
    chemin = chemin or K.GLB + r'\chr_fantassin_v18_test.glb'; gel = {}
    for src, dst in NOMS.items():
        o = bpy.data.objects.get(dst)
        if o is not None: gel[dst + '_tmp18'] = dst; o.name = dst + '_tmp18'
    for src, dst in NOMS.items(): bpy.data.objects[src].name = dst
    try:
        noms = list(NOMS.values()) + ['OEIL15_L', 'OEIL15_R', 'OREILLE15_L', 'OREILLE15_R']
        for o in bpy.data.objects: o.select_set(False)
        for n in noms:
            o = bpy.data.objects[n]; o.hide_set(False); o.hide_viewport = False; o.select_set(True)
        bpy.context.view_layer.objects.active = bpy.data.objects['Fantassin_Rig']
        bpy.ops.export_scene.gltf(filepath=chemin, export_format='GLB', use_selection=True, export_apply=False, export_skins=True,
                                  export_all_influences=False, export_animations=False, export_yup=True, export_tangents=True,
                                  export_image_format='AUTO', export_materials='EXPORT')
    finally:
        for src, dst in NOMS.items(): bpy.data.objects[dst].name = src
        for tmp, dst in gel.items(): bpy.data.objects[tmp].name = dst
    return chemin, round(os.path.getsize(chemin) / 1e6, 1)
def godot(chemin=None):
    """Ouvre le GLB dans Godot 4.7.2 headless (GLTFDocument), comme en v5/v17 ; renvoie la sortie."""
    chemin = chemin or K.GLB + r'\chr_fantassin_v18_test.glb'; d = os.path.dirname(chemin)
    open(os.path.join(d, 'project.godot'), 'w').write('config_version=5\n[application]\nconfig/name="glb_test"\n')
    src = open(os.path.join(K.S, 'v18_godot_test.gd')).read(); open(os.path.join(d, 'v18_godot_test.gd'), 'w').write(src)
    r = subprocess.run([GODOT, '--headless', '--path', d, '-s', 'v18_godot_test.gd'], capture_output=True, text=True, timeout=120)
    return r.returncode, r.stdout[-4000:], r.stderr[-1500:]
