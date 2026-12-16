"""Foreuse du mode Débordement : « La Remontée », un CAROTTIER gothique (2026-12-16, direction validée par Juan David).

Une couronne de carottier creuse en fonte noircie (bague de coupe à dents d'acier, arcade d'ogives, bague haute à
fleurons), ceinturée de plaques de cuivre rivetées, plantée dans un puits aux dalles soulevées ; trois étriers en
contrefort (pile à ressauts, pinacle, arc-boutant, mâchoires à galets) la tiennent. Dedans monte la carotte : une colonne
de roche en strates dont les joints laissent voir la Faille.

Pièces SÉPARÉES (nœuds du GLB, lus par `src/gameplay/pvp/foreuse_look.gd`) :
  couronne            tourne (fonte, cuivre, acier)
  plaque_00 … 23      plaques de coque en cuivre, origine à leur charnière haute (arrachées avec les PV)
  etrier_0 … 2        contreforts, origine au pied (le pylône se tord quand la coque lâche)
  fleche_0 … 2        pinacles, origine à leur base (flèche brisée)
  jauge_<e>_<n>       cerclages de cuivre des pylônes : n = 0…3 pour 25, 50, 75, 100 % de la course de la carotte
  dalles              fixes : dalles soulevées, blocs, déblais, tuyaux arrachés (pierre, deblais, cuivre)
  carotte_0 … 7       strates de roche, du sommet (0) vers le bas ; posées sommet à z = CORE_TOP (pression 1)
  faille              colonne de lumière à l'intérieur de la carotte
  jet_0 … 2           repères vides : buses de vapeur des étriers

Repères : 1 = 1 m, origine au sol au centre du puits, Z vers le haut ici (Y dans Godot), l'avant (côté arène) vers -Y
ici (+Z dans Godot). Matériaux nommés, sans texture : le jeu pose ses matières PBR (textures CC0 de
`assets/textures/pbr/`). UV en mètres (1 UV = 1 m). Couleur de sommet « Col » : R = arête usée (biseaux), V = occlusion
cuite, B = proximité d'un joint de strate (carotte).

Lancement : python3 tools/blender/pvp/build_foreuse.py
Sortie : assets/models/pvp/prp_foreuse_carottier.glb
"""
import math
import os
import random

import bpy
import bmesh  # après bpy
from mathutils import Matrix, Vector, noise
from mathutils.bvhtree import BVHTree

ROOT = os.path.abspath(os.path.join(os.path.dirname(__file__), "..", "..", ".."))
OUT = os.path.join(ROOT, "assets", "models", "pvp", "prp_foreuse_carottier.glb")
MATS = ["fonte", "cuivre", "acier", "pierre", "deblais", "roche", "faille", "jauge"]
MAX_TRIS = 60000

# --- Cotes (m) ---------------------------------------------------------------------------------------------------------
R_OUT = 2.30          # rayon hors tout de la couronne (diamètre 4,6 m)
R_BODY = 2.20         # fond des gorges où se logent les plaques
R_IN = 1.93           # alésage
SEGS = 48
BAYS = 12             # travées de l'arcade
LOW = (0.55, 1.20)    # bague de coupe
HIGH = (1.95, 2.40)   # bague haute (basse exprès : la carotte dépasse dès 0,4 de pression)
PLATE_T = 0.045
STIRRUPS = (90.0, 210.0, 330.0)   # degrés ; l'avant (270°) reste ouvert entre deux étriers
CORE_R = 1.50
CORE_TOP = 6.0
CORE_SEGMENTS = (0.45, 1.10, 0.60, 0.95, 0.50, 1.20, 0.70, 0.90)   # du sommet vers le bas
CORE_GAP = 0.07

PARTS = {}
ORIGINS = {}   # pièce → matrice de son origine (pivot d'animation)
GAUGE_Z = (2.25, 3.50, 4.75, 6.00)   # cerclages-jauge : 25, 50, 75, 100 % de la course de la carotte (1 → 6 m)
rnd = random.Random(1612)


# --- Outils ------------------------------------------------------------------------------------------------------------

def reset():
    bpy.ops.wm.read_factory_settings(use_empty=True)
    for name in MATS:
        bpy.data.materials.new(name)


def col(bm):
    layer = bm.verts.layers.float_color.get("Col")
    if layer is None:
        layer = bm.verts.layers.float_color.new("Col")
        for v in bm.verts:
            v[layer] = (0.0, 1.0, 0.0, 1.0)
    return layer


def radial(a_deg, r=0.0, z=0.0):
    """Repère local d'une pièce posée à l'angle `a_deg` : X = vers l'extérieur, Y = tangent, Z = haut."""
    return Matrix.Rotation(math.radians(a_deg), 4, "Z") @ Matrix.Translation((r, 0.0, z))


def box_uv(bm, scale=1.0, off=(0.0, 0.0)):
    """UV par projection en boîte, en mètres, dans le repère local (avant la pose)."""
    uv = bm.loops.layers.uv.verify()
    bm.normal_update()
    for f in bm.faces:
        n = f.normal
        ax = max(range(3), key=lambda i: abs(n[i]))
        for lp in f.loops:
            c = lp.vert.co
            p = (c.y, c.z) if ax == 0 else ((c.x, c.z) if ax == 1 else (c.x, c.y))
            lp[uv].uv = (p[0] * scale + off[0], p[1] * scale + off[1])


def cyl_uv(bm, r_ref, u_off=0.0, v_off=0.0):
    """UV cylindriques en mètres autour de Z : u = arc à `r_ref`, v = hauteur (rayon sur les faces horizontales)."""
    uv = bm.loops.layers.uv.verify()
    bm.normal_update()
    for f in bm.faces:
        c = f.calc_center_median()
        ac = math.atan2(c.y, c.x)
        flat = abs(f.normal.z) > 0.7
        for lp in f.loops:
            p = lp.vert.co
            a = math.atan2(p.y, p.x)
            while a - ac > math.pi:
                a -= 2 * math.pi
            while a - ac < -math.pi:
                a += 2 * math.pi
            lp[uv].uv = (a * r_ref + u_off, (math.hypot(p.x, p.y) if flat else p.z) + v_off)


def bevel(bm, width, angle=0.45, edge=1.0):
    """Biseaute les arêtes vives (2 segments) et marque le fil du biseau dans Col.R (arête usée)."""
    layer = col(bm)
    if width <= 0.0:
        return
    bm.normal_update()
    edges = [e for e in bm.edges if e.is_manifold and e.calc_face_angle(0.0) > angle]
    if not edges:
        return
    convex = {e.index: e.is_convex for e in edges}
    bm.edges.index_update()
    res = bmesh.ops.bevel(bm, geom=edges, offset=width, offset_type="OFFSET", segments=2, profile=0.5,
                          affect="EDGES", clamp_overlap=True)
    faces = set(res["faces"])
    del convex
    for v in res["verts"]:
        if v.link_faces and all(f in faces for f in v.link_faces):
            v[layer] = (edge, 1.0, 0.0, 1.0)


def emit(part, bm, mat, mtx=None, smooth=True, name=None):
    """Transforme le bmesh en objet de la pièce `part` (matériau `mat`)."""
    col(bm)
    if mtx is not None:
        bm.transform(mtx)
    bm.normal_update()
    for f in bm.faces:
        f.smooth = smooth
    me = bpy.data.meshes.new(name or part)
    bm.to_mesh(me)
    bm.free()
    me.materials.append(bpy.data.materials[mat])
    ob = bpy.data.objects.new(name or part, me)
    bpy.context.collection.objects.link(ob)
    PARTS.setdefault(part, []).append(ob)
    return ob


def bm_box(size, jitter=0.0):
    bm = bmesh.new()
    bmesh.ops.create_cube(bm, size=1.0)
    for v in bm.verts:
        v.co = Vector((v.co.x * size[0], v.co.y * size[1], v.co.z * size[2]))
        if jitter > 0.0:
            v.co += Vector((rnd.uniform(-1, 1), rnd.uniform(-1, 1), rnd.uniform(-1, 1))) * jitter
    return bm


def bm_extrude(points, vec):
    """Prisme : polygone plan `points` (Vector) extrudé de `vec`."""
    bm = bmesh.new()
    a = [bm.verts.new(p) for p in points]
    b = [bm.verts.new(Vector(p) + Vector(vec)) for p in points]
    n = len(points)
    bm.faces.new(list(reversed(a)))
    bm.faces.new(b)
    for i in range(n):
        bm.faces.new([a[i], a[(i + 1) % n], b[(i + 1) % n], b[i]])
    bmesh.ops.recalc_face_normals(bm, faces=bm.faces)
    return bm


def chamfer_profile(corners, ch):
    """Profil (r, z, arête) d'un polygone fermé dont chaque coin est chanfreiné en 3 points ; coins saillants marqués."""
    pts = [Vector((c[0], c[1])) for c in corners]
    area = sum(pts[i].x * pts[(i + 1) % len(pts)].y - pts[(i + 1) % len(pts)].x * pts[i].y for i in range(len(pts)))
    if area < 0:
        pts.reverse()
    out = []
    n = len(pts)
    for i in range(n):
        p, a, b = pts[i], pts[i - 1], pts[(i + 1) % n]
        d1, d2 = (a - p), (b - p)
        c = min(ch, 0.4 * d1.length, 0.4 * d2.length)
        d1.normalize()
        d2.normalize()
        convex = (p - a).x * (b - p).y - (p - a).y * (b - p).x > 0
        out.append((p.x + d1.x * c, p.y + d1.y * c, 0.0))
        m = p + (d1 + d2) * c * 0.29
        out.append((m.x, m.y, 1.0 if convex else 0.0))
        out.append((p.x + d2.x * c, p.y + d2.y * c, 0.0))
    return out


def bm_lathe(prof, segs=SEGS, a0=None, a1=None, closed_prof=True):
    """Révolution autour de Z du profil [(r, z, arête)] (sens trigonométrique dans le plan r, z). Arc `a0`–`a1` en
    radians avec flasques, ou tour complet."""
    bm = bmesh.new()
    layer = col(bm)
    full = a0 is None
    cols = segs if full else segs + 1
    grid = []
    for k in range(cols):
        a = 2 * math.pi * k / segs if full else a0 + (a1 - a0) * k / segs
        ring = []
        for r, z, e in prof:
            v = bm.verts.new((math.cos(a) * r, math.sin(a) * r, z))
            v[layer] = (e, 1.0, 0.0, 1.0)
            ring.append(v)
        grid.append(ring)
    n = len(prof)
    rows = n if closed_prof else n - 1
    for k in range(segs):
        k1 = (k + 1) % cols
        for i in range(rows):
            i1 = (i + 1) % n
            bm.faces.new([grid[k][i], grid[k1][i], grid[k1][i1], grid[k][i1]])
    if not full and closed_prof:
        bm.faces.new(grid[0])
        bm.faces.new(list(reversed(grid[-1])))
    return bm


def bm_sweep(path, section, ref, caps=True):
    """Balaye le polygone `section` [(a, b)] le long de `path` ; `ref` donne l'axe « a » (perpendiculaire au chemin)."""
    bm = bmesh.new()
    rings = []
    n = len(path)
    ref = Vector(ref)
    for i, p in enumerate(path):
        t = (Vector(path[min(i + 1, n - 1)]) - Vector(path[max(i - 1, 0)])).normalized()
        s = (ref - t * ref.dot(t)).normalized()
        nn = t.cross(s)
        rings.append([bm.verts.new(Vector(p) + s * a + nn * b) for a, b in section])
    m = len(section)
    for i in range(n - 1):
        for j in range(m):
            bm.faces.new([rings[i][j], rings[i][(j + 1) % m], rings[i + 1][(j + 1) % m], rings[i + 1][j]])
    if caps:
        bm.faces.new(list(reversed(rings[0])))
        bm.faces.new(rings[-1])
    bmesh.ops.recalc_face_normals(bm, faces=bm.faces)
    return bm


def circle(r, n):
    return [(math.cos(2 * math.pi * k / n) * r, math.sin(2 * math.pi * k / n) * r) for k in range(n)]


def rect(a, b):
    return [(-a / 2, -b / 2), (a / 2, -b / 2), (a / 2, b / 2), (-a / 2, b / 2)]


def domes(part, mat, mats, r=0.045, h=0.03, sides=6, edge=0.9):
    """Têtes de rivets (dôme bas, axe +Z local) posées par les matrices `mats`, en un seul objet."""
    bm = bmesh.new()
    layer = col(bm)
    for m in mats:
        base = [bm.verts.new(m @ Vector((math.cos(2 * math.pi * k / sides) * r, math.sin(2 * math.pi * k / sides) * r, 0)))
                for k in range(sides)]
        mid = [bm.verts.new(m @ Vector((math.cos(2 * math.pi * k / sides) * r * 0.7, math.sin(2 * math.pi * k / sides) * r * 0.7,
                                        h * 0.7))) for k in range(sides)]
        top = bm.verts.new(m @ Vector((0, 0, h)))
        for v in base:
            v[layer] = (0.0, 0.55, 0.0, 1.0)
        for v in mid + [top]:
            v[layer] = (edge, 1.0, 0.0, 1.0)
        for k in range(sides):
            k1 = (k + 1) % sides
            bm.faces.new([base[k], base[k1], mid[k1], mid[k]])
            bm.faces.new([mid[k], mid[k1], top])
    uv = bm.loops.layers.uv.verify()
    for f in bm.faces:
        for lp in f.loops:
            lp[uv].uv = (lp.vert.co.x * 3.0, lp.vert.co.z * 3.0)
    return emit(part, bm, mat)


def outward(a_deg, r, z):
    """Matrice d'un rivet posé sur un cylindre : son axe +Z regarde vers l'extérieur."""
    return radial(a_deg, r, z) @ Matrix.Rotation(math.pi / 2, 4, "Y")


def bolts(part, mat, mats, r=0.07, h=0.07):
    """Têtes de boulons à six pans (axe +Z local)."""
    for m in mats:
        bm = bmesh.new()
        bmesh.ops.create_cone(bm, cap_ends=True, segments=6, radius1=r, radius2=r * 0.86, depth=h)
        layer = col(bm)
        for v in bm.verts:
            if v.co.z > 0:
                v[layer] = (0.3, 1.0, 0.0, 1.0)
        box_uv(bm, 3.0)
        emit(part, bm, mat, m @ Matrix.Translation((0, 0, h / 2)))


# --- Couronne ----------------------------------------------------------------------------------------------------------

def ring(z0, z1, lip):
    """Bague de fonte : deux brides saillantes (R_OUT) et une gorge (R_BODY) où se logent les plaques de cuivre."""
    prof = chamfer_profile([(R_IN, z0), (R_OUT, z0), (R_OUT, z0 + lip), (R_BODY, z0 + lip), (R_BODY, z1 - lip),
                            (R_OUT, z1 - lip), (R_OUT, z1), (R_IN, z1)], 0.035)
    bm = bm_lathe(prof)
    cyl_uv(bm, R_OUT)
    emit("couronne", bm, "fonte")


def arcade():
    """Arcade d'ogives entre les deux bagues : 12 piles, 12 baies en arc brisé (équilatéral)."""
    z0, z1 = LOW[1], HIGH[0]
    ro, ri = R_BODY - 0.01, R_IN + 0.04
    pw = 0.40
    bay = 2 * math.pi / BAYS
    w = bay * ro - pw
    zs = z0 + 0.05
    cols = 8
    bm = bmesh.new()
    cache = {}

    def vert(a, z, r):
        key = (round(a, 5), round(z, 4), round(r, 3))
        if key not in cache:
            cache[key] = bm.verts.new((math.cos(a) * r, math.sin(a) * r, z))
        return cache[key]

    for b in range(BAYS):
        ac = b * bay
        al, ar = ac - pw / 2 / ro, ac + pw / 2 / ro
        for za, zb in ((z0, zs), (zs, z1)):
            bm.faces.new([vert(al, za, ro), vert(ar, za, ro), vert(ar, zb, ro), vert(al, zb, ro)])
            bm.faces.new([vert(ar, za, ri), vert(al, za, ri), vert(al, zb, ri), vert(ar, zb, ri)])
        bm.faces.new([vert(ar, z0, ro), vert(ar, z0, ri), vert(ar, zs, ri), vert(ar, zs, ro)])
        an = ac + bay - pw / 2 / ro
        bm.faces.new([vert(an, z0, ro), vert(an, zs, ro), vert(an, zs, ri), vert(an, z0, ri)])
        for j in range(cols):
            s0, s1 = w * j / cols, w * (j + 1) / cols
            a0, a1 = ar + s0 / ro, ar + s1 / ro
            h0 = zs + math.sqrt(max(w * w - (abs(s0 - w / 2) + w / 2) ** 2, 0.0))
            h1 = zs + math.sqrt(max(w * w - (abs(s1 - w / 2) + w / 2) ** 2, 0.0))
            bm.faces.new([vert(a0, h0, ro), vert(a1, h1, ro), vert(a1, z1, ro), vert(a0, z1, ro)])
            bm.faces.new([vert(a1, h1, ri), vert(a0, h0, ri), vert(a0, z1, ri), vert(a1, z1, ri)])
            bm.faces.new([vert(a0, h0, ro), vert(a0, h0, ri), vert(a1, h1, ri), vert(a1, h1, ro)])
    bevel(bm, 0.03)
    cyl_uv(bm, R_OUT)
    emit("couronne", bm, "fonte")
    # Nervure sur chaque pile (colonnette carrée à base et chapiteau) : des verticales qui rendent la rotation lisible
    for b in range(BAYS):
        a = math.degrees(b * bay)
        bm = bm_box((0.09, 0.14, z1 - z0 - 0.02))
        bevel(bm, 0.02)
        box_uv(bm)
        emit("couronne", bm, "fonte", radial(a, ro + 0.035, (z0 + z1) / 2))
        for z in (z0 + 0.07, z1 - 0.07):
            bm = bm_box((0.14, 0.22, 0.12))
            bevel(bm, 0.022)
            box_uv(bm)
            emit("couronne", bm, "fonte", radial(a, ro + 0.05, z))


def teeth():
    """Dents de coupe sous la bague basse : porte-plaquette et pointe d'acier inclinée dans le sens de rotation."""
    n = 16
    z = LOW[0]
    for k in range(n):
        prof = [(-0.20, 0.03), (0.20, 0.03), (0.22, -0.20), (0.27, -0.52), (0.03, -0.36), (-0.20, -0.22)]
        pts = [Vector((-0.22, y, zz)) for y, zz in prof]
        bm = bm_extrude(pts, (0.46, 0, 0))
        bevel(bm, 0.028)
        box_uv(bm, 1.0, (k * 0.37, 0.0))
        emit("couronne", bm, "acier", radial(360.0 * k / n, (R_IN + R_OUT) / 2 + 0.02, z))


def cresting():
    """Fleurons de la bague haute : une pointe d'ogive au-dessus de chaque pile (la couronne est une couronne)."""
    z = HIGH[1]
    for b in range(BAYS):
        prof = [(-0.16, -0.02), (0.16, -0.02), (0.16, 0.12), (0.09, 0.19), (0.0, 0.40), (-0.09, 0.19), (-0.16, 0.12)]
        pts = [Vector((-0.15, y, zz)) for y, zz in prof]
        bm = bm_extrude(pts, (0.30, 0, 0))
        bevel(bm, 0.025)
        box_uv(bm)
        emit("couronne", bm, "fonte", radial(360.0 * b / BAYS, (R_IN + R_OUT) / 2, z))


def crown_rivets():
    mats = []
    for z0, z1 in (LOW, HIGH):
        for z in (z0 + 0.06, z1 - 0.06):
            for k in range(36):
                mats.append(outward(360.0 * k / 36 + 5.0, R_OUT - 0.004, z))
    domes("couronne", "acier", mats, r=0.042, h=0.03)


def plates():
    """Plaques de coque en cuivre : 12 sur la bague de coupe, 12 sur la bague haute (décalées d'une demi-travée).
    Chacune est un objet à part, origine à sa charnière (milieu du bord haut, contre la fonte)."""
    idx = 0
    for (z0, z1), shift, lip in ((LOW, 0.0, 0.13), (HIGH, 0.5, 0.11)):
        zb, zt = z0 + lip + 0.012, z1 - lip - 0.012
        half = math.pi / BAYS - 0.012
        for b in range(BAYS):
            a = (b + shift) * 2 * math.pi / BAYS
            prof = chamfer_profile([(R_BODY - 0.004, zb), (R_BODY + PLATE_T, zb), (R_BODY + PLATE_T, zt),
                                    (R_BODY - 0.004, zt)], 0.014)
            bm = bm_lathe(prof, segs=5, a0=-half, a1=half)
            layer = col(bm)
            # rivets de la plaque (même cuivre : leurs têtes prennent le reflet ambre)
            for ang in (-half * 0.86, half * 0.86):
                for z in (zb + 0.055, zt - 0.055):
                    m = Matrix.Rotation(ang, 4, "Z") @ Matrix.Translation((R_BODY + PLATE_T - 0.003, 0, z)) \
                        @ Matrix.Rotation(math.pi / 2, 4, "Y")
                    base = [bm.verts.new(m @ Vector((math.cos(k * math.pi / 3) * 0.036, math.sin(k * math.pi / 3) * 0.036, 0)))
                            for k in range(6)]
                    top = bm.verts.new(m @ Vector((0, 0, 0.026)))
                    for v in base:
                        v[layer] = (0.0, 0.6, 0.0, 1.0)
                    top[layer] = (1.0, 1.0, 0.0, 1.0)
                    for k in range(6):
                        bm.faces.new([base[k], base[(k + 1) % 6], top])
            cyl_uv(bm, R_OUT, u_off=a * R_OUT, v_off=0.0)
            # repère local de la plaque : origine à la charnière (bord haut, contre la fonte), X vers l'extérieur
            hinge = Matrix.Translation((R_BODY, 0.0, zt))
            bm.transform(hinge.inverted())
            ob = emit("plaque_%02d" % idx, bm, "cuivre")
            ob.matrix_world = Matrix.Rotation(a, 4, "Z") @ hinge
            idx += 1


# --- Étriers -----------------------------------------------------------------------------------------------------------

def stirrup(a):
    """Un étrier en contrefort : semelle boulonnée, pile à ressauts et lancettes aveugles, pinacle (pièce à part),
    arc-boutant, deux mâchoires à galets, et quatre cerclages-jauge de cuivre (pièces à part)."""
    idx = STIRRUPS.index(a)
    part = "etrier_%d" % idx
    spire = "fleche_%d" % idx
    m = radial(a)
    ORIGINS[part] = radial(a, 3.62, 0.0)
    ORIGINS[spire] = radial(a, 3.44, 5.12)

    def put(bm, mat, local=None, w=0.03, uvs=1.0, to=None):
        bevel(bm, w)
        box_uv(bm, uvs, (a * 0.01, 0.0))
        emit(to or part, bm, mat, m @ local if local is not None else m)

    # Semelle et boulons d'ancrage
    put(bm_box((1.10, 1.00, 0.26)), "fonte", Matrix.Translation((3.62, 0, 0.13)), 0.04)
    bolts(part, "acier", [m @ Matrix.Translation((3.62 + sx * 0.42, sy * 0.37, 0.26)) for sx in (-1, 1) for sy in (-1, 1)],
          r=0.075, h=0.08)
    # Pile à ressauts (profil dans le plan radial, extrudé en épaisseur)
    wd = 0.54
    prof = [(3.20, 0.24), (3.98, 0.24), (3.98, 1.85), (3.82, 2.15), (3.82, 3.65), (3.68, 3.95), (3.68, 5.00), (3.20, 5.00)]
    put(bm_extrude([Vector((r, -wd / 2, z)) for r, z in prof], (0, wd, 0)), "fonte", None, 0.04)
    # Contre-pile : nervure en ogive sur la face extérieure, du pied au premier ressaut
    prof = [(3.98, 0.24), (4.16, 0.24), (4.16, 0.95), (3.98, 1.75)]
    put(bm_extrude([Vector((r, -0.14, z)) for r, z in prof], (0, 0.28, 0)), "fonte", None, 0.03)
    # Lancettes aveugles sur les deux flancs (cadres en ogive) et larmiers aux ressauts : des arêtes à lire
    for sy in (-1, 1):
        y = sy * (wd / 2 + 0.012)
        for pts in ([(3.34, 0.50), (3.34, 1.38), (3.59, 1.70), (3.84, 1.38), (3.84, 0.50)],
                    [(3.31, 2.50), (3.31, 3.02), (3.51, 3.30), (3.71, 3.02), (3.71, 2.50)],
                    [(3.31, 4.10), (3.31, 4.52), (3.44, 4.72), (3.57, 4.52), (3.57, 4.10)]):
            put(bm_sweep([Vector((r, y, z)) for r, z in pts], rect(0.05, 0.07), (0, 1, 0)), "fonte", None, 0.012)
    for z, r0, r1 in ((1.92, 3.20, 3.98), (3.72, 3.20, 3.82)):
        put(bm_box((r1 - r0 + 0.08, wd + 0.08, 0.07)), "fonte", Matrix.Translation(((r0 + r1) / 2, 0, z)), 0.02)
    # Cerclages-jauge de cuivre : ils s'allument quand la carotte les dépasse
    for n, z in enumerate(GAUGE_Z):
        if n < 3:
            r0, r1 = 3.20, (3.82 if z < 3.8 else 3.68)
            bm = bm_box((r1 - r0 + 0.10, wd + 0.10, 0.17))
            loc = Matrix.Translation(((r0 + r1) / 2, 0, z))
        else:
            bm = bm_box((0.30, 0.30, 0.15))
            loc = Matrix.Translation((3.44, 0, z))
        bevel(bm, 0.022)
        box_uv(bm, 1.0, (n * 0.37, a * 0.01))
        name = "jauge_%d_%d" % (idx, n)
        emit(name, bm, "jauge", m @ loc)
        ORIGINS[name] = ORIGINS[spire] if n == 3 else ORIGINS[part]
    # Chapeau ; pinacle, fleuron et quatre pinacles d'angle (pièce « fleche »)
    put(bm_box((0.66, 0.72, 0.14)), "fonte", Matrix.Translation((3.44, 0, 5.05)), 0.03)
    bm = bmesh.new()
    bmesh.ops.create_cone(bm, cap_ends=True, segments=4, radius1=0.30, radius2=0.025, depth=1.40)
    put(bm, "fonte", Matrix.Translation((3.44, 0, 5.82)) @ Matrix.Rotation(math.pi / 4, 4, "Z"), 0.02, to=spire)
    bm = bmesh.new()
    bmesh.ops.create_icosphere(bm, subdivisions=1, radius=0.085)
    box_uv(bm, 3.0)
    emit(spire, bm, "fonte", m @ Matrix.Translation((3.44, 0, 6.52)))
    bm = bmesh.new()
    bmesh.ops.create_cone(bm, cap_ends=True, segments=4, radius1=0.05, radius2=0.004, depth=0.30)
    box_uv(bm, 3.0)
    emit(spire, bm, "fonte", m @ Matrix.Translation((3.44, 0, 6.72)))
    for sx in (-1, 1):
        for sy in (-1, 1):
            bm = bmesh.new()
            bmesh.ops.create_cone(bm, cap_ends=True, segments=4, radius1=0.085, radius2=0.01, depth=0.42)
            put(bm, "fonte", Matrix.Translation((3.44 + sx * 0.25, sy * 0.28, 5.33)) @ Matrix.Rotation(math.pi / 4, 4, "Z"),
                0.0, to=spire)
    # Arc-boutant : de la pile à la mâchoire haute, avec quatre crochets sur l'extrados
    p0, p1, p2 = Vector((3.24, 0, 4.72)), Vector((2.50, 0, 4.55)), Vector((2.52, 0, 2.50))
    path = [(1 - t) ** 2 * p0 + 2 * t * (1 - t) * p1 + t * t * p2 for t in [i / 9 for i in range(10)]]
    put(bm_sweep(path, rect(0.24, 0.30), (0, 1, 0)), "fonte", None, 0.03)
    for t in (0.16, 0.36, 0.56, 0.76):
        p = (1 - t) ** 2 * p0 + 2 * t * (1 - t) * p1 + t * t * p2
        d = (2 * (1 - t) * (p1 - p0) + 2 * t * (p2 - p1)).normalized()
        nrm = Vector((d.z, 0, -d.x))
        if nrm.z < 0:
            nrm = -nrm
        base = p + nrm * 0.13
        pts = [base - d * 0.10, base + d * 0.10, base + nrm * 0.26 - d * 0.06]
        put(bm_extrude([Vector((q.x, -0.06, q.z)) for q in pts], (0, 0.12, 0)), "fonte", None, 0.012)
    put(bm_sweep([Vector((3.22, 0, 3.05)), Vector((2.64, 0, 2.62))], rect(0.14, 0.16), (0, 1, 0)), "fonte", None, 0.02)
    # Mâchoires haute et basse : chape, galet d'acier contre la bride, tirant vers la pile
    for zc, zl in ((2.175, 0.36), (0.875, 0.50)):
        put(bm_box((0.40, 0.62, zl + 0.30)), "fonte", Matrix.Translation((2.70, 0, zc)), 0.035)
        for sgn in (-1, 1):
            put(bm_box((0.36, 0.10, 0.16)), "fonte", Matrix.Translation((2.50, 0, zc + sgn * (zl / 2 + 0.02))), 0.02)
        bm = bmesh.new()
        bmesh.ops.create_cone(bm, cap_ends=True, segments=14, radius1=0.15, radius2=0.15, depth=zl - 0.1)
        bevel(bm, 0.02, edge=0.6)
        box_uv(bm, 2.0)
        emit(part, bm, "acier", m @ Matrix.Translation((R_OUT + 0.155, 0, zc)))
        put(bm_box((0.42, 0.26, 0.24)), "fonte", Matrix.Translation((3.02, 0, zc)), 0.025)
        bolts(part, "acier", [m @ Matrix.Translation((2.70, sy * 0.31, zc + sz * 0.17)) @ Matrix.Rotation(-sy * math.pi / 2, 4, "X")
                              for sy in (-1, 1) for sz in (-1, 1)], r=0.05, h=0.05)
    put(bm_sweep([Vector((3.24, 0, 1.95)), Vector((2.82, 0, 1.30))], rect(0.16, 0.20), (0, 1, 0)), "fonte", None, 0.025)
    # Conduite de vapeur en cuivre le long de la pile, colliers et buse tournée vers l'extérieur
    y = wd / 2 + 0.13
    path = [Vector((3.50, y, 0.26)), Vector((3.50, y, 1.3)), Vector((3.46, y, 2.6)), Vector((3.44, y, 3.9)),
            Vector((3.44, y, 4.30)), Vector((3.50, y + 0.10, 4.50)), Vector((3.62, y + 0.22, 4.62))]
    bm = bm_sweep(path, circle(0.065, 8), (1, 0, 0))
    box_uv(bm, 1.0)
    emit(part, bm, "cuivre", m)
    for z in (0.7, 1.95, 3.1, 4.15):
        bm = bmesh.new()
        bmesh.ops.create_cone(bm, cap_ends=True, segments=8, radius1=0.10, radius2=0.10, depth=0.09)
        box_uv(bm, 2.0)
        emit(part, bm, "cuivre", m @ Matrix.Translation((3.50 if z < 2 else 3.45, y, z)))
    jet = bpy.data.objects.new("jet_%d" % idx, None)
    bpy.context.collection.objects.link(jet)
    jet.matrix_world = m @ Matrix.Translation((3.66, y + 0.26, 4.66))


# --- Puits : dalles soulevées, blocs, déblais, tuyaux ------------------------------------------------------------------

def near_stirrup(a_deg, margin):
    return any(abs((a_deg - s + 180.0) % 360.0 - 180.0) < margin for s in STIRRUPS)


def pit():
    part = "dalles"
    # Bourrelet de déblais (volume bosselé, contour irrégulier : jamais un anneau net)
    bm = bmesh.new()
    layer = col(bm)
    na, nr = 56, 6
    grid = []
    for k in range(na):
        a = 2 * math.pi * k / na
        d = Vector((math.cos(a), math.sin(a), 0))
        reach = max(0.2, 0.75 + 1.0 * noise.noise(d * 1.4 + Vector((3.1, 0, 0))) + 0.3 * noise.noise(d * 5.0))
        row = []
        for i in range(nr + 1):
            t = i / nr
            r = 2.40 + reach * t
            p = d * r
            h = 0.30 * math.sin(math.pi * min(t * 1.15, 1.0)) ** 0.8 * (0.75 + 0.6 * noise.noise(p * 1.3))
            h += 0.07 * noise.noise(p * 4.0) * math.sin(math.pi * t)
            v = bm.verts.new((p.x, p.y, max(h, 0.0) - (0.03 if i in (0, nr) else 0.0)))
            v[layer] = (0.0, 0.55 + 0.45 * t, 0.0, 1.0)
            row.append(v)
        grid.append(row)
    for k in range(na):
        for i in range(nr):
            bm.faces.new([grid[k][i], grid[k][i + 1], grid[(k + 1) % na][i + 1], grid[(k + 1) % na][i]])
    bmesh.ops.recalc_face_normals(bm, faces=bm.faces)
    for f in bm.faces:
        if f.normal.z < 0:
            f.normal_flip()
    uv = bm.loops.layers.uv.verify()
    for f in bm.faces:
        for lp in f.loops:
            lp[uv].uv = (lp.vert.co.x, lp.vert.co.y)
    emit(part, bm, "deblais")

    def slab(a, r_out, length, width, thick, tilt, roll, yaw):
        n = 4 if rnd.random() < 0.7 else 5
        pts = []
        for k in range(n):
            ang = 2 * math.pi * (k + rnd.uniform(-0.16, 0.16)) / n + math.pi / n
            pts.append(Vector((-length / 2 + math.cos(ang) * length * 0.70 * rnd.uniform(0.85, 1.1),
                               math.sin(ang) * width * 0.70 * rnd.uniform(0.85, 1.1), 0.0)))
        bm = bm_extrude(pts, (0, 0, -thick))
        for v in bm.verts:
            v.co += Vector((rnd.uniform(-1, 1), rnd.uniform(-1, 1), rnd.uniform(-1, 1))) * 0.04
        bevel(bm, 0.03)
        box_uv(bm, 1.0, (a * 0.07, r_out))
        mtx = radial(a, r_out, 0.0) @ Matrix.Rotation(math.radians(yaw), 4, "Z") @ Matrix.Rotation(math.radians(tilt), 4, "Y") \
            @ Matrix.Rotation(math.radians(roll), 4, "X") @ Matrix.Translation((0, 0, thick * 0.55))
        emit(part, bm, "pierre", mtx)

    # Dalles soulevées : trois amas inégaux (jamais une couronne régulière), quelques dalles déchaussées plus loin
    for a, r_out, tilt in ((238, 3.7, 34), (257, 3.95, 19), (279, 3.6, 27), (322, 3.75, 38), (24, 3.6, 22), (131, 3.9, 30),
                           (158, 3.65, 16)):
        slab(a + rnd.uniform(-4, 4), r_out, rnd.uniform(0.95, 1.3), rnd.uniform(0.8, 1.4), rnd.uniform(0.24, 0.34), tilt,
             rnd.uniform(-10, 10), rnd.uniform(-22, 22))
    for a, r_out in ((262, 4.9), (300, 4.5), (146, 4.7)):
        slab(a, r_out, rnd.uniform(0.8, 1.0), rnd.uniform(0.9, 1.3), rnd.uniform(0.16, 0.22), rnd.uniform(3, 8),
             rnd.uniform(-5, 5), rnd.uniform(-25, 25))
    # Blocs cassés, groupés près des amas
    for k in range(14):
        a = rnd.choice((250.0, 250.0, 318.0, 140.0, 25.0)) + rnd.gauss(0, 13)
        r = rnd.uniform(2.6, 4.1)
        if near_stirrup(a, 9.0) and r > 3.0:
            continue
        sz = rnd.uniform(0.16, 0.46)
        bm = bm_box((sz * rnd.uniform(0.8, 1.6), sz * rnd.uniform(0.6, 1.2), sz * rnd.uniform(0.4, 1.0)), jitter=sz * 0.16)
        bevel(bm, 0.02)
        box_uv(bm, 1.0, (k * 0.31, k * 0.17))
        z = 0.06 + 0.26 * max(0.0, 1.0 - abs(r - 3.0) / 0.9) + sz * 0.25
        emit(part, bm, "pierre", radial(a, r, z) @ Matrix.Rotation(rnd.uniform(0, 3), 4, "Z")
             @ Matrix.Rotation(rnd.uniform(-0.6, 0.6), 4, "X") @ Matrix.Rotation(rnd.uniform(-0.6, 0.6), 4, "Y"))
    # Tuyaux de cuivre arrachés : ils sortent du sol, se tordent, finissent ouverts ; un tronçon gît à côté
    for a, bend, lift in ((246.0, 0.9, 1.05), (38.0, 0.5, 1.25), (150.0, -0.9, 0.9)):
        path = [Vector((2.70, 0, -0.1)), Vector((2.80, 0.02, 0.3)), Vector((2.95, bend * 0.12, lift * 0.62)),
                Vector((3.25, bend * 0.34, lift * 0.9)), Vector((3.55, bend * 0.62, lift))]
        fine = []
        for i in range(len(path) - 1):
            for t in (0.0, 0.5):
                fine.append(path[i].lerp(path[i + 1], t))
        fine.append(path[-1])
        bm = bm_sweep(fine, circle(0.095, 8), (0, 1, 0), caps=False)
        inner = bmesh.ops.extrude_edge_only(bm, edges=[e for e in bm.edges if e.is_boundary])
        tips = [v for v in inner["geom"] if isinstance(v, bmesh.types.BMVert)]
        for v in tips:   # lèvre déchirée, rentrée vers l'intérieur (l'ouverture se lit en creux)
            v.co += Vector((rnd.uniform(-0.03, 0.03), rnd.uniform(-0.03, 0.03), rnd.uniform(-0.03, 0.03)))
        box_uv(bm, 1.0, (a * 0.03, 0))
        emit(part, bm, "cuivre", radial(a))
        for t in (1, 4):
            p = fine[t]
            d = (fine[t + 1] - fine[t - 1]).normalized()
            bm = bmesh.new()
            bmesh.ops.create_cone(bm, cap_ends=True, segments=8, radius1=0.14, radius2=0.14, depth=0.08)
            bevel(bm, 0.014)
            box_uv(bm, 2.0)
            emit(part, bm, "acier", radial(a) @ Matrix.Translation(p) @ Vector((0, 0, 1)).rotation_difference(d).to_matrix().to_4x4())
    bm = bm_sweep([Vector((0, -0.6, 0)), Vector((0, 0.0, 0.0)), Vector((0, 0.6, 0))], circle(0.095, 8), (1, 0, 0), caps=False)
    box_uv(bm)
    emit(part, bm, "cuivre", radial(318.0, 4.2, 0.10) @ Matrix.Rotation(0.5, 4, "Z") @ Matrix.Rotation(0.07, 4, "X"))


# --- Carotte -----------------------------------------------------------------------------------------------------------

def core():
    """Colonne de ROCHE en strates : 8 tronçons d'épaisseurs inégales, joints inclinés et irréguliers (ouverts par
    endroits, fermés ailleurs : la Faille affleure en fissures, jamais en anneaux), éclats plans, sommet cassé."""
    total = sum(CORE_SEGMENTS)
    z_bottom = CORE_TOP - total
    na = 48
    two_pi = 2 * math.pi

    def tilt():
        ang, m = rnd.uniform(0, two_pi), rnd.uniform(0.04, 0.13)
        return (math.cos(ang) * m, math.sin(ang) * m)

    joints = [tilt() for _ in range(len(CORE_SEGMENTS) + 1)]
    joints[0] = (0.0, 0.0)

    def gap(a, zj):
        """Ouverture (m) du joint à la hauteur `zj` vers l'angle `a` : 0 sur un bon tiers du tour (roche jointive)."""
        n = noise.noise(Vector((math.cos(a) * 1.5, math.sin(a) * 1.5, zj * 3.1)))
        return max(0.0, -0.005 + 0.13 * n)

    layers = []
    z = z_bottom
    while z < CORE_TOP:
        th = rnd.choice((0.05, 0.08, 0.12, 0.2, 0.3, 0.42)) * rnd.uniform(0.8, 1.2)
        layers.append((z, min(z + th, CORE_TOP), rnd.uniform(-0.12, 0.05), rnd.random()))
        z += th
    break_a = math.radians(250.0)   # côté haut de la cassure du sommet (vers l'avant)
    z_hi = CORE_TOP
    for s, height in enumerate(CORE_SEGMENTS):
        z_lo = z_hi - height
        top = s == 0
        t_top, t_bot = joints[s], joints[s + 1]
        seed = Vector((s * 7.3, s * 1.9, 0.0))
        # Éclats : plans de cassure qui entament le fût sur une partie de la hauteur
        spalls = [(rnd.uniform(0, two_pi), rnd.uniform(0.10, 0.36), rnd.uniform(-0.1, 0.7), rnd.uniform(0.2, 0.8))
                  for _ in range(rnd.randint(7, 10))]
        shift = Vector((rnd.uniform(-0.09, 0.09), rnd.uniform(-0.09, 0.09), 0.0))   # tronçon désaxé
        # Fissures : chemins sinueux d'un joint à l'autre (la lumière y passe quand la pression monte)
        walks = []
        for _ in range(rnd.randint(2, 3)):
            walks.append([rnd.uniform(0, na), rnd.uniform(-0.6, 0.6)])
        rows = [(0.0, "rim_b", 0.0, 0.5), (0.07 / height, "lip_b", 0.0, 0.5)]
        for (la, lb, off, tone) in layers:
            a, b = max(la, z_lo + 0.10), min(lb, z_hi - 0.10)
            if b - a < 0.025:
                continue
            rows.append(((a + 0.01 - z_lo) / height, "body", off, tone))
            rows.append(((b - 0.01 - z_lo) / height, "body", off, tone))
        rows.append((1.0 - 0.07 / height, "lip_t", 0.0, 0.5))
        rows.append((1.0, "rim_t", 0.0, 0.5))
        bm = bmesh.new()
        layer = col(bm)
        uv = bm.loops.layers.uv.verify()
        grid = []
        heights = []
        for ri, (f, kind, off, tone) in enumerate(rows):
            ring_v = []
            for w in walks:
                w[0] += w[1] + rnd.uniform(-0.9, 0.9)
            for k in range(na):
                a = two_pi * k / na
                d = Vector((math.cos(a), math.sin(a), 0.0))
                zz = z_lo + f * height
                tz = ((t_bot[0] * (1 - f) + t_top[0] * f) * d.x + (t_bot[1] * (1 - f) + t_top[1] * f) * d.y) * CORE_R
                g_b, g_t = gap(a, z_lo), (0.0 if top else gap(a, z_hi))
                p = d * CORE_R + Vector((0, 0, zz))
                lobe = 0.16 * noise.noise(d * 1.3 + seed) + 0.08 * noise.noise(d * 3.1 + seed * 0.7)   # contour non circulaire
                base_r = CORE_R * (1.0 + lobe) + 0.05 * noise.noise(p * Vector((3.0, 3.0, 7.0)) + seed)
                r = base_r + off
                seam = 0.0
                ao = 1.0
                if kind == "rim_b":
                    zz += g_b / 2
                    r = base_r - 0.04 - 0.6 * g_b + 0.03 * noise.noise(p * 2.0)
                    seam, ao = min(1.0, g_b / 0.07), 0.35
                elif kind == "lip_b":
                    zz += g_b / 2
                    r -= 0.02
                    seam, ao = 0.45 * min(1.0, g_b / 0.07), 0.7
                elif kind == "rim_t" and not top:
                    zz -= g_t / 2
                    r = base_r - 0.04 - 0.6 * g_t + 0.03 * noise.noise(p * 2.0)
                    seam, ao = min(1.0, g_t / 0.07), 0.35
                elif kind == "lip_t" and not top:
                    zz -= g_t / 2
                    r -= 0.02
                    seam, ao = 0.45 * min(1.0, g_t / 0.07), 0.7
                for (a_c, depth, fa, span) in spalls:
                    if fa <= f <= fa + span:
                        da = (a - a_c + math.pi) % two_pi - math.pi
                        dpl = CORE_R - depth
                        if abs(da) < math.acos(dpl / (CORE_R + 0.06)):
                            r = min(r, dpl / math.cos(da))
                for w in walks:
                    dk = abs((k - w[0] + na / 2) % na - na / 2)
                    if dk < 1.0:
                        seam = max(seam, 0.9 * (1.0 - dk))
                        r -= 0.08 * (1.0 - dk)   # la fissure est en creux
                if top and kind in ("rim_t", "lip_t"):   # sommet cassé : un côté plus haut, bord déchiqueté
                    zz += 0.42 * max(0.0, math.cos(a - break_a)) ** 1.5 + 0.12 * noise.noise(p * 2.3)
                r = min(max(r, CORE_R - 0.42), R_IN - 0.20)   # reste dans l'alésage, couvre la colonne de lumière
                v = bm.verts.new((d.x * r + shift.x, d.y * r + shift.y, zz + tz - z_lo))
                v[layer] = (tone, ao * (0.8 + 0.2 * (off + 0.12) / 0.17), seam, 1.0)
                ring_v.append(v)
            grid.append(ring_v)
            heights.append(z_lo + f * height)
        for i in range(len(grid) - 1):
            for k in range(na):
                k1 = (k + 1) % na
                f = bm.faces.new([grid[i][k], grid[i][k1], grid[i + 1][k1], grid[i + 1][k]])
                for lp, (ii, kk) in zip(f.loops, ((i, k), (i, k + 1), (i + 1, k + 1), (i + 1, k))):
                    lp[uv].uv = (kk / na * two_pi * CORE_R, heights[ii])

        def cap(ring_v, up):
            """Calotte : plate et sombre dans un joint ; au sommet, un cône brisé désaxé, à facettes."""
            broken = up and top
            peak = Vector((math.cos(break_a) * CORE_R * 0.38, math.sin(break_a) * CORE_R * 0.38, 0.0))
            prev = ring_v
            faces = []
            for fr in ((0.82, 0.6, 0.38, 0.18) if broken else (0.5,)):
                cur = []
                for k in range(na):
                    src = ring_v[k].co
                    p = Vector((src.x * fr, src.y * fr, 0.0))
                    zt = src.z * (fr if broken else 1.0) + (0.0 if broken else (-0.03 if up else 0.03))
                    if broken:
                        zt = src.z - (1 - fr) * 0.25 + 0.62 * max(0.0, 1.0 - (p - peak).length / (CORE_R * 0.75)) ** 1.3
                        zt += 0.11 * noise.noise(p * 3.1 + Vector((0, 0, 9.0))) + (0.09 if (k // 3 + int(fr * 10)) % 2 else -0.04)
                    v = bm.verts.new((p.x, p.y, zt))
                    v[layer] = (0.1 + 0.25 * rnd.random(), 0.6 if broken else 0.3, 0.0, 1.0)
                    cur.append(v)
                for k in range(na):
                    k1 = (k + 1) % na
                    q = [prev[k], prev[k1], cur[k1], cur[k]]
                    faces.append(bm.faces.new(q if up else list(reversed(q))))
                prev = cur
            zc = sum(v.co.z for v in prev) / na + (0.12 if broken else 0.0)
            c = bm.verts.new((peak.x * 0.5 if broken else 0.0, peak.y * 0.5 if broken else 0.0, zc))
            c[layer] = (0.2, 0.6 if broken else 0.3, 0.0, 1.0)
            for k in range(na):
                k1 = (k + 1) % na
                tri = [prev[k], prev[k1], c]
                faces.append(bm.faces.new(tri if up else list(reversed(tri))))
            for f in faces:
                for lp in f.loops:
                    lp[uv].uv = (lp.vert.co.x + 3.0, lp.vert.co.y + 3.0)

        cap(grid[-1], True)
        cap(grid[0], False)
        ob = emit("carotte_%d" % s, bm, "roche")
        ob.data.set_sharp_from_angle(angle=math.radians(26.0))
        ob.matrix_world = Matrix.Translation((0, 0, z_lo))
        z_hi = z_lo
    # Colonne de lumière intérieure (vue par les joints ouverts)
    prof = [(CORE_R - 0.52, z_bottom, 0.0), (CORE_R - 0.52, CORE_TOP - 0.25, 0.0)]
    bm = bm_lathe(prof, segs=24, closed_prof=False)
    cyl_uv(bm, CORE_R)
    emit("faille", bm, "faille")


# --- Occlusion cuite ---------------------------------------------------------------------------------------------------

def hemisphere(n):
    out = []
    r = random.Random(7)
    while len(out) < n:
        v = Vector((r.uniform(-1, 1), r.uniform(-1, 1), r.uniform(0.05, 1)))
        if 0.05 < v.length <= 1.0:
            out.append(v.normalized())
    return out


def bake_ao(targets, occluders, dist=1.3, rays=18, ground=True):
    """Occlusion ambiante par sommet (Col.V) : rayons sur l'hémisphère, contre `occluders` et le sol."""
    verts, polys = [], []
    for ob in occluders:
        base = len(verts)
        mw = ob.matrix_world
        verts.extend(mw @ v.co for v in ob.data.vertices)
        polys.extend(tuple(base + i for i in p.vertices) for p in ob.data.polygons)
    if ground:
        base = len(verts)
        verts.extend(Vector(p) for p in ((-9, -9, 0), (9, -9, 0), (9, 9, 0), (-9, 9, 0)))
        polys.append((base, base + 1, base + 2, base + 3))
    tree = BVHTree.FromPolygons(verts, polys)
    dirs = hemisphere(rays)
    for ob in targets:
        me = ob.data
        attr = me.color_attributes["Col"]
        mw = ob.matrix_world
        rot = mw.to_3x3()
        normals = [v.normal.copy() for v in me.vertices]
        for i, v in enumerate(me.vertices):
            n = (rot @ normals[i]).normalized()
            o = mw @ v.co + n * 0.02
            q = Vector((0, 0, 1)).rotation_difference(n)
            occ = 0.0
            for d in dirs:
                hit = tree.ray_cast(o, q @ d, dist)
                if hit[0] is not None:
                    occ += 1.0 - hit[3] / dist
            c = attr.data[i].color
            ao = max(0.0, 1.0 - 1.5 * occ / rays)
            attr.data[i].color = (c[0], min(c[1], ao), c[2], 1.0)


# --- Assemblage et export ----------------------------------------------------------------------------------------------

def join_parts():
    out = {}
    for part, obs in PARTS.items():
        bpy.ops.object.select_all(action="DESELECT")
        for ob in obs:
            ob.select_set(True)
        bpy.context.view_layer.objects.active = obs[0]
        if len(obs) > 1:
            bpy.ops.object.join()
        ob = bpy.context.view_layer.objects.active
        ob.name = part
        ob.data.name = part
        ob.data.color_attributes.active_color = ob.data.color_attributes["Col"]
        ob.data.color_attributes.render_color_index = ob.data.color_attributes.find("Col")
        if not part.startswith("carotte") and part != "faille":
            mod = ob.modifiers.new("wn", "WEIGHTED_NORMAL")
            mod.keep_sharp = False
            mod.weight = 60
            bpy.ops.object.modifier_apply(modifier=mod.name)
        if part in ORIGINS:   # pivot d'animation : l'origine de l'objet passe au pied de la pièce
            ob.data.transform(ORIGINS[part].inverted())
            ob.matrix_world = ORIGINS[part]
        out[part] = ob
    return out


def build():
    reset()
    ring(LOW[0], LOW[1], 0.13)
    ring(HIGH[0], HIGH[1], 0.11)
    arcade()
    teeth()
    cresting()
    crown_rivets()
    plates()
    for a in STIRRUPS:
        stirrup(a)
    pit()
    core()
    obs = join_parts()
    bpy.context.view_layer.update()
    plaques = [o for p, o in obs.items() if p.startswith("plaque")]
    bake_ao([obs["couronne"]], [obs["couronne"]])   # les plaques gardent leur cuivre clair (pas d'occlusion cuite)
    piles = [o for p, o in obs.items() if p.startswith(("etrier", "fleche"))]
    bake_ao(piles, piles + [obs["couronne"], obs["dalles"]])
    bake_ao([obs["dalles"]], [obs["dalles"], obs["couronne"]] + piles, dist=1.0)
    tris = {p: sum(len(pl.vertices) - 2 for pl in o.data.polygons) for p, o in obs.items()}
    total = sum(tris.values())
    groups = {}
    for p, t in tris.items():
        groups[p.split("_")[0]] = groups.get(p.split("_")[0], 0) + t
    print("TRIANGLES", total, groups)
    assert total < MAX_TRIS, "budget de triangles dépassé : %d" % total
    os.makedirs(os.path.dirname(OUT), exist_ok=True)
    bpy.ops.export_scene.gltf(filepath=OUT, export_format="GLB", export_yup=True, export_apply=False,
                              export_materials="EXPORT", export_vertex_color="ACTIVE",
                              export_all_vertex_colors=False, export_active_vertex_color_when_no_material=True,
                              export_tangents=False, export_normals=True)
    print("EXPORT", OUT, os.path.getsize(OUT) // 1024, "Ko")


if __name__ == "__main__":
    build()
