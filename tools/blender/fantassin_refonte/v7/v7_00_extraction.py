"""Extrait du blend v6b les seuls objets utiles a la tete v7 et les enregistre dans un petit fichier."""
import bpy, sys
SRC = '/mnt/user-data/uploads/best-slayer/.scratch/fantassin-v6b/06b_modele.blend'
sys.path.insert(0, __file__.rsplit('/', 1)[0]); import v7lib as L
bpy.ops.wm.open_mainfile(filepath=SRC)
keep = {'TETE6', 'TETE6_N3', 'TETE6_LO', 'TETE6_FIN', 'OEIL6_L', 'OEIL6_R', 'CORPS', 'SKIN', 'Cheveux6b', 'HAIR6B'}
for o in list(bpy.data.objects):
    if o.name not in keep: bpy.data.objects.remove(o)
for _ in range(4): bpy.ops.outliner.orphans_purge(do_recursive=True) if False else bpy.data.orphans_purge(do_recursive=True)
bpy.ops.wm.save_as_mainfile(filepath=L.W7 + '/00_base.blend', compress=True)
