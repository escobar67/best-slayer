"""Fantassin v20 : GLB d'ESSAI (hors `assets/`, pas intégré au jeu) pour vérifier le contrat technique avec toutes les pièces v20.
Nœuds : Fantassin_Rig > Skeleton3D > Fantassin (peau, couverte retirée), Gilet, Epauliere (os `epauliere`), Equipement (jupe /
ceinture, bottes, brassard, bandage, poche), Vetements (pantalon), Cape (os de cape), Cheveux / yeux / oreilles sous `Head`,
Epee sous `mixamorig:RightHand`, Lames sous `mixamorig:Spine2`.
    import v20_glb as GL ; GL.poids_source() ; GL.corps() ; GL.poids() ; GL.exporter() ; GL.godot()
"""
import bpy, os, subprocess, numpy as np
import v20pc as K, v17_rig as RG, v17_anatomie as A, v18_glb as G18

RIG = 'Fantassin_Rig18'
PIECES = ('Gilet20', 'Epauliere20', 'Equipement20', 'Vetements20', 'Cape20', 'Epee20', 'Lames20')
def poids_source():
    """POIDS20 : corps athlétique COMPLET (aucune peau retirée) pondéré par chaleur des os : source des transferts de poids."""
    o = K.copie('CORPS18', 'POIDS20', 'V20_FINAL'); RG.corps(rig=RIG, nom='POIDS20'); return len(o.vertex_groups)
def corps():
    """Fantassin20 = POIDS20 (poids gardés) dont la peau entièrement couverte par les nouvelles pièces est retirée."""
    o = K.copie('POIDS20', 'Fantassin20', 'V20_FINAL'); o.data = o.data.copy()
    r = A.peau_cachee('Fantassin20', equip=['Gilet20', 'Equipement20', 'Vetements20'], zmax=1.47); RG._armature(o, bpy.data.objects[RIG]); return r
def poids():
    rg = bpy.data.objects[RIG]; out = {}
    for n in ('Gilet20', 'Equipement20', 'Vetements20'): out[n] = RG.transferer(n, source='POIDS20', rig=RIG)
    out['Cape20'] = RG.transferer('Cape20', source='Cape18', rig=RIG)
    o = bpy.data.objects['Epauliere20']; o.vertex_groups.clear(); g = o.vertex_groups.new(name='epauliere'); g.add(list(range(len(o.data.vertices))), 1.0, 'REPLACE'); RG._armature(o, rg)
    for n, os_ in (('Epee20', 'mixamorig:RightHand'), ('Lames20', 'mixamorig:Spine2')):
        x = bpy.data.objects[n]; mw = x.matrix_world.copy(); x.parent = rg; x.parent_type = 'BONE'; x.parent_bone = os_; x.matrix_world = mw
    for n in ('Cheveux17', 'OEIL15_L', 'OEIL15_R', 'OREILLE15_L', 'OREILLE15_R'):
        x = bpy.data.objects[n]; mw = x.matrix_world.copy(); x.parent = rg; x.parent_type = 'BONE'; x.parent_bone = 'mixamorig:Head'; x.matrix_world = mw
    out['controle'] = RG.controle(('Fantassin20', 'Gilet20', 'Epauliere20', 'Equipement20', 'Vetements20', 'Cape20')); return out
NOMS = {RIG: 'Fantassin_Rig', 'Fantassin20': 'Fantassin', 'Cheveux17': 'Cheveux', 'Gilet20': 'Gilet', 'Epauliere20': 'Epauliere',
        'Equipement20': 'Equipement', 'Vetements20': 'Vetements', 'Cape20': 'Cape', 'Epee20': 'Epee', 'Lames20': 'Lames'}
def exporter(chemin=None):
    chemin = chemin or K.GLB + r'\chr_fantassin_v20_test.glb'; G18.NOMS = NOMS
    _old = G18.K; G18.K = K
    try: return G18.exporter(chemin)
    finally: G18.K = _old
def godot(chemin=None):
    chemin = chemin or K.GLB + r'\chr_fantassin_v20_test.glb'; d = os.path.dirname(chemin)
    open(os.path.join(d, 'project.godot'), 'w').write('config_version=5\n[application]\nconfig/name="glb_test"\n')
    open(os.path.join(d, 'v20_godot_test.gd'), 'w').write(open(os.path.join(K.S, 'v20_godot_test.gd')).read())
    r = subprocess.run([G18.GODOT, '--headless', '--path', d, '-s', 'v20_godot_test.gd'], capture_output=True, text=True, timeout=120)
    return r.returncode, r.stdout[-5000:], r.stderr[-1500:]
def budget():
    """Triangles du corps habillé hors tête (budget ~25 k) et des armes."""
    t = {n: K.tris(bpy.data.objects[n]) for n in ('Fantassin20', 'Gilet20', 'Epauliere20', 'Equipement20', 'Vetements20', 'Cape20', 'Epee20', 'Lames20')}
    o = bpy.data.objects['Fantassin20']; P = K.wco(o); tete = 0
    for p in o.data.polygons:
        if P[list(p.vertices)][:, 2].min() > 1.47: tete += len(p.vertices) - 2
    t['peau_hors_tete'] = t['Fantassin20'] - tete; t['corps_habille_hors_tete'] = t['peau_hors_tete'] + sum(t[n] for n in ('Gilet20', 'Epauliere20', 'Equipement20', 'Vetements20', 'Cape20'))
    return t
