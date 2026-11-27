"""Tete v11 : oreilles refaites. Le pavillon du Human Base Mesh (159 sommets, anguleux, lobe tronque) est retire du bas-poly ;
chaque oreille est un relief dessine en coordonnees polaires autour de la conque : anneaux = conque, anthelix / tragus, gouttiere,
crete de l'helix, bord, jupe. Hauteurs (cm au-dessus du crane) ecrites a la main par anneau et par angle ; la texture est peinte
avec la MEME fonction (ombres des creux, lumiere des cretes) : dessin net, plaque a la tete. 242 triangles par oreille."""
import bpy, bmesh, math, numpy as np
from mathutils import Vector
from mathutils.bvhtree import BVHTree
import v11pc as K
CENTRE = (-2.55, 164.75)          # y, z du centre du pavillon (cm)
DEMI = (1.70, 2.75)               # demi-largeur (profondeur) et demi-hauteur : 3,4 x 5,5 cm
INCL = math.radians(12)           # haut du pavillon penche vers l'arriere
C0 = (-0.20, -0.04)               # conque, en coordonnees normalisees (a = vers l'arriere, b = vers le haut)
ANNEAUX = (0.0, 0.30, 0.50, 0.68, 0.88, 1.0)
NS = 22
# contour dessine a la main (a, b) : haut large et rond, bord arriere oblique, lobe etroit en bas et en avant, bord avant droit
BORD = [(-0.62, 0.02), (-0.60, 0.52), (-0.44, 0.86), (-0.10, 0.99), (0.32, 0.99), (0.70, 0.86), (0.95, 0.50),   # v11 : haut plus large et plus rond
        (0.95, 0.00), (0.74, -0.38), (0.44, -0.66),
        (0.26, -0.84), (0.04, -0.98), (-0.26, -1.00), (-0.50, -0.84), (-0.60, -0.52), (-0.62, -0.25)]
def sm(a, b, x): t = np.clip((x - a) / (b - a), 0, 1); return t * t * (3 - 2 * t)
_C = {}
def _rayon():
    if 'r' not in _C:
        P = np.array(BORD) - np.array(C0); t = np.arctan2(P[:, 1], P[:, 0]) % (2 * math.pi); r = np.hypot(P[:, 0], P[:, 1]); o = np.argsort(t); t, r = t[o], r[o]
        g = np.arange(720) / 720 * 2 * math.pi; rr = np.interp(g, np.concatenate([t - 2 * math.pi, t, t + 2 * math.pi]), np.concatenate([r, r, r]))
        k = np.ones(41) / 41; _C['r'] = np.convolve(np.concatenate([rr[-40:], rr, rr[:40]]), k, 'same')[40:-40]
    return _C['r']
def contour(th):
    """Bord du pavillon (a, b) normalise, a l'angle th autour de la conque."""
    th = np.asarray(th, 'f8') % (2 * math.pi); R = _rayon(); i = th / (2 * math.pi) * 720; i0 = np.floor(i).astype(int) % 720; f = i - np.floor(i)
    r = R[i0] * (1 - f) + R[(i0 + 1) % 720] * f; return C0[0] + r * np.cos(th), C0[1] + r * np.sin(th)
def pic(th, c, l):
    d = np.angle(np.exp(1j * (th - math.radians(c)))); return np.exp(-(d / math.radians(l)) ** 2)
def hauteur(f, th):
    """Hauteur (cm) au-dessus du crane au point (fraction d'anneau f, angle th). th = 0 arriere, 90 haut, 180 avant, 270 bas."""
    f = np.asarray(f, 'f8'); th = np.asarray(th, 'f8'); ca, cb = contour(th); a = C0[0] + f * (ca - C0[0]); b = C0[1] + f * (cb - C0[1])
    L = (0.25 + 0.95 * sm(-0.8, 0.9, a)) * (1 - 0.40 * sm(-0.40, -1.0, b))          # decollement : nul devant, 1,2 cm derriere, lobe plaque
    lobe = pic(th, 275, 30); avant = pic(th, 182, 26); crus = pic(th, 140, 14); antitr = pic(th, 300, 13); fosse = pic(th, 95, 20); notch = pic(th, 238, 12)
    helix = np.clip(1 - lobe - avant, 0, 1)
    h0 = 0.00 + 0 * th                                                               # fond de la conque
    h1 = 0.04 + 0.08 * helix * sm(0.0, 1.0, a + 0.3) + 0.25 * crus                   # paroi de la conque ; racine de l'helix
    h2 = L * (1.00 - 0.30 * fosse) * helix + 0.55 * L * lobe + 0.62 * avant + 0.18 * antitr - 0.35 * notch * L - 0.30 * crus * L   # anthelix, tragus
    h3 = L * 0.30 * helix + 0.80 * L * lobe + 0.22 * avant + 0.35 * crus * L        # gouttiere (scapha)
    h4 = (L + 0.22) * helix + 0.90 * L * lobe + 0.10 * avant                        # crete de l'helix
    h5 = L * 0.55 * helix + 0.50 * L * lobe + 0.03 * avant                          # bord roule
    H = np.stack(np.broadcast_arrays(h0, h1, h2, h3, h4, h5), -1); R = np.array(ANNEAUX)
    i = np.clip(np.searchsorted(R, f, side='right') - 1, 0, len(R) - 2); t = np.clip((f - R[i]) / (R[i + 1] - R[i]), 0, 1); t = t * t * (3 - 2 * t) * 0.6 + t * 0.4
    return np.take_along_axis(H, i[..., None], -1)[..., 0] * (1 - t) + np.take_along_axis(H, (i + 1)[..., None], -1)[..., 0] * t, L
def plan(f, th):
    """(y, z) cm du point (f, th)."""
    ca, cb = contour(th); a = (C0[0] + f * (ca - C0[0])) * DEMI[0]; b = (C0[1] + f * (cb - C0[1])) * DEMI[1]
    return CENTRE[0] + a * math.cos(INCL) + b * math.sin(INCL), CENTRE[1] - a * math.sin(INCL) + b * math.cos(INCL)
def reboucher(bm):
    """Rebouche les deux trous laisses par le pavillon d'origine (appele par v11_lo.lo avant la triangulation)."""
    for sg in (1, -1):
        e = [x for x in bm.edges if x.is_boundary and all(sg * v.co.x > 0.045 and 1.60 < v.co.z < 1.72 and -0.07 < v.co.y < 0.03 for v in x.verts)]
        if e: bmesh.ops.holes_fill(bm, edges=e, sides=0)
    return bm
def construire(tete='H9_LO'):
    o = bpy.data.objects[tete]; bvh = BVHTree.FromObject(o, bpy.context.evaluated_depsgraph_get()); out = {}
    th = np.arange(NS) / NS * 2 * math.pi
    for nom, sg in (('OREILLE10_R', -1), ('OREILLE10_L', 1)):
        if nom in bpy.data.objects: bpy.data.objects.remove(bpy.data.objects[nom])
        def crane(y, z):
            h = bvh.ray_cast(Vector((sg * 0.25, y / 100, z / 100)), Vector((-sg, 0, 0)), 0.3); return abs(h[0].x) * 100 if h[0] is not None else 6.5
        bm = bmesh.new(); uvl = bm.loops.layers.uv.new('UVMap'); V = {}; UV = {}
        y, z = plan(0.0, 0.0); x0 = crane(y, z); V[(0, 0)] = bm.verts.new((sg * (x0 + float(hauteur(0.0, 0.0)[0])) / 100, y / 100, z / 100))
        for r, f in enumerate(ANNEAUX[1:], 1):
            for k in range(NS):
                y, z = plan(f, th[k]); h = float(hauteur(f, th[k])[0]); V[(r, k)] = bm.verts.new((sg * (crane(y, z) + h) / 100, y / 100, z / 100))
        rj = len(ANNEAUX)
        for k in range(NS):                                                          # jupe : rentre dans la tete, un peu en retrait du bord
            y, z = plan(0.90, th[k]); V[(rj, k)] = bm.verts.new((sg * (crane(y, z) - 0.35) / 100, y / 100, z / 100))
        def uv(r, k): return ((k % (NS + 1)) / NS, 0.03 + 0.80 * (ANNEAUX[r] if r < rj else 1.15))
        def face(vs, uvs):
            if sg > 0: vs = vs[::-1]; uvs = uvs[::-1]
            try: fc = bm.faces.new(vs)
            except ValueError: return
            fc.smooth = True
            for l, u in zip(fc.loops, uvs): l[uvl].uv = u
        for k in range(NS):
            k1 = (k + 1) % NS
            face([V[(0, 0)], V[(1, k1)], V[(1, k)]], [((k + 0.5) / NS, 0.03), uv(1, k + 1), uv(1, k)])
            for r in range(1, rj):
                face([V[(r, k)], V[(r, k1)], V[(r + 1, k1)], V[(r + 1, k)]], [uv(r, k), uv(r, k + 1), uv(r + 1, k + 1), uv(r + 1, k)])
        bmesh.ops.triangulate(bm, faces=bm.faces[:]); me = bpy.data.meshes.new(nom); bm.to_mesh(me); bm.free()
        ob = bpy.data.objects.new(nom, me); bpy.context.scene.collection.objects.link(ob); out[nom] = len(me.polygons)
    return out
def peindre(nom, peau, ombre, T=(512, 256), consume=False):
    """Texture polaire (u = angle, v = anneau) peinte avec la fonction du relief : conque et conduit sombres, gouttiere ombree avec un
    trait net sous la crete de l'helix, cretes (helix, anthelix, tragus) eclairees, lobe plein. Aucune photo, aucun flou."""
    W, Hh = T; v, u = np.mgrid[0:Hh, 0:W].astype('f8'); th = (u + 0.5) / W * 2 * math.pi; f = np.clip(((1 - (v + 0.5) / Hh) - 0.03) / 0.80, 0, 1.2); fc = np.minimum(f, 1.0)
    h, L = hauteur(fc, th); e = 0.012; hf = (hauteur(np.minimum(fc + e, 1.0), th)[0] - hauteur(np.maximum(fc - e, 0), th)[0]) / (2 * e)
    rel = np.clip(h / np.maximum(L + 0.22, 0.25), 0, 1.2); lobe = pic(th, 275, 30); avant = pic(th, 182, 26); helix = np.clip(1 - lobe - avant, 0, 1)
    ton = 0.36 + 0.66 * sm(0.05, 0.90, rel)                                          # creux sombres, cretes claires
    ton *= 1 - 0.42 * sm(0.4, 2.2, hf) * (f > 0.58) * (f < 0.90) * helix             # ombre portee nette sous la crete de l'helix
    ton *= 1 - 0.45 * sm(0.36, 0.10, f)                                              # conque
    ton *= 1 - 0.55 * np.exp(-((f - 0.16) / 0.10) ** 2) * pic(th, 185, 40)           # conduit, sous le tragus
    ton += 0.16 * np.exp(-((f - 0.885) / 0.035) ** 2) * helix                        # lumiere sur la crete de l'helix
    ton += 0.12 * np.exp(-((f - 0.50) / 0.04) ** 2) * (helix * (1 - 0.6 * pic(th, 95, 20)) + avant)   # crete de l'anthelix, tragus
    ton *= 1 - 0.40 * sm(1.0, 1.12, f)                                               # jupe (arriere du pavillon)
    peau = np.array(peau, 'f4'); ombre = np.array(ombre, 'f4'); t = np.clip(ton, 0, 1.12)[..., None]
    col = ombre * (1 - np.minimum(t, 1)) + peau * t
    if not consume: col = col * (1 + np.array([0.12, -0.03, -0.05], 'f4') * (sm(0.75, 0.25, rel) * sm(0.2, 0.5, f) + 0.5 * lobe * sm(0.6, 0.9, f))[..., None])   # sang sous la peau fine
    p = K.T9D + '\\chr_fantassin_v11_%s.png' % nom.lower(); K.save(np.clip(col, 0, 1), p); return p
