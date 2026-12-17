"""Le Fanal du mode Débordement : une TOUR-LANTERNE gothique par équipe (choix de Juan David du 2026-12-17, à la place
de la Foreuse « La Remontée »). Mêmes règles, autre lecture :
  - la FLAMME est posée sur une nacelle qui glisse dans la tour : à 100 % de PV elle brûle dans la lanterne au sommet,
    puis elle DESCEND dans la cage de piliers à mesure que les PV baissent ; à 0 elle s'éteint au pied ;
  - la FAILLE (violet) monte le long de la pierre avec la pression de la moitié : des veines qui grimpent depuis le socle.
  Les deux lumières vont l'une vers l'autre : la partie se lit de loin, sans texte.

Pièces SÉPARÉES (nœuds du GLB, lus par `src/gameplay/pvp/fanal_look.gd`) :
  tour                fixe : socle à degrés, cage de 8 piliers, bandeaux, arcs brisés, rails de la nacelle (pierre, fonte)
  lanterne            fixe : chambre de la lanterne, meneaux de fer, corniche de cuivre, galerie, gâbles (pierre, fonte, cuivre)
  fleche              flèche octogonale à crochets et épi de faîtage ; origine à sa base (penche aux derniers PV, tombe à 0)
  vitre_00 … 15       vitraux de la lanterne, origine à leur bord haut (ils se fendent puis tombent avec les PV)
  contrefort_0 … 2    contreforts, origine au pied
  pinacle_0 … 2       pinacles des contreforts, origine à leur base (brisés aux paliers de PV)
  jauge_<c>_<n>       tablettes de runes des contreforts (n = 0…3 : 25, 50, 75, 100 % de la montée de la Faille)
  nacelle             berceau de fer de la flamme, origine au point où naît la flamme (il glisse sur ses rails)
  gravats             fixes : blocs et éclats au pied du socle

Repères : 1 = 1 m, origine au sol au centre, Z vers le haut ici (Y dans Godot), l'avant (côté arène) vers -Y ici (+Z
dans Godot). Matériaux nommés, sans texture : le jeu pose ses matières PBR (textures CC0 de `assets/textures/pbr/`).
UV en mètres. Couleur de sommet « Col » : R = arête usée (biseaux), V = occlusion cuite.

Lancement : python3 tools/blender/pvp/build_fanal.py
Sortie : assets/models/pvp/prp_fanal.glb
"""
import math
import os
import random

import bpy
import bmesh  # après bpy
from mathutils import Matrix, Vector
from mathutils.bvhtree import BVHTree

ROOT = os.path.abspath(os.path.join(os.path.dirname(__file__), "..", "..", ".."))
OUT = os.path.join(ROOT, "assets", "models", "pvp", "prp_fanal.glb")
MATS = ["pierre", "fonte", "cuivre", "acier", "verre", "deblais", "jauge"]
MAX_TRIS = 60000

# --- Cotes (m) ---------------------------------------------------------------------------------------------------------
SEGS = 8                     # la tour est octogonale
OCT = 22.5                   # rotation : un pan face à chaque axe (l'avant -Y regarde un pan)
SOCLE = ((3.15, 0.0, 0.26), (2.78, 0.26, 0.52), (2.42, 0.52, 0.78))   # degrés : rayon, bas, haut
PIER_R0, PIER_R1 = 1.52, 1.34          # rayon de la cage au pied et sous la lanterne
CAGE = (0.78, 7.15)                     # bas et haut de la cage de piliers
COURSES = (0.78, 2.95, 5.05, 7.0)       # bandeaux (bas)
COURSE_H = 0.17
LANTERN = (7.17, 9.42)                  # chambre de la lanterne
LANTERN_R = 1.62
SPIRE = (9.68, 12.35)                   # flèche
BUTTRESSES = (90.0, 210.0, 330.0)       # degrés ; mêmes angles que la collision (arena_debordement.json)
RAIL_R = 0.46
GAUGE_Z = (1.25, 2.35, 3.45, 4.55)      # tablettes de runes (25, 50, 75, 100 % de la montée de la Faille)

PARTS = {}
ORIGINS = {}
rnd = random.Random(1712)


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
    uv = bm.loops.layers.uv.verify()
    bm.normal_update()
    for f in bm.faces:
        n = f.normal
        ax = max(range(3), key=lambda i: abs(n[i]))
        for lp in f.loops:
            c = lp.vert.co
            p = (c.y, c.z) if ax == 0 else ((c.x, c.z) if ax == 1 else (c.x, c.y))
            lp[uv].uv = (p[0] * scale + off[0], p[1] * scale + off[1])


def bevel(bm, width, angle=0.45, edge=1.0):
    """Biseaute les arêtes vives (2 segments) et marque le fil du biseau dans Col.R (arête usée)."""
    layer = col(bm)
    if width <= 0.0:
        return
    bm.normal_update()
    edges = [e for e in bm.edges if e.is_manifold and e.calc_face_angle(0.0) > angle]
    if not edges:
        return
    res = bmesh.ops.bevel(bm, geom=edges, offset=width, offset_type="OFFSET", segments=2, profile=0.5,
                          affect="EDGES", clamp_overlap=True)
    faces = set(res["faces"])
    for v in res["verts"]:
        if v.link_faces and all(f in faces for f in v.link_faces):
            v[layer] = (edge, 1.0, 0.0, 1.0)


def emit(part, bm, mat, mtx=None, smooth=True):
    col(bm)
    if mtx is not None:
        bm.transform(mtx)
    bm.normal_update()
    for f in bm.faces:
        f.smooth = smooth
    me = bpy.data.meshes.new(part)
    bm.to_mesh(me)
    bm.free()
    me.materials.append(bpy.data.materials[mat])
    ob = bpy.data.objects.new(part, me)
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
    """Prisme : polygone plan `points` extrudé de `vec`."""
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


def bm_sweep(path, section, ref, caps=True):
    """Balaye le polygone `section` [(a, b)] le long de `path` ; `ref` donne l'axe « a »."""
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


def bm_lathe(prof, segs=SEGS, rot=OCT):
    """Révolution octogonale (par défaut) du profil fermé [(r, z)] : r = rayon de l'APOTHÈME (pan plat)."""
    bm = bmesh.new()
    grid = []
    k_r = 1.0 / math.cos(math.pi / segs) if segs <= 12 else 1.0
    for k in range(segs):
        a = math.radians(rot) + 2 * math.pi * k / segs
        grid.append([bm.verts.new((math.cos(a) * r * k_r, math.sin(a) * r * k_r, z)) for r, z in prof])
    n = len(prof)
    for k in range(segs):
        k1 = (k + 1) % segs
        for i in range(n):
            i1 = (i + 1) % n
            bm.faces.new([grid[k][i], grid[k1][i], grid[k1][i1], grid[k][i1]])
    bmesh.ops.recalc_face_normals(bm, faces=bm.faces)
    return bm


def circle(r, n):
    return [(math.cos(2 * math.pi * k / n) * r, math.sin(2 * math.pi * k / n) * r) for k in range(n)]


def rect(a, b):
    return [(-a / 2, -b / 2), (a / 2, -b / 2), (a / 2, b / 2), (-a / 2, b / 2)]


def cone(r0, r1, h, segs=4, rot=45.0):
    bm = bmesh.new()
    bmesh.ops.create_cone(bm, cap_ends=True, segments=segs, radius1=r0, radius2=r1, depth=h)
    bm.transform(Matrix.Translation((0, 0, h / 2)) @ Matrix.Rotation(math.radians(rot), 4, "Z"))
    return bm


def ogive(span, rise_k=1.0, n=7):
    """Points (u, v) d'un arc brisé de portée `span` (équilatéral si rise_k = 1), du pied gauche au pied droit."""
    r = span * rise_k
    c = r - span / 2                       # centre de la branche gauche, à droite de l'axe (u = +c)
    a_top = math.acos(min(1.0, c / r))     # angle de la clé, vu depuis ce centre
    pts = []
    for i in range(n + 1):
        a = math.pi - (math.pi - a_top) * i / n
        pts.append((c + r * math.cos(a), r * math.sin(a)))
    pts[-1] = (0.0, pts[-1][1])
    return pts + [(-u, v) for u, v in reversed(pts[:-1])]


def face_frame(k, r, z):
    """Repère du pan `k` de l'octogone (apothème `r`) : X = normale sortante, Y = le long du pan, Z = haut."""
    return radial(OCT + 45.0 * k + 22.5, r, z)


def pier_r(z):
    t = (z - CAGE[0]) / (CAGE[1] - CAGE[0])
    return PIER_R0 + (PIER_R1 - PIER_R0) * max(0.0, min(1.0, t))


# --- Tour --------------------------------------------------------------------------------------------------------------

def socle():
    """Socle octogonal à trois degrés, blocs appareillés (joints creusés par des blocs séparés légèrement décalés)."""
    for r, z0, z1 in SOCLE:
        bm = bm_lathe([(r - 0.55, z0), (r, z0), (r, z1 - 0.06), (r - 0.06, z1), (r - 0.55, z1)])
        bevel(bm, 0.02, angle=0.3)
        box_uv(bm, 1.0)
        emit("tour", bm, "pierre")
    # Dalle du sol de la cage (sans elle, on voyait l'intérieur creux des degrés) et grille ronde sous la flamme
    r_top = SOCLE[-1][0]
    bm = cone((r_top - 0.3) / math.cos(math.pi / 8), (r_top - 0.3) / math.cos(math.pi / 8), 0.06, 8, OCT)
    box_uv(bm, 1.0)
    emit("tour", bm, "pierre", Matrix.Translation((0, 0, SOCLE[-1][2] - 0.05)))
    for k in range(9):
        y = -0.8 + 0.2 * k
        w = 2 * math.sqrt(max(0.0, 0.85 ** 2 - y * y))
        if w < 0.1:
            continue
        bm = bm_box((w, 0.05, 0.05))
        box_uv(bm, 2.0)
        emit("tour", bm, "fonte", Matrix.Translation((0, y, SOCLE[-1][2] + 0.02)))
    bm = bm_lathe([(0.82, SOCLE[-1][2]), (0.95, SOCLE[-1][2]), (0.95, SOCLE[-1][2] + 0.07), (0.82, SOCLE[-1][2] + 0.07)], segs=16, rot=0.0)
    box_uv(bm, 2.0)
    emit("tour", bm, "fonte")
    # Assises : blocs en saillie légère sur le premier degré (ressauts irréguliers, la pierre n'est pas un aplat)
    for k in range(8):
        for j in range(3):
            w = rnd.uniform(0.55, 0.85)
            bm = bm_box((0.12, w, rnd.uniform(0.16, 0.2)), 0.008)
            bevel(bm, 0.018)
            box_uv(bm, 1.0, (k * 0.3, j * 0.2))
            emit("tour", bm, "pierre", face_frame(k, SOCLE[0][0] + 0.03, 0.12) @ Matrix.Translation((0, (j - 1) * 0.92, 0)))


def piers():
    """Cage de 8 piliers à colonnettes engagées, du socle à la lanterne : la flamme se voit entre eux."""
    z0, z1 = CAGE
    for k in range(8):
        a = math.radians(OCT + 45.0 * k)
        dr = Vector((math.cos(a), math.sin(a), 0))
        tg = Vector((-dr.y, dr.x, 0))
        # pilier principal : section en losange chanfreiné, effilé vers le haut
        sec = [(0.17, 0.0), (0.07, 0.12), (-0.12, 0.10), (-0.16, 0.0), (-0.12, -0.10), (0.07, -0.12)]
        bm = bmesh.new()
        rings = []
        for z in (z0, (z0 + z1) / 2, z1):
            c = dr * (pier_r(z) / math.cos(math.pi / 8)) + Vector((0, 0, z))
            rings.append([bm.verts.new(c + dr * s0 + tg * s1) for s0, s1 in sec])
        for i in range(2):
            for j in range(len(sec)):
                j1 = (j + 1) % len(sec)
                bm.faces.new([rings[i][j], rings[i][j1], rings[i + 1][j1], rings[i + 1][j]])
        bm.faces.new(list(reversed(rings[0])))
        bm.faces.new(rings[-1])
        bmesh.ops.recalc_face_normals(bm, faces=bm.faces)
        bevel(bm, 0.025, angle=0.3)
        box_uv(bm, 1.0, (k * 0.41, 0.0))
        emit("tour", bm, "pierre")
        # colonnette engagée sur la face extérieure, avec bague à chaque bandeau
        path = [dr * (pier_r(z) / math.cos(math.pi / 8) + 0.19) + Vector((0, 0, z)) for z in (z0 + 0.05, z1 - 0.05)]
        bm = bm_sweep(path, circle(0.055, 6), tuple(tg))
        box_uv(bm, 2.0)
        emit("tour", bm, "pierre")


def courses():
    """Bandeaux octogonaux (larmier saillant) et arcs brisés sous chacun, sur les 8 pans."""
    for zc in COURSES:
        r = pier_r(zc) + 0.30
        bm = bm_lathe([(r - 0.55, zc), (r - 0.05, zc), (r, zc + 0.05), (r, zc + COURSE_H - 0.03),
                       (r - 0.04, zc + COURSE_H), (r - 0.55, zc + COURSE_H)])
        bevel(bm, 0.015, angle=0.3)
        box_uv(bm, 1.0, (zc, 0.0))
        emit("tour", bm, "pierre")
    for t in range(3):
        top = COURSES[t + 1]
        for k in range(8):
            r = pier_r(top)
            side = 2 * (r + 0.05) * math.tan(math.pi / 8)
            span = side - 0.30
            pts = ogive(span, 1.0, 6)
            rise = max(v for _, v in pts)
            z_spring = top - rise - 0.04
            path = [Vector((0.06, u, z_spring + v)) for u, v in pts]
            bm = bm_sweep(path, rect(0.16, 0.13), (1, 0, 0))
            bevel(bm, 0.015, angle=0.3)
            box_uv(bm, 1.0, (k * 0.2, t * 0.5))
            emit("tour", bm, "pierre", face_frame(k, r, 0.0))
            # clé de voûte en saillie
            bm = bm_box((0.2, 0.12, 0.2), 0.006)
            bevel(bm, 0.02)
            box_uv(bm, 2.0)
            emit("tour", bm, "pierre", face_frame(k, r + 0.06, z_spring + rise + 0.02))


def rails():
    """Trois rails de fer où glisse la nacelle, entretoisés à chaque bandeau."""
    for i, a in enumerate((30.0, 150.0, 270.0)):
        m = radial(a)
        bm = bm_sweep([Vector((RAIL_R, 0, CAGE[0])), Vector((RAIL_R, 0, LANTERN[1] - 0.1))], rect(0.07, 0.11), (1, 0, 0))
        bevel(bm, 0.012)
        box_uv(bm, 1.0, (i * 0.3, 0))
        emit("tour", bm, "fonte", m)
        for zc in COURSES[1:]:
            r_in = pier_r(zc) - 0.25
            bm = bm_sweep([Vector((RAIL_R + 0.03, 0, zc + 0.08)), Vector((r_in, 0, zc + 0.08))], rect(0.05, 0.06), (0, 1, 0))
            box_uv(bm, 1.0)
            emit("tour", bm, "fonte", m)


def lantern():
    """Chambre de la lanterne : galerie en encorbellement, meneaux de fer, vitraux (pièces à part), corniche de cuivre,
    gâbles ajourés au pied de la flèche."""
    z0, z1 = LANTERN
    # galerie : dalle débordante sur corbeaux
    bm = bm_lathe([(0.9, z0 - 0.08), (1.95, z0 - 0.08), (2.0, z0), (2.0, z0 + 0.1), (0.9, z0 + 0.1)])
    bevel(bm, 0.015, angle=0.3)
    box_uv(bm, 1.0)
    emit("lanterne", bm, "pierre")
    for k in range(16):
        a = OCT + 22.5 * k
        bm = bm_extrude([Vector((1.30, -0.08, z0 - 0.08)), Vector((1.92, -0.08, z0 - 0.08)), Vector((1.92, -0.08, z0 - 0.2)),
                         Vector((1.30, -0.08, z0 - 0.55))], (0, 0.16, 0))
        bevel(bm, 0.012)
        box_uv(bm, 2.0)
        emit("lanterne", bm, "pierre", radial(a))
    # garde-corps de fer : main courante et barreaux
    bm = bm_lathe([(1.88, z0 + 0.55), (1.94, z0 + 0.55), (1.94, z0 + 0.6), (1.88, z0 + 0.6)])
    box_uv(bm, 2.0)
    emit("lanterne", bm, "fonte")
    for k in range(32):
        a = math.radians(OCT + 11.25 * k)
        r = 1.91
        p = Vector((math.cos(a) * r, math.sin(a) * r, 0))
        bm = bm_sweep([p + Vector((0, 0, z0 + 0.1)), p + Vector((0, 0, z0 + 0.55))], circle(0.018, 4), (1, 0, 0))
        box_uv(bm, 3.0)
        emit("lanterne", bm, "fonte")
    # meneaux : 8 montants de fer, tête en crochet
    for k in range(8):
        a = math.radians(OCT + 45.0 * k)
        dr = Vector((math.cos(a), math.sin(a), 0))
        c = dr * (LANTERN_R / math.cos(math.pi / 8))
        bm = bm_sweep([c + Vector((0, 0, z0 + 0.1)), c + Vector((0, 0, z1))], rect(0.13, 0.15), tuple(dr))
        bevel(bm, 0.018)
        box_uv(bm, 1.0, (k * 0.3, 0))
        emit("lanterne", bm, "fonte")
    # traverses (entre les deux rangs de vitraux) et seuil
    for zc in (z0 + 0.1, z0 + 1.12):
        bm = bm_lathe([(LANTERN_R - 0.06, zc), (LANTERN_R + 0.05, zc), (LANTERN_R + 0.05, zc + 0.08), (LANTERN_R - 0.06, zc + 0.08)])
        bevel(bm, 0.01, angle=0.3)
        box_uv(bm, 2.0)
        emit("lanterne", bm, "fonte")
    # corniche : pierre et cuivre (le seul cuivre de la tour : arêtes ambrées)
    bm = bm_lathe([(0.0, z1), (LANTERN_R + 0.18, z1), (LANTERN_R + 0.28, z1 + 0.1), (LANTERN_R + 0.28, z1 + 0.2), (0.0, z1 + 0.2)])
    bevel(bm, 0.015, angle=0.3)
    box_uv(bm, 1.0)
    emit("lanterne", bm, "pierre")
    bm = bm_lathe([(LANTERN_R + 0.10, z1 + 0.2), (LANTERN_R + 0.22, z1 + 0.2), (LANTERN_R + 0.22, z1 + 0.27), (LANTERN_R + 0.10, z1 + 0.27)])
    bevel(bm, 0.01, angle=0.3)
    box_uv(bm, 2.0)
    emit("lanterne", bm, "cuivre")
    # gâbles : un triangle ajouré par pan, au pied de la flèche, avec fleuron
    for k in range(8):
        r = LANTERN_R + 0.14
        side = 2 * r * math.tan(math.pi / 8)
        w = side * 0.5
        h = 0.95
        bm = bm_extrude([Vector((0, -w, 0)), Vector((0, w, 0)), Vector((0, 0.0, h))], (-0.14, 0, 0))
        bevel(bm, 0.015)
        box_uv(bm, 1.0, (k * 0.2, 0))
        emit("lanterne", bm, "pierre", face_frame(k, r, z1 + 0.27))
        bm = cone(0.06, 0.005, 0.32)
        box_uv(bm, 3.0)
        emit("lanterne", bm, "pierre", face_frame(k, r - 0.07, z1 + 0.27 + h))
        # crochets sur les rampants
        for s in (-1, 1):
            for t in (0.3, 0.6):
                bm = cone(0.035, 0.004, 0.14)
                box_uv(bm, 3.0)
                emit("lanterne", bm, "pierre", face_frame(k, r - 0.07, z1 + 0.27 + h * t + 0.05) @ Matrix.Translation((0, s * w * (1 - t), 0))
                     @ Matrix.Rotation(s * -0.9, 4, "X"))


def panes():
    """16 vitraux (2 par pan), origine au bord haut : ils pendent puis tombent avec les PV."""
    z0 = LANTERN[0]
    rows = ((z0 + 0.2, z0 + 1.1, False), (z0 + 1.22, LANTERN[1] - 0.05, True))
    idx = 0
    for row, (lo, hi, pointed) in enumerate(rows):
        for k in range(8):
            r = LANTERN_R - 0.01
            side = 2 * r * math.tan(math.pi / 8)
            w = side / 2 - 0.09
            pts = [Vector((0, -w, lo)), Vector((0, w, lo))]
            if pointed:
                arc = ogive(2 * w, 1.0, 5)
                top0 = hi - max(v for _, v in arc)
                pts = [Vector((0, -w, lo)), Vector((0, w, lo)), Vector((0, w, top0))] + \
                      [Vector((0, u, top0 + v)) for u, v in reversed(arc[1:-1])] + [Vector((0, -w, top0))]
            else:
                pts += [Vector((0, w, hi)), Vector((0, -w, hi))]
            bm = bm_extrude(pts, (0.025, 0, 0))
            # plomb : quadrillage en losanges, gravé dans les UV (le jeu le dessine) ; UV en mètres
            box_uv(bm, 1.0)
            name = "vitre_%02d" % idx
            m = face_frame(k, r, 0.0)
            emit(name, bm, "verre", m)
            ORIGINS[name] = m @ Matrix.Translation((0, 0, hi))
            idx += 1


def spire():
    """Flèche octogonale à crochets, épi de faîtage de cuivre ; origine à sa base."""
    z0, z1 = SPIRE
    ORIGINS["fleche"] = Matrix.Translation((0, 0, z0))
    r0 = LANTERN_R + 0.05
    bm = cone(r0 / math.cos(math.pi / 8), 0.06, z1 - z0 + 0.02, 8, OCT)
    box_uv(bm, 1.0)
    emit("fleche", bm, "pierre")
    # arêtiers et crochets
    for k in range(8):
        a = math.radians(OCT + 45.0 * k)
        dr = Vector((math.cos(a), math.sin(a), 0)) / math.cos(math.pi / 8)
        p0 = dr * r0 + Vector((0, 0, z0))
        p1 = dr * 0.06 + Vector((0, 0, z1))
        bm = bm_sweep([p0 + dr * 0.03, p1 + dr * 0.02], rect(0.07, 0.07), (0, 0, 1))
        box_uv(bm, 2.0)
        emit("fleche", bm, "pierre")
        for i in range(1, 6):
            t = i / 6.4
            p = p0.lerp(p1, t) + dr * 0.04
            bm = cone(0.05 * (1 - t * 0.5), 0.004, 0.2 * (1 - t * 0.4), 4)
            box_uv(bm, 3.0)
            emit("fleche", bm, "pierre", Matrix.Translation(p) @ Matrix.Rotation(a, 4, "Z") @ Matrix.Rotation(0.7, 4, "Y"))
    # épi : boule, couronne, pointe (cuivre)
    bm = bmesh.new()
    bmesh.ops.create_uvsphere(bm, u_segments=10, v_segments=6, radius=0.13)
    box_uv(bm, 3.0)
    emit("fleche", bm, "cuivre", Matrix.Translation((0, 0, z1 + 0.05)))
    bm = cone(0.045, 0.004, 0.75, 6, 0.0)
    box_uv(bm, 3.0)
    emit("fleche", bm, "cuivre", Matrix.Translation((0, 0, z1 + 0.15)))
    for k in range(4):
        bm = cone(0.03, 0.004, 0.22, 4)
        box_uv(bm, 3.0)
        emit("fleche", bm, "cuivre", Matrix.Translation((0, 0, z1 + 0.42)) @ Matrix.Rotation(math.radians(90 * k), 4, "Z")
             @ Matrix.Rotation(math.pi / 2, 4, "Y"))


def buttress(a):
    """Un contrefort : pile à ressauts posée sur une semelle (boîte de collision), arc-boutant vers le bandeau du milieu,
    tablettes de runes (pièces à part), pinacle (pièce à part)."""
    idx = BUTTRESSES.index(a)
    part = "contrefort_%d" % idx
    pin = "pinacle_%d" % idx
    m = radial(a)
    ORIGINS[part] = radial(a, 3.62, 0.0)
    ORIGINS[pin] = radial(a, 3.55, 4.82)
    wd = 0.62

    def put(bm, mat, local=None, w=0.03, to=None):
        bevel(bm, w)
        box_uv(bm, 1.0, (a * 0.01, 0.0))
        emit(to or part, bm, mat, m @ local if local is not None else m)

    put(bm_box((1.12, 0.78, 0.28)), "pierre", Matrix.Translation((3.70, 0, 0.14)), 0.03)
    prof = [(2.70, 0.26), (4.20, 0.26), (4.20, 1.10), (4.02, 1.38), (4.02, 2.85), (3.86, 3.12), (3.86, 4.82), (3.22, 4.82),
            (3.22, 2.9), (2.70, 1.6)]
    put(bm_extrude([Vector((r, -wd / 2, z)) for r, z in prof], (0, wd, 0)), "pierre", None, 0.035)
    for z, r0, r1 in ((1.16, 2.95, 4.20), (2.92, 3.22, 4.02)):
        put(bm_box((r1 - r0 + 0.08, wd + 0.08, 0.08)), "pierre", Matrix.Translation(((r0 + r1) / 2, 0, z)), 0.02)
    # lancettes aveugles sur la face extérieure
    for z0, z1, x in ((0.45, 1.0, 4.21), (1.55, 2.6, 4.03), (3.3, 4.5, 3.87)):
        arc = ogive(0.3, 1.0, 4)
        rise = max(v for _, v in arc)
        pts = [Vector((x, -0.15, z0))] + [Vector((x, u, z1 - rise + v)) for u, v in arc] + [Vector((x, 0.15, z0))]
        put(bm_sweep(pts, rect(0.05, 0.05), (1, 0, 0)), "pierre", None, 0.0)
    # arc-boutant : du haut de la pile au bandeau à 5,05 m
    p0, p1, p2 = Vector((3.30, 0, 4.62)), Vector((2.35, 0, 4.95)), Vector((pier_r(5.1) + 0.32, 0, 5.12))
    path = [(1 - t) ** 2 * p0 + 2 * t * (1 - t) * p1 + t * t * p2 for t in [i / 9 for i in range(10)]]
    put(bm_sweep(path, rect(0.22, 0.30), (0, 1, 0)), "pierre", None, 0.025)
    p0b, p1b = Vector((3.25, 0, 3.4)), Vector((2.65, 0, 4.0))
    path = [(1 - t) ** 2 * p0b + 2 * t * (1 - t) * p1b + t * t * (p2 + Vector((0, 0, -0.18))) for t in [i / 7 for i in range(8)]]
    put(bm_sweep(path, rect(0.14, 0.18), (0, 1, 0)), "pierre", None, 0.02)
    # conduit de cuivre : un câble gainé qui monte le long de la pile jusqu'à la lanterne (la machine greffée)
    y = wd / 2 + 0.08
    path = [Vector((4.05, y, 0.28)), Vector((4.05, y, 1.2)), Vector((3.90, y, 1.5)), Vector((3.90, y, 2.9)), Vector((3.74, y, 3.2)),
            Vector((3.74, y, 4.4)), Vector((3.2, y * 0.6, 4.95)), Vector((2.2, y * 0.4, 5.5)), Vector((1.75, 0.15, 6.9))]
    bm = bm_sweep(path, circle(0.05, 6), (1, 0, 0))
    box_uv(bm, 1.0)
    emit(part, bm, "cuivre", m)
    for z in (0.7, 2.0, 3.6):
        bm = bm_box((0.1, 0.16, 0.08))
        box_uv(bm, 2.0)
        emit(part, bm, "fonte", m @ Matrix.Translation((4.02 if z < 1.3 else (3.88 if z < 3 else 3.72), y, z)))
    # tablettes de runes : la Faille les allume en montant
    for n, z in enumerate(GAUGE_Z):
        x = 4.21 if z < 1.1 else (4.03 if z < 2.85 else 3.87)
        bm = bm_box((0.06, 0.34, 0.26))
        bevel(bm, 0.015)
        box_uv(bm, 1.0, (n * 0.37, a * 0.01))
        name = "jauge_%d_%d" % (idx, n)
        emit(name, bm, "jauge", m @ Matrix.Translation((x + 0.03 if n < 3 else 3.89, 0, z if n < 3 else 4.2)))
        ORIGINS[name] = ORIGINS[part]
    # chaperon, pinacle et clochetons
    put(bm_box((0.74, 0.74, 0.12)), "pierre", Matrix.Translation((3.55, 0, 4.86)), 0.025)
    bm = bm_box((0.42, 0.42, 0.6))
    put(bm, "pierre", Matrix.Translation((3.55, 0, 5.22)), 0.02, to=pin)
    put(cone(0.33, 0.02, 1.45), "pierre", Matrix.Translation((3.55, 0, 5.52)), 0.015, to=pin)
    for sx in (-1, 1):
        for sy in (-1, 1):
            put(cone(0.07, 0.006, 0.42), "pierre", Matrix.Translation((3.55 + sx * 0.25, sy * 0.25, 4.92)), 0.0, to=pin)
    for i in range(1, 5):
        t = i / 5.2
        for k in range(4):
            ang = math.radians(45 + 90 * k)
            rr = 0.33 * (1 - t) * 1.414 * 0.72
            bm = cone(0.035, 0.003, 0.12)
            box_uv(bm, 3.0)
            emit(pin, bm, "pierre", m @ Matrix.Translation((3.55 + math.cos(ang) * rr, math.sin(ang) * rr, 5.52 + 1.45 * t))
                 @ Matrix.Rotation(ang, 4, "Z") @ Matrix.Rotation(0.8, 4, "Y"))


def cradle():
    """Nacelle de la flamme : coupe de fer à griffes, trois bras vers les rails ; origine = naissance de la flamme."""
    ORIGINS["nacelle"] = Matrix.Translation((0, 0, 0.0))
    bm = bm_lathe([(0.0, -0.32), (0.10, -0.32), (0.30, -0.08), (0.34, 0.0), (0.27, 0.0), (0.08, -0.2), (0.0, -0.2)], segs=12, rot=0.0)
    bevel(bm, 0.01, angle=0.4)
    box_uv(bm, 2.0)
    emit("nacelle", bm, "fonte")
    for k in range(6):
        a = 60.0 * k + 30.0
        pts = [Vector((0.30, 0, -0.04)), Vector((0.40, 0, 0.18)), Vector((0.34, 0, 0.42)), Vector((0.22, 0, 0.55))]
        bm = bm_sweep(pts, rect(0.04, 0.05), (0, 1, 0))
        box_uv(bm, 3.0)
        emit("nacelle", bm, "fonte", radial(a))
        bm = cone(0.03, 0.003, 0.12, 4)
        box_uv(bm, 3.0)
        emit("nacelle", bm, "fonte", radial(a) @ Matrix.Translation((0.22, 0, 0.55)) @ Matrix.Rotation(-0.9, 4, "Y"))
    for a in (30.0, 150.0, 270.0):
        bm = bm_sweep([Vector((0.3, 0, -0.12)), Vector((RAIL_R - 0.05, 0, -0.16))], rect(0.05, 0.07), (0, 1, 0))
        box_uv(bm, 3.0)
        emit("nacelle", bm, "fonte", radial(a))
        bm = bm_box((0.1, 0.2, 0.22))
        bevel(bm, 0.01)
        box_uv(bm, 3.0)
        emit("nacelle", bm, "fonte", radial(a, RAIL_R + 0.02, -0.16))
    # chaîne de la nacelle, vers le haut (quelques maillons : elle se lit, sans tout le cordage)
    for i in range(6):
        bm = bm_box((0.03, 0.08, 0.13))
        box_uv(bm, 3.0)
        emit("nacelle", bm, "acier", Matrix.Translation((0, 0, 0.75 + i * 0.12)) @ Matrix.Rotation(math.pi / 2 * (i % 2), 4, "Z"))


def rubble():
    """Gravats au pied du socle (loin de l'avant), éclats de pierre."""
    for i in range(22):
        a = rnd.uniform(0, 360)
        if 235 < a < 305:
            continue
        r = rnd.uniform(3.2, 3.9)
        s = rnd.uniform(0.12, 0.34)
        bm = bm_box((s * rnd.uniform(0.8, 1.6), s * rnd.uniform(0.8, 1.4), s * rnd.uniform(0.5, 0.9)), s * 0.12)
        bevel(bm, 0.015)
        box_uv(bm, 1.0, (i * 0.3, 0))
        emit("gravats", bm, "deblais", radial(a, r, s * 0.25) @ Matrix.Rotation(rnd.uniform(-0.4, 0.4), 4, "X"))


# --- Occlusion cuite ---------------------------------------------------------------------------------------------------

def hemisphere(n):
    out = []
    r = random.Random(7)
    while len(out) < n:
        v = Vector((r.uniform(-1, 1), r.uniform(-1, 1), r.uniform(0.05, 1)))
        if 0.05 < v.length <= 1.0:
            out.append(v.normalized())
    return out


def bake_ao(targets, occluders, dist=1.3, rays=16, ground=True):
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
        for i, v in enumerate(me.vertices):
            n = (rot @ v.normal).normalized()
            o = mw @ v.co + n * 0.02
            q = Vector((0, 0, 1)).rotation_difference(n)
            occ = 0.0
            for d in dirs:
                hit = tree.ray_cast(o, q @ d, dist)
                if hit[0] is not None:
                    occ += 1.0 - hit[3] / dist
            c = attr.data[i].color
            attr.data[i].color = (c[0], min(c[1], max(0.0, 1.0 - 1.5 * occ / rays)), c[2], 1.0)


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
        if not part.startswith("vitre"):
            mod = ob.modifiers.new("wn", "WEIGHTED_NORMAL")
            mod.keep_sharp = False
            mod.weight = 60
            bpy.ops.object.modifier_apply(modifier=mod.name)
        if part in ORIGINS:
            ob.data.transform(ORIGINS[part].inverted())
            ob.matrix_world = ORIGINS[part]
        out[part] = ob
    return out


def build():
    reset()
    socle()
    piers()
    courses()
    rails()
    lantern()
    panes()
    spire()
    for a in BUTTRESSES:
        buttress(a)
    cradle()
    rubble()
    obs = join_parts()
    bpy.context.view_layer.update()
    stone = [o for p, o in obs.items() if p.startswith(("tour", "lanterne", "contrefort", "pinacle", "fleche"))]
    bake_ao(stone, stone + [obs["gravats"]])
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
