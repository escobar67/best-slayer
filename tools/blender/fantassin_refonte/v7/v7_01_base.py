"""Tete de depart v7 : la tete propre du corps de base (CORPS, Human Base Mesh) et non le sculpt v6b abime.
Cree T7_BASE (tete + cou, topologie d'origine) dans 01_base.blend."""
import bpy, sys, bmesh, numpy as np
sys.path.insert(0, __file__.rsplit('/', 1)[0]); import v7lib as L
bpy.ops.wm.open_mainfile(filepath=L.W7 + '/00_base.blend')
src = bpy.data.objects['CORPS']
o = src.copy(); o.data = src.data.copy(); o.name = 'T7_BASE'; o.data.name = 'T7_BASE'
bpy.context.scene.collection.objects.link(o)
o.modifiers.clear(); o.vertex_groups.clear(); o.data.materials.clear()
bm = bmesh.new(); bm.from_mesh(o.data)
bmesh.ops.delete(bm, geom=[v for v in bm.verts if v.co.z < 1.435], context='VERTS')
bm.to_mesh(o.data); bm.free()
for n in ['CORPS', 'SKIN', 'TETE6', 'TETE6_N3', 'TETE6_LO', 'TETE6_FIN', 'Cheveux6b', 'HAIR6B']:
    bpy.data.objects.remove(bpy.data.objects[n])
bpy.data.orphans_purge(do_recursive=True)
print('T7_BASE', len(o.data.vertices), len(o.data.polygons))
bpy.ops.wm.save_as_mainfile(filepath=L.W7 + '/01_base.blend', compress=True)
