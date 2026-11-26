"""Fantassin v17 : rig Mixamo du v5 recalé sur la nouvelle anatomie (copie `Fantassin_Rig17`, l'original n'est pas modifié),
poids : chaleur des os (automatique) sur le corps soudé, puis transfert vers l'équipement (face la plus proche, interpolée),
cape = poids de la cape v16 (os cape_*) + colonne, épaulière = 100 % os `epauliere`. 4 influences max, normalisées."""
import bpy, numpy as np
from mathutils import Vector
import v17pc as K
from v17_anatomie import SC

def _g(x, y, z): return Vector((x, y, z))
def cibles():
    """Têtes d'os (repère monde) lues sur l'anatomie v17 (repères HBM x SC, épaules élargies de 2,6 cm)."""
    T = {}
    for s, c in ((1, 'Left'), (-1, 'Right')):
        T['mixamorig:%sArm' % c] = _g(s * 0.207, 0.0, 1.405)
        T['mixamorig:%sForeArm' % c] = _g(s * 0.335, -0.012, 1.118)
        T['mixamorig:%sHand' % c] = _g(s * 0.417, -0.064, 0.884)
        T['mixamorig:%sUpLeg' % c] = _g(s * 0.097, -0.005, 0.925)
        T['mixamorig:%sLeg' % c] = _g(s * 0.122, 0.018, 0.494)
        T['mixamorig:%sFoot' % c] = _g(s * 0.165, 0.058, 0.093)
    T['mixamorig:Hips'] = _g(0, -0.01, 0.965); T['mixamorig:Neck'] = _g(0, -0.005, 1.455); T['mixamorig:Head'] = _g(0, -0.018, 1.575)
    return T
def recaler(src='Fantassin_Rig', nom='Fantassin_Rig17'):
    K.remove(nom); r = bpy.data.objects[src]; o = r.copy(); o.data = r.data.copy(); o.name = nom; o.data.name = nom
    o.animation_data_clear(); K.coll('V17_FINAL').objects.link(o); o.data.pose_position = 'REST'
    M = o.matrix_world; Mi = M.inverted(); T = cibles()
    K.ctx_obj(o); bpy.ops.object.mode_set(mode='EDIT'); eb = o.data.edit_bones
    old = {b.name: (M @ b.head.copy(), M @ b.tail.copy()) for b in eb}; d = {}
    def delta(b):
        if b.name in d: return d[b.name]
        d[b.name] = (T[b.name] - old[b.name][0]) if b.name in T else (delta(b.parent) if b.parent else Vector())
        return d[b.name]
    for b in eb: delta(b)
    for b in eb:
        h, t = old[b.name]; ch = [c for c in b.children if (old[c.name][0] - t).length < 1e-4]
        b.head = Mi @ (h + d[b.name]); b.tail = Mi @ (t + (d[ch[0].name] if ch else d[b.name]))
    bpy.ops.object.mode_set(mode='OBJECT'); o.data.pose_position = 'POSE'; return len(old)

def _limiter(o, n=4):
    K.ctx_obj(o); bpy.ops.object.vertex_group_limit_total(group_select_mode='ALL', limit=n); bpy.ops.object.vertex_group_normalize_all(lock_active=False)
def _armature(o, rig):
    for m in list(o.modifiers):
        if m.type == 'ARMATURE': o.modifiers.remove(m)
    m = o.modifiers.new('Armature', 'ARMATURE'); m.object = rig; o.parent = rig; o.matrix_parent_inverse = rig.matrix_world.inverted()
def corps(rig='Fantassin_Rig17', nom='Fantassin'):
    """Chaleur des os sur le corps soudé (os de déformation Mixamo uniquement : cape et épaulière exclus)."""
    r = bpy.data.objects[rig]; o = bpy.data.objects[nom]; o.vertex_groups.clear()
    hors = [b for b in r.data.bones if not b.name.startswith('mixamorig')]; old = {b.name: b.use_deform for b in hors}
    for b in hors: b.use_deform = False
    K.ctx_obj(o); r.hide_set(False); r.select_set(True); bpy.context.view_layer.objects.active = r
    bpy.ops.object.parent_set(type='ARMATURE_AUTO'); 
    for b in hors: b.use_deform = old[b.name]
    _limiter(o); return len(o.vertex_groups)
def transferer(cible, source='Fantassin', rig='Fantassin_Rig17'):
    o = bpy.data.objects[cible]; o.vertex_groups.clear(); s = bpy.data.objects[source]
    for g in s.vertex_groups: o.vertex_groups.new(name=g.name)
    m = o.modifiers.new('dt', 'DATA_TRANSFER'); m.object = s; m.use_vert_data = True; m.data_types_verts = {'VGROUP_WEIGHTS'}
    m.vert_mapping = 'POLYINTERP_NEAREST'; m.layers_vgroup_select_src = 'ALL'; m.layers_vgroup_select_dst = 'NAME'
    K.ctx_obj(o); bpy.ops.object.modifier_apply(modifier=m.name); _limiter(o); _armature(o, bpy.data.objects[rig]); return len(o.vertex_groups)
def cape(rig='Fantassin_Rig17', src='CORPS16'):
    """Poids de la cape : os cape_* et colonne lus sur la cape v16 (face la plus proche), puis mêmes contrôles."""
    o = bpy.data.objects['Cape']; o.vertex_groups.clear(); s = bpy.data.objects[src]
    for g in s.vertex_groups: o.vertex_groups.new(name=g.name)
    m = o.modifiers.new('dt', 'DATA_TRANSFER'); m.object = s; m.use_vert_data = True; m.data_types_verts = {'VGROUP_WEIGHTS'}
    m.vert_mapping = 'POLYINTERP_NEAREST'; m.layers_vgroup_select_src = 'ALL'; m.layers_vgroup_select_dst = 'NAME'
    K.ctx_obj(o); bpy.ops.object.modifier_apply(modifier=m.name); _limiter(o); _armature(o, bpy.data.objects[rig])
    P = K.wco(o); w = np.zeros(len(P))
    for v in o.data.vertices:
        w[v.index] = sum(g.weight for g in v.groups if o.vertex_groups[g.group].name.startswith('cape'))
    return dict(groupes=len(o.vertex_groups), part_cape=round(float(w.mean()), 2))
def epauliere(rig='Fantassin_Rig17'):
    o = bpy.data.objects['Epauliere']; o.vertex_groups.clear(); g = o.vertex_groups.new(name='epauliere')
    g.add(list(range(len(o.data.vertices))), 1.0, 'REPLACE'); _armature(o, bpy.data.objects[rig]); return 1
def controle(noms=('Fantassin', 'Equipement', 'Vetements', 'Cape', 'Epauliere')):
    out = {}
    for n in noms:
        o = bpy.data.objects[n]; cnt = [sum(1 for g in v.groups if g.weight > 0) for v in o.data.vertices]
        sw = [sum(g.weight for g in v.groups) for v in o.data.vertices]
        out[n] = dict(max_infl=max(cnt), sans_poids=sum(1 for c in cnt if c == 0), somme_min=round(min(sw), 3), tris=K.tris(o))
    return out
