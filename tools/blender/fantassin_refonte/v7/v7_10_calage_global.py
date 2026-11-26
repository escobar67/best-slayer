"""Etape 1 : calage global de la tete de base sur les reperes (2 passes lisses puis 3 passes locales). Ecrit 10_calage.blend et reperes.json."""
import bpy, sys, json
sys.path.insert(0, __file__.rsplit('/', 1)[0]); import v7lib as L, v7_calage as C
bpy.ops.wm.open_mainfile(filepath=L.W7 + '/01_base.blend')
o = bpy.data.objects['T7_BASE']
lm = C.poser_reperes(o); json.dump(lm, open(L.W7 + '/reperes.json', 'w'))
print('H', C.hauteur_tete(o)); print('avant', C.mesurer(o, lm))
d0 = C.mesurer(o, lm, True); json.dump({k: v for k, v in d0.items()}, open(L.W7 + '/mesure_avant.json', 'w'), indent=1)
for k, v in d0.items(): print(k, {a: round(b, 2) for a, b in v.items()} if k[0] != '_' else v)
for i in range(2):
    C.deformer(o, lm, lam=1.5); print('global', i, C.mesurer(o, lm))
for i in range(3):
    C.deformer_local(o, lm); print('local', i, C.mesurer(o, lm))
print('profil dense avant', C.ecart_profil(o, lm))
for i in range(6):
    C.profil_dense(o, lm); 
    if i % 2 == 1: C.deformer_local(o, lm, gain=0.6)
    print('dense', i, C.ecart_profil(o, lm), C.mesurer(o, lm))
d1 = C.mesurer(o, lm, True)
for k, v in d1.items(): print(k, {a: round(b, 2) for a, b in v.items()} if k[0] != '_' else v)
o.name = 'T7'; bpy.ops.wm.save_as_mainfile(filepath=L.W7 + '/10_calage.blend', compress=True)
