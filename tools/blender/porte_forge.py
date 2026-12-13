"""Porte de forge enfoncée par le Contremaître (apparition C2, 2026-12-10, demande de Juan David).

Grande porte gothique de fer à deux battants, à la taille d'une arche de La Fonderie (portée 6,5 m, naissance de
l'ogive à 6 m, clé à 11 m ; arcs de rayon 0,85 × portée, comme `fonderie_decor.gd > _ogive_mesh`).

Usage :  python3 tools/blender/porte_forge.py [--apercu]
Sortie : assets/models/environment/env_porte_forge.glb (+ production/qa/evidence/porte-forge-2026-12-10/modele-*.png
avec --apercu).

Pièces (nœuds du GLB, repère Godot : face avant vers +Z, sol à y = 0, porte centrée en x = 0) :
- Cadre      : chambranle de fer riveté qui suit l'ogive, gonds, seuil, plaque de clé à l'enclume. Immobile.
- BattantG/D : un battant chacun, origine sur l'axe de ses gonds (x = ∓3,25). Clés de forme « bombe1 » (1er et 2e
               coups, bosse sous la barre) et « bombe2 » (3e coup, plus haut et plus fort) : le fer se déforme vraiment.
- BarreG/D   : les deux moitiés de la barre de fer posée en travers côté cour, origine au point de rupture (x = 0).
Matières (remplacées dans Godot par les textures PBR) : porte_fer (tôles), porte_ferrures (pentures, rivets, barre),
porte_cadre (chambranle).
"""
import math
import os
import sys

import bpy  # noqa: I001 (bpy avant bmesh)
import bmesh
from mathutils import Vector

ROOT = os.path.abspath(os.path.join(os.path.dirname(__file__), "..", ".."))
OUT = os.path.join(ROOT, "assets", "models", "environment", "env_porte_forge.glb")
PREVIEW_DIR = os.path.join(ROOT, "production", "qa", "evidence", "porte-forge-2026-12-10")

W = 6.5               # portée (pilier à pilier)
H0 = 6.0              # naissance de l'ogive
R = 0.85 * W          # rayon des arcs
CX = R - W * 0.5      # décalage des centres des arcs
APEX = H0 + math.sqrt(R * R - CX * CX)
T = 0.30              # épaisseur d'un battant
GAP = 0.018           # demi-jeu entre les battants
EDGE = 0.03           # jeu entre battant et cadre
BAR_Z = 3.3           # hauteur de la barre
BULGE1 = (0.0, 3.2, 0.55, 2.0)   # x, z, amplitude (m), rayon (m) du 1er bombement
BULGE2 = (0.0, 4.4, 0.95, 2.6)   # 3e coup


def half_width(z: float) -> float:
    """Demi-largeur de l'ouverture à la hauteur z (ogive au-dessus de H0)."""
    if z <= H0:
        return W * 0.5
    dz = z - H0
    if dz >= R:
        return 0.0
    return max(math.sqrt(max(R * R - dz * dz, 0.0)) - CX, 0.0)


def clean_scene():
    bpy.ops.wm.read_factory_settings(use_empty=True)


def material(name, color, metal, rough):
    m = bpy.data.materials.new(name)
    m.use_nodes = True
    p = m.node_tree.nodes.get("Principled BSDF")
    p.inputs["Base Color"].default_value = (*color, 1.0)
    p.inputs["Metallic"].default_value = metal
    p.inputs["Roughness"].default_value = rough
    return m


def new_obj(name, bm, mat_index_map=None, mats=()):
    me = bpy.data.meshes.new(name)
    bm.to_mesh(me)
    bm.free()
    for m in mats:
        me.materials.append(m)
    ob = bpy.data.objects.new(name, me)
    bpy.context.scene.collection.objects.link(ob)
    return ob


# --- Formes de base (bmesh) -------------------------------------------------------------------------------------------

def add_box(bm, center, size, mat=0, segs=(1, 1, 1)):
    """Boîte subdivisée (pour qu'elle suive les bombements). Repère Blender : x largeur, y profondeur, z hauteur."""
    cx, cy, cz = center
    sx, sy, sz = size
    nx, ny, nz = segs
    verts = {}

    def v(i, j, k):
        key = (i, j, k)
        if key not in verts:
            verts[key] = bm.verts.new((cx - sx / 2 + sx * i / nx, cy - sy / 2 + sy * j / ny, cz - sz / 2 + sz * k / nz))
        return verts[key]

    faces = []
    for i in range(nx):
        for k in range(nz):
            faces.append((v(i, 0, k), v(i + 1, 0, k), v(i + 1, 0, k + 1), v(i, 0, k + 1)))
            faces.append((v(i, ny, k), v(i, ny, k + 1), v(i + 1, ny, k + 1), v(i + 1, ny, k)))
    for i in range(nx):
        for j in range(ny):
            faces.append((v(i, j, 0), v(i, j + 1, 0), v(i + 1, j + 1, 0), v(i + 1, j, 0)))
            faces.append((v(i, j, nz), v(i + 1, j, nz), v(i + 1, j + 1, nz), v(i, j + 1, nz)))
    for j in range(ny):
        for k in range(nz):
            faces.append((v(0, j, k), v(0, j, k + 1), v(0, j + 1, k + 1), v(0, j + 1, k)))
            faces.append((v(nx, j, k), v(nx, j + 1, k), v(nx, j + 1, k + 1), v(nx, j, k + 1)))
    for f in faces:
        face = bm.faces.new(f)
        face.material_index = mat
        face.smooth = False


def add_prism(bm, outline, y0, y1, mat=0, cap_front=True, cap_back=True):
    """Prisme droit : contour (x, z) extrudé de y0 à y1 (contour orienté dans le sens trigonométrique vu de -Y)."""
    front = [bm.verts.new((x, y0, z)) for x, z in outline]
    back = [bm.verts.new((x, y1, z)) for x, z in outline]
    n = len(outline)
    if cap_front:
        f = bm.faces.new(list(reversed(front)))
        f.material_index = mat
    if cap_back:
        f = bm.faces.new(back)
        f.material_index = mat
    for i in range(n):
        a, b = i, (i + 1) % n
        f = bm.faces.new((front[a], front[b], back[b], back[a]))
        f.material_index = mat


def add_rivet(bm, pos, r=0.045, mat=1, toward=-1.0):
    """Tête de rivet en dôme (demi-sphère aplatie) posée sur un plan y, bombée vers `toward` (−1 = vers la cour)."""
    seg, rings = 8, 3
    x0, y0, z0 = pos
    top = bm.verts.new((x0, y0 + toward * r * 0.6, z0))
    prev = None
    ring_list = []
    for k in range(1, rings + 1):
        a = (math.pi / 2) * k / rings
        rr = r * math.sin(a)
        h = r * 0.6 * math.cos(a)
        ring = [bm.verts.new((x0 + rr * math.cos(2 * math.pi * s / seg), y0 + toward * h, z0 + rr * math.sin(2 * math.pi * s / seg))) for s in range(seg)]
        ring_list.append(ring)
    for s in range(seg):
        f = bm.faces.new((top, ring_list[0][(s + 1) % seg], ring_list[0][s]) if toward < 0 else (top, ring_list[0][s], ring_list[0][(s + 1) % seg]))
        f.material_index = mat
        f.smooth = True
    for k in range(rings - 1):
        for s in range(seg):
            a, b = ring_list[k][s], ring_list[k][(s + 1) % seg]
            c, d = ring_list[k + 1][(s + 1) % seg], ring_list[k + 1][s]
            f = bm.faces.new((a, d, c, b) if toward < 0 else (a, b, c, d))
            f.material_index = mat
            f.smooth = True


def add_torus(bm, center, R1, r1, axis_y=True, mat=1, seg=16, sides=6):
    cx, cy, cz = center
    grid = []
    for i in range(seg):
        a = 2 * math.pi * i / seg
        ring = []
        for j in range(sides):
            b = 2 * math.pi * j / sides
            rr = R1 + r1 * math.cos(b)
            # anneau dans le plan x-z (pend contre la porte), épaisseur en y
            ring.append(bm.verts.new((cx + rr * math.cos(a), cy + r1 * math.sin(b), cz + rr * math.sin(a))))
        grid.append(ring)
    for i in range(seg):
        for j in range(sides):
            a, b = grid[i][j], grid[(i + 1) % seg][j]
            c, d = grid[(i + 1) % seg][(j + 1) % sides], grid[i][(j + 1) % sides]
            f = bm.faces.new((a, b, c, d))
            f.material_index = mat
            f.smooth = True


def add_disc(bm, center, r, depth, mat=1, seg=14, toward=-1.0):
    """Plaque ronde posée sur la face (épaisseur `depth` vers `toward`)."""
    cx, cy, cz = center
    pts = [(cx + r * math.cos(2 * math.pi * i / seg), cz + r * math.sin(2 * math.pi * i / seg)) for i in range(seg)]
    y0, y1 = (cy + toward * depth, cy) if toward < 0 else (cy, cy + depth)
    add_prism(bm, pts, y0, y1, mat)


# --- Battant ----------------------------------------------------------------------------------------------------------

def leaf_outline_x(z, side):
    """Bornes x (intérieur = jointure, extérieur = gond) d'un battant à la hauteur z ; side = −1 gauche, +1 droite."""
    outer = half_width(z) - EDGE
    inner = GAP
    if outer < inner + 0.02:
        return None
    return (side * inner, side * outer)


def build_leaf(side, mats):
    """Un battant, dans le repère de la porte (y = 0 au milieu de l'épaisseur, −Y = cour)."""
    bm = bmesh.new()
    name = "BattantG" if side < 0 else "BattantD"
    # Âme : grille conforme (colonnes de la jointure au gond, rangées du sol à la pointe), faces avant et arrière
    nz, nx = 56, 14
    z_top = H0 + math.sqrt(max(R * R - (CX + GAP + 0.02) ** 2, 0.0))
    rows = []
    for k in range(nz + 1):
        z = 0.02 + (z_top - 0.02) * k / nz
        xs = leaf_outline_x(z, side)
        if xs is None:
            break
        rows.append([(xs[0] + (xs[1] - xs[0]) * i / nx, z) for i in range(nx + 1)])
    front = [[bm.verts.new((x, -T / 2, z)) for x, z in row] for row in rows]
    back = [[bm.verts.new((x, T / 2, z)) for x, z in row] for row in rows]
    for k in range(len(rows) - 1):
        for i in range(nx):
            q = (front[k][i], front[k][i + 1], front[k + 1][i + 1], front[k + 1][i])
            f = bm.faces.new(q if side > 0 else tuple(reversed(q)))
            f.material_index = 0
            q = (back[k][i], back[k + 1][i], back[k + 1][i + 1], back[k][i + 1])
            f = bm.faces.new(q if side > 0 else tuple(reversed(q)))
            f.material_index = 0
    # Tranches (bas, haut, jointure, gond)
    last = len(rows) - 1

    def wall(a, b, c, d):
        try:
            f = bm.faces.new((a, b, c, d))
            f.material_index = 0
        except ValueError:
            pass

    for i in range(nx):
        q = (front[0][i], back[0][i], back[0][i + 1], front[0][i + 1])
        wall(*(q if side > 0 else tuple(reversed(q))))
        q = (front[last][i], front[last][i + 1], back[last][i + 1], back[last][i])
        wall(*(q if side > 0 else tuple(reversed(q))))
    for k in range(last):
        for col, sgn in ((0, 1), (nx, -1)):
            q = (front[k][col], front[k + 1][col], back[k + 1][col], back[k][col])
            wall(*(q if sgn * side > 0 else tuple(reversed(q))))

    def strip_x(z):
        return leaf_outline_x(z, side)

    # Pentures (bandes horizontales) côté cour, terminées en fer de lance vers la jointure, et leurs rivets
    for zc in (0.55, 2.15, 4.55, 6.3, 7.9, 9.3):
        xs = strip_x(zc + 0.2)
        if xs is None or abs(xs[1] - xs[0]) < 0.6:
            continue
        x_in, x_out = xs
        tip = x_in + side * 0.28
        x_lo, x_hi = sorted((tip, x_out))
        hgt = 0.30
        add_box(bm, ((x_lo + x_hi) / 2, -T / 2 - 0.03, zc), (x_hi - x_lo, 0.06, hgt), 1, (max(int((x_hi - x_lo) / 0.25), 2), 1, 1))
        # fer de lance
        add_prism(bm, [(tip, zc - hgt / 2), (tip, zc + hgt / 2), (x_in + side * 0.05, zc)][::side if side > 0 else -1],
                  -T / 2 - 0.06, -T / 2, 1)
        n_riv = max(int(abs(x_out - tip) / 0.38), 2)
        for r in range(n_riv):
            x = tip + (x_out - tip) * (r + 0.5) / n_riv
            add_rivet(bm, (x, -T / 2 - 0.06, zc), 0.05)
        # même penture côté forge (dos), plus sobre
        add_box(bm, ((x_lo + x_hi) / 2, T / 2 + 0.025, zc), (x_hi - x_lo, 0.05, hgt * 0.9), 1, (max(int((x_hi - x_lo) / 0.3), 2), 1, 1))
    # Montants rivetés : bord côté gond et bord côté jointure, jusqu'à la naissance de l'ogive
    for edge in ("gond", "jointure"):
        for k in range(12):
            z0 = 0.1 + k * (H0 - 0.1) / 12
            xs = strip_x(z0 + 0.25)
            if xs is None:
                continue
            x = (xs[1] - side * 0.13) if edge == "gond" else (xs[0] + side * 0.11)
            add_box(bm, (x, -T / 2 - 0.02, z0 + 0.25), (0.2, 0.04, 0.5), 1, (1, 1, 2))
            add_rivet(bm, (x, -T / 2 - 0.04, z0 + 0.25), 0.04)
    # Tôles : joints verticaux en relief (trois tôles par battant)
    for frac in (0.34, 0.67):
        for k in range(14):
            z0 = 0.2 + k * (H0 + 2.0) / 14
            xs = strip_x(z0 + 0.3)
            if xs is None:
                continue
            x = xs[0] + (xs[1] - xs[0]) * frac
            add_box(bm, (x, -T / 2 - 0.012, z0 + 0.3), (0.06, 0.024, 0.6), 1, (1, 1, 2))
    # Anneau de tirage et sa platine
    xs = strip_x(3.0)
    ax = xs[0] + side * 0.75
    add_disc(bm, (ax, -T / 2, 3.25), 0.26, 0.05, 1)
    add_rivet(bm, (ax, -T / 2 - 0.05, 3.25), 0.07)
    add_torus(bm, (ax, -T / 2 - 0.1, 2.95), 0.3, 0.05, mat=1)
    # Crampons de la barre (deux par battant), côté cour
    for off in (0.45, 1.9):
        bx = side * off
        add_box(bm, (bx, -T / 2 - 0.22, BAR_Z - 0.3), (0.22, 0.44, 0.1), 1, (1, 2, 1))
        add_box(bm, (bx, -T / 2 - 0.42, BAR_Z), (0.22, 0.06, 0.62), 1, (1, 1, 3))
        add_rivet(bm, (bx, -T / 2 - 0.45, BAR_Z + 0.18), 0.04)
    # Dos (côté forge) : écharpe en Z (deux montants obliques)
    for z0, z1 in ((0.55, 2.15), (2.15, 4.55)):
        xs0, xs1 = strip_x(z0), strip_x(z1)
        a = Vector((xs0[1] - side * 0.3, T / 2 + 0.03, z0))
        b = Vector((xs1[0] + side * 0.3, T / 2 + 0.03, z1))
        mid = (a + b) / 2
        length = (b - a).length
        ang = math.atan2(b.z - a.z, b.x - a.x)
        tmp = bmesh.new()
        add_box(tmp, (0, 0, 0), (length, 0.06, 0.24), 1, (6, 1, 1))
        for v in tmp.verts:
            x, y, z = v.co
            v.co = Vector((mid.x + x * math.cos(ang) - z * math.sin(ang), mid.y + y, mid.z + x * math.sin(ang) + z * math.cos(ang)))
        # recopie dans bm
        vmap = {v: bm.verts.new(v.co) for v in tmp.verts}
        for f in tmp.faces:
            nf = bm.faces.new([vmap[v] for v in f.verts])
            nf.material_index = 1
        tmp.free()
    ob = new_obj(name, bm, mats=mats)
    # Origine sur l'axe des gonds
    hinge_x = side * (W * 0.5)
    for v in ob.data.vertices:
        v.co.x -= hinge_x
    ob.location = (hinge_x, 0.0, 0.0)
    return ob


def add_bulge_keys(ob):
    """Clés de forme : bosse vers la cour (−Y) autour du point frappé, nulle sur l'axe des gonds."""
    ob.shape_key_add(name="Basis")
    hinge_x = ob.location.x
    for key_name, (bx, bz, amp, rad) in (("bombe1", BULGE1), ("bombe2", BULGE2)):
        k = ob.shape_key_add(name=key_name)
        for i, v in enumerate(ob.data.vertices):
            x = v.co.x + hinge_x
            z = v.co.z
            # bosse large (le fer plie sur toute la largeur du battant) + creux net au point d'impact
            d2 = ((x - bx) ** 2 / (1.6 * rad) ** 2 + (z - bz) ** 2 / rad ** 2)
            fall = math.exp(-d2 * 1.4)
            dent = math.exp(-((x - bx) ** 2 + (z - bz) ** 2) / (0.45 * rad) ** 2)
            fall = 0.75 * fall + 0.25 * dent
            # le fer reste tenu aux gonds : rien sur l'axe, presque tout dès le milieu du battant
            hold = min(abs(v.co.x) / (W * 0.5), 1.0) ** 0.6
            hold = hold * hold * (3 - 2 * hold)
            k.data[i].co = v.co + Vector((0.0, -amp * fall * hold, -0.04 * amp * fall * hold))


def build_bar(side, mats):
    """Moitié de barre : de la jointure (rupture, x = 0) à 2,4 m vers l'extérieur, dans les crampons."""
    bm = bmesh.new()
    length = 2.4
    add_box(bm, (side * length / 2, -T / 2 - 0.25, BAR_Z), (length, 0.26, 0.3), 1, (10, 1, 1))
    # extrémité de rupture déchiquetée (dents sur la tranche)
    for j in range(3):
        add_box(bm, (side * -0.03, -T / 2 - 0.2 + j * 0.05 - 0.05, BAR_Z - 0.09 + j * 0.09), (0.08, 0.06, 0.08), 1)
    # renfort et rivets
    for r in range(5):
        add_rivet(bm, (side * (0.3 + r * 0.45), -T / 2 - 0.38, BAR_Z), 0.045)
    ob = new_obj("BarreG" if side < 0 else "BarreD", bm, mats=mats)
    return ob


def build_frame(mats):
    """Chambranle de fer : montants et arcs autour de l'ouverture, gonds, seuil, plaque de clé à l'enclume."""
    bm = bmesh.new()
    band = 0.42
    depth = 0.7
    # Montants (de chaque côté, du sol à la naissance)
    for s in (-1, 1):
        x = s * (W * 0.5 + band * 0.5)
        add_box(bm, (x, 0.0, H0 / 2), (band, depth, H0), 2, (1, 1, 6))
        # gonds : trois nœuds cylindriques sur l'axe
        for zc in (0.7, 3.0, 5.3):
            seg = 10
            pts = [(s * W * 0.5 + 0.09 * math.cos(2 * math.pi * i / seg), 0.09 * math.sin(2 * math.pi * i / seg)) for i in range(seg)]
            ring_b = [bm.verts.new((px, py - T / 2 - 0.05, zc - 0.3)) for px, py in pts]
            ring_t = [bm.verts.new((px, py - T / 2 - 0.05, zc + 0.3)) for px, py in pts]
            for i in range(seg):
                f = bm.faces.new((ring_b[i], ring_b[(i + 1) % seg], ring_t[(i + 1) % seg], ring_t[i]))
                f.material_index = 1
                f.smooth = True
            bm.faces.new(list(reversed(ring_b))).material_index = 1
            bm.faces.new(ring_t).material_index = 1
            add_box(bm, (s * (W * 0.5 + 0.2), -T / 2 - 0.05, zc), (0.42, 0.12, 0.22), 1)
        # rivets du montant
        for k in range(10):
            add_rivet(bm, (x, -depth / 2, 0.35 + k * (H0 - 0.5) / 9), 0.055)
    # Arcs : anneau entre l'intrados (ouverture) et l'extrados (+ band), de la naissance à la clé
    seg = 18
    for s in (-1, 1):
        inner, outer = [], []
        for k in range(seg + 1):
            ang = math.acos(CX / R) * k / seg
            # arc du côté s : centre en (−s·CX, H0)
            inner.append((-s * CX + s * R * math.cos(ang), H0 + R * math.sin(ang)))
            outer.append((-s * CX + s * (R + band) * math.cos(ang), H0 + (R + band) * math.sin(ang)))
        for k in range(seg):
            q = [inner[k], inner[k + 1], outer[k + 1], outer[k]]
            if s < 0:
                q = q[::-1]
            add_prism(bm, q, -depth / 2, depth / 2, 2)
        for k in range(0, seg, 2):
            mx = (inner[k][0] + outer[k][0]) / 2
            mz = (inner[k][1] + outer[k][1]) / 2
            add_rivet(bm, (mx, -depth / 2, mz), 0.05)
    # Seuil
    add_box(bm, (0.0, -0.2, 0.05), (W + 1.0, 1.1, 0.1), 2, (4, 2, 1))
    # Plaque de clé : écu et enclume en relief
    shield = [(-0.75, APEX - 0.1), (0.75, APEX - 0.1), (0.75, APEX + 0.9), (0.0, APEX + 1.35), (-0.75, APEX + 0.9)]
    add_prism(bm, shield, -depth / 2 - 0.08, -depth / 2 + 0.02, 1)
    anvil = [(-0.5, APEX + 0.62), (0.45, APEX + 0.62), (0.6, APEX + 0.74), (0.25, APEX + 0.74), (0.18, APEX + 0.5),
             (0.3, APEX + 0.28), (-0.3, APEX + 0.28), (-0.18, APEX + 0.5), (-0.25, APEX + 0.6)]
    add_prism(bm, anvil[::-1], -depth / 2 - 0.16, -depth / 2 - 0.08, 2)
    for x in (-0.6, 0.6):
        add_rivet(bm, (x, -depth / 2 - 0.08, APEX + 0.05), 0.06)
    return new_obj("Cadre", bm, mats=mats)


def finish(ob, bevel=0.012):
    bpy.context.view_layer.objects.active = ob
    ob.select_set(True)
    mod = ob.modifiers.new("biseau", "BEVEL")
    mod.width = bevel
    mod.segments = 1
    mod.limit_method = "ANGLE"
    mod.angle_limit = math.radians(40)
    bpy.ops.object.modifier_apply(modifier=mod.name)
    # UV : projection intelligente (les matières Godot sont en triplanaire, les UV servent aux décalques)
    bpy.ops.object.mode_set(mode="EDIT")
    bpy.ops.mesh.select_all(action="SELECT")
    bpy.ops.uv.smart_project(angle_limit=math.radians(66), island_margin=0.01)
    bpy.ops.object.mode_set(mode="OBJECT")
    ob.select_set(False)


def build():
    clean_scene()
    mats = [
        material("porte_fer", (0.10, 0.085, 0.075), 0.7, 0.62),
        material("porte_ferrures", (0.06, 0.06, 0.065), 0.85, 0.45),
        material("porte_cadre", (0.08, 0.075, 0.07), 0.75, 0.55),
    ]
    frame = build_frame(mats)
    finish(frame)
    leaves = []
    for side in (-1, 1):
        leaf = build_leaf(side, mats)
        finish(leaf, 0.01)
        add_bulge_keys(leaf)
        leaves.append(leaf)
        bar = build_bar(side, mats)
        finish(bar, 0.012)
    return frame, leaves


def export():
    os.makedirs(os.path.dirname(OUT), exist_ok=True)
    bpy.ops.export_scene.gltf(filepath=OUT, export_format="GLB", export_apply=False, export_morph=True,
                              export_morph_normal=True, export_yup=True, export_materials="EXPORT")
    tris = sum(sum(len(p.vertices) - 2 for p in o.data.polygons) for o in bpy.data.objects if o.type == "MESH")
    print("EXPORT", OUT, "triangles", tris, "clé", round(APEX, 2))


def preview():
    """Aperçus rendus (Cycles CPU) : face, trois quarts, et bombement maximal."""
    os.makedirs(PREVIEW_DIR, exist_ok=True)
    scene = bpy.context.scene
    scene.render.engine = "CYCLES"
    scene.cycles.samples = 48
    scene.cycles.device = "CPU"
    scene.render.resolution_x = 1280
    scene.render.resolution_y = 1280
    world = bpy.data.worlds.new("w")
    world.use_nodes = True
    world.node_tree.nodes["Background"].inputs["Color"].default_value = (0.02, 0.022, 0.026, 1)
    scene.world = world
    # lumière de forge derrière (orange) + clé froide + contre-jour
    def light(name, kind, loc, energy, color, rot=None, size=1.0):
        ld = bpy.data.lights.new(name, kind)
        ld.energy = energy
        ld.color = color
        if kind == "AREA":
            ld.size = size
        lo = bpy.data.objects.new(name, ld)
        lo.location = loc
        if rot:
            lo.rotation_euler = rot
        scene.collection.objects.link(lo)
    light("cle", "AREA", (-6, -9, 9), 4500, (0.75, 0.85, 1.0), (math.radians(55), 0, math.radians(-35)), 6)
    light("forge", "POINT", (0, 2.0, 3.2), 3000, (1.0, 0.45, 0.15))
    light("rasant", "AREA", (8, -3, 2), 1500, (1.0, 0.6, 0.35), (math.radians(80), 0, math.radians(70)), 3)
    # mur de pierre sombre autour
    bm = bmesh.new()
    add_box(bm, (0, 0.6, 7), (16, 0.4, 14), 0)
    floor = bmesh.new()
    wall = new_obj("Mur", bm, mats=[material("pierre", (0.05, 0.05, 0.055), 0.0, 0.9)])
    add_box(floor, (0, -4, -0.05), (20, 12, 0.1), 0)
    new_obj("Sol", floor, mats=[material("sol", (0.04, 0.04, 0.045), 0.0, 0.85)])
    # trou dans le mur : on décale juste le mur derrière la porte (aperçu seulement)
    wall.location.y = 0.5
    cam_d = bpy.data.cameras.new("cam")
    cam_d.lens = 32
    cam = bpy.data.objects.new("cam", cam_d)
    scene.collection.objects.link(cam)
    scene.camera = cam
    leaves = [o for o in bpy.data.objects if o.name.startswith("Battant")]
    shots = [("modele-face.png", (0, -17, 5.8), (math.radians(90), 0, 0), 0.0, 0.0),
             ("modele-trois-quarts.png", (-9, -12, 3.2), (math.radians(84), 0, math.radians(-36)), 0.0, 0.0),
             ("modele-coup-2.png", (-9, -12, 3.2), (math.radians(84), 0, math.radians(-36)), 1.0, 0.0),
             ("modele-coup-3.png", (-9, -12, 3.2), (math.radians(84), 0, math.radians(-36)), 1.0, 1.0)]
    for name, loc, rot, k1, k2 in shots:
        for leaf in leaves:
            leaf.data.shape_keys.key_blocks["bombe1"].value = k1
            leaf.data.shape_keys.key_blocks["bombe2"].value = k2
        cam.location = loc
        cam.rotation_euler = rot
        scene.render.filepath = os.path.join(PREVIEW_DIR, name)
        bpy.ops.render.render(write_still=True)
        print("APERCU", name)


if __name__ == "__main__":
    build()
    export()
    if "--apercu" in sys.argv:
        preview()
