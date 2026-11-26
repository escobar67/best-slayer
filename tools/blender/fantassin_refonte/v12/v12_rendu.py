"""Tete v9 : materiaux PBR (Principled, peau mate, pas de contour ni de cel-shading), lumieres, planches."""
import bpy, math, numpy as np
from mathutils import Vector
import v12pc as K, v12_forme as F
def _img(p, nom, cs):
    old = bpy.data.images.get(nom)
    if old: bpy.data.images.remove(old)
    im = bpy.data.images.load(p); im.name = nom; im.colorspace_settings.name = cs; return im
def mat_tete(o=None, emission=2.2):
    o = o or bpy.data.objects['H9_LO']; m = bpy.data.materials.get('M9_TETE') or bpy.data.materials.new('M9_TETE'); m.use_nodes = True
    nt = m.node_tree; nt.nodes.clear(); out = nt.nodes.new('ShaderNodeOutputMaterial'); b = nt.nodes.new('ShaderNodeBsdfPrincipled'); nt.links.new(b.outputs[0], out.inputs[0])
    def tex(n, cs): t = nt.nodes.new('ShaderNodeTexImage'); t.image = _img(K.T9D + '\\chr_fantassin_v12_tete_%s.png' % n, 'v9_' + n, cs); return t
    a = tex('albedo', 'sRGB'); r = tex('orm', 'Non-Color'); e = tex('emission', 'sRGB')
    sp = nt.nodes.new('ShaderNodeSeparateColor'); nt.links.new(r.outputs[0], sp.inputs[0]); nt.links.new(sp.outputs[1], b.inputs['Roughness'])
    nt.links.new(a.outputs[0], b.inputs['Base Color']); nt.links.new(e.outputs[0], b.inputs['Emission Color'])
    b.inputs['Emission Strength'].default_value = emission; b.inputs['Specular IOR Level'].default_value = 0.12
    o.data.materials.clear(); o.data.materials.append(m); return m
def mat_yeux(emission=4.0):
    for n, c in (('R', False), ('L', True)):
        o = bpy.data.objects['OEIL9_' + n]; m = bpy.data.materials.get('M9_OEIL_' + n) or bpy.data.materials.new('M9_OEIL_' + n); m.use_nodes = True
        nt = m.node_tree; nt.nodes.clear(); out = nt.nodes.new('ShaderNodeOutputMaterial'); b = nt.nodes.new('ShaderNodeBsdfPrincipled'); nt.links.new(b.outputs[0], out.inputs[0])
        t = nt.nodes.new('ShaderNodeTexImage'); t.image = _img(K.T9D + '\\chr_fantassin_v12_oeil_%s.png' % n, 'v9_oeil_' + n, 'sRGB'); t.extension = 'EXTEND'
        nt.links.new(t.outputs[0], b.inputs['Base Color']); b.inputs['Roughness'].default_value = 0.6 if c else 0.38; b.inputs['Specular IOR Level'].default_value = 0.25
        if not c: nt.links.new(t.outputs[0], b.inputs['Emission Color']); b.inputs['Emission Strength'].default_value = 0.12
        if c:
            e = nt.nodes.new('ShaderNodeTexImage'); e.image = _img(K.T9D + '\\chr_fantassin_v12_oeil_%s_emission.png' % n, 'v9_oeil_e_' + n, 'sRGB'); e.extension = 'EXTEND'
            nt.links.new(e.outputs[0], b.inputs['Emission Color']); b.inputs['Emission Strength'].default_value = emission
        o.data.materials.clear(); o.data.materials.append(m)
def lumieres(force=1.8):
    for o in [x for x in bpy.data.objects if x.type == 'LIGHT']: bpy.data.objects.remove(o)
    def lum(nom, loc, e, taille, col=(1, 1, 1)):
        d = bpy.data.lights.new(nom, 'AREA'); d.energy = e * force; d.size = taille; d.color = col
        o = bpy.data.objects.new(nom, d); bpy.context.scene.collection.objects.link(o); o.location = loc
        o.rotation_euler = (Vector((0, -0.03, 1.66)) - Vector(loc)).to_track_quat('-Z', 'Y').to_euler()
    lum('LU9_cle', (-0.7, -1.6, 2.4), 25, 1.6, (1.0, 0.96, 0.92)); lum('LU9_face', (0.3, -1.9, 1.6), 10, 2.6)
    lum('LU9_rim_g', (1.0, 1.6, 2.1), 6, 1.2, (1.0, 0.97, 0.94)); lum('LU9_rim_d', (-1.0, 1.6, 2.1), 6, 1.2, (1.0, 0.97, 0.94))
    lum('LU9_bas', (0.0, -0.9, 0.9), 5, 1.5, (1.0, 0.98, 0.96)); lum('LU9_dos', (0.0, 1.9, 1.8), 5, 2.5)
    for n in ('LU9_rim_g', 'LU9_rim_d', 'LU9_bas', 'LU9_dos'): bpy.data.lights[n].specular_factor = 0.0
    w = bpy.context.scene.world or bpy.data.worlds.new('W9'); bpy.context.scene.world = w; w.use_nodes = True
    bg = next(n for n in w.node_tree.nodes if n.type == 'BACKGROUND'); bg.inputs[0].default_value = (0.013, 0.013, 0.017, 1); bg.inputs[1].default_value = 1.0
def reglages():
    s = bpy.context.scene; s.render.engine = 'BLENDER_EEVEE_NEXT'; s.eevee.taa_render_samples = 32
    s.view_settings.view_transform = 'Standard'; s.view_settings.look = 'None'
    try: s.eevee.use_raytracing = False; s.eevee.use_shadows = True
    except Exception: pass
VUES9 = {'face': (0, 0), '34': (35, 4), '34s': (-35, 4), 'profil': (-90, 0), 'profil_c': (90, 0), 'dos': (180, 0), 'plongee': (-25, 25), 'contre': (-20, -20), 'dessus': (0, 89.5), '34c': (35, 4)}
NOMS = ('H9_LO', 'OEIL9_L', 'OEIL9_R', 'OREILLE10_R', 'OREILLE10_L')
def mat_oreilles():
    for n in ('OREILLE10_R', 'OREILLE10_L'):
        o = bpy.data.objects[n]; m = bpy.data.materials.get('M10_' + n) or bpy.data.materials.new('M10_' + n); m.use_nodes = True
        nt = m.node_tree; nt.nodes.clear(); out = nt.nodes.new('ShaderNodeOutputMaterial'); b = nt.nodes.new('ShaderNodeBsdfPrincipled'); nt.links.new(b.outputs[0], out.inputs[0])
        t = nt.nodes.new('ShaderNodeTexImage'); t.image = _img(K.T9D + '\\chr_fantassin_v12_%s.png' % n.lower(), 'v12_' + n, 'sRGB')
        nt.links.new(t.outputs[0], b.inputs['Base Color']); b.inputs['Roughness'].default_value = 0.86 if n.endswith('R') else 0.62; b.inputs['Specular IOR Level'].default_value = 0.12
        o.data.materials.clear(); o.data.materials.append(m)
def cadre(): return ((599.5 - F.MID) * F.S / 100, 0, (F.Z_YEUX - (656 - F.PY_YEUX) * F.S) / 100), 1312 * F.S / 100
def vue(v, out, k=0.5, noms=NOMS):
    reglages(); c, sc = cadre(); cen = c if v == 'face' else (0, -0.02, c[2]); K.only(*[n for n in noms if n in bpy.data.objects])
    K.render(out, K.cam('C9_' + v, VUES9[v], cen, sc), (int(1199 * k), int(1312 * k)), engine='BLENDER_EEVEE_NEXT'); return out
def planche(out, vues=('face', '34s', 'profil'), noms=NOMS, k=0.5, ref=True, quality=90):
    """Illustration en haut (meme echelle), modele dessous."""
    T = [K.img(vue(v, K.R9 + '\\_p_%s.png' % v, k, noms))[..., :3] for v in vues]; bas = np.hstack(T); h, w = T[0].shape[:2]
    if not ref: K.save(bas, out, quality=quality); return out
    r = K.img(K.REFS + '\\tete_face_illustration.png')[..., :3]; st = max(1, int(round(1 / k))); r = r[::st, ::st][:h, :w]
    fond = np.zeros((h, bas.shape[1], 3), 'f4') + np.array([0.118, 0.118, 0.137], 'f4'); x0 = (bas.shape[1] - r.shape[1]) // 2
    fond[:r.shape[0], x0:x0 + r.shape[1]] = r; K.save(np.vstack([fond, bas]), out, quality=quality); return out
def cote_a_cote(out, k=0.6):
    """Illustration et rendu de face dans le meme cadre, cote a cote."""
    m = K.img(vue('face', K.R9 + '\\_cc.png', k))[..., :3]; r = K.img(K.REFS + '\\tete_face_illustration.png')[..., :3]
    h, w = m.shape[:2]; yy = (np.arange(h) / k).astype('i4').clip(0, 1311); xx = (np.arange(w) / k).astype('i4').clip(0, 1198)
    K.save(np.hstack([r[yy][:, xx], m]), out, quality=90); return out

def gros_plan(out, vues=('face', '34s', 'profil'), res=900, echelle=0.215):
    reglages(); K.only(*[n for n in NOMS if n in bpy.data.objects]); T = []
    for v in vues:
        p = K.R9 + '\\_g_%s.png' % v; K.render(p, K.cam('C9g_' + v, VUES9[v], (0, -0.055 if v != 'face' else 0, 1.648), echelle), (res, res), engine='BLENDER_EEVEE_NEXT'); T.append(K.img(p)[..., :3])
    K.save(np.hstack(T), out, quality=90); return out

def planche_finale(out, k=0.5, quality=88, cheveux='Cheveux12'):
    """Illustration en haut ; dessous : face, 3/4 sain, profil sain, profil consume AVEC cheveux ; derniere rangee : les memes SANS cheveux."""
    def rang(vues, noms): return np.hstack([K.img(vue(v, K.R9 + '\\_p_%s.png' % v, k, noms))[..., :3] for v in vues])
    V4 = ('face', '34s', 'profil', 'profil_c'); a = rang(V4, NOMS + (cheveux,)); b = rang(V4, NOMS); h = a.shape[0]
    r = K.img(K.REFS + '\\tete_face_illustration.png')[..., :3]; st = max(1, int(round(1 / k))); r = r[::st, ::st][:h]
    fond = np.zeros((h, a.shape[1], 3), 'f4') + np.array([0.118, 0.118, 0.137], 'f4'); x0 = (a.shape[1] - r.shape[1]) // 2
    fond[:r.shape[0], x0:x0 + r.shape[1]] = r; K.save(np.vstack([fond, a, b]), out, quality=quality); return out
def cote_a_cote_cheveux(out, k=0.6, cheveux='Cheveux12'):
    m = K.img(vue('face', K.R9 + '\\_cc.png', k, NOMS + (cheveux,)))[..., :3]; r = K.img(K.REFS + '\\tete_face_illustration.png')[..., :3]
    h, w = m.shape[:2]; yy = (np.arange(h) / k).astype('i4').clip(0, 1311); xx = (np.arange(w) / k).astype('i4').clip(0, 1198)
    K.save(np.hstack([r[yy][:, xx], m]), out, quality=90); return out

def rasante(out, noms=('H9_LO', 'OEIL9_L', 'OEIL9_R'), vues=('face', '34s', 'profil'), res=520, centre=(0, -0.05, 1.672), echelle=0.17):
    """Controle du relief reel : matiere grise mate (aucune texture), une seule lumiere rasante. Rangee 1 : lumiere du dessus ;
    rangee 2 : lumiere de cote. Sert a voir si l'arcade / la glabelle font une barre."""
    reglages(); K.only(*[n for n in noms if n in bpy.data.objects]); s = bpy.context.scene; vl = bpy.context.view_layer
    g = bpy.data.materials.get('M11_GRIS') or bpy.data.materials.new('M11_GRIS'); g.use_nodes = True
    b = next(n for n in g.node_tree.nodes if n.type == 'BSDF_PRINCIPLED'); b.inputs['Base Color'].default_value = (0.55, 0.55, 0.55, 1); b.inputs['Roughness'].default_value = 0.9; b.inputs['Specular IOR Level'].default_value = 0.05
    L = [o for o in bpy.data.objects if o.type == 'LIGHT']; etat = [(o, o.hide_render) for o in L]
    for o in L: o.hide_render = True
    d = bpy.data.lights.new('LU11_ras', 'SUN'); d.energy = 4.0; d.angle = math.radians(3); so = bpy.data.objects.new('LU11_ras', d); s.collection.objects.link(so)
    objs = [bpy.data.objects[n] for n in noms if n in bpy.data.objects]; mats = [list(o.data.materials) for o in objs]; rangs = []
    for o in objs: o.data.materials.clear(); o.data.materials.append(g)
    try:
        for nom, v in (('haut', Vector((0.0, -0.35, 1.0))), ('cote', Vector((-1.0, -0.30, 0.25)))):
            so.rotation_euler = (-v).to_track_quat('-Z', 'Y').to_euler(); T = []
            for vu in vues:
                p = K.R9 + '\\_r_%s_%s.png' % (nom, vu); c = centre if vu != 'face' else (0, 0, centre[2])
                K.render(p, K.cam('C11r_' + vu, VUES9[vu], c, echelle), (res, res), engine='BLENDER_EEVEE_NEXT'); T.append(K.img(p)[..., :3])
            rangs.append(np.hstack(T))
    finally:
        bpy.data.objects.remove(so)
        for o, ms in zip(objs, mats):
            o.data.materials.clear()
            for m in ms: o.data.materials.append(m)
        for o, h in etat: o.hide_render = h
    K.save(np.vstack(rangs), out, quality=88); return out
V11 = ('face', '34s', 'profil', 'profil_c', 'dos')
VUES9['34d'] = (-145, 8)
def _rang(vues, noms, k, pre='_q'): return [K.img(vue(v, K.R9 + '\\%s_%s.png' % (pre, v), k, noms))[..., :3] for v in vues]
def _illu(h, st):
    r = K.img(K.REFS + '\\tete_face_illustration.png')[..., :3]; return r[::st, ::st][:h]
def controle11(out, k=0.5, cheveux='Cheveux12', quality=86):
    """Planche de controle : illustration, face, 3/4, profil sain / profil consume, dos, dessus (avec cheveux)."""
    n = NOMS + (cheveux,); T = _rang(V11 + ('dessus',), n, k); h, w = T[0].shape[:2]; r = _illu(h, max(1, int(round(1 / k))))
    a = np.zeros((h, w, 3), 'f4') + np.array([0.118, 0.118, 0.137], 'f4'); a[:r.shape[0], :min(w, r.shape[1])] = r[:, :w]
    K.save(np.vstack([np.hstack([a, T[0], T[1], T[2]]), np.hstack([T[3], T[4], T[5], T[5] * 0 + 0.12])]), out, quality=quality); return out
def planche11(out, k=0.4, cheveux='Cheveux12', quality=88):
    """Planche de livraison v12 : illustration en haut ; dessous face, 3/4, profil sain, profil consume, dos."""
    T = _rang(V11, NOMS + (cheveux,), k, '_l'); bas = np.hstack(T); h = T[0].shape[0]; r = _illu(int(h / k * 0.5) if k < 0.5 else h, 2)
    fond = np.zeros((r.shape[0], bas.shape[1], 3), 'f4') + np.array([0.118, 0.118, 0.137], 'f4'); x0 = (bas.shape[1] - r.shape[1]) // 2
    fond[:, x0:x0 + r.shape[1]] = r; K.save(np.vstack([fond, bas]), out, quality=quality); return out
