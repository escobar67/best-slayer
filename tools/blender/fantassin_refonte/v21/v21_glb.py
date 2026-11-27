"""Fantassin v21 : GLB d'ESSAI (hors `assets/`, pas intégré au jeu), même contrat de nœuds que v20 ; seule la peau change :
`Fantassin` = `Fantassin21` (cou réparé, 2 surfaces : `M21_PEAU` atlas cuit + `M15_TETE` visage / crâne peints) ; Cape / Vetements
portent `M21F_TISSU` (atlas tissu v20 dont seule l'écharpe est recuite).
    import v21_glb as GL ; GL.exporter() ; GL.godot()
"""
import bpy, os, subprocess
import v20pc as K, v18_glb as G18, v20_glb as G20

D = r"C:\Users\escoj\Documents\best-slayer\.scratch\fantassin-v21"
GLB = D + r"\glb\chr_fantassin_v21_test.glb"
S = D + r"\s21"
NOMS = dict(G20.NOMS); NOMS.pop('Fantassin20'); NOMS['Fantassin21'] = 'Fantassin'
def exporter(chemin=GLB):
    os.makedirs(os.path.dirname(chemin), exist_ok=True); G18.NOMS = NOMS; _old = G18.K; G18.K = K
    try: return G18.exporter(chemin)
    finally: G18.K = _old
def godot(chemin=GLB):
    d = os.path.dirname(chemin)
    open(os.path.join(d, 'project.godot'), 'w').write('config_version=5\n[application]\nconfig/name="glb_test"\n')
    open(os.path.join(d, 'v21_godot_test.gd'), 'w').write(open(os.path.join(S, 'v21_godot_test.gd')).read())
    r = subprocess.run([G18.GODOT, '--headless', '--path', d, '-s', 'v21_godot_test.gd'], capture_output=True, text=True, timeout=120)
    return r.returncode, r.stdout[-6000:], r.stderr[-1500:]
def budget():
    """Triangles du corps habillé hors tête (même définition que v20 : faces de la peau entièrement au-dessus de 147 cm = tête)."""
    import numpy as np
    t = {n: K.tris(bpy.data.objects[n]) for n in ('Fantassin21', 'Gilet20', 'Epauliere20', 'Equipement20', 'Vetements20', 'Cape20')}
    o = bpy.data.objects['Fantassin21']; P = K.wco(o); tete = sum(len(p.vertices) - 2 for p in o.data.polygons if P[list(p.vertices)][:, 2].min() > 1.47)
    t['peau_hors_tete'] = t['Fantassin21'] - tete; t['corps_habille_hors_tete'] = t['peau_hors_tete'] + sum(t[n] for n in ('Gilet20', 'Epauliere20', 'Equipement20', 'Vetements20', 'Cape20'))
    return t
