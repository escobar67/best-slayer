"""Etape 2a : maillage haute definition T7_HI (subdivision 2 appliquee, ~62 k sommets) + suivi des reperes
(sommet HI le plus proche de chaque repere materiel). Ecrit 20_hi.blend et reperes_hi.json."""
import bpy, sys, json, numpy as np
sys.path.insert(0, __file__.rsplit('/', 1)[0]); import v7lib as L, v7_calage as C
bpy.ops.wm.open_mainfile(filepath=L.W7 + '/10_calage.blend')
o = bpy.data.objects['T7']; lm = json.load(open(L.W7 + '/reperes.json')); M = C.pos_reperes(o, lm)
h = o.copy(); h.data = o.data.copy(); h.name = 'T7_HI'; bpy.context.scene.collection.objects.link(h)
m = h.modifiers.new('s', 'SUBSURF'); m.levels = 2; m.subdivision_type = 'CATMULL_CLARK'
bpy.context.view_layer.objects.active = h; bpy.ops.object.modifier_apply(modifier='s')
for p in h.data.polygons: p.use_smooth = True
P = L.co(h) / C.CM
idx = {n: int(np.argmin(np.linalg.norm(P - v, axis=1))) for n, v in M.items() if n in lm}
json.dump(idx, open(L.W7 + '/reperes_hi.json', 'w'))
print('T7_HI', len(h.data.vertices), 'ecart max repere-sommet (cm)', max(np.linalg.norm(P[i] - M[n]) for n, i in idx.items()))
bpy.ops.wm.save_as_mainfile(filepath=L.W7 + '/20_hi.blend', compress=True)
