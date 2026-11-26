"""Tete v10 : cheveux. 45 meches DESSINEES A LA MAIN (table MECHES : points de passage en cm, largeur, variante), d'apres
l'illustration : raie a droite du sommet (cote consume), grandes meches larges couchees sur la masse puis decollees, effilees, pointe
redressee en crochet ; frange en travers du front qui encadre l'oeil sain sans le couvrir ; gros volume au sommet ; cotes degages
autour des oreilles ; nuque courte. Chaque meche est un VOLUME large (section en lentille : deux bords, une crete, un dessous) pose
en tuiles sur une calotte (la masse de la chevelure) : ni cartes plates ni plumes (v8), ni tentacules (premier essai v10).
Repere : cm, Z haut, visage vers -Y, cote consume = +X. Budget : <= 3 500 triangles."""
import bpy, bmesh, math, numpy as np
from mathutils import Vector
from mathutils.bvhtree import BVHTree
import v10pc as K
NOM = 'Cheveux10'
ECH = np.array([0.91, 0.95, 1.00])      # reduction finale de toute la chevelure autour du centre de la calotte
CENTRE = np.array([0.0, -2.0, 171.5]); RAYONS = np.array([10.3, 12.6, 10.0])   # calotte = masse de la chevelure (ellipsoide)
# bord bas de la calotte : (azimut en degres depuis l'avant, z cm) ; sous ce bord la calotte rentre jusqu'au crane
LIGNE = [(0, 174.0), (30, 173.8), (55, 172.0), (75, 169.6), (90, 168.4), (108, 165.6), (128, 162.6), (150, 161.2), (180, 161.0)]
def c(x, y, l=0.6):
    """Point pose sur la calotte a la verticale de (x, y), decolle de l cm le long de la normale."""
    q = np.array([x / RAYONS[0], (y - CENTRE[1]) / RAYONS[1]]); r2 = float(q @ q); z = math.sqrt(max(1 - r2, 0.02))
    p = CENTRE + RAYONS * np.array([q[0], q[1], z]); n = np.array([q[0] / RAYONS[0], q[1] / RAYONS[1], z / RAYONS[2]]); n /= np.linalg.norm(n)
    return tuple((p + n * l).round(2))
# (nom, points de passage (x, y, z), largeur maximale, variante de texture, segments). Ordre = ordre des couches (dessous d'abord).
MECHES = [
 # ---- nuque courte (sous le bord de la calotte)
 ('N4', [(0.0, 9.5, 166.0), (0.6, 10.4, 162.6), (-0.2, 9.9, 160.0), (-0.6, 10.2, 158.6), (-0.4, 11.2, 158.0)], 4.0, 1, 7),
 ('N5', [(-3.6, 9.0, 165.6), (-4.4, 9.9, 162.4), (-3.8, 9.5, 159.8), (-4.6, 9.8, 158.6), (-5.6, 10.6, 158.6)], 4.0, 2, 7),
 ('N6', [(3.6, 9.0, 165.4), (3.8, 10.0, 161.8), (4.6, 9.5, 159.0), (4.4, 9.8, 157.6), (5.2, 10.7, 157.2)], 4.0, 3, 7),
 ('N7', [(-6.6, 6.4, 165.2), (-7.7, 7.4, 162.0), (-7.2, 7.4, 159.6), (-7.9, 7.9, 158.4), (-8.9, 8.5, 158.6)], 3.8, 0, 7),
 ('N8', [(6.6, 6.6, 165.0), (7.4, 7.8, 161.4), (7.6, 7.4, 158.8), (7.6, 8.0, 157.2), (8.4, 8.7, 156.8)], 3.8, 1, 7),
 ('G5', [(-7.6, 3.4, 166.6), (-8.9, 4.4, 163.2), (-8.8, 5.2, 160.6), (-9.2, 5.8, 159.2), (-10.2, 6.2, 159.5)], 3.8, 3, 7),
 ('D5', [(7.6, 3.6, 166.4), (8.8, 4.6, 162.8), (8.7, 5.4, 160.0), (9.0, 6.0, 158.6), (9.9, 6.4, 158.8)], 3.8, 2, 7),
 # ---- arriere et cotes : panneaux qui descendent sur la calotte et se decollent en bas
 ('N1', [(0.4, 9.5, 175.4), (1.6, 12.2, 171.6), (0.2, 12.6, 168.0), (-1.2, 12.2, 165.4), (-1.6, 12.8, 164.2), (-1.2, 13.8, 164.0)], 5.8, 0, 9),
 ('N2', [(-4.6, 9.0, 174.8), (-6.6, 11.0, 171.0), (-5.6, 11.8, 167.6), (-6.8, 11.4, 165.4), (-7.8, 11.8, 164.6), (-8.6, 12.6, 165.4)], 5.6, 1, 9),
 ('N3', [(4.6, 9.0, 174.6), (5.2, 11.4, 170.4), (6.6, 11.4, 166.6), (5.8, 11.4, 163.6), (6.4, 12.0, 162.4), (7.4, 12.8, 162.6)], 5.6, 2, 9),
 ('G4', [(-7.6, 6.4, 174.2), (-9.8, 8.2, 170.8), (-9.2, 10.2, 167.2), (-9.8, 10.8, 164.6), (-10.6, 11.4, 163.8), (-11.6, 11.8, 164.8)], 5.4, 3, 9),
 ('D4', [(7.6, 6.6, 174.0), (9.0, 9.0, 170.4), (9.9, 10.0, 166.4), (9.0, 11.2, 163.6), (9.6, 12.0, 162.6), (10.6, 12.6, 163.4)], 5.4, 0, 9),
 ('G3', [(-9.0, 1.0, 174.6), (-10.8, 3.0, 171.0), (-11.0, 5.0, 167.4), (-10.6, 6.4, 164.8), (-11.2, 7.2, 163.6), (-12.2, 7.8, 164.3)], 4.8, 2, 9),
 ('D3', [(9.0, 1.2, 174.4), (10.7, 3.2, 170.6), (10.8, 5.2, 166.6), (10.4, 6.6, 164.0), (10.9, 7.4, 162.8), (11.8, 8.0, 163.4)], 4.8, 1, 9),
 ('G2', [(-8.6, -5.0, 176.2), (-11.0, -4.5, 173.2), (-11.8, -2.5, 170.8), (-12.4, -0.8, 169.8), (-13.4, 0.2, 170.7)], 4.8, 0, 8),
 ('D2', [(8.6, -4.8, 176.0), (10.9, -4.2, 172.8), (11.6, -2.2, 170.4), (12.1, -0.6, 169.3), (13.0, 0.4, 170.1)], 4.8, 3, 8),
 ('G1', [(-6.6, -10.0, 177.2), (-9.6, -10.2, 174.2), (-10.4, -9.4, 171.4), (-10.2, -8.2, 169.4), (-11.0, -7.6, 168.9)], 4.4, 1, 8),
 ('G0', [(-7.2, -6.8, 171.0), (-7.9, -6.6, 169.0), (-7.9, -6.2, 167.2), (-7.5, -5.9, 165.6)], 2.4, 2, 5),
 ('D0', [(7.2, -6.6, 171.0), (7.9, -6.4, 169.0), (7.9, -6.0, 167.4), (7.5, -5.7, 166.0)], 2.4, 0, 5),
 ('D1', [(6.8, -9.8, 177.0), (9.6, -10.0, 174.0), (10.3, -9.2, 171.4), (10.1, -8.0, 169.6), (10.8, -7.4, 169.2)], 4.4, 2, 8),
 # ---- dessus, cote sain : grandes meches parties de la raie (x = +2), couchees sur la masse, decollees au bord, crochet vers le haut
 ('A5', [c(1.0, 2.0), c(-3.0, 3.2), c(-7.0, 5.2), (-10.0, 6.6, 173.4), (-11.4, 7.6, 170.8), (-12.0, 8.0, 170.0), (-12.9, 8.4, 170.9)], 6.2, 3, 10),
 ('A4', [c(1.8, -1.0), c(-2.5, -1.0), c(-7.0, 0.5), (-10.8, 1.5, 173.4), (-12.5, 2.0, 170.4), (-13.2, 2.2, 169.5), (-14.2, 2.3, 170.4)], 6.4, 2, 10),
 ('A3', [c(2.2, -4.5), c(-2.0, -5.0), c(-6.5, -4.0), (-10.8, -3.0, 174.4), (-13.0, -2.5, 171.9), (-14.0, -2.3, 171.5), (-15.0, -2.1, 172.8)], 6.4, 1, 10),
 ('A2', [c(2.2, -8.0), c(-2.0, -9.0), c(-6.5, -8.0), (-10.6, -6.6, 175.0), (-13.0, -6.0, 173.4), (-14.3, -5.8, 173.6), (-15.1, -5.6, 175.2)], 6.2, 0, 10),
 ('A1', [c(1.8, -11.0), c(-2.0, -12.6), c(-6.0, -11.8), (-9.6, -10.6, 176.6), (-11.6, -9.6, 175.9), (-12.5, -9.3, 176.2), (-13.1, -9.1, 177.8)], 5.6, 2, 10),
 # ---- dessus, cote consume
 ('B5', [c(1.5, 2.5), c(5.5, 4.6), (9.4, 6.9, 173.6), (10.8, 7.9, 171.0), (11.4, 8.3, 170.2), (12.2, 8.7, 171.0)], 6.0, 0, 9),
 ('B4', [c(2.2, -0.5), c(6.5, 0.8), (10.6, 2.0, 173.9), (12.2, 2.6, 170.9), (12.8, 2.8, 170.2), (13.6, 2.9, 171.0)], 6.2, 1, 9),
 ('B3', [c(2.6, -4.0), c(6.5, -3.5), (10.6, -2.5, 174.9), (12.6, -2.0, 172.4), (13.4, -1.8, 172.0), (14.2, -1.6, 173.2)], 6.2, 3, 9),
 ('B2', [c(2.6, -7.5), c(6.0, -7.6), (10.0, -6.6, 175.9), (12.2, -6.0, 173.9), (13.2, -5.8, 173.8), (14.0, -5.6, 175.2)], 6.0, 2, 9),
 ('B1', [c(2.2, -11.0), c(5.5, -11.6), (8.7, -10.6, 177.0), (10.8, -9.6, 176.0), (11.6, -9.3, 176.1), (12.3, -9.1, 177.5)], 5.4, 0, 9),
 # ---- couronne : vers l'arriere
 ('C2', [c(-1.0, 3.5), c(-4.2, 6.6), (-5.4, 10.2, 175.4), (-7.4, 11.4, 172.4), (-8.0, 11.9, 171.6), (-8.8, 12.6, 172.6)], 6.0, 1, 9),
 ('C3', [c(2.0, 3.5), c(3.6, 7.2), (6.4, 9.6, 175.4), (7.0, 11.6, 172.2), (7.6, 12.2, 171.2), (8.4, 12.9, 172.0)], 6.0, 3, 9),
 ('C1', [c(0.5, 3.0), c(0.8, 7.0), (-0.6, 10.8, 176.4), (0.4, 12.6, 173.4), (0.8, 13.2, 172.4), (0.6, 14.2, 173.2)], 6.2, 2, 9),
 # ---- frange : F1 descend sur l'arete du nez, F2 tombe a l'exterieur de l'oeil sain, F3 s'arrete au-dessus du sourcil : l'oeil reste visible
 ('F5', [c(4.0, -9.0, 0.9), (7.6, -12.2, 175.4), (8.8, -11.2, 172.2), (8.6, -10.8, 169.6), (9.3, -11.1, 168.8)], 4.0, 1, 8),
 ('F4', [c(2.4, -10.5, 0.9), (4.6, -14.8, 176.0), (6.4, -14.0, 173.6), (7.2, -12.8, 171.4), (6.8, -13.2, 170.5)], 3.8, 3, 8),
 ('F2', [c(1.2, -9.5, 1.0), c(-2.5, -12.8, 1.0), (-5.8, -14.6, 174.6), (-7.3, -13.2, 170.6), (-7.0, -12.5, 167.2), (-6.3, -12.8, 165.8)], 4.2, 1, 10),
 ('F7', [c(0.6, -10.0, 1.0), c(-3.5, -12.2, 1.0), (-5.0, -15.2, 174.6), (-5.4, -14.6, 172.2), (-4.9, -14.9, 171.3)], 3.4, 3, 8),
 ('F6', [c(-3.0, -10.5, 0.9), (-6.6, -13.6, 175.6), (-8.6, -12.4, 172.8), (-9.0, -11.6, 170.6), (-9.8, -11.8, 170.0)], 3.6, 0, 8),
 ('F3', [c(1.6, -10.5, 1.1), (-1.4, -15.4, 176.2), (-3.2, -15.8, 173.4), (-3.8, -15.4, 171.4), (-3.2, -15.7, 170.6)], 3.4, 2, 8),
 ('F1', [c(1.8, -10.0, 1.2), c(1.0, -13.4, 1.2), (-0.4, -15.9, 173.8), (-1.1, -15.7, 170.2), (-1.3, -15.3, 167.2), (-0.7, -15.6, 166.0)], 3.6, 0, 10),
 # ---- epis du sommet (volume) : decolles, pointes dressees
 ('S5', [c(2.0, -9.5, 0.8), c(0.0, -11.5, 2.0), c(-2.5, -12.3, 2.6), c(-4.0, -12.2, 2.6), c(-5.2, -12.0, 4.6)], 4.4, 3, 8),
 ('S1', [c(1.5, -6.0, 0.8), c(-1.5, -6.5, 1.9), c(-4.5, -6.0, 2.8), c(-6.5, -5.6, 2.8), c(-7.9, -5.4, 5.0)], 4.8, 1, 8),
 ('S3', [c(2.5, -5.0, 0.8), c(4.5, -5.5, 1.8), c(6.5, -5.0, 2.4), c(7.4, -4.8, 2.5), c(8.3, -4.7, 4.8)], 4.4, 0, 8),
 ('S2', [c(1.5, -2.0, 0.8), c(-1.0, -2.5, 2.0), c(-3.5, -2.5, 3.0), c(-5.0, -2.4, 3.1), c(-6.1, -2.3, 3.6)], 4.8, 2, 8),
 ('S4', [c(1.0, 1.0, 0.8), c(0.0, 3.5, 2.0), c(-1.0, 6.0, 2.8), c(-1.4, 7.2, 2.9), c(-1.8, 8.3, 5.2)], 4.6, 3, 8),
]
COTES = ('G1', 'G2', 'G3', 'G4', 'G5', 'D1', 'D2', 'D3', 'D4', 'D5')
def balayer(nom, pts):
    """Meches des cotes : balayees vers l'arriere et raccourcies (elles ne pendent pas a la verticale comme des tresses)."""
    if nom not in COTES: return pts
    P = np.array(pts, 'f8'); z0 = P[0, 2]; d = np.maximum(z0 - P[:, 2], 0); P[:, 1] += 0.55 * d; P[:, 2] = z0 - 0.72 * (z0 - P[:, 2]); return [tuple(p) for p in P]
LARGES = {'N4': 5.2, 'N5': 5.2, 'N6': 5.2, 'N7': 5.0, 'N8': 5.0, 'G5': 4.6, 'D5': 4.6}     # nuque : masse continue, pas des doigts
def sm(a, b, x): t = np.clip((x - a) / (b - a), 0, 1); return t * t * (3 - 2 * t)
def courbe(P, n):
    """Catmull-Rom par les points de passage, n + 1 points regulierement espaces en longueur."""
    P = np.array(P, 'f8'); Q = np.vstack([2 * P[0] - P[1], P, 2 * P[-1] - P[-2]]); out = []
    for i in range(len(P) - 1):
        p0, p1, p2, p3 = Q[i:i + 4]
        for t in np.linspace(0, 1, 16, endpoint=False):
            out.append(0.5 * ((2 * p1) + (-p0 + p2) * t + (2 * p0 - 5 * p1 + 4 * p2 - p3) * t * t + (-p0 + 3 * p1 - 3 * p2 + p3) * t ** 3))
    out.append(P[-1]); C = np.array(out); d = np.concatenate([[0], np.cumsum(np.linalg.norm(np.diff(C, axis=0), axis=1))])
    s = np.linspace(0, d[-1], n + 1); return np.stack([np.interp(s, d, C[:, k]) for k in range(3)], 1), d[-1]
def largeur(t, w0): return 0.92 * w0 * (0.86 + 0.14 * sm(0.0, 0.2, t)) * np.maximum(1 - t ** 1.8, 0) ** 1.0      # effilee, pointe en crochet (ni plume ni aiguille)
def degager(C, bvh, marge):
    """Les points d'une meche ne traversent pas la tete : pousses dehors le long de la normale (sauf la racine)."""
    C = C.copy()
    for i in range(1, len(C)):
        r = bvh.find_nearest(Vector((C[i] / 100).tolist()))
        if r[0] is None: continue
        p, n = np.array(r[0]) * 100, np.array(r[1]); d = float((C[i] - p) @ n)
        if d < marge[i]: C[i] = C[i] + n * (marge[i] - d)
        q = (C[i] - CENTRE) / RAYONS; r = np.linalg.norm(q); a = math.degrees(math.atan2(abs(q[0]), -q[1])); zl = np.interp(a, [x for x, _ in LIGNE], [z for _, z in LIGNE])
        m = 1 + marge[i] / 10.0
        if r < m and C[i][2] > zl - 1.0: C[i] = CENTRE + q / max(r, 1e-6) * m * RAYONS      # ni dans la calotte
    return C
def meche(bm, uvl, pts, w0, var, nseg, bvh, couche=0.0):
    nseg = 5 if nseg <= 7 else nseg - 1                                             # budget : 10 triangles par segment
    C, L = courbe(pts, nseg); t = np.linspace(0, 1, nseg + 1); w = largeur(t, w0); ep = 0.15 * w + 0.03
    C = degager(C, bvh, 0.35 * ep + 0.15 + 0.25 * couche); T = np.gradient(C, axis=0); T /= np.linalg.norm(T, axis=1, keepdims=True) + 1e-9
    up = C[0] - CENTRE; R = []
    for i in range(nseg + 1):
        o = C[i] - CENTRE; o = o - (o @ T[i]) * T[i]; u = up - (up @ T[i]) * T[i]
        if np.linalg.norm(o) > 0.45 * np.linalg.norm(C[i] - CENTRE): u = 0.5 * u / (np.linalg.norm(u) + 1e-9) + 0.5 * o / np.linalg.norm(o)
        up = u / (np.linalg.norm(u) + 1e-9); sd = np.cross(T[i], up); sd /= np.linalg.norm(sd) + 1e-9
        if i < nseg:                                                                 # section : bord, deux epaules, bord, dessous (bande bombee, sans arete centrale)
            dr = up * w[i] ** 2 / 90
            R.append([bm.verts.new(((C[i] + d) / 100).tolist()) for d in (-sd * w[i] / 2 - dr, -sd * w[i] * 0.21 + up * ep[i], sd * w[i] * 0.21 + up * ep[i], sd * w[i] / 2 - dr, -up * ep[i] * 0.35 - dr)])
        else:
            R.append([bm.verts.new((C[i] / 100).tolist())] * 5)
    u0 = var * 0.2; UT = (u0 + 0.012, u0 + 0.063, u0 + 0.137, u0 + 0.188); UB = (0.812, 0.90, 0.988); n0 = 0
    def face(vs, uvs):
        nonlocal n0
        vs2 = []; uv2 = []
        for v, q in zip(vs, uvs):
            if v not in vs2: vs2.append(v); uv2.append(q)
        if len(vs2) < 3: return
        f = bm.faces.new(vs2); f.smooth = True; n0 += len(vs2) - 2
        for l, q in zip(f.loops, uv2): l[uvl].uv = q
    for i in range(nseg):
        a, b = R[i], R[i + 1]; v0, v1 = 0.02 + 0.96 * t[i], 0.02 + 0.96 * t[i + 1]
        for k in range(3): face([a[k], a[k + 1], b[k + 1], b[k]], [(UT[k], v0), (UT[k + 1], v0), (UT[k + 1], v1), (UT[k], v1)])
        face([a[3], a[4], b[4], b[3]], [(UB[2], v0), (UB[1], v0), (UB[1], v1), (UB[2], v1)])
        face([a[4], a[0], b[0], b[4]], [(UB[1], v0), (UB[0], v0), (UB[0], v1), (UB[1], v1)])
    return n0
def calotte(bm, uvl, bvh, naz=18, nel=5):
    az = np.array([a for a, _ in LIGNE], 'f8'); zl = np.array([z for _, z in LIGNE], 'f8'); V = {}
    top = bm.verts.new(((CENTRE + [0, 0, RAYONS[2]]) / 100).tolist()); n0 = 0
    for k in range(naz):
        phi = 360.0 * k / naz; a = phi if phi <= 180 else 360 - phi; z = float(np.interp(a, az, zl)); thm = math.acos(np.clip((z - CENTRE[2]) / RAYONS[2], -1, 1))
        for r in range(1, nel + 1):
            th = thm * r / nel; f = math.radians(phi); p = CENTRE + RAYONS * np.array([math.sin(th) * math.sin(f), -math.sin(th) * math.cos(f), math.cos(th)])
            if r == nel:                                                              # bord : pose sur le crane, legerement rentre
                h = bvh.ray_cast(Vector((p / 100).tolist()), Vector(((CENTRE - p) / np.linalg.norm(CENTRE - p)).tolist()), 0.2)
                if h[0] is not None: p = np.array(h[0]) * 100 + (CENTRE - p) / np.linalg.norm(CENTRE - p) * 0.3
            V[(r, k)] = bm.verts.new((p / 100).tolist())
    def face(vs, rs):
        nonlocal n0
        f = bm.faces.new(vs); f.smooth = True; n0 += len(vs) - 2
        for l, r in zip(f.loops, rs): l[uvl].uv = (0.86 + 0.08 * math.sin(l.vert.co.x * 90), 0.15 + 0.5 * r / nel)
    for k in range(naz):
        k1 = (k + 1) % naz; face([top, V[(1, k)], V[(1, k1)]], [0, 1, 1])
        for r in range(1, nel): face([V[(r, k)], V[(r + 1, k)], V[(r + 1, k1)], V[(r, k1)]], [r, r + 1, r + 1, r])
    return n0
def construire(tete='H9_LO'):
    if NOM in bpy.data.objects: bpy.data.objects.remove(bpy.data.objects[NOM])
    bvh = BVHTree.FromObject(bpy.data.objects[tete], bpy.context.evaluated_depsgraph_get())
    bm = bmesh.new(); uvl = bm.loops.layers.uv.new('UVMap'); n = calotte(bm, uvl, bvh); nc = n
    for k, (nom, pts, w0, var, nseg) in enumerate(MECHES): n += meche(bm, uvl, balayer(nom, pts), LARGES.get(nom, w0), var, nseg, bvh, k / len(MECHES))
    for v in bm.verts: v.co = Vector((((np.array(v.co) * 100 - CENTRE) * ECH + CENTRE) / 100).tolist())      # masse ramenee a la taille du dessin
    bmesh.ops.recalc_face_normals(bm, faces=bm.faces[:]); bmesh.ops.triangulate(bm, faces=bm.faces[:])
    me = bpy.data.meshes.new(NOM); bm.to_mesh(me); bm.free(); o = bpy.data.objects.new(NOM, me); bpy.context.scene.collection.objects.link(o)
    return dict(meches=len(MECHES), calotte=nc, tris=len(me.polygons))
def texture(W=1024, H=512, seed=3):
    """5 colonnes : 4 variantes du dessus d'une meche (rubans de cheveux le long de la meche, reflet doux, lisere bleu clair sur les
    deux bords qui s'elargit vers la pointe, racine sombre, pointe plus claire), 1 colonne de dessous (sombre). Alpha doux racine / pointe."""
    rng = np.random.default_rng(seed); cw = W // 5; a = np.zeros((H, W, 4), 'f4'); v = (1 - (np.arange(H) + 0.5) / H)[:, None]; u = ((np.arange(cw) + 0.5) / cw)[None, :]
    racine = np.array([0.055, 0.034, 0.040], 'f4'); milieu = np.array([0.128, 0.080, 0.090], 'f4'); pointe = np.array([0.185, 0.120, 0.130], 'f4'); bleu = np.array([0.50, 0.75, 0.90], 'f4')
    bord = np.abs(2 * u - 1)
    for j in range(5):
        s = np.zeros((H, cw))
        for _ in range(5):
            f = rng.uniform(1.5, 6.0); ph = rng.uniform(0, 6.28); g = rng.uniform(0.3, 1.0); s = s + np.sin(2 * math.pi * (f * u + 0.08 * np.sin(2 * math.pi * (g * v + ph))) + ph) / 5
        nb = rng.integers(4, 7); sep = np.abs(np.sin(math.pi * (nb * u + 0.05 * np.sin(2 * math.pi * (v * 0.7 + j * 0.3))))); trait = sm(0.16, 0.0, sep) * sm(0.05, 0.3, v)
        if j < 4:
            base = racine + (milieu - racine) * sm(0.0, 0.38, v)[..., None] + (pointe - milieu) * sm(0.55, 1.0, v)[..., None]
            col = base * (1 + 0.34 * s[..., None]) * (1 - 0.50 * trait[..., None]) * (1 - 0.45 * sm(0.55, 1.0, bord) * sm(0.85, 0.35, v))[..., None]     # bords sombres pres de la racine : les meches se detachent
            refl = np.exp(-((v - 0.36 - 0.05 * np.sin(5 * u + j)) / 0.11) ** 2) * (0.5 + 0.5 * s) * (1 - bord ** 2)
            col = col + refl[..., None] * np.array([0.16, 0.10, 0.095], 'f4')
            lis = 0.70 * sm(0.80, 0.98, bord) * sm(0.45, 0.85, v); lis = np.maximum(lis, 0.80 * sm(0.84, 1.0, v) * np.ones_like(u))
            col = col * (1 - 0.9 * lis[..., None]) + bleu * 0.9 * lis[..., None]
        else:
            col = (racine * 0.75 + (milieu * 0.55 - racine * 0.75) * sm(0.0, 0.8, v)[..., None]) * (1 + 0.25 * s[..., None]) * (1 - 0.35 * trait[..., None])
            lis = sm(0.90, 1.0, bord) * sm(0.3, 0.9, v) * 0.5; col = col * (1 - lis[..., None]) + bleu * 0.55 * lis[..., None]
        al = sm(0.0, 0.035, v) * sm(1.0, 0.965, v) * np.ones_like(u)
        a[:, j * cw:(j + 1) * cw, :3] = np.clip(col, 0, 1); a[:, j * cw:(j + 1) * cw, 3] = al if j < 4 else 1.0
    p = K.T9D + '\\chr_fantassin_v10_cheveux.png'; K.save(a, p); return p
def materiau():
    o = bpy.data.objects[NOM]; m = bpy.data.materials.get('M10_CHEVEUX') or bpy.data.materials.new('M10_CHEVEUX'); m.use_nodes = True
    nt = m.node_tree; nt.nodes.clear(); out = nt.nodes.new('ShaderNodeOutputMaterial'); b = nt.nodes.new('ShaderNodeBsdfPrincipled'); nt.links.new(b.outputs[0], out.inputs[0])
    old = bpy.data.images.get('v10_cheveux')
    if old: bpy.data.images.remove(old)
    im = bpy.data.images.load(K.T9D + '\\chr_fantassin_v10_cheveux.png'); im.name = 'v10_cheveux'; im.alpha_mode = 'STRAIGHT'
    t = nt.nodes.new('ShaderNodeTexImage'); t.image = im; nt.links.new(t.outputs[0], b.inputs['Base Color']); nt.links.new(t.outputs[1], b.inputs['Alpha'])
    b.inputs['Roughness'].default_value = 0.70; b.inputs['Specular IOR Level'].default_value = 0.18
    m.use_backface_culling = False
    try: m.surface_render_method = 'DITHERED'
    except Exception: m.blend_method = 'HASHED'
    o.data.materials.clear(); o.data.materials.append(m); return m.name
def controle():
    """Mesures : part de l'ouverture de l'oeil sain cachee par les cheveux vue de face ; part du pavillon cachee vue de cote."""
    dg = bpy.context.evaluated_depsgraph_get(); bv = BVHTree.FromObject(bpy.data.objects[NOM], dg); r = {}
    n = c = 0
    for x in np.linspace(-5.3, -2.0, 23):
        for z in np.linspace(166.9, 168.2, 9):
            n += 1; c += bv.ray_cast(Vector((x / 100, -0.40, z / 100)), Vector((0, 1, 0)), 0.30)[0] is not None
    r['oeil_sain_cache_%'] = round(100 * c / n, 1)
    for nom, sg in (('oreille_saine', -1), ('oreille_consumee', 1)):
        n = c = 0
        for y in np.linspace(-4.0, -1.0, 13):
            for z in np.linspace(162.6, 167.0, 15):
                n += 1; c += bv.ray_cast(Vector((sg * 0.40, y / 100, z / 100)), Vector((-sg, 0, 0)), 0.31)[0] is not None
        r[nom + '_cachee_%'] = round(100 * c / n, 1)
    return r
