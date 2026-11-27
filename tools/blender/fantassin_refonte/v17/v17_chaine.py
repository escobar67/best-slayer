"""Fantassin v17 : chaîne complète (MCP, Blender 4.5.16 du PC), dans l'ordre. Chaque étape lourde tient dans un appel (< 140 s).
    import v17_chaine as V
    V.anatomie()         # HBM -> héroïque, cou cousu à T16 (CORPS17, NU17_TETE)
    V.equipement()       # pièces E17_* modelées sur l'anatomie
    V.cheveux()          # brun foncé naturel (Cheveux17, tex17/chr_fantassin_v17_cheveux.png)
    V.preparer()         # PEAU17 (peau cachée retirée), Equipement / Vetements / Cape / Epauliere, UV
    C.cuire(...)         # par atlas et par étape (voir v17_cuisson.ETAPES) : peau (haut='HBM17' pour la normale), cuir, drap
    V.finir()            # matières finales, Fantassin soudé, rig recalé, poids, sortie de peau, export GLB test
    V.planches()         # les trois planches de sortie
"""
import bpy, numpy as np
import v17pc as K, v17_anatomie as A, v17_geo as G, v17_pieces as PI, v17_matieres as MA, v17_cuisson as C, v17_rig as RG, v17_export as X, v17_planche as PL

def anatomie():
    o = A.charger(neuf=True); A.heroique(o); A.cou(o); K.remove('CORPS17_t'); r = A.souder('HBM17', 'CORPS17'); MA.tout(); MA.peau(base=(0.128, 0.071, 0.050))
    o.data.materials.clear(); o.data.materials.append(bpy.data.materials['M17_PEAU']); return r
def equipement():
    for o in list(bpy.data.objects):
        if o.name.startswith('E17_'): K.remove(o.name)
    return len(PI.tout())
def cheveux(base=(0.098, 0.068, 0.052), pointe=(0.165, 0.115, 0.082)):
    """Recolore la texture v14 des cheveux en brun foncé naturel (valeurs sRGB) en gardant ses nuances (racine sombre -> pointe claire)."""
    src = bpy.data.images['v14_cheveux']; w, h = src.size; a = np.array(src.pixels[:]).reshape(h, w, 4)
    L = a[..., :3] @ np.array([0.299, 0.587, 0.114]); t = np.clip(L / L.mean(), 0, 3); k = np.clip((t - 1.0) / 1.2, 0, 1)[..., None]
    col = (np.array(base) * (1 - k) + np.array(pointe) * k) * np.clip(t, 0.35, 1.7)[..., None]
    rng = np.random.default_rng(3); n = np.kron(rng.normal(0, 1, (h // 32 + 1, w // 32 + 1)), np.ones((32, 32)))[:h, :w]
    g = col.mean(-1, keepdims=True); col = g + (col - g) * (1 + 0.12 * n[..., None]); out = np.dstack([np.clip(col, 0, 1), a[..., 3:]])
    im = bpy.data.images.get('v17_cheveux') or bpy.data.images.new('v17_cheveux', w, h, alpha=True); im.colorspace_settings.name = 'sRGB'
    im.pixels.foreach_set(out.ravel().astype('f4')); im.filepath_raw = K.TX + r'\chr_fantassin_v17_cheveux.png'; im.file_format = 'PNG'; im.save()
    m = bpy.data.materials.get('M17_CHEVEUX') or bpy.data.materials['M14_CHEVEUX'].copy(); m.name = 'M17_CHEVEUX'
    for nd in m.node_tree.nodes:
        if nd.type == 'TEX_IMAGE': nd.image = im
    c = K.copie('Cheveux16', 'Cheveux17'); c.data.materials.clear(); c.data.materials.append(m)
    return [round(float(x), 3) for x in out[..., :3].reshape(-1, 3).mean(0)]
def preparer():
    p = K.copie('HBM17', 'PEAU17', 'V17_FINAL'); [p.modifiers.remove(m) for m in list(p.modifiers)]
    for k in list(p.keys()): del p[k]
    r = A.peau_cachee('PEAU17', zmax=1.47); r.update(C.preparer()); C.repacker('PEAU17'); return r
CAPE_OS = ('mixamorig:Hips', 'mixamorig:Spine', 'mixamorig:Spine1', 'mixamorig:Spine2', 'mixamorig:Neck', 'mixamorig:LeftShoulder', 'mixamorig:LeftUpLeg')
def finir():
    out = {}
    for noms, at in ((['PEAU17'], 'peau'), (['Equipement'], 'cuir'), (['Vetements', 'Cape', 'Epauliere'], 'drap')): C.appliquer_final(noms, at)
    for n in ('Equipement', 'Vetements', 'Cape', 'Epauliere'): C.fusionner_emplacements(n)
    K.remove('Fantassin_t'); out['soudure'] = A.souder('PEAU17', 'Fantassin')
    if 'Fantassin_Rig17' not in bpy.data.objects: RG.recaler()     # recréer le rig déparenterait cheveux, yeux, oreilles
    K.remove('POIDS17_t'); A.souder('HBM17', 'POIDS17'); RG.corps(nom='POIDS17'); RG.corps(nom='Fantassin')
    for n in ('Equipement', 'Vetements'): RG.transferer(n, source='POIDS17')
    RG.cape(); RG.epauliere(); c = bpy.data.objects['Cape']
    for g in list(c.vertex_groups):
        if not (g.name.startswith('cape') or g.name in CAPE_OS): c.vertex_groups.remove(g)
    g = c.vertex_groups.get('mixamorig:Spine2') or c.vertex_groups.new(name='mixamorig:Spine2'); g.add([v.index for v in c.data.vertices if not v.groups], 1.0, 'REPLACE')
    K.ctx_obj(c); bpy.ops.object.vertex_group_normalize_all(lock_active=False)
    r = bpy.data.objects['Fantassin_Rig17']
    for n in ('Cheveux17', 'OEIL15_L', 'OEIL15_R', 'OREILLE15_L', 'OREILLE15_R'):
        o = bpy.data.objects[n]; mw = o.matrix_world.copy(); o.parent = r; o.parent_type = 'BONE'; o.parent_bone = 'mixamorig:Head'; o.matrix_world = mw
    b = G.surf(('HBM17',), 2, neuf=True); out['sortie_peau'] = {}
    for n, m in (('Equipement', 0.002), ('Vetements', 0.002), ('Cape', 0.006), ('Epauliere', 0.003)):
        for _ in range(3): s = G.sortir(bpy.data.objects[n], b, m, lissage=0)
        out['sortie_peau'][n] = s
    out['poids'] = RG.controle(); out['budget'] = X.budget(); out['uv_drap'] = C.chevauchement(['Vetements', 'Cape', 'Epauliere'])
    out['glb'] = X.exporter(); return out
def planches():
    return [PL.corps_entier(K.R + r'\v17_corps_entier.jpg'), PL.details(K.R + r'\v17_equipement.jpg', h=360), PL.anatomie(K.R + r'\v17_anatomie.jpg')]
