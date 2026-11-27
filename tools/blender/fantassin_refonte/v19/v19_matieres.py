"""Fantassin v19 : matières de travail (haut-poly, Cycles) aux couleurs de la PLANCHE, cuites ensuite sur les bas-polys.
- M19_CUIR : cuir noir bleuté contrasté ; arêtes usées claires (pointiness) ; lignes de craquelure claires (attribut `fis`,
  calculé avec le relief) dont une partie teintée bleu ; AO de contact ; micro-grain ;
- M19_PIERRE : pierre gris-bleuté, arêtes claires, lignes de fissure claires (`fis`), cratères et creux sombres (AO) ;
- M19_FISSURE : turquoise émissif saturé (fond des joints) ; M19_LAITON : laiton patiné, arêtes vives ; M19_FIL : fil gris.
    import v19_matieres as MA ; MA.creer() ; MA.appliquer()
"""
import bpy

def _n(nt, t, x, y, **k):
    n = nt.nodes.new(t); n.location = (x, y)
    for a, v in k.items(): setattr(n, a, v)
    return n
def _mr(nt, x, y, a, b, c=0.0, d=1.0):
    m = _n(nt, 'ShaderNodeMapRange', x, y); m.inputs[1].default_value = a; m.inputs[2].default_value = b; m.inputs[3].default_value = c; m.inputs[4].default_value = d; return m
def _mix(nt, x, y, a, b):
    m = _n(nt, 'ShaderNodeMix', x, y); m.data_type = 'RGBA'; m.inputs[6].default_value = a; m.inputs[7].default_value = b; return m
def _base(nom):
    m = bpy.data.materials.get(nom) or bpy.data.materials.new(nom); m.use_nodes = True; nt = m.node_tree; nt.nodes.clear()
    out = _n(nt, 'ShaderNodeOutputMaterial', 1400, 0); b = _n(nt, 'ShaderNodeBsdfPrincipled', 1100, 0); nt.links.new(b.outputs[0], out.inputs[0])
    return m, nt, b

def matiere_surface(nom, fonce, clair, arete, fis_col, rough=(0.5, 0.7), metal=0.0, teinte=None, pt=(0.5, 0.56), ao_dist=0.012):
    m, nt, b = _base(nom); L = nt.links
    tc = _n(nt, 'ShaderNodeTexCoord', -1400, 0)
    nz = _n(nt, 'ShaderNodeTexNoise', -1200, 300); nz.inputs['Scale'].default_value = 28.0; nz.inputs['Detail'].default_value = 8.0; L.new(tc.outputs['Object'], nz.inputs['Vector'])
    c0 = _mix(nt, -900, 300, fonce, clair)
    r0 = _mr(nt, -1050, 420, 0.35, 0.7); L.new(nz.outputs['Fac'], r0.inputs[0]); L.new(r0.outputs[0], c0.inputs[0])
    ao = _n(nt, 'ShaderNodeAmbientOcclusion', -900, 0); ao.inputs['Distance'].default_value = ao_dist; ao.samples = 16
    c1 = _mix(nt, -600, 200, (0.0, 0.0, 0.0, 1.0), (0, 0, 0, 1)); L.new(c0.outputs[2], c1.inputs[7]); c1.inputs[6].default_value = tuple(x * 0.35 for x in fonce[:3]) + (1,)
    r_ao = _mr(nt, -750, 0, 0.25, 0.95); L.new(ao.outputs['AO'], r_ao.inputs[0]); L.new(r_ao.outputs[0], c1.inputs[0])
    g = _n(nt, 'ShaderNodeNewGeometry', -900, -300); r_pt = _mr(nt, -750, -300, pt[0], pt[1]); L.new(g.outputs['Pointiness'], r_pt.inputs[0])
    c2 = _mix(nt, -400, 100, (0, 0, 0, 1), arete); L.new(c1.outputs[2], c2.inputs[6]); L.new(r_pt.outputs[0], c2.inputs[0])
    at = _n(nt, 'ShaderNodeAttribute', -900, -550); at.attribute_name = 'fis'; r_f = _mr(nt, -750, -550, 0.35, 0.85, 0.0, 0.85); L.new(at.outputs['Fac'], r_f.inputs[0])
    c3 = _mix(nt, -200, 100, (0, 0, 0, 1), fis_col); L.new(c2.outputs[2], c3.inputs[6]); L.new(r_f.outputs[0], c3.inputs[0])
    last = c3
    if teinte:
        n2 = _n(nt, 'ShaderNodeTexNoise', -600, -800); n2.inputs['Scale'].default_value = 9.0; L.new(tc.outputs['Object'], n2.inputs['Vector'])
        r_t = _mr(nt, -400, -800, 0.55, 0.68); L.new(n2.outputs['Fac'], r_t.inputs[0]); mt = _n(nt, 'ShaderNodeMath', -250, -700, operation='MULTIPLY')
        L.new(r_t.outputs[0], mt.inputs[0]); L.new(r_f.outputs[0], mt.inputs[1]); c4 = _mix(nt, 0, 100, (0, 0, 0, 1), teinte)
        L.new(c3.outputs[2], c4.inputs[6]); L.new(mt.outputs[0], c4.inputs[0]); last = c4
    L.new(last.outputs[2], b.inputs['Base Color'])
    rr = _mr(nt, 600, -300, 0.0, 1.0, rough[1], rough[0]); L.new(r_pt.outputs[0], rr.inputs[0]); L.new(rr.outputs[0], b.inputs['Roughness'])
    b.inputs['Metallic'].default_value = metal
    nb = _n(nt, 'ShaderNodeTexNoise', 400, -600); nb.inputs['Scale'].default_value = 900.0; L.new(tc.outputs['Object'], nb.inputs['Vector'])
    bu = _n(nt, 'ShaderNodeBump', 800, -500); bu.inputs['Strength'].default_value = 0.08; bu.inputs['Distance'].default_value = 0.0004
    L.new(nb.outputs['Fac'], bu.inputs['Height']); L.new(bu.outputs['Normal'], b.inputs['Normal']); return m

def creer():
    matiere_surface('M19_CUIR', (0.010, 0.012, 0.018, 1), (0.022, 0.026, 0.038, 1), (0.30, 0.31, 0.33, 1), (0.055, 0.062, 0.078, 1),
                    rough=(0.40, 0.62), teinte=(0.02, 0.12, 0.20, 1), pt=(0.515, 0.57))
    matiere_surface('M19_PIERRE', (0.055, 0.062, 0.078, 1), (0.10, 0.11, 0.13, 1), (0.34, 0.37, 0.42, 1), (0.17, 0.185, 0.21, 1),
                    rough=(0.55, 0.85), pt=(0.51, 0.555), ao_dist=0.02)
    matiere_surface('M19_LAITON', (0.24, 0.16, 0.06, 1), (0.40, 0.29, 0.12, 1), (0.75, 0.62, 0.36, 1), (0.3, 0.22, 0.1, 1),
                    rough=(0.28, 0.5), metal=1.0, pt=(0.5, 0.55))
    matiere_surface('M19_FIL', (0.16, 0.16, 0.15, 1), (0.26, 0.26, 0.24, 1), (0.32, 0.32, 0.30, 1), (0.2, 0.2, 0.2, 1), rough=(0.7, 0.8))
    m, nt, b = _base('M19_FISSURE'); b.inputs['Base Color'].default_value = (0.02, 0.6, 0.62, 1)
    b.inputs['Emission Color'].default_value = (0.0, 0.80, 0.78, 1); b.inputs['Emission Strength'].default_value = 9.0
    return [x.name for x in bpy.data.materials if x.name.startswith('M19_')]

MAP = {'M18_CUIR': 'M19_CUIR', 'M18_PIERRE': 'M19_PIERRE', 'M18_LAITON': 'M19_LAITON', 'M18_FIL': 'M19_FIL', 'M18_FISSURE': 'M19_FISSURE'}
def appliquer(coll='V19_HP'):
    n = 0
    for o in bpy.data.collections[coll].objects:
        if o.type != 'MESH': continue
        for i, s in enumerate(o.material_slots):
            if s.material and s.material.name in MAP: o.data.materials[i] = bpy.data.materials[MAP[s.material.name]]; n += 1
    return n
