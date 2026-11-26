"""Comparaison modele / references dans le meme cadre orthographique.
La reference est reechantillonnee dans le cadre du rendu (face : echelle fixe ; profils : similitude ajustee sur les
reperes), ce qui donne pour chaque vue : reference | modele | fondu 50 %."""
import bpy, sys, json, numpy as np
from PIL import Image, ImageDraw
sys.path.insert(0, __file__.rsplit('/', 1)[0]); import v7lib as L, v7_calage as C, v7_reperes as R
IMG = {'face': L.REFS + '/tete_face_et_details.png', 'droit': L.REFS + '/tete_profil_droit_sain.png',
       'gauche': L.REFS + '/tete_profil_gauche_consume.png'}
CADRE = {'face': ((0, 0, 1.655), 0.24), 'droit': ((0, -0.065, 1.645), 0.27), 'gauche': ((0, -0.065, 1.645), 0.27)}

def transfos(o, lm):
    """Pour chaque vue : fonction (h, z) en cm du cadre -> pixel de la reference."""
    M = C.pos_reperes(o, lm); out = {}
    out['face'] = lambda h, z: (R.FACE_MID + h / C.S_FACE, C.PY_YEUX - (z - C.Z_YEUX) / C.S_FACE)
    for cote, ref, vue in (('D', R.PROFIL_D, 'droit'), ('G', R.PROFIL_G, 'gauche')):
        noms = [n for n in ref if n in M]
        A = np.array([C.profil_cm(ref[n], cote) for n in noms]); B = np.array([[-M[n][1], M[n][2]] for n in noms])
        g, _ = C.similitude(B, A, w=C.poids_profil(noms))      # modele -> reference
        sg = 1 if cote == 'D' else -1
        # h du cadre : pour 'droit' la camera est en -X, l'avant (-y) est a droite : h = -y = d ; pour 'gauche' h = y = -d
        out[vue] = (lambda h, z, g=g, sg=sg: (lambda p: (sg * p[0], -p[1]))(g([[h * sg, z]])[0]))
    return out

def ref_cadre(vue, tf, res):
    """Reference reechantillonnee dans le cadre orthographique de la vue (affine exacte par 3 points)."""
    (cx, cy, cz), sc = CADRE[vue]; sc *= 100; ch = {'face': cx, 'droit': -cy, 'gauche': cy}[vue] * 100; cz *= 100
    def uv2cm(u, v): return ch + (u / res - 0.5) * sc, cz - (v / res - 0.5) * sc
    P = [(0, 0), (res, 0), (0, res)]; Q = [tf(*uv2cm(u, v)) for u, v in P]
    a = (Q[1][0] - Q[0][0]) / res; b = (Q[2][0] - Q[0][0]) / res; c0 = Q[0][0]
    d = (Q[1][1] - Q[0][1]) / res; e = (Q[2][1] - Q[0][1]) / res; f0 = Q[0][1]
    im = Image.open(IMG[vue]).convert('RGB')
    if vue == 'face': im = im.crop((0, 0, 598, 572))
    return im.transform((res, res), Image.AFFINE, (a, b, c0, d, e, f0), Image.BICUBIC, fillcolor=(40, 40, 44))

def rendre_vues(noms, prefixe, res=512, engine='BLENDER_WORKBENCH', clay=True, samples=24, vues=('face', 'gauche', 'droit')):
    out = {}
    for v in vues:
        L.only(*noms); c, s = CADRE[v]; p = f'{prefixe}_{v}.png'
        L.render(p, L.cam_ortho('C_' + v, v, c, s), (res, res), engine=engine, clay=clay, samples=samples); out[v] = p
    return out

def planche(o, lm, noms, sortie, res=512, **kw):
    tf = transfos(o, lm); rv = rendre_vues(noms, sortie[:-4], res, **kw)
    W = Image.new('RGB', (res * 3, res * 3)); d = ImageDraw.Draw(W)
    for i, v in enumerate(('face', 'gauche', 'droit')):
        r = ref_cadre(v, tf[v], res); m = Image.open(rv[v]).convert('RGB')
        W.paste(r, (i * res, 0)); W.paste(m, (i * res, res)); W.paste(Image.blend(r, m, 0.5), (i * res, 2 * res))
    W.save(sortie, quality=88); return W
if __name__ == '__main__':
    bpy.ops.wm.open_mainfile(filepath=sys.argv[-2]); o = bpy.data.objects['T7']; lm = json.load(open(L.W7 + '/reperes.json'))
    if not any(m.type == 'SUBSURF' for m in o.modifiers):
        m = o.modifiers.new('s', 'SUBSURF'); m.levels = 2; m.render_levels = 2
        for p in o.data.polygons: p.use_smooth = True
    planche(o, lm, ['T7'], sys.argv[-1])
