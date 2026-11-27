"""Tete v14 : vues de controle et planches (cheveux v14, cou raccorde au buste v5)."""
import bpy, bmesh, math, numpy as np
import v14pc as K, v14_rendu as RE
TETE = ('T14', 'OEIL13_L', 'OEIL13_R', 'OREILLE13_R', 'OREILLE13_L')
VUES = {'face': (0, 0), '34': (-40, 5), '34c': (40, 5), 'profil': (-90, 0), 'profil_c': (90, 0), 'dos': (180, 0), 'dessus': (0, 89.9), '34dos': (-140, 8)}
SIX = ('face', '34', 'profil', 'profil_c', 'dos', 'dessus')
REFH = K.D9 + r'\refs\cheveux_4vues.png'
def noms(cheveux='Cheveux14', extra=()):
    n = [x if x in bpy.data.objects else x.replace('14', '13') for x in TETE] + ([cheveux] if cheveux else []) + list(extra); return [x for x in n if x in bpy.data.objects]
def normales(nom='Cheveux14'):
    o = bpy.data.objects[nom]; bm = bmesh.new(); bm.from_mesh(o.data); bmesh.ops.recalc_face_normals(bm, faces=bm.faces); bm.to_mesh(o.data); bm.free(); o.data.update()
def vues(vs=SIX, cheveux='Cheveux14', res=(400, 500), echelle=0.42, pre='_v', extra=(), cen=None, clay=False):
    RE.reglages(); T = []
    for v in vs:
        c = cen or ((0, 0.0, 1.668) if v != 'dessus' else (0, -0.02, 1.70)); p = K.R9 + '\\%s_%s.png' % (pre, v); K.only(*noms(cheveux, extra))
        K.render(p, K.cam('C14_' + v, VUES[v], c, echelle), res, engine='BLENDER_WORKBENCH' if clay else 'BLENDER_EEVEE_NEXT', clay=clay); T.append(K.img(p)[..., :3])
    return T
def redim(a, w):
    k = w / a.shape[1]; yy = (np.arange(int(a.shape[0] * k)) / k).astype('i4').clip(0, a.shape[0] - 1); xx = (np.arange(w) / k).astype('i4').clip(0, a.shape[1] - 1); return a[yy][:, xx]
def controle(out, cheveux='Cheveux14', res=(400, 500), clay=False, quality=85):
    """Reference cheveux en haut ; dessous les six vues (face, 3/4, profil sain, profil consume, dos, dessus)."""
    T = vues(cheveux=cheveux, res=res, clay=clay); m = np.hstack(T); r = redim(K.img(REFH)[..., :3], m.shape[1]); K.save(np.vstack([r, m]), out, quality=quality); return out
REF = K.D9 + r'\refs\tete_chauve_3vues.png'
def cou(out, res=(480, 480), quality=86):
    """Test d'assemblage tete v14 + corps v5 : argile puis rendu, de face, 3/4, profil sain, profil consume, dos."""
    RE.reglages(); L = []
    for clay in (True, False):
        T = []
        for v in ('face', '34', 'profil', 'profil_c', 'dos'):
            p = K.R9 + '\\_a_%s.png' % v; K.only(*(('ASSEMBLAGE14',) if clay else ('ASSEMBLAGE14', 'OREILLE13_L', 'OREILLE13_R', 'OEIL13_L', 'OEIL13_R', 'Cheveux14')))
            K.render(p, K.cam('C14a', VUES[v], (0, -0.02, 1.585), 0.44), res, engine='BLENDER_WORKBENCH' if clay else 'BLENDER_EEVEE_NEXT', clay=clay); T.append(K.img(p)[..., :3])
        L.append(np.hstack(T))
    K.save(np.vstack(L), out, quality=quality); return out
def livraison(out, quality=86):
    """Planche : reference cheveux en haut ; six vues du modele ; puis tete chauve de reference et assemblage sur le buste v5 (face, profil, dos)."""
    T = vues(res=(440, 540)); m = np.hstack(T); w = m.shape[1]; r = redim(K.img(REFH)[..., :3], w); A = []
    for v in ('face', 'profil', 'dos'):
        p = K.R9 + '\\_b_%s.png' % v; K.only('ASSEMBLAGE14', 'OREILLE13_L', 'OREILLE13_R', 'OEIL13_L', 'OEIL13_R', 'Cheveux14')
        K.render(p, K.cam('C14b', VUES[v], (0, -0.02, 1.60), 0.50), (440, 440), engine='BLENDER_EEVEE_NEXT'); A.append(K.img(p)[..., :3])
    a = np.hstack(A); c = redim(K.img(REF)[..., :3], w - a.shape[1]); h = min(a.shape[0], c.shape[0]); bas = np.hstack([c[:h], a[:h]])
    K.save(np.vstack([r, m, bas]), out, quality=quality); return out
