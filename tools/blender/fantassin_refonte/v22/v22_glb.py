"""Fantassin v22 : GLB d'ESSAI (hors `assets/`, pas intégré au jeu), même contrat de nœuds que v21 :
Fantassin_Rig > Fantassin (Fantassin21, M22_PEAU : bras droit infesté + M15_TETE), Gilet, Epauliere, Equipement (= Equipement22 :
Equipement20 sans les anciennes bottes + bottes v22, 2 surfaces M20F_CUIR + M22F_BOTTES), Vetements, Cape, Cheveux / yeux / oreilles
sous Head, Epee (= Epee22, M22F_EPEE, sous mixamorig:RightHand, pivot = centre du poing sur l'axe de la poignée), Lames (v20).
Les os des doigts droits ont une nouvelle pose de REPOS (poing fermé, `v22_poing`) : 70 os, mêmes noms.
    import v22_glb as GL ; GL.equipement() ; GL.exporter() ; GL.godot() ; GL.budget()
"""
import bpy, bmesh, os, subprocess, numpy as np
import v22pc as K, v17_rig as RG, v18_glb as G18, v20_glb as G20, v21_glb as G21

RIG = 'Fantassin_Rig18'
GLB = K.GLB + r'\chr_fantassin_v22_test.glb'
NOMS = dict(G21.NOMS); NOMS.pop('Equipement20'); NOMS['Equipement22'] = 'Equipement'; NOMS.pop('Epee20'); NOMS['Epee22'] = 'Epee'
def equipement():
    """Equipement22 = copie d'Equipement20 dont les faces des anciennes bottes (z max < 0,43 m) sont retirées, + Bottes22 joint
    (poids des bottes transférés depuis POIDS20, 4 influences max)."""
    K.remove('Equipement22'); src = bpy.data.objects['Equipement20']; o = src.copy(); o.data = src.data.copy(); o.name = 'Equipement22'; o.data.name = 'Equipement22'
    K.coll('V22_FINAL').objects.link(o); P = K.wco(o); bm = bmesh.new(); bm.from_mesh(o.data); bm.faces.ensure_lookup_table()
    bm.verts.ensure_lookup_table(); rm = [f for f in bm.faces if max(P[v.index][2] for v in f.verts) < 0.43]; n_rm = sum(len(f.verts) - 2 for f in rm)
    bmesh.ops.delete(bm, geom=rm, context='FACES'); bmesh.ops.delete(bm, geom=[v for v in bm.verts if not v.link_faces], context='VERTS'); bm.to_mesh(o.data); bm.free()
    b = bpy.data.objects['Bottes22']; c = b.copy(); c.data = b.data.copy(); c.name = 'tmp_bottes22'; K.coll('V22_FINAL').objects.link(c)
    RG.transferer('tmp_bottes22', source='POIDS20', rig=RIG)
    for m in list(c.modifiers): c.modifiers.remove(m)
    for m in list(o.modifiers): o.modifiers.remove(m)
    j = K.joindre(['Equipement22', 'tmp_bottes22'], 'Equipement22'); RG._armature(j, bpy.data.objects[RIG])
    return dict(retire=n_rm, tris=K.tris(j), materiaux=[m.name for m in j.data.materials], controle=RG.controle(('Equipement22',)))
def epee():
    e = bpy.data.objects['Epee22']; bm = bmesh.new(); bm.from_mesh(e.data); bmesh.ops.triangulate(bm, faces=bm.faces[:]); bm.to_mesh(e.data); bm.free()
    return dict(tris=K.tris(e), parent=e.parent.name if e.parent else None, os=e.parent_bone)
def nettoyer():
    """Supprime les scènes d'import GLB_* (sinon leurs objets partent dans l'export par sélection)."""
    main = bpy.data.scenes['Scene']; n = 0
    for sc in [s for s in bpy.data.scenes if s.name.startswith('GLB_')]:
        for o in list(sc.collection.all_objects):
            if o.name not in main.collection.all_objects: bpy.data.objects.remove(o); n += 1
        bpy.data.scenes.remove(sc)
    return n
def exporter(chemin=GLB):
    nettoyer(); G18.NOMS = NOMS; _old = G18.K; G18.K = K
    try: return G18.exporter(chemin)
    finally: G18.K = _old
def godot(chemin=GLB):
    d = os.path.dirname(chemin)
    open(os.path.join(d, 'project.godot'), 'w').write('config_version=5\n[application]\nconfig/name="glb_test"\n')
    open(os.path.join(d, 'v22_godot_test.gd'), 'w').write(open(os.path.join(K.S, 'v22_godot_test.gd')).read())
    r = subprocess.run([G18.GODOT, '--headless', '--path', d, '-s', 'v22_godot_test.gd'], capture_output=True, text=True, timeout=120)
    return r.returncode, r.stdout[-6000:], r.stderr[-1500:]
def budget():
    t = {n: K.tris(bpy.data.objects[n]) for n in ('Fantassin21', 'Gilet20', 'Epauliere20', 'Equipement22', 'Vetements20', 'Cape20', 'Epee22', 'Lames20')}
    o = bpy.data.objects['Fantassin21']; P = K.wco(o); tete = sum(len(p.vertices) - 2 for p in o.data.polygons if P[list(p.vertices)][:, 2].min() > 1.47)
    t['peau_hors_tete'] = t['Fantassin21'] - tete
    t['corps_habille_hors_tete'] = t['peau_hors_tete'] + sum(t[n] for n in ('Gilet20', 'Epauliere20', 'Equipement22', 'Vetements20', 'Cape20')); return t
