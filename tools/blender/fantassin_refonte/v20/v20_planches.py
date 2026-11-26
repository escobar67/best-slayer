"""Fantassin v20 : rendus de comparaison avec la planche (même point de vue que le dessin de chaque pièce, orthographique) :
couleur (Cycles) + silhouette (alpha), puis, dans le cloud, `v20_comparer.py` (IoU + superposition) et `v20_planches_pil.py`.
    import v20_planches as PL ; PL.tout()      # écrit r20\\cmp_<piece>_{col,sil}.png
Vues : gilet / jupe / pantalon / bottes = face ; cape = DOS (le décalque est posé vu de dos) ; épaulière = vue de la planche
(élévation 35°) ; épée = perpendiculaire au plat, pointe à gauche ; lames = de dos, manches remis à l'angle de la planche le temps
du rendu (la croix est volontairement redressée sur le personnage) ; brassard / bandage = de face, avant-bras vertical.
"""
import bpy, math, numpy as np
from mathutils import Vector, Matrix
import v20pc as K, v18_planche as PL18, v20_pieces as PI, v20_rendu as RD

def cam_axes(nom, centre, regard, haut, echelle):
    """Caméra orthographique : regard = direction de visée, haut = vertical de l'image."""
    c = bpy.data.objects.get(nom) or bpy.data.objects.new(nom, bpy.data.cameras.new(nom))
    if c.name not in bpy.context.scene.collection.objects: bpy.context.scene.collection.objects.link(c)
    z = -np.asarray(regard, 'f8'); z /= np.linalg.norm(z); y = np.asarray(haut, 'f8'); y = y - z * (y @ z); y /= np.linalg.norm(y); x = np.cross(y, z)
    R = Matrix(((x[0], y[0], z[0]), (x[1], y[1], z[1]), (x[2], y[2], z[2]))); c.matrix_world = Matrix.Translation(Vector(np.asarray(centre) + z * 3.0)) @ R.to_4x4()
    c.data.type = 'ORTHO'; c.data.ortho_scale = echelle; c.data.clip_start = 0.01; c.data.clip_end = 10; return c
def paire(noms, nom, cam, res):
    PL18.reglages(48); K.only(*noms); s = bpy.context.scene
    pc = K.R + '\\cmp_%s_col.png' % nom; K.render(pc, cam, res, engine='CYCLES')
    ps = K.R + '\\cmp_%s_sil.png' % nom; K.render(ps, cam, res, engine='BLENDER_WORKBENCH', clay=True, transparent=True); return pc, ps
def hp(piece): return [n for n in PI.ETAT['hp'].get(piece, []) if bpy.data.objects.get(n)]
def tout():
    out = {}
    out['gilet'] = paire(RD.gilet_hp(), 'gilet', cam_axes('C20_cmp', (0, -0.02, 1.155), (0, 1, 0), (0, 0, 1), 0.78), (700, 900))
    import v19_epauliere as EP
    out['epauliere'] = paire(RD.epauliere_hp(), 'epauliere', cam_axes('C20_cmp', (0.20, -0.02, 1.37), EP.W_, EP.U_, 0.50), (800, 760))
    out['jupe'] = paire(hp('jupe'), 'jupe', cam_axes('C20_cmp', (0, -0.02, 0.78), (0, 1, 0), (0, 0, 1), 0.75), (500, 900))
    out['pantalon'] = paire(hp('pantalon'), 'pantalon', cam_axes('C20_cmp', (0, -0.02, 0.67), (0, 1, 0), (0, 0, 1), 0.80), (500, 900))
    for c, nom in ((-1, 'botte_g'), (1, 'botte_d')):          # planche : botte de gauche de l'image = pied DROIT du personnage
        cc = 'D' if c < 0 else 'G'; noms = [n for n in hp('bottes') if ('_%s_' % cc) in n or n.endswith('_%s_HP' % cc)]
        out[nom] = paire(noms, nom, cam_axes('C20_cmp', (0.20 * c, -0.03, 0.21), (0, 1, 0), (0, 0, 1), 0.46), (500, 800))
    out['cape'] = paire(hp('cape'), 'cape', cam_axes('C20_cmp', (0.045, 0.1, 1.0), (0, -1, 0), (0, 0, 1), 1.10), (600, 1000))
    t = PI.ETAT['avbras-1']; ax = t.C[-1] - t.C[0]; ax /= np.linalg.norm(ax); c = (t.C[0] + t.C[-1]) / 2
    out['brassard'] = paire(hp('brassard'), 'brassard', cam_axes('C20_cmp', c, (0, 1, 0), -ax, 0.30), (400, 700))
    t = PI.ETAT['avbras1']; ax = t.C[-1] - t.C[0]; ax /= np.linalg.norm(ax); c = t.C[0] + ax * 0.22
    out['bandage'] = paire(hp('bandage'), 'bandage', cam_axes('C20_cmp', c, (0, 1, 0), -ax, 0.20), (400, 700))
    G, D, W, N = PI._epee_repere(); cen = G + D * 0.40
    out['epee'] = paire(hp('epee'), 'epee', cam_axes('C20_cmp', cen, N, W, 1.02), (1200, 260))
    out['lames'] = lames_planche()
    return out
def lames_planche():
    """Rendu des lames avec les manches remis à l'angle de la planche (rotation autour du centre, le temps du rendu)."""
    L = PI.LAMES; C3, Xi, Yi, Nn = PI._lames_repere(); A = PI.K.TRACE20['armes']['lames']; cx, cy = L['centre']; mats = {}
    def manche_obj(n):
        if 'MANCHE_1' in n or 'BAGUE_1' in n: return 1
        if 'MANCHE_2' in n or 'BAGUE_2' in n: return 2
        if 'LAME_' in n:
            i = int(n.split('_')[2]); Cb = np.asarray(A['lames'][i]).mean(0); return 1 if (Cb[0] - cx) * (Cb[1] - cy) > 0 else 2
        return 0
    noms = hp('lames')
    for n in noms:
        m = manche_obj(n)
        if not m: continue
        a_pl = math.atan2(148, -314) if m == 1 else math.atan2(148, 314); a_new = math.radians(90 + L['incl']) if m == 1 else math.radians(90 - L['incl'])
        r = -(a_new - a_pl); o = bpy.data.objects[n]; mats[n] = o.matrix_world.copy()
        # rotation dans le plan de la croix : axe = normale (Nn), sens : X image = Xi (-x monde)
        R = Matrix.Translation(Vector(C3)) @ Matrix.Rotation(r, 4, Vector(Nn)) @ Matrix.Translation(Vector(-C3)); o.matrix_world = R @ o.matrix_world
    try: res = paire(noms, 'lames', cam_axes('C20_cmp', C3, (0, -1, 0), (0, 0, 1), 0.95), (1000, 520))
    finally:
        for n, M in mats.items(): bpy.data.objects[n].matrix_world = M
    return res

FINAUX = ('Fantassin20', 'Gilet20', 'Epauliere20', 'Equipement20', 'Vetements20', 'Cape20', 'Epee20', 'Lames20', 'Cheveux17',
          'OEIL15_L', 'OEIL15_R', 'OREILLE15_L', 'OREILLE15_R')
def camera_jeu(nom, azimut, distance=3.9, pivot=1.6, tangage=-10.0, fov=80.0):
    """Caméra de jeu (hero_controller.json > camera, FOV joueur 80°) tournée autour du héros : azimut 0 = face, 180 = dos."""
    c = bpy.data.objects.get(nom) or bpy.data.objects.new(nom, bpy.data.cameras.new(nom))
    if c.name not in bpy.context.scene.collection.objects: bpy.context.scene.collection.objects.link(c)
    a, t = math.radians(azimut), math.radians(tangage); d = Vector((math.sin(a) * math.cos(t), -math.cos(a) * math.cos(t), -math.sin(t)))
    P = Vector((0, 0, pivot)); c.location = P + d * distance; c.rotation_euler = (P - c.location).to_track_quat('-Z', 'Y').to_euler()
    c.data.type = 'PERSP'; c.data.sensor_fit = 'VERTICAL'; c.data.angle_y = math.radians(fov); c.data.clip_start = 0.05; return c
def corps_jeu():
    PL18.reglages(64); K.only(*FINAUX); out = []
    for v, az in (('face', 0), ('34', 35), ('profil', 90), ('dos', 180)):
        p = K.R + '\\jeu_%s.png' % v; K.render(p, camera_jeu('C20_jeu', az), (1500, 2000), engine='CYCLES'); out.append(p)
    return out
def corps_hp():
    PL18.reglages(48); noms = RD.gilet_hp() + RD.epauliere_hp() + [n for v in PI.ETAT['hp'].values() for n in v] + ['HBM18', 'T16', 'OEIL15_L', 'OEIL15_R', 'OREILLE15_L', 'OREILLE15_R', 'Cheveux17']
    K.only(*noms); out = []
    for v in ('face', 'profil', 'dos'):
        p = K.R + '\\hp_%s.png' % v; K.render(p, K.cam('C20_hp', v, (0, 0, 0.87), 1.9), (600, 1100), engine='CYCLES'); out.append(p)
    return out
