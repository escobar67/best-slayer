"""Meubles et accessoires du hub « Parvis des Astres » en géométrie procédurale (Blender, sans service payant).

Contrôle AAA, écart U46 : l'enclume, l'établi, le mannequin, l'armure et la stèle étaient des volumes à facettes, les
outils des plaques, les bougies des cônes. Ici chaque objet est modelé pour être vu à deux mètres : sections rondes,
arêtes chanfreinées et usées, bois dont le fil suit la pièce, couture et rivets, texte gravé.

Partis pris :
- Mannequin : une quintaine de tir, cible de paille cousue en spirale comme les vraies buttes d'archerie, chapeau de fer.
- Enclume : patron de Londres (corne, table, trou carré) sur un billot fendu cerclé, une barre rougie posée dessus.
- Établi : valet à vis de fer au bout, outils rangés au bord, meule à manivelle à côté.
- Armure : barbute à fente, crinière de crin, lames articulées. Stèle : les quatre noms en lettres de bronze rapportées.

Repère : mètres, origine au sol, avant vers Blender -Y (= +Z glTF = sud du hub). BSMenuHubLayout.cpp pose chaque modèle.
Usage :  python3 unreal/tools/blender/hub_props.py [enclume|etabli|...] [--preview]
Sortie : unreal/tools/props/hub_<id>.glb
"""
import math
import os
import random
import struct
import sys
import zlib


import bpy
import bmesh  # après bpy, qui le fournit
from mathutils import Matrix, Vector, noise

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
sys.path.insert(0, os.path.join(HERE, ".."))
import glb_rest_pose  # noqa: E402
import glb_unskin  # noqa: E402
import hub_embers  # noqa: E402
import event_props as ep  # noqa: E402
from event_props import OUT, REPO, SCANS, be, forge, pbr_bake  # noqa: E402
from event_props import arch, band, bolt, box, chain, cyl, gear, loft, prism, rbox, rivet_line, sphere, spike, torus  # noqa: E402

HUB_TEX = os.path.join(REPO, "unreal", "BestSlayer", "Data", "hub_textures")
FONT = os.path.join(REPO, "unreal", "BestSlayer", "Fonts", "Cormorant-SemiBold.ttf")

# Mêmes scans que le décor (Data/hub_materials.json) ; le suffixe _v tourne le fil du bois à la verticale
SCANS.update({
    "h_bois": (os.path.join(HUB_TEX, "bois"), 1.1, 0.30, (0.36, 0.30, 0.25), 0.55, 0.55, 0.92, 0.0, 0.004),
    "h_bois_v": (os.path.join(HUB_TEX, "bois"), 1.1, 0.30, (0.36, 0.30, 0.25), 0.55, 0.55, 0.92, 0.0, 0.004),
    "h_frene": (os.path.join(HUB_TEX, "bois"), 1.7, 0.43, (0.47, 0.41, 0.33), 0.60, 0.50, 0.85, 0.0, 0.003),
    "h_tronc": (os.path.join(HUB_TEX, "bois"), 3.4, 0.26, (0.32, 0.27, 0.22), 0.60, 0.65, 0.95, 0.0, 0.006),
    "h_paille": (os.path.join(HUB_TEX, "paille"), 0.55, 0.50, (0.60, 0.53, 0.40), 0.55, 0.85, 1.0, 0.0, 0.010),
    "h_drap": (os.path.join(HUB_TEX, "drap"), 1.0, 0.27, (0.23, 0.28, 0.35), 1.0, 0.75, 1.0, 0.0, 0.002),
    "h_ardoise": ("pierre_grain", 1.6, 0.17, (0.19, 0.22, 0.27), 0.90, 0.42, 0.78, 0.0, 0.003),
    "h_pierre": ("pierre_grain", 1.1, 0.27, (0.255, 0.265, 0.29), 0.80, 0.74, 0.97, 0.0, 0.006),
})
be.KINDS.update({
    "h_bois": ((0.30, 0.25, 0.20), 0.0, 0.7), "h_bois_v": ((0.30, 0.25, 0.20), 0.0, 0.7), "h_frene": ((0.43, 0.37, 0.29), 0.0, 0.5),
    "h_tronc": ((0.26, 0.22, 0.18), 0.0, 0.7), "h_forge": ((0.20, 0.20, 0.205), 0.12, 1.3),
    "h_paille": ((0.50, 0.44, 0.32), 0.0, 0.0), "h_drap": ((0.22, 0.26, 0.33), 0.0, 0.0),
    "h_bronze": ((0.37, 0.30, 0.20), 0.0, 0.9), "h_ardoise": ((0.19, 0.22, 0.27), 0.0, 0.6), "h_pierre": ((0.26, 0.27, 0.29), 0.0, 0.9),
    "h_acier": ((0.33, 0.34, 0.36), 0.05, 1.0), "h_lettre": ((0.66, 0.57, 0.41), 0.0, 0.3),
    "h_charbon": ((0.058, 0.055, 0.060), 0.0, 0.0),
    "h_cire": ((0.72, 0.65, 0.50), 0.0, 0.0), "h_corde": ((0.44, 0.37, 0.26), 0.0, 0.1),
    "h_cuir": ((0.20, 0.13, 0.09), 0.0, 0.5), "h_crin": ((0.13, 0.16, 0.22), 0.0, 0.0),
    "h_noir": ((0.02, 0.02, 0.025), 0.0, 0.0), "h_eau": ((0.03, 0.045, 0.055), 0.0, 0.0),
    "h_page": ((0.62, 0.55, 0.42), 0.0, 0.0), "h_encre": ((0.05, 0.04, 0.035), 0.0, 0.0),
})
pbr_bake.SURF.update({
    "h_bronze": (0.42, 0.92, "metal"), "h_lettre": (0.40, 0.55, "metal"), "h_charbon": (0.6, 0.0, "smooth"), "h_acier": (0.36, 0.92, "metal"), "h_forge": (0.44, 0.88, "metal"),
    "h_cire": (0.45, 0.0, "smooth"), "h_corde": (0.92, 0.0, "cloth"), "h_cuir": (0.62, 0.0, "leather"),
    "h_crin": (0.70, 0.0, "cloth"), "h_noir": (0.95, 0.0, "smooth"), "h_eau": (0.06, 0.0, "smooth"),
    "h_page": (0.85, 0.0, "cloth"), "h_encre": (0.8, 0.0, "smooth"),
})
for _k in [k for k in SCANS if k.startswith("h_")]:
    pbr_bake.SURF[_k] = ((SCANS[_k][5] + SCANS[_k][6]) / 2, SCANS[_k][7], "scan")

_flat_tex = ep._scan_tex


def _grain_tex(nt, kind, name, color=True):
    """Fil du bois debout : coordonnées permutées pour que la longueur du motif suive Z sur les quatre flancs."""
    out = _flat_tex(nt, kind, name, color)
    if out is None or kind not in ("h_bois", "h_bois_v", "h_frene", "h_tronc"):
        return out
    tex = out.node
    mapping = tex.inputs["Vector"].links[0].from_node
    if kind == "h_bois":
        # Projection boîte de Blender : (y, x) sur une face horizontale ; on rend (x, y), le fil suit la planche
        coord, norm = nt.nodes.new("ShaderNodeSeparateXYZ"), nt.nodes.new("ShaderNodeSeparateXYZ")
        nt.links.new(mapping.outputs[0], coord.inputs[0])
        nt.links.new(mapping.inputs["Vector"].links[0].from_node.outputs["Normal"], norm.inputs[0])
        lift = nt.nodes.new("ShaderNodeMath")
        lift.operation = "ABSOLUTE"
        nt.links.new(norm.outputs["Z"], lift.inputs[0])
        flat = nt.nodes.new("ShaderNodeMath")
        flat.operation = "GREATER_THAN"
        flat.inputs[1].default_value = 0.7
        nt.links.new(lift.outputs[0], flat.inputs[0])
        swap = nt.nodes.new("ShaderNodeCombineXYZ")
        for i, axis in enumerate("YXZ"):
            nt.links.new(coord.outputs[axis], swap.inputs[i])
        pick = nt.nodes.new("ShaderNodeMix")
        pick.data_type = "VECTOR"
        nt.links.new(flat.outputs[0], pick.inputs[0])
        nt.links.new(mapping.outputs[0], pick.inputs[4])
        nt.links.new(swap.outputs[0], pick.inputs[5])
        nt.links.new(pick.outputs[1], tex.inputs["Vector"])
        return out
    sep = nt.nodes.new("ShaderNodeSeparateXYZ")
    nt.links.new(mapping.outputs[0], sep.inputs[0])
    lean = [nt.nodes.new("ShaderNodeMath") for _ in range(3)]
    for m, (a, k, b) in zip(lean, (("Z", 0.12, "X"), ("Z", 0.12, "Y"), ("X", 1.0, "Y"))):
        m.operation = "MULTIPLY_ADD"
        nt.links.new(sep.outputs[b], m.inputs[0])
        m.inputs[1].default_value = k
        nt.links.new(sep.outputs[a], m.inputs[2])
    comb = nt.nodes.new("ShaderNodeCombineXYZ")
    for i, m in enumerate(lean):
        nt.links.new(m.outputs[0], comb.inputs[i])
    nt.links.new(comb.outputs[0], tex.inputs["Vector"])
    return out


ep._scan_tex = _grain_tex


class HubProp(ep.Prop):
    prefix = "hub"
    max_tris = 65000


# --- Petits ateliers --------------------------------------------------------------------------------------------------
def lathe(B, at, prof, kind, sides=48, depth=1.0, keel=0.0, res=3, cut=None, lean=0.0, wobble=0.0, seed=0, caps=True, eclats=None):
    """Pièce tournée : profil (rayon, hauteur) lissé, écrasée en profondeur, arête pincée à l'avant (-Y), bois ou paille cabossés."""
    rows = forge._resample([(r, z, 0.0) for r, z in prof], res) if res > 1 else [(r, z, 0.0) for r, z in prof]
    rnd = random.Random(seed)
    waves = [(rnd.randint(2, 5), rnd.uniform(0, 6.28), rnd.uniform(3, 9)) for _ in range(4)]
    bm = bmesh.new()
    rings = []
    for r, z, _ in rows:
        ring = []
        for k in range(sides):
            a = 2 * math.pi * k / sides
            front = max(0.0, -math.sin(a))
            rr = max(r, 1e-4) * (1.0 + keel * front ** 12)
            if wobble:
                rr *= 1.0 + wobble * sum(math.sin(n * a + p + z * w) for n, p, w in waves) / 2.5
            ring.append(bm.verts.new((at[0] + math.cos(a) * rr + lean * z, at[1] + math.sin(a) * rr * depth, at[2] + z)))
        rings.append(ring)
    for lo, hi in zip(rings[:-1], rings[1:]):
        for k in range(sides):
            f = bm.faces.new((lo[k], lo[(k + 1) % sides], hi[(k + 1) % sides], hi[k]))
            if cut and cut(f.calc_center_median() - Vector(at)):
                bm.faces.remove(f)
    if caps:
        for ring, flip in ((rings[0], True), (rings[-1], False)):
            if (ring[0].co - ring[sides // 2].co).length > 1e-3:
                bm.faces.new(list(reversed(ring)) if flip else ring)
    bmesh.ops.remove_doubles(bm, verts=bm.verts, dist=2e-4)
    if eclats:   # (hauteurs et rayons des arêtes saillantes, nombre)
        def rebord(rnd):
            (r, z), a = rnd.choice(eclats[0]), rnd.uniform(0, 2 * math.pi)
            return Vector((at[0] + math.cos(a) * r, at[1] + math.sin(a) * r, at[2] + z)), Vector((math.cos(a), math.sin(a), 0.35)).normalized()
        ebrecher(bm, rebord, seed, eclats[1])
    return B.add_bm(bm, kind, "root", 0.0, recalc=cut is None, smooth=True)


def ebrecher(bm, rebords, seed, n, taille=(0.025, 0.06)):
    """Pierre ancienne : éclats taillés à plat dans les arêtes, peau irrégulière. `rebords` : (x, y, z, direction vers l'extérieur) ;
    chaque éclat ramène les sommets proches sous un plan penché, rongé par le bruit."""
    rnd = random.Random(seed)
    coupes = []
    for _ in range(n):
        at, out = rebords(rnd)
        r = rnd.uniform(*taille) * (1.9 if rnd.random() < 0.22 else 1.0)
        face = (out + Vector((rnd.uniform(-0.45, 0.45), rnd.uniform(-0.45, 0.45), rnd.uniform(-0.3, 0.5)))).normalized()
        coupes.append((at, face, r, at.dot(face) - 0.34 * r))
    for v in bm.verts:
        co = v.co.copy()
        for at, face, r, d in coupes:
            loin = (co - at).length
            over = co.dot(face) - d + 0.10 * r * noise.noise(co * 55.0)
            if loin < 2.2 * r and over > 0:
                co -= face * over
        v.co = co + co.normalized() * 0.0016 * noise.noise(co * 21.0)
    bm.normal_update()
    return bm


def dalle_usee(B, size, at, seed, n, kind="h_pierre"):
    """Socle carré aux angles épaufrés."""
    bm = bmesh.new()
    bmesh.ops.create_cube(bm, size=1.0, matrix=Matrix.Translation(at) @ Matrix.Diagonal((*size, 1.0)))
    bmesh.ops.bevel(bm, geom=list(bm.edges), offset=0.012, segments=2, affect="EDGES")
    for axe, pas in ((0, 0.022), (1, 0.022), (2, 0.022)):
        for k in range(1, int(size[axe] / pas)):
            no = Vector([1.0 if i == axe else 0.0 for i in range(3)])
            co = Vector(at) + no * (k * pas - size[axe] / 2)
            bmesh.ops.bisect_plane(bm, geom=list(bm.verts) + list(bm.edges) + list(bm.faces), plane_co=co, plane_no=no, dist=1e-5)

    def rebord(rnd):
        sx, sy = rnd.choice((-1, 1)), rnd.choice((-1, 1))
        t = rnd.choice((1.0, rnd.uniform(-1, 1), rnd.uniform(-1, 1)))   # un éclat sur trois emporte un angle
        x, y = (sx, sy * t) if rnd.random() < 0.5 else (sx * t, sy)
        out = Vector((x if abs(x) == 1 else 0.0, y if abs(y) == 1 else 0.0, 0.9))
        return Vector((at[0] + x * size[0] / 2, at[1] + y * size[1] / 2, at[2] + size[2] / 2)), out.normalized()
    ebrecher(bm, rebord, seed, n)
    return B.add_bm(bm, kind, "root", 0.0, smooth=True)


def plank(B, size, at, kind="h_bois", rot=(0, 0, 0), bevel=0.012, seed=0):
    """Planche : arêtes adoucies, léger désordre."""
    rnd = random.Random(seed)
    j = [rnd.uniform(-1, 1) for _ in range(3)]
    return box(B, size, (at[0], at[1], at[2] + j[0] * 0.002), kind, "root", (rot[0] + j[1] * 0.25, rot[1] + j[2] * 0.15, rot[2]), bevel)


def rope(B, center, rx, ry, r, turns=1, step=0.03, rot=(0, 0, 0)):
    """Tours de corde serrés ; la torsade se lit par le relief du tore."""
    for i in range(turns):
        torus(B, 1.0, r / max(rx, ry), (center[0], center[1], center[2] + step * (i - (turns - 1) / 2)), "h_corde", "root", rot=rot,
              U=40, V=8, scale=(rx, ry, max(rx, ry)))


def candle(B, at, h, r, seed=0):
    """Bougie qui a déjà brûlé : bord creusé, coulures, mèche. La flamme est posée par le jeu à h + 1 cm."""
    x, y, z = at
    lathe(B, at, [(r * 1.12, 0.0), (r * 1.02, h * 0.12), (r, h * 0.5), (r * 0.98, h * 0.9), (r * 0.94, h), (r * 0.66, h * 0.985), (r * 0.2, h * 0.965)],
          "h_cire", sides=28, res=2, wobble=0.05, seed=seed)
    rnd = random.Random(seed + 5)
    for _ in range(3):
        a, d = rnd.uniform(0, 6.28), rnd.uniform(0.3, 0.75) * h
        px, py = x + math.cos(a) * r * 0.98, y + math.sin(a) * r * 0.98
        loft(B, [(px, py, z + h * 0.99), (px, py, z + h - d * 0.5), (px, py, z + h - d), (px, py, z + h - d - 0.006)],
             [r * 0.16, r * 0.14, r * 0.24, r * 0.05], "h_cire", "root", sides=8, res=2)
    be.between(B, (x, y, z + h * 0.95), (x + 0.002, y, z + h + 0.012), 0.0022, "h_noir", "root", sides=6, bevel=0.0)


def rod(B, pts, r, kind="f_fer", sides=12, res=5):
    return loft(B, pts, r if isinstance(r, list) else [r] * len(pts), kind, "root", sides=sides, res=res)


def letters(B, text, at, size, kind="h_lettre", thick=0.006):
    """Ligne de lettres rapportées sur une face tournée vers -Y, centrée en `at`."""
    curve = bpy.data.curves.new("t", "FONT")
    curve.body, curve.size, curve.extrude, curve.bevel_depth, curve.bevel_resolution = text, size, thick, 0.0014, 0
    curve.align_x, curve.align_y, curve.space_character = "CENTER", "CENTER", 1.12
    curve.font = bpy.data.fonts.load(FONT, check_existing=True)
    curve.resolution_u = 4
    ob = bpy.data.objects.new("t", curve)
    bpy.context.scene.collection.objects.link(ob)
    bpy.context.view_layer.update()
    mesh = bpy.data.meshes.new_from_object(ob.evaluated_get(bpy.context.evaluated_depsgraph_get()))
    bm = bmesh.new()
    bm.from_mesh(mesh)
    bmesh.ops.transform(bm, matrix=be.mtx(at, (90, 0, 0)), verts=bm.verts)
    bpy.data.objects.remove(ob)
    return B.add_bm(bm, kind, "root", 0.0, recalc=False)


def under(B, matrix, fn):
    keep = B.xf
    B.xf = matrix if keep is None else keep @ matrix
    fn()
    B.xf = keep


# --- Enclume ----------------------------------------------------------------------------------------------------------
def build_enclume():
    """Longueur le long de X, corne vers +X. Dessus de table à 0,985 m."""
    B = HubProp("enclume", (1.0, 0.36, 0.06))
    B.tex = 2048
    B.glow_strength = 5.0
    lathe(B, (0, 0, 0), [(0.385, 0), (0.375, 0.05), (0.35, 0.2), (0.335, 0.4), (0.335, 0.54), (0.325, 0.565)], "h_tronc", sides=64, wobble=0.018, seed=3)
    for k in range(5):   # fentes du bois debout, du cœur vers l'écorce
        a = 1.1 + k * 1.31
        c = Vector((math.cos(a), math.sin(a), 0))
        loft(B, [c * 0.20 + Vector((0, 0, 0.562)), c * 0.26 + Vector((0, 0, 0.562)), c * 0.327 + Vector((0, 0, 0.560))], [(0.0008, 0.004), (0.0025, 0.004), (0.0050, 0.006)], "h_noir", "root", sides=8, up=(0, 0, 1))
    for z, r in ((0.11, 0.374), (0.475, 0.345)):
        lathe(B, (0, 0, z), [(r * 0.96, -0.032), (r, -0.028), (r + 0.004, 0.0), (r, 0.028), (r * 0.96, 0.032)], "f_fer", sides=64, res=1)
        for a in (0.3, 0.45):
            sphere(B, 0.013, (math.cos(a - 1.7) * (r + 0.005), math.sin(a - 1.7) * (r + 0.005), z), "f_fer", "root", u=10, v=6)
    # Corps : pieds évasés, taille étranglée, table
    z0 = 0.565
    loft(B, [(0, 0, z0 + h) for h in (0.0, 0.035, 0.05, 0.10, 0.16, 0.22, 0.27, 0.31)],
         [(0.235, 0.150), (0.235, 0.150), (0.205, 0.132), (0.135, 0.095), (0.112, 0.075), (0.150, 0.080), (0.235, 0.086), (0.255, 0.088)],
         "h_forge", "root", sides=48, power=5.5, res=4)
    for sx in (-1, 1):
        for sy in (-1, 1):   # crampons dans le billot
            rod(B, [(sx * 0.20, sy * 0.125, z0 + 0.045), (sx * 0.225, sy * 0.16, z0 + 0.05), (sx * 0.23, sy * 0.175, z0 + 0.02), (sx * 0.23, sy * 0.178, z0 - 0.02)], 0.011, sides=8)
    box(B, (0.50, 0.176, 0.105), (-0.085, 0, z0 + 0.355), "h_forge", "root", bevel=0.011)
    box(B, (0.496, 0.170, 0.012), (-0.085, 0, z0 + 0.413), "h_forge", "root", bevel=0.004)   # mise d'acier rapportée
    box(B, (0.085, 0.150, 0.09), (0.195, 0, z0 + 0.342), "h_forge", "root", bevel=0.012)      # table basse
    loft(B, [(0.20, 0, z0 + 0.335), (0.27, 0, z0 + 0.343), (0.38, 0, z0 + 0.362), (0.48, 0, z0 + 0.384), (0.555, 0, z0 + 0.405), (0.572, 0, z0 + 0.410)],
         [(0.080, 0.058), (0.080, 0.058), (0.062, 0.046), (0.038, 0.029), (0.013, 0.012), (0.004, 0.004)], "h_forge", "root", sides=32, res=5, up=(0, 0, 1))
    box(B, (0.030, 0.030, 0.004), (-0.275, 0.03, z0 + 0.4185), "h_noir", "root", bevel=0.0)
    cyl(B, 0.010, 0.004, (-0.225, 0.045, z0 + 0.4185), "h_noir", "root", sides=16, bevel=0.0)
    top = z0 + 0.419
    # Barre rougie, tenue au bout par la pince : l'orange reste au feu
    under(B, be.mtx((0.0, -0.01, top + 0.013), (0, 0, 17)), lambda: (
        loft(B, [(-0.02, 0, 0), (0.10, 0, 0), (0.17, 0, 0), (0.185, 0, 0)], [(0.017, 0.012)] * 3 + [(0.012, 0.008)], "glow", "root", sides=16, power=5, res=2, up=(0, 0, 1)),
        loft(B, [(-0.30, 0, 0), (-0.12, 0, 0), (-0.018, 0, 0)], [(0.016, 0.011)] * 3, "f_fer", "root", sides=16, power=5, res=2, up=(0, 0, 1))))
    # Marteau à deux pannes posé sur la table basse et le billot
    def hammer():
        rod(B, [(0, 0, 0), (0.12, 0, 0.004), (0.25, 0, 0.002), (0.36, 0, 0)], [(0.017, 0.012), (0.014, 0.010), (0.017, 0.013), (0.019, 0.014)], "h_frene", sides=16)
        loft(B, [(0, -0.075, 0), (0, -0.068, 0), (0, -0.03, 0), (0, 0.0, 0), (0, 0.035, 0), (0, 0.082, 0)],
             [(0.020, 0.020), (0.024, 0.024), (0.021, 0.021), (0.024, 0.022), (0.021, 0.019), (0.022, 0.004)], "h_acier", "root", sides=24, power=3.5, res=3, up=(0, 0, 1))
    under(B, be.mtx((-0.27, -0.255, z0 + 0.025), (0, 0, -8)), hammer)
    # Pince de forge suspendue au cerclage
    def tongs():
        for s in (-1, 1):
            rod(B, [(s * 0.030, 0, 0), (s * 0.026, 0, -0.20), (s * 0.010, 0, -0.33), (-s * 0.012, 0, -0.37), (-s * 0.026, 0, -0.41), (-s * 0.008, 0, -0.47)], 0.0075, sides=10)
        cyl(B, 0.016, 0.028, (0, 0, -0.35), "f_fer", "root", rot=(90, 0, 0), sides=16, bevel=0.003)
        torus(B, 0.036, 0.004, (0, 0, -0.03), "f_fer", "root", U=20, V=6, scale=(1, 0.4, 1))
    under(B, be.mtx((0.13, -0.355, 0.535), (2, 3, 20)), tongs)
    return B


# --- Établi -----------------------------------------------------------------------------------------------------------
def build_etabli():
    """2,5 m le long de X, plateau à 1,01 m. Étau à pied à gauche, meule à 2 m à gauche (x -2), en retrait."""
    B = HubProp("etabli", (1.0, 0.72, 0.38))
    rnd = random.Random(4)
    for i in range(4):   # plateau en madriers
        plank(B, (2.5 - 0.02 * (i % 2), 0.268, 0.095), (0.01 * (i % 2), -0.405 + 0.27 * i, 0.963), bevel=0.012, seed=i)
    for sx in (-1, 1):
        for sy in (-1, 1):
            loft(B, [(sx * 1.08, sy * 0.42, z) for z in (0.0, 0.03, 0.45, 0.88, 0.915)], [(0.062, 0.062), (0.068, 0.068), (0.062, 0.062), (0.066, 0.066), (0.066, 0.066)],
                 "h_bois_v", "root", sides=24, power=7)
        box(B, (0.075, 0.92, 0.11), (sx * 1.08, 0, 0.86), "h_bois", "root", bevel=0.010)
        box(B, (0.065, 0.86, 0.09), (sx * 1.08, 0, 0.20), "h_bois", "root", bevel=0.010)
        for sy in (-1, 1):
            box(B, (0.16, 0.012, 0.16), (sx * 1.08, sy * 0.492, 0.855), "f_fer", "root", bevel=0.003)
            for bx in (-1, 1):
                sphere(B, 0.012, (sx * 1.08 + bx * 0.05, sy * 0.50, 0.855), "f_fer", "root", u=10, v=6)
    for sy in (-1, 1):
        box(B, (2.10, 0.055, 0.12), (0, sy * 0.44, 0.855), "h_bois", "root", bevel=0.010)
        box(B, (2.10, 0.055, 0.09), (0, sy * 0.40, 0.20), "h_bois", "root", bevel=0.010)
    for i in range(4):
        plank(B, (2.20, 0.205, 0.035), (0, -0.325 + 0.217 * i, 0.262), bevel=0.008, seed=20 + i)
    # Sous le plateau : lingots empilés, creuset, caisse
    for layer, n in ((0, 4), (1, 3), (2, 2)):
        for i in range(n):
            rbox(B, (0.30, 0.075, 0.05), (-0.62 + rnd.uniform(-0.01, 0.01), -0.17 + 0.085 * i + 0.042 * layer, 0.306 + 0.052 * layer), "h_acier", "root", power=8, taper=0.86, rot=(0, 0, rnd.uniform(-2, 2)))
    lathe(B, (-0.12, -0.10, 0.28), [(0.075, 0), (0.105, 0.02), (0.125, 0.12), (0.12, 0.2), (0.128, 0.225), (0.118, 0.228), (0.105, 0.2), (0.09, 0.06), (0.01, 0.05)], "f_fer", sides=36)
    def crate():
        for i in range(3):
            for sy in (-1, 1):
                plank(B, (0.62, 0.022, 0.105), (0, sy * 0.21, 0.055 + 0.112 * i), bevel=0.004, seed=40 + i)
            for sx in (-1, 1):
                box(B, (0.022, 0.40, 0.105), (sx * 0.298, 0, 0.055 + 0.112 * i), "h_bois", "root", bevel=0.004)
        for k in range(9):
            a = rnd.uniform(-0.4, 0.4)
            rod(B, [(-0.24 + 0.06 * k, -0.12 + 0.05 * (k % 4), 0.05), (-0.24 + 0.06 * k + a * 0.2, -0.12 + 0.05 * (k % 4), 0.42 + 0.02 * (k % 3))], 0.009 + 0.004 * (k % 2), sides=8, res=1)
    under(B, be.mtx((0.60, 0.02, 0.28), (0, 0, 3)), crate)
    # Étau à pied : mors, vis à filet, levier, jambe jusqu'au sol
    vx, vy = -0.80, -0.60
    loft(B, [(vx, vy + 0.045, z) for z in (0.0, 0.05, 0.6, 0.92, 1.05, 1.13, 1.15)], [(0.026, 0.026), (0.022, 0.022), (0.026, 0.024), (0.040, 0.030), (0.052, 0.030), (0.085, 0.024), (0.085, 0.020)],
         "f_fer", "root", sides=20, power=4, res=3)
    loft(B, [(vx, vy - 0.03 + 0.05 * max(0, 0.6 - z), z) for z in (0.42, 0.6, 0.92, 1.05, 1.13, 1.15)], [(0.022, 0.018), (0.030, 0.022), (0.042, 0.026), (0.052, 0.028), (0.085, 0.024), (0.085, 0.020)],
         "f_fer", "root", sides=20, power=4, res=3)
    box(B, (0.16, 0.10, 0.03), (vx, vy + 0.11, 0.93), "f_fer", "root", bevel=0.006)
    cyl(B, 0.021, 0.18, (vx, vy - 0.10, 0.985), "h_acier", "root", rot=(90, 0, 0), sides=20, bevel=0.002)
    for i in range(12):
        torus(B, 0.021, 0.0035, (vx, vy - 0.06 - 0.009 * i, 0.985), "h_acier", "root", rot=(90, 0, 0), U=20, V=6)
    cyl(B, 0.034, 0.05, (vx, vy - 0.20, 0.985), "f_fer", "root", rot=(90, 0, 0), sides=20, bevel=0.006)
    rod(B, [(vx - 0.15, vy - 0.205, 1.05), (vx + 0.13, vy - 0.205, 0.93)], 0.0095, "h_acier", res=1)
    for s in ((-0.15, 1.05), (0.13, 0.93)):
        sphere(B, 0.017, (vx + s[0], vy - 0.205, s[1]), "h_acier", "root", u=14, v=9)
    top = 1.012
    # Porte-outils au bord arrière : ciseaux, limes, poinçons debout dans une traverse percée
    box(B, (1.05, 0.075, 0.022), (-0.15, 0.40, top + 0.13), "h_bois", "root", bevel=0.005)
    for sx in (-1, 1):
        box(B, (0.03, 0.075, 0.13), (-0.15 + sx * 0.50, 0.40, top + 0.065), "h_bois_v", "root", bevel=0.005)
    for i in range(8):
        x = -0.56 + 0.117 * i
        long = 0.10 + 0.05 * ((i * 5) % 3)
        lathe(B, (x, 0.40, top + 0.14), [(0.010, 0), (0.017, 0.02), (0.015, 0.06), (0.019, 0.10), (0.013, 0.122), (0.002, 0.126)], "h_frene", sides=16, res=2)
        cyl(B, 0.0125, 0.012, (x, 0.40, top + 0.142), "h_bronze", "root", sides=16, bevel=0.002)
        loft(B, [(x, 0.40, top + 0.135), (x, 0.40, top + 0.14 - long * 0.5), (x, 0.40, top + 0.14 - long * 0.8)], [(0.006, 0.006), (0.010, 0.004), (0.013, 0.0015)], "h_acier", "root", sides=12, power=4)
    # Marteau de forge couché, masse à côté, tenailles
    def hammer(k):
        rod(B, [(0, 0, 0), (0.13 * k, 0, 0.003), (0.27 * k, 0, 0.001), (0.40 * k, 0, 0)], [(0.018 * k, 0.013 * k), (0.014 * k, 0.011 * k), (0.018 * k, 0.014 * k), (0.020 * k, 0.015 * k)], "h_frene", sides=16)
        loft(B, [(0, -0.085 * k, 0), (0, -0.078 * k, 0), (0, -0.035 * k, 0), (0, 0, 0), (0, 0.035 * k, 0), (0, 0.078 * k, 0), (0, 0.085 * k, 0)],
             [(0.024 * k,) * 2, (0.029 * k,) * 2, (0.024 * k,) * 2, (0.028 * k, 0.025 * k), (0.024 * k,) * 2, (0.029 * k,) * 2, (0.024 * k,) * 2], "h_acier", "root", sides=24, power=4, res=3, up=(0, 0, 1))
    under(B, be.mtx((-0.12, -0.22, top + 0.028), (0, 0, 24)), lambda: hammer(1.0))
    under(B, be.mtx((-0.36, 0.02, top + 0.036), (0, 0, -12)), lambda: hammer(1.25))
    def pincers():
        for s in (-1, 1):
            rod(B, [(0.0, s * 0.045, 0), (0.12, s * 0.032, 0), (0.22, s * 0.008, 0), (0.25, -s * 0.012, 0), (0.285, -s * 0.034, 0), (0.33, -s * 0.004, 0)], 0.008, sides=10)
        cyl(B, 0.017, 0.026, (0.235, 0, 0), "f_fer", "root", sides=16, bevel=0.003)
    under(B, be.mtx((0.28, -0.30, top + 0.010), (0, 0, 160)), pincers)
    # Coffret cerclé à couvercle bombé
    def coffer():
        rbox(B, (0.46, 0.30, 0.17), (0, 0, 0.085), "h_bois", "root", power=14, sides=32)
        loft(B, [(-0.235, 0, 0.172), (0.235, 0, 0.172)], [(0.155, 0.085)] * 2, "h_bois", "root", sides=40, up=(0, 0, 1))
        for x in (-0.17, 0.17):
            loft(B, [(x - 0.018, 0, 0.172), (x + 0.018, 0, 0.172)], [(0.160, 0.090)] * 2, "f_fer", "root", sides=40, up=(0, 0, 1))
            box(B, (0.036, 0.312, 0.165), (x, 0, 0.083), "f_fer", "root", bevel=0.003)
            for z in (0.04, 0.12):
                sphere(B, 0.008, (x, -0.157, z), "h_bronze", "root", u=10, v=6)
        box(B, (0.07, 0.012, 0.09), (0, -0.155, 0.15), "h_bronze", "root", bevel=0.004)
        torus(B, 0.017, 0.004, (0, -0.166, 0.125), "h_bronze", "root", rot=(90, 0, 0), U=20, V=8)
    under(B, be.mtx((0.80, 0.10, top), (0, 0, -9)), coffer)
    # Gants de cuir et chiffon au bord
    def glove():
        loft(B, [(0, 0, 0.016), (0.10, 0, 0.022), (0.17, 0, 0.020), (0.20, 0, 0.014)], [(0.060, 0.012), (0.048, 0.018), (0.052, 0.016), (0.046, 0.010)], "h_cuir", "root", sides=20, power=3, res=3, up=(0, 0, 1))
        for i in range(4):
            y = -0.036 + 0.024 * i
            rod(B, [(0.19, y, 0.015), (0.25, y * 1.15, 0.014), (0.285 - 0.012 * abs(i - 1.5), y * 1.2, 0.010)], [0.0125, 0.0125, 0.009], "h_cuir", sides=12, res=3)
        rod(B, [(0.09, -0.045, 0.016), (0.13, -0.078, 0.014), (0.17, -0.090, 0.010)], [0.015, 0.0135, 0.009], "h_cuir", sides=12, res=3)
    under(B, be.mtx((0.36, 0.06, top), (0, 0, -62)), glove)
    # Meule : roue de grès sur bâti de chêne, manivelle, godet d'eau
    gx, gy = -2.0, 0.30
    def wheel():
        lathe(B, (0, 0, -0.065), [(0.02, 0), (0.37, 0.0), (0.392, 0.012), (0.40, 0.03), (0.40, 0.10), (0.392, 0.118), (0.37, 0.13), (0.02, 0.13)], "h_pierre", sides=72, res=1)
        for z in (-0.075, 0.075):
            cyl(B, 0.075, 0.018, (0, 0, z), "f_fer", "root", sides=28, bevel=0.004)
        cyl(B, 0.022, 0.46, (0, 0, 0), "h_acier", "root", sides=20, bevel=0.003)
    under(B, be.mtx((gx, gy, 0.74), (90, 0, 90)), wheel)
    for sx in (-1, 1):
        for sy in (-1, 1):
            loft(B, [(gx + sx * 0.17, gy + sy * 0.36, 0.0), (gx + sx * 0.15, gy + sy * 0.05, 0.70)], [(0.042, 0.042)] * 2, "h_bois_v", "root", sides=20, power=6)
        box(B, (0.075, 0.20, 0.10), (gx + sx * 0.15, gy, 0.71), "h_bois", "root", bevel=0.012)
        box(B, (0.05, 0.62, 0.06), (gx + sx * 0.165, gy, 0.16), "h_bois", "root", bevel=0.008)
        box(B, (0.07, 0.07, 0.05), (gx + sx * 0.15, gy, 0.775), "f_fer", "root", bevel=0.006)
    for sy in (-1, 1):
        cyl(B, 0.022, 0.36, (gx, gy + sy * 0.25, 0.16), "h_bois", "root", rot=(0, 90, 0), sides=16, bevel=0.003)
    rod(B, [(gx + 0.23, gy, 0.74), (gx + 0.27, gy, 0.74), (gx + 0.275, gy - 0.06, 0.66), (gx + 0.28, gy - 0.13, 0.56), (gx + 0.31, gy - 0.135, 0.553)], 0.012, sides=12)
    lathe(B, (0, 0, 0), [(0.001, 0), (0.014, 0.005), (0.019, 0.05), (0.014, 0.10), (0.001, 0.105)], "h_bois_v", sides=16, res=3)
    B.parts[-1].data.transform(be.mtx((gx + 0.305, gy - 0.135, 0.553), (0, 90, 0)))
    return B


# --- Râtelier de lames ------------------------------------------------------------------------------------------------
def blade(B, x, y, top, long, wide, tip="pointe", bend=0.0, guard="h_bronze", fuller=True):
    """Lame pendue pointe en bas : section en losange, gorge, garde aux bouts forgés, poignée de cuir filée, pommeau."""
    z = [0.0, 0.12, 0.55, 0.80, 0.93, 1.0]
    w = {"pointe": [1.0, 0.97, 0.86, 0.74, 0.45, 0.02], "large": [0.72, 0.74, 0.92, 1.12, 0.95, 0.05], "dague": [1.0, 0.94, 0.70, 0.46, 0.22, 0.02]}[tip]
    path = [(x + bend * math.sin(t * math.pi * 0.5) ** 2 * long, y, top - t * long) for t in z]
    loft(B, path, [(wide / 2 * k, 0.0055 * (1.0 - 0.45 * t)) for k, t in zip(w, z)], "h_acier", "root", sides=16, power=1.12, res=5)
    if fuller:
        for s in (-1, 1):
            box(B, (wide * 0.14, 0.0016, long * 0.56), (x + bend * long * 0.12, y + s * 0.0052, top - long * 0.33), "f_fer", "root", bevel=0.0)
    g = wide * 1.75 + 0.05
    rod(B, [(x - g, y, top - 0.012), (x - g * 0.55, y, top + 0.006), (x, y, top + 0.010), (x + g * 0.55, y, top + 0.006), (x + g, y, top - 0.012)], [0.013, 0.010, 0.016, 0.010, 0.013], guard, sides=16)
    grip = 0.15
    lathe(B, (x, y, top + 0.018), [(0.0125, 0), (0.0155, 0.05), (0.0145, 0.10), (0.0115, grip)], "h_cuir", sides=16)
    for i in range(9):
        torus(B, 0.0152, 0.0016, (x, y, top + 0.03 + 0.0145 * i), guard, "root", rot=(8, 0, 0), U=16, V=5)
    lathe(B, (x, y, top + 0.018 + grip), [(0.010, 0), (0.022, 0.010), (0.026, 0.024), (0.020, 0.040), (0.004, 0.048)], guard, sides=20, depth=0.7)


def build_ratelier():
    """Panneau de 2,5 m × 2,4 m, face à -Y : cinq armes que l'on reconnaît, pas cinq plaques."""
    B = HubProp("ratelier", (1.0, 0.72, 0.38))
    for sx in (-1, 1):
        loft(B, [(sx * 1.25, 0, z) for z in (0, 0.04, 1.3, 2.42, 2.50)], [(0.06, 0.06), (0.066, 0.066), (0.058, 0.058), (0.058, 0.058), (0.05, 0.05)], "h_bois_v", "root", sides=24, power=7)
        lathe(B, (sx * 1.25, 0, 2.50), [(0.052, 0), (0.06, 0.012), (0.035, 0.035), (0.045, 0.065), (0.03, 0.10), (0.003, 0.135)], "h_bronze", sides=28)
    for i in range(6):
        plank(B, (2.42, 0.032, 0.196), (0, 0.05, 1.22 + 0.2 * i), bevel=0.006, seed=60 + i)
    for z in (1.10, 2.36):
        box(B, (2.62, 0.10, 0.10), (0, 0, z), "h_bois", "root", bevel=0.012)
        for sx in (-1, 1):
            for dx in (-0.05, 0.05):
                sphere(B, 0.013, (sx * 1.25 + dx * 0.6, -0.062, z), "f_fer", "root", u=10, v=6)
    y = -0.085
    for i in range(5):   # crochets de fer
        x = -0.96 + 0.48 * i
        for s in (-1, 1):
            rod(B, [(x + s * 0.042, 0.03, 2.13), (x + s * 0.042, -0.06, 2.12), (x + s * 0.042, -0.115, 2.125), (x + s * 0.042, -0.12, 2.155)], 0.0085, sides=10)
    blade(B, -0.96, y, 2.15, 0.96, 0.062)
    blade(B, -0.48, y, 2.15, 0.72, 0.090, tip="large", bend=0.05, fuller=False)
    blade(B, 0.48, y, 2.15, 0.88, 0.054, guard="f_fer")
    # au milieu : masse à ailettes ; à droite : hache barbue
    x = 0.0
    lathe(B, (x, y, 1.32), [(0.016, 0), (0.014, 0.1), (0.013, 0.5), (0.014, 0.80), (0.017, 0.86), (0.004, 0.875)], "h_frene", sides=20)
    lathe(B, (x, y, 1.23), [(0.003, -0.07), (0.018, -0.045), (0.028, 0.0), (0.028, 0.10), (0.020, 0.14)], "h_acier", sides=24)
    for k in range(7):
        a = 2 * math.pi * k / 7
        prism(B, [(0.02, -0.03), (0.055, 0.0), (0.082, 0.05), (0.055, 0.10), (0.02, 0.125)], 0.007, "h_acier", "root",
              Matrix.Translation((x, y, 1.235)) @ Matrix.Rotation(a, 4, "Z") @ Matrix.Rotation(math.radians(90), 4, "X"), bevel=0.002)
    x = 0.96
    lathe(B, (x, y, 1.18), [(0.017, 0), (0.019, 0.02), (0.014, 0.10), (0.013, 0.6), (0.016, 0.98), (0.016, 1.02)], "h_frene", sides=20)
    edge = [(0.0, 0.05), (0.05, 0.055), (0.11, 0.075), (0.165, 0.11), (0.182, 0.03), (0.178, -0.05), (0.155, -0.13), (0.11, -0.085), (0.06, -0.045), (0.0, -0.04)]
    prism(B, [(-px, py) for px, py in reversed(edge)], 0.022, "h_acier", "root", be.mtx((x - 0.012, y, 1.36), (90, 0, 0)), bevel=0.003, edge_thin=[4, 5, 6, 7])
    rbox(B, (0.05, 0.042, 0.10), (x, y, 1.365), "h_acier", "root", power=5)
    return B


# --- Mannequin --------------------------------------------------------------------------------------------------------
def straw_tuft(B, at, normal, n, length, seed, spread=0.7):
    """Brins qui dépassent d'une couture : la paille se lit au bord de la silhouette."""
    rnd = random.Random(seed)
    d = Vector(normal).normalized()
    for _ in range(n):
        p = Vector(at) + Vector((rnd.uniform(-1, 1), rnd.uniform(-1, 1), rnd.uniform(-1, 1))) * 0.022
        w = (d + Vector((rnd.uniform(-1, 1), rnd.uniform(-1, 1), rnd.uniform(-1, 1))) * spread).normalized()
        k = length * rnd.uniform(0.6, 1.2)
        loft(B, [p, p + w * k * 0.5 - Vector((0, 0, k * 0.05)), p + w * k - Vector((0, 0, k * 0.22))], [0.0028, 0.0024, 0.0008], "h_paille", "root", sides=4, res=1)


def coil_target(B, at, R, thick, kind="h_paille", cord=0.05):
    """Butte d'archerie : cordons de paille enroulés et cousus, disque face à -Y."""
    x, y, z = at
    r = cord * 0.62
    n = max(2, round(R / cord))
    for i in range(n):
        rr = R * (i + 0.45) / n
        torus(B, rr, r, (x, y, z), kind, "root", rot=(90, 0, 0), U=60, V=8, flat=thick / (2 * r))
    sphere(B, cord * 0.5, (x, y, z), kind, "root", scale=(1, thick / cord, 1), u=16, v=10)
    for i in range(1, n):   # points de couture en quinconce
        rr = R * i / n
        m = max(6, round(rr * 34))
        for k in range(m):
            a = 2 * math.pi * (k + 0.5 * (i % 2)) / m
            c, s = math.cos(a), math.sin(a)
            box(B, (cord * 0.80, 0.007, 0.007), (x + c * rr, y - thick * 0.49, z + s * rr), "h_corde", "root", rot=(0, -math.degrees(a), 0), bevel=0.0)


def build_mannequin():
    """Pied à l'origine, 2,02 m. Le corps entier bascule sur son pied dans le jeu."""
    B = HubProp("mannequin", (1.0, 0.72, 0.38))
    # Pied de fonte lesté, nervuré
    lathe(B, (0, 0, 0), [(0.50, 0), (0.525, 0.012), (0.525, 0.05), (0.49, 0.068), (0.30, 0.088), (0.14, 0.115), (0.12, 0.16), (0.105, 0.24), (0.092, 0.25)], "f_fer", sides=72, res=2)
    for k in range(6):
        a = math.radians(30 + 60 * k)
        loft(B, [(math.cos(a) * 0.46, math.sin(a) * 0.46, 0.066), (math.cos(a) * 0.28, math.sin(a) * 0.28, 0.105), (math.cos(a) * 0.12, math.sin(a) * 0.12, 0.17)], [(0.016, 0.014)] * 3, "f_fer", "root", sides=12, power=4, res=3, up=(0, 0, 1))
        a += math.radians(30)
        sphere(B, 0.026, (math.cos(a) * 0.44, math.sin(a) * 0.44, 0.072), "f_fer", "root", scale=(1, 1, 0.6), u=14, v=8)
    lathe(B, (0, 0, 0.20), [(0.078, 0), (0.074, 0.3), (0.076, 0.9), (0.072, 1.36)], "h_bois_v", sides=32, wobble=0.03, seed=9)
    # Torse : sac de toile bourré de paille, serré à la taille
    lathe(B, (0, 0.03, 0.62), [(0.05, 0), (0.17, 0.015), (0.215, 0.08), (0.20, 0.18), (0.185, 0.24), (0.22, 0.36), (0.262, 0.52), (0.268, 0.66), (0.235, 0.78), (0.15, 0.87), (0.07, 0.90)],
          "h_paille", sides=56, depth=0.72, wobble=0.045, seed=12)
    for z, rx in ((0.845, 0.196), (1.10, 0.262), (1.33, 0.268)):
        rope(B, (0, 0.03, z), rx, rx * 0.74, 0.0105, turns=3, step=0.021)
    for k in range(14):
        a = 2 * math.pi * k / 14
        straw_tuft(B, (math.cos(a) * 0.14, 0.03 + math.sin(a) * 0.10, 0.645), (math.cos(a) * 0.5, math.sin(a) * 0.5, -1), 9, 0.13, 100 + k, 0.5)
    # Bras : traverse de chêne, manchons de cuir cloutés, poids de fer pendus
    rod(B, [(-0.70, 0.02, 1.42), (0, 0.02, 1.43), (0.70, 0.02, 1.42)], [0.050, 0.055, 0.050], "h_bois", sides=24, res=3)
    for s in (-1, 1):
        lathe(B, (0, 0, 0), [(0.058, 0), (0.068, 0.012), (0.066, 0.11), (0.069, 0.20), (0.058, 0.215)], "h_cuir", sides=28)
        B.parts[-1].data.transform(be.mtx((s * 0.46, 0.02, 1.424), (0, 90 * s, 0)))
        for k in range(8):
            a = 2 * math.pi * k / 8
            for x in (0.485, 0.65):
                sphere(B, 0.009, (s * x, 0.02 + math.cos(a) * 0.069, 1.424 + math.sin(a) * 0.069), "h_bronze", "root", u=8, v=6)
        lathe(B, (0, 0, 0), [(0.052, 0), (0.060, 0.008), (0.060, 0.03), (0.04, 0.045), (0.004, 0.05)], "f_fer", sides=28, res=2)
        B.parts[-1].data.transform(be.mtx((s * 0.695, 0.02, 1.42), (0, 90 * s, 0)))
        straw_tuft(B, (s * 0.44, 0.02, 1.42), (-s, -0.2, 0.1), 16, 0.09, 200 + s, 0.8)
        chain(B, [(s * 0.60, -0.035, 1.36), (s * 0.60, -0.035, 1.12)], "f_fer", "root", link=0.045, wire=0.0065, sides=(12, 6))
        lathe(B, (s * 0.60, -0.035, 0.985), [(0.004, 0), (0.035, 0.012), (0.046, 0.05), (0.036, 0.09), (0.012, 0.115), (0.010, 0.14)], "f_fer", sides=28)
    # Cible de paille en spirale, frettée de fer, umbo rivé
    coil_target(B, (0, -0.215, 1.12), 0.44, 0.11)
    torus(B, 0.452, 0.020, (0, -0.215, 1.12), "f_fer", "root", rot=(90, 0, 0), U=80, V=10, flat=2.4)
    for k in range(12):
        a = 2 * math.pi * k / 12 + 0.13
        sphere(B, 0.013, (math.cos(a) * 0.45, -0.265, 1.12 + math.sin(a) * 0.45), "h_bronze", "root", u=10, v=6)
    lathe(B, (0, 0, 0), [(0.135, 0), (0.135, 0.008), (0.105, 0.014), (0.085, 0.022), (0.060, 0.050), (0.025, 0.066), (0.002, 0.069)], "h_acier", sides=48)
    B.parts[-1].data.transform(be.mtx((0, -0.268, 1.12), (90, 0, 0)))
    for k in range(6):
        a = 2 * math.pi * k / 6
        sphere(B, 0.011, (math.cos(a) * 0.118, -0.281, 1.12 + math.sin(a) * 0.118), "h_bronze", "root", u=10, v=6)
    for k in (0.24, 0.245):   # cercle de visée peint : pâle, jamais rouge (corps à corps)
        torus(B, k, 0.006, (0, -0.268, 1.12), "h_cire", "root", rot=(90, 0, 0), U=72, V=6)
    for s in (-1, 1):
        rod(B, [(s * 0.30, -0.18, 1.40), (s * 0.24, -0.05, 1.50), (s * 0.16, 0.12, 1.47)], 0.012, "h_corde", sides=10)
    # Tête : sac noué au cou, chapeau de fer à large bord
    lathe(B, (0, 0.02, 1.50), [(0.085, 0), (0.082, 0.03), (0.13, 0.08), (0.152, 0.16), (0.148, 0.25), (0.11, 0.32), (0.03, 0.35)], "h_paille", sides=44, depth=0.95, wobble=0.04, seed=31)
    rope(B, (0, 0.02, 1.525), 0.088, 0.084, 0.0095, turns=3, step=0.018)
    for k in range(10):
        a = 2 * math.pi * k / 10
        straw_tuft(B, (math.cos(a) * 0.075, 0.02 + math.sin(a) * 0.075, 1.505), (math.cos(a), math.sin(a), -0.5), 7, 0.08, 300 + k, 0.4)
    lathe(B, (0, 0.015, 1.745), [(0.226, -0.075), (0.231, -0.070), (0.226, -0.062), (0.196, -0.022), (0.170, 0.018), (0.163, 0.06), (0.148, 0.13), (0.108, 0.195), (0.050, 0.235), (0.012, 0.250), (0.003, 0.262)],
          "h_acier", sides=64, keel=0.05)
    lathe(B, (0, 0.015, 1.745), [(0.218, -0.072), (0.15, -0.005), (0.01, 0.01)], "h_noir", sides=40, res=1)
    lathe(B, (0, 0.015, 1.772), [(0.170, 0), (0.176, 0.006), (0.174, 0.024), (0.166, 0.030)], "h_bronze", sides=64, res=1, keel=0.05)
    for k in range(12):
        a = 2 * math.pi * k / 12
        sphere(B, 0.0075, (math.cos(a) * 0.177, 0.015 + math.sin(a) * 0.177, 1.787), "h_acier", "root", u=8, v=6)
    for k in range(7):   # couture qui ferme le sac
        box(B, (0.030, 0.007, 0.006), (0.004 * (-1) ** k, -0.118 - 0.010 * math.sin(k / 6 * math.pi), 1.575 + 0.024 * k), "h_corde", "root", rot=(0, 12 * (-1) ** k, 0), bevel=0.0)
    return B


def build_quintaine():
    """Mannequin simple du fond : tronc de paille sur croix de bois (1,85 m)."""
    B = HubProp("quintaine", (1.0, 0.72, 0.38))
    B.tex = 1024
    for a in (0, 90):
        box(B, (0.80, 0.11, 0.09), (0, 0, 0.045), "h_bois", "root", rot=(0, 0, a + 45), bevel=0.012)
    lathe(B, (0, 0, 0.06), [(0.062, 0), (0.058, 0.8), (0.056, 1.5)], "h_bois_v", sides=20, wobble=0.03, seed=2)
    rod(B, [(-0.60, 0, 1.36), (0, 0, 1.38), (0.60, 0, 1.35)], [0.045, 0.05, 0.045], "h_bois", sides=20, res=2)
    lathe(B, (0, 0, 0.78), [(0.08, 0), (0.19, 0.02), (0.20, 0.14), (0.185, 0.24), (0.23, 0.40), (0.25, 0.54), (0.20, 0.66), (0.09, 0.72)], "h_paille", sides=40, depth=0.8, wobble=0.05, seed=5)
    for z, r in ((1.03, 0.192), (1.30, 0.250)):
        rope(B, (0, 0, z), r, r * 0.81, 0.011, turns=2, step=0.022)
    lathe(B, (0, 0, 1.50), [(0.075, 0), (0.13, 0.05), (0.145, 0.15), (0.12, 0.26), (0.03, 0.31)], "h_paille", sides=32, wobble=0.05, seed=8)
    rope(B, (0, 0, 1.525), 0.092, 0.092, 0.010, turns=2, step=0.02)
    for k in range(10):
        a = 2 * math.pi * k / 10
        straw_tuft(B, (math.cos(a) * 0.15, math.sin(a) * 0.12, 0.80), (math.cos(a) * 0.5, math.sin(a) * 0.5, -1), 6, 0.12, 400 + k, 0.5)
    for s in (-1, 1):
        straw_tuft(B, (s * 0.56, 0, 1.36), (s, 0, -0.2), 14, 0.12, 420 + s, 0.5)
        rope(B, (0, 0, 0), 0.056, 0.056, 0.009, turns=3, step=0.018)
        for ob in B.parts[-3:]:
            ob.data.transform(be.mtx((s * 0.50, 0, 1.36), (0, 90, 0)))
    return B


def build_cible():
    """Butte d'archerie sur trépied, face à -Y, inclinée en arrière."""
    B = HubProp("cible", (1.0, 0.72, 0.38))
    B.tex = 1024
    under(B, be.mtx((0, 0, 1.12), (-10, 0, 0)), lambda: (
        coil_target(B, (0, 0, 0), 0.54, 0.13, cord=0.06), torus(B, 0.553, 0.018, (0, 0, 0), "h_corde", "root", rot=(90, 0, 0), U=72, V=8, flat=2.6),
        [torus(B, r, 0.006, (0, -0.063, 0), "h_cire", "root", rot=(90, 0, 0), U=72, V=6) for r in (0.18, 0.36)]))
    for s in (-1, 1):
        rod(B, [(s * 0.44, -0.10, 0.0), (s * 0.12, 0.17, 1.72)], 0.036, "h_bois_v", sides=16, res=1)
    rod(B, [(0, 0.72, 0.0), (0, 0.17, 1.66)], 0.036, "h_bois_v", sides=16, res=1)
    rope(B, (0, 0.17, 1.60), 0.17, 0.07, 0.012, turns=4, step=0.022)
    box(B, (0.86, 0.05, 0.07), (0, -0.02, 0.50), "h_bois", "root", rot=(0, 0, 0), bevel=0.008)
    for s, (tx, tz) in enumerate(((0.09, 1.20), (-0.22, 0.98))):   # deux flèches restées plantées
        rod(B, [(tx, -0.05, tz), (tx + 0.03, -0.62, tz + 0.10)], 0.0045, "h_bois", sides=8, res=1)
        for k in range(3):
            under(B, be.mtx((tx + 0.0275, -0.57, tz + 0.092), (-10, 120 * k, -3)), lambda: box(B, (0.0015, 0.10, 0.028), (0, 0, 0.016), "h_cire", "root", bevel=0.0))
    return B


# --- Armure -----------------------------------------------------------------------------------------------------------
def build_armure():
    """Harnois sur son support, face à -Y, 2,05 m."""
    B = HubProp("armure", (1.0, 0.72, 0.38))
    lathe(B, (0, 0, 0), [(0.32, 0), (0.33, 0.015), (0.33, 0.05), (0.29, 0.07), (0.10, 0.09), (0.06, 0.13), (0.045, 0.20)], "h_bois_v", sides=56, res=2)
    lathe(B, (0, 0, 0.18), [(0.042, 0), (0.036, 0.2), (0.042, 0.6)], "h_bois_v", sides=24)
    lathe(B, (0, 0, 0.19), [(0.05, 0), (0.058, 0.012), (0.05, 0.024)], "h_bronze", sides=28, res=2)
    D = 0.74
    # Gambison sombre sous l'acier, jupe de mailles
    lathe(B, (0, 0, 0.55), [(0.285, 0), (0.29, 0.02), (0.25, 0.20), (0.21, 0.32), (0.24, 0.45), (0.27, 0.62), (0.22, 0.78), (0.10, 0.90), (0.09, 1.00)], "h_drap", sides=56, depth=D, wobble=0.015, seed=4)
    # Braconnière : cinq lames qui se recouvrent, filet de bronze sur la dernière
    for i in range(5):
        z, r = 0.90 - 0.058 * i, 0.250 + 0.020 * i
        lathe(B, (0, 0, z), [(r + 0.006, -0.062), (r + 0.010, -0.058), (r + 0.002, -0.03), (r - 0.012, -0.002), (r - 0.030, 0.018)], "h_acier", sides=72, depth=D, res=2, keel=0.05, caps=False)
        for s in (-1, 1):
            sphere(B, 0.0085, (s * (r + 0.004), 0.02, z - 0.03), "h_bronze", "root", u=10, v=6)
    lathe(B, (0, 0, 0.606), [(0.336, 0), (0.345, 0.006), (0.343, 0.014), (0.334, 0.018)], "h_bronze", sides=72, depth=D, res=1, keel=0.05, caps=False)
    # Plastron à arête, bord d'encolure roulé
    lathe(B, (0, 0, 0.90), [(0.236, 0), (0.240, 0.01), (0.252, 0.06), (0.292, 0.17), (0.318, 0.27), (0.312, 0.36), (0.272, 0.44), (0.205, 0.50), (0.165, 0.515)], "h_acier", sides=80, depth=D, keel=0.13, res=4, caps=False)
    lathe(B, (0, 0, 0.895), [(0.236, 0), (0.250, 0.006), (0.252, 0.022), (0.240, 0.030)], "h_bronze", sides=80, depth=D, keel=0.12, res=2, caps=False)
    torus(B, 1.0, 0.055, (0, 0, 1.412), "h_bronze", "root", U=56, V=10, scale=(0.168, 0.168 * D * 1.08, 0.168))
    for s in (-1, 1):   # filets repoussés, de la taille aux épaules
        pts = []
        for t in range(9):
            k = t / 8
            a = math.radians(-90 + s * (13 + 44 * k))
            z = 0.06 + 0.40 * k
            r = [0.252, 0.278, 0.300, 0.314, 0.320, 0.313, 0.300, 0.282, 0.256][t] + 0.004
            pts.append((math.cos(a) * r, math.sin(a) * r * D, 0.90 + z))
        rod(B, pts, 0.0052, "h_bronze", sides=8, res=3)
    under(B, be.mtx((0, -0.258, 1.205), (84, 0, 0)), lambda: [   # étoile du parvis, rapportée sur l'arête
        prism(B, [(0, -0.008), (0.052 if k % 2 == 0 else 0.032, 0), (0, 0.008)], 0.006, "h_bronze", "root", Matrix.Rotation(k * math.pi / 4, 4, "Z"), bevel=0.0) for k in range(8)])
    # Gorgerin en deux lames
    for z, r in ((1.415, 0.150), (1.455, 0.132)):
        lathe(B, (0, 0, z), [(r + 0.012, 0), (r + 0.014, 0.006), (r, 0.04), (r - 0.012, 0.062)], "h_acier", sides=56, depth=0.9, res=2, keel=0.05, caps=False)
    # Bras : spallières à quatre lames, cubitière à aile, canon, gantelet
    for s in (-1, 1):
        def arm():
            for i in range(4):
                r, z = 0.142 - 0.011 * i, -0.055 * i
                prof = [(r, -0.052), (r + 0.003, -0.046), (r * 0.97, -0.01), (r * 0.84, 0.045), (r * 0.58, 0.085), (r * 0.25, 0.104), (0.002, 0.107)] if i == 0 else [(r, -0.052), (r + 0.003, -0.046), (r * 0.98, -0.015), (r * 0.93, 0.02)]
                lathe(B, (0, 0, z), prof, "h_acier", sides=48, res=2, depth=0.96, caps=False)
                lathe(B, (0, 0, z), [(r + 0.001, -0.056), (r + 0.007, -0.052), (r + 0.003, -0.044)], "h_bronze", sides=48, res=1, depth=0.96, caps=False)
                sphere(B, 0.008, (0, -r * 0.965, z - 0.028), "h_bronze", "root", u=10, v=6)
        under(B, be.mtx((s * 0.345, 0, 1.315), (0, 15 * s, 0)), arm)
        ax = s * 0.405
        rod(B, [(s * 0.21, 0, 1.33), (s * 0.31, 0, 1.31), (s * 0.385, 0, 1.22), (ax, 0, 1.08), (ax, 0, 0.98)], [0.098, 0.100, 0.088, 0.074, 0.062], "h_drap", sides=28)
        lathe(B, (ax, 0, 0.98), [(0.056, 0), (0.066, 0.04), (0.070, 0.10), (0.062, 0.16)], "h_acier", sides=36, res=3)
        lathe(B, (ax, 0, 0.905), [(0.058, 0), (0.076, 0.03), (0.082, 0.055), (0.074, 0.085), (0.058, 0.11)], "h_acier", sides=36, res=3, keel=0.18)
        for z in (0.912, 1.0):
            torus(B, 0.063, 0.0055, (ax, 0, z), "h_bronze", "root", U=36, V=8)
        loft(B, [(ax + s * 0.075, 0.0, 0.96), (ax + s * 0.092, 0.012, 0.96)], [(0.050, 0.058), (0.060, 0.070)], "h_acier", "root", sides=28, res=1, up=(0, 0, 1), bevel=0.003)
        lathe(B, (ax, 0, 0.665), [(0.044, 0), (0.048, 0.02), (0.062, 0.12), (0.066, 0.20), (0.058, 0.25)], "h_acier", sides=36, res=3)
        lathe(B, (ax, 0, 0.60), [(0.050, 0), (0.046, 0.03), (0.056, 0.07), (0.076, 0.13), (0.079, 0.136), (0.074, 0.138)], "h_acier", sides=36, res=2)
        torus(B, 0.077, 0.0045, (ax, 0, 0.735), "h_bronze", "root", U=36, V=8)
        rbox(B, (0.055, 0.095, 0.085), (ax, -0.004, 0.565), "h_acier", "root", power=3.5, taper=1.05, sides=24)
        for f in range(4):
            y = -0.036 + 0.024 * f
            rod(B, [(ax, y, 0.53), (ax - s * 0.004, y, 0.495), (ax - s * 0.016, y, 0.462), (ax - s * 0.030, y, 0.440)], [0.0135, 0.0130, 0.0115, 0.008], "h_acier", sides=12, res=3)
        rod(B, [(ax - s * 0.010, -0.045, 0.58), (ax - s * 0.022, -0.066, 0.545), (ax - s * 0.032, -0.070, 0.505)], [0.014, 0.0125, 0.008], "h_acier", sides=12, res=3)
    # Barbute : la fente en T est un vrai vide sur fond noir
    def slit(c):
        front = c.y < -0.03
        eyes = 0.150 < c.z < 0.186 and abs(c.x) < 0.098
        nose = 0.02 < c.z <= 0.152 and abs(c.x) < 0.017
        return front and (eyes or nose)
    at = (0, -0.01, 1.485)
    helm = [(0.118, 0.0), (0.124, 0.008), (0.130, 0.05), (0.138, 0.10), (0.1425, 0.149), (0.1428, 0.151), (0.1440, 0.168), (0.1440, 0.185), (0.1438, 0.187), (0.140, 0.24), (0.126, 0.30), (0.098, 0.35), (0.055, 0.382), (0.004, 0.392)]
    lathe(B, at, helm, "h_acier", sides=112, depth=1.12, keel=0.06, res=2, cut=slit, caps=False)
    lathe(B, at, [(r * 0.93, z) for r, z in helm], "h_noir", sides=40, depth=1.10, res=1)
    r = 0.1475
    for z in (0.147, 0.189):   # bourrelet de bronze autour de la fente
        rod(B, [(math.sin(a) * r, at[1] - math.cos(a) * r * 1.12 * (1 + 0.06 * max(0, math.cos(a)) ** 12), at[2] + z) for a in [math.radians(d) for d in range(-42, 43, 6)]], 0.0042, "h_bronze", sides=8, res=2)
    for s in (-1, 1):
        rod(B, [(s * 0.020, at[1] - 0.139 - 0.006 * k, at[2] + 0.02 + 0.021 * k) for k in range(7)], 0.0042, "h_bronze", sides=8, res=2)
    torus(B, 1.0, 0.045, (0, at[1], at[2] + 0.006), "h_bronze", "root", U=56, V=8, scale=(0.123, 0.123 * 1.12, 0.123))
    # Crête de bronze et crinière : crins couchés vers l'arrière
    def crest(t):
        a = math.radians(38 + 118 * t)
        return Vector((0, at[1] - math.cos(a) * 0.165, at[2] + 0.215 + math.sin(a) * 0.182))
    rod(B, [crest(t / 8) for t in range(9)], [(0.010, 0.010)] * 9, "h_bronze", sides=12, res=2)
    rnd = random.Random(77)
    for i in range(150):
        t = i / 149
        p = crest(t) + Vector((rnd.uniform(-0.008, 0.008), 0, 0))
        out = (p - Vector((0, at[1], at[2] + 0.215))).normalized()
        k = (0.07 + 0.05 * math.sin(math.pi * t) + 0.13 * t) * rnd.uniform(0.85, 1.12)
        side = rnd.uniform(-0.18, 0.18)
        q = p + (out + Vector((side, 0.35, 0))) * k * 0.55
        e = p + (out * 0.75 + Vector((side * 1.6, 1.0, -0.55 * t))) * k * 1.15
        loft(B, [p, q, e], [0.0075, 0.0070, 0.0012], "h_crin", "root", sides=6, res=3)
    return B


def build_bouclier():
    """Rondache de planches, posée contre l'armoire : centre à l'origine, face à -Y."""
    B = HubProp("bouclier", (1.0, 0.72, 0.38))
    B.tex = 1024
    lathe(B, (0, 0, 0), [(0.56, 0.0), (0.56, 0.02), (0.48, 0.040), (0.30, 0.066), (0.10, 0.080), (0.002, 0.081)], "h_bois", sides=72)
    torus(B, 0.565, 0.020, (0, 0, 0.012), "f_fer", "root", U=80, V=10, flat=1.3)
    lathe(B, (0, 0, 0.072), [(0.165, 0), (0.165, 0.008), (0.130, 0.014), (0.105, 0.030), (0.070, 0.064), (0.025, 0.080), (0.002, 0.082)], "h_bronze", sides=56)
    for k in range(16):
        a = 2 * math.pi * k / 16
        sphere(B, 0.012, (math.cos(a) * 0.55, math.sin(a) * 0.55, 0.036), "h_bronze", "root", u=10, v=6)
        if k % 2 == 0:
            sphere(B, 0.011, (math.cos(a) * 0.147, math.sin(a) * 0.147, 0.086), "f_fer", "root", u=10, v=6)
    for k in range(4):   # pattes de fer en croix
        under(B, be.mtx((0, 0, 0), (0, 0, 45 + 90 * k)), lambda: loft(B, [(0.15, 0, 0.082), (0.32, 0, 0.069), (0.46, 0, 0.049), (0.55, 0, 0.034)], [(0.030, 0.006), (0.020, 0.006), (0.026, 0.006), (0.010, 0.006)], "f_fer", "root", sides=12, power=5, res=3, up=(0, 0, 1)))
    for ob in B.parts:   # couché → debout, face à -Y
        ob.data.transform(be.mtx((0, 0, 0), (90, 0, 0)))
    return B


# --- Stèle ------------------------------------------------------------------------------------------------------------
def build_stele():
    """2,4 m de large, 3,95 m : dalle d'ardoise en ogive entre deux colonnettes, étoile et noms rapportés en bronze."""
    B = HubProp("stele", (0.49, 0.81, 0.86))
    B.glow_strength = 2.2
    for w, d, z0, h, n in ((2.40, 0.96, 0.0, 0.17, 4), (2.16, 0.78, 0.17, 0.15, 3)):
        for i in range(n):
            box(B, (w / n - 0.008, d, h), (-w / 2 + w / n * (i + 0.5), 0, z0 + h / 2), "h_pierre", "root", bevel=0.022)
    box(B, (1.96, 0.60, 0.12), (0, 0, 0.38), "h_pierre", "root", bevel=0.03)
    up = lambda y, z=0.44: be.mtx((0, y, z), (90, 0, 0))
    prism(B, arch(1.86, 3.05, 18), 0.42, "h_pierre", "root", up(0.0), bevel=0.02)
    # moulures concentriques de l'ogive, puis l'ardoise en creux
    for w, h, y, r, kind in ((1.70, 2.92, -0.215, 0.038, "h_pierre"), (1.52, 2.76, -0.225, 0.020, "h_bronze")):
        pts = [(x, y, 0.46 + z) for x, z in arch(w, h, 18)]
        half = len(pts) // 2 + 1
        rod(B, pts[:half], r, kind, sides=16, res=1)
        rod(B, [(-p[0], p[1], p[2]) for p in pts[:half]], r, kind, sides=16, res=1)
        rod(B, [pts[0], (-pts[0][0], pts[0][1], pts[0][2])], r, kind, sides=16, res=1)
    prism(B, arch(1.50, 2.75, 18), 0.05, "h_ardoise", "root", up(-0.20, 0.465), bevel=0.0)
    face = -0.228
    # Étoile à huit branches en relief, cœur froid
    def star():
        for k in range(8):
            R = 0.30 if k % 2 == 0 else 0.19
            for s in (-1, 1):   # deux facettes par branche : l'arête prend la lumière
                bm = bmesh.new()
                a, b, c, d = [bm.verts.new(v) for v in ((0.0, 0.0, 0.030), (R, 0, 0.0), (R * 0.24, s * R * 0.12, 0.0), (0, 0, 0))]
                bm.faces.new((a, b, c) if s < 0 else (a, c, b))
                bmesh.ops.transform(bm, matrix=Matrix.Rotation(k * math.pi / 4, 4, "Z"), verts=bm.verts)
                B.add_bm(bm, "h_bronze", "root", recalc=False)
        torus(B, 0.345, 0.009, (0, 0, 0.004), "h_bronze", "root", U=72, V=10)
        sphere(B, 0.036, (0, 0, 0.024), "glow", "root", u=24, v=14)
    under(B, be.mtx((0, face, 2.52), (90, 0, 0)), star)
    for i, name in enumerate(("FANTASSIN", "SÉVÈRE", "BRÈCHE", "DEMAIN-9")):
        z = 1.93 - 0.285 * i
        letters(B, name, (0, face, z), 0.205)
        if i < 3:
            for s in (-1, 1):
                rod(B, [(s * 0.03, face - 0.002, z - 0.143), (s * 0.40, face - 0.002, z - 0.143)], [0.0045, 0.001], "h_bronze", sides=8, res=1)
            under(B, be.mtx((0, face, z - 0.143), (90, 45, 0)), lambda: box(B, (0.020, 0.020, 0.012), (0, 0, 0), "h_bronze", "root", bevel=0.002))
    # Colonnettes torsadées, bases et chapiteaux
    for s in (-1, 1):
        x, y = s * 0.98, -0.17
        lathe(B, (x, y, 0.44), [(0.135, 0), (0.135, 0.05), (0.115, 0.07), (0.125, 0.095), (0.09, 0.125), (0.082, 0.15)], "h_pierre", sides=40, res=2)
        rows = 44
        bm = bmesh.new()
        rings = []
        for j in range(rows + 1):
            t = j / rows
            rings.append([bm.verts.new((x + math.cos(a) * r, y + math.sin(a) * r, 0.58 + 1.72 * t)) for a, r in
                          [(2 * math.pi * k / 48, 0.074 * (1 + 0.12 * abs(math.cos(3 * (2 * math.pi * k / 48) + 7.0 * t)) )) for k in range(48)]])
        for lo, hi in zip(rings[:-1], rings[1:]):
            for k in range(48):
                bm.faces.new((lo[k], lo[(k + 1) % 48], hi[(k + 1) % 48], hi[k]))
        B.add_bm(bm, "h_pierre", "root", smooth=True)
        lathe(B, (x, y, 2.28), [(0.080, 0), (0.094, 0.012), (0.082, 0.03), (0.088, 0.09), (0.135, 0.16), (0.14, 0.185)], "h_bronze", sides=40, res=2)
        box(B, (0.31, 0.31, 0.06), (x, y, 2.495), "h_pierre", "root", bevel=0.012)
        spike(B, (x, y, 2.52), (x, y, 3.12), 0.125, "h_pierre", "root", sides=8, power=4)
        lathe(B, (x, y, 3.03), [(0.012, 0), (0.030, 0.025), (0.016, 0.055), (0.024, 0.075), (0.002, 0.13)], "h_bronze", sides=20)
    lathe(B, (0, -0.02, 3.43), [(0.045, 0), (0.075, 0.05), (0.04, 0.10), (0.060, 0.15), (0.026, 0.25), (0.003, 0.46)], "h_bronze", sides=28)
    return B


# --- Lumières portées -------------------------------------------------------------------------------------------------
def build_candelabre():
    """Cinq bougies en éventail, fût torsadé, trépied. Flammes à x = 0,26·k, z = 2,13 - 0,04·|k|."""
    B = HubProp("candelabre", (1.0, 0.72, 0.38))
    B.tex = 1024
    for k in range(3):
        a = math.radians(-90 + 120 * k)
        d = Vector((math.cos(a), math.sin(a), 0))
        rod(B, [Vector((0, 0, 0.26)) + d * 0.02, d * 0.12 + Vector((0, 0, 0.22)), d * 0.24 + Vector((0, 0, 0.08)), d * 0.30 + Vector((0, 0, 0.014)), d * 0.34 + Vector((0, 0, 0.022))], [0.020, 0.019, 0.017, 0.016, 0.011], sides=12)
    lathe(B, (0, 0, 0.22), [(0.03, 0), (0.05, 0.03), (0.03, 0.07)], "h_bronze", sides=24)
    loft(B, [(0, 0, 0.26 + 0.05 * i) for i in range(32)], [0.021] * 32, "f_fer", "root", sides=16, power=5, twist=9 * math.pi)
    for z in (1.0, 1.80):
        lathe(B, (0, 0, z), [(0.024, 0), (0.044, 0.02), (0.024, 0.045)], "h_bronze", sides=24, res=2)
    for k in range(-2, 3):
        x, y = 0.26 * k, 1.90 - 0.04 * abs(k)
        if k:
            s = 1 if k > 0 else -1
            rod(B, [(0, 0, 1.70 - 0.05 * abs(k)), (x * 0.45, 0, 1.60), (x * 0.9, 0, 1.66), (x, 0, y - 0.045)], [0.013, 0.012, 0.011, 0.010], sides=12)
            rod(B, [(x * 0.45, 0, 1.60), (x * 0.45 + s * 0.05, 0, 1.55), (x * 0.45 + s * 0.02, 0, 1.52), (x * 0.45 - s * 0.01, 0, 1.545)], [0.008, 0.007, 0.006, 0.004], sides=8)
        lathe(B, (x, 0, y - 0.05), [(0.010, 0), (0.016, 0.018), (0.058, 0.034), (0.064, 0.046), (0.060, 0.047), (0.032, 0.038)], "h_bronze", sides=28, res=2)
        candle(B, (x, 0, y - 0.012), 0.23, 0.028, seed=abs(k) * 3 + (k > 0))
    return B


def build_bougie():
    """Bougeoir à anse : flamme à 0,235 m."""
    B = HubProp("bougie", (1.0, 0.72, 0.38))
    B.tex = 512
    lathe(B, (0, 0, 0), [(0.07, 0), (0.092, 0.006), (0.098, 0.022), (0.092, 0.022), (0.05, 0.010), (0.034, 0.014), (0.033, 0.045), (0.042, 0.052)], "h_bronze", sides=40, res=2)
    torus(B, 0.024, 0.0045, (0.112, 0, 0.022), "h_bronze", "root", rot=(90, 0, 0), U=24, V=8)
    candle(B, (0, 0, 0.03), 0.20, 0.026, seed=5)
    return B


def lantern_body(B, top):
    """Lanterne pendue par le haut (z = top) ; la bougie brûle dedans, flamme à top - 0,235."""
    torus(B, 0.028, 0.006, (0, 0, top - 0.02), "f_fer", "root", rot=(90, 0, 0), U=24, V=8)
    lathe(B, (0, 0, top - 0.145), [(0.172, 0), (0.178, 0.006), (0.150, 0.020), (0.095, 0.060), (0.060, 0.078), (0.056, 0.092), (0.030, 0.104), (0.012, 0.115)], "f_fer", sides=48, res=2)
    for k in range(6):   # évents du chapeau
        a = math.radians(60 * k)
        box(B, (0.012, 0.022, 0.012), (math.cos(a) * 0.058, math.sin(a) * 0.058, top - 0.060), "h_noir", "root", rot=(0, 0, math.degrees(a)), bevel=0.0)
        rod(B, [(math.cos(a) * 0.135, math.sin(a) * 0.135, top - 0.135), (math.cos(a) * 0.150, math.sin(a) * 0.150, top - 0.28), (math.cos(a) * 0.128, math.sin(a) * 0.128, top - 0.435)], 0.0075, sides=10)
    lathe(B, (0, 0, top - 0.468), [(0.03, 0), (0.10, 0.004), (0.140, 0.014), (0.145, 0.028), (0.135, 0.036), (0.02, 0.034)], "f_fer", sides=48, res=2)
    for z in (-0.20, -0.37):
        torus(B, 0.147 if z > -0.3 else 0.142, 0.0045, (0, 0, top + z), "f_fer", "root", U=48, V=8)
    spike(B, (0, 0, top - 0.465), (0, 0, top - 0.500), 0.014, "f_fer", "root", sides=16)
    candle(B, (0, 0, top - 0.436), 0.155, 0.032, seed=8)


def build_lanterne():
    """Origine au point d'accroche."""
    B = HubProp("lanterne", (1.0, 0.72, 0.38))
    B.tex = 1024
    lantern_body(B, 0.0)
    return B


def build_lanterne_pied():
    """Potence de fer forgé : la lanterne pend à 1,95 m d'une crosse, à l'aplomb du pied."""
    B = HubProp("lanterne_pied", (1.0, 0.72, 0.38))
    B.tex = 1024
    y = 0.20
    lathe(B, (0, y, 0), [(0.17, 0), (0.18, 0.012), (0.175, 0.04), (0.10, 0.06), (0.05, 0.10), (0.03, 0.16)], "f_fer", sides=40, res=2)
    loft(B, [(0, y, 0.12 + 0.05 * i) for i in range(33)], [0.019] * 33, "f_fer", "root", sides=16, power=5, twist=6 * math.pi)
    lathe(B, (0, y, 1.0), [(0.022, 0), (0.040, 0.02), (0.022, 0.045)], "h_bronze", sides=24, res=2)
    rod(B, [(0, y, 1.70), (0, y + 0.01, 1.92), (0, y - 0.03, 2.09), (0, y - 0.13, 2.13), (0, 0.0, 2.06), (0, -0.01, 1.98), (0, 0.02, 1.955), (0, 0.035, 1.985)], [0.019, 0.018, 0.016, 0.014, 0.012, 0.010, 0.009, 0.006], sides=12)
    rod(B, [(0, y, 1.72), (0, y - 0.09, 1.80), (0, y - 0.14, 1.92), (0, y - 0.10, 1.99), (0, y - 0.065, 1.94)], [0.011, 0.010, 0.009, 0.008, 0.005], sides=10)
    lantern_body(B, 1.955)
    return B


# --- Pied du foyer ----------------------------------------------------------------------------------------------------
def build_trempe():
    """Bac de trempe en douves cerclées, eau noire, pince et lame qui refroidit."""
    B = HubProp("trempe", (1.0, 0.72, 0.38))
    B.tex = 1024
    n = 18
    for k in range(n):
        a = 2 * math.pi * k / n
        under(B, be.mtx((0, 0, 0), (0, 0, math.degrees(a))), lambda: loft(B, [(0.372, 0, 0.0), (0.405, 0, 0.36), (0.435, 0, 0.72 + 0.006 * (k % 3))], [(0.026, 0.066), (0.027, 0.0715), (0.026, 0.0765)], "h_bois_v", "root", sides=16, power=6, up=(0, -1, 0)))
    for z, r in ((0.10, 0.432), (0.56, 0.474)):
        lathe(B, (0, 0, z), [(r - 0.012, -0.03), (r, -0.027), (r + 0.003, 0.027), (r - 0.010, 0.030)], "f_fer", sides=72, res=1, caps=False)
    lathe(B, (0, 0, 0.60), [(0.41, 0), (0.2, 0.001), (0.002, 0.0015)], "h_eau", sides=48, res=1, caps=False)
    for s in (-1, 1):
        rod(B, [(s * 0.012 + 0.10, 0.12, 0.45), (s * 0.010 + 0.17, 0.20, 0.80), (s * 0.028 + 0.26, 0.30, 1.22)], 0.008, sides=10, res=2)
    cyl(B, 0.015, 0.028, (0.17, 0.20, 0.80), "f_fer", "root", rot=(60, 0, -30), sides=16, bevel=0.003)
    return B


def build_charbon():
    """Tas de charbon, pelle plantée."""
    B = HubProp("charbon", (1.0, 0.72, 0.38))
    B.tex = 1024
    rnd = random.Random(21)
    lathe(B, (0, 0, 0), [(0.46, 0), (0.36, 0.10), (0.20, 0.24), (0.06, 0.30), (0.002, 0.305)], "h_noir", sides=32, wobble=0.12, seed=4)
    for i in range(95):
        a, q = rnd.uniform(0, 6.28), rnd.random() ** 0.6
        r = 0.50 * q
        z = max(0.02, 0.31 * (1 - q ** 1.3))
        forge.rock(B, rnd.uniform(0.032, 0.075), (math.cos(a) * r, math.sin(a) * r, z), "root", seed=i, kind="h_charbon", detail=2, rough=0.45, scale=(1, rnd.uniform(0.7, 1.1), rnd.uniform(0.6, 0.9)))
    rod(B, [(0.10, 0.02, 0.24), (0.22, 0.16, 0.72), (0.34, 0.30, 1.22)], 0.016, "h_bois_v", sides=16, res=2)
    under(B, be.mtx((0.08, 0.0, 0.17), (-14, 14, 40)), lambda: loft(B, [(0, 0, -0.14), (0, 0, -0.10), (0, 0, 0.08), (0, 0, 0.13)], [(0.055, 0.004), (0.095, 0.006), (0.105, 0.007), (0.03, 0.016)], "f_fer", "root", sides=20, power=3, res=3))
    return B


def build_vasque():
    """Vasque de l'allée : pied de pierre tourné, coupe de bronze à godrons. Braises : hub_embers.py. Feu à 1,11 m."""
    B = HubProp("vasque", (1.0, 0.50, 0.16))
    B.tex = 1024
    dalle_usee(B, (0.80, 0.80, 0.13), (0, 0, 0.065), 3, 15)
    dalle_usee(B, (0.66, 0.66, 0.05), (0, 0, 0.152), 8, 9)
    lathe(B, (0, 0, 0.176), [(0.30, 0), (0.315, 0.025), (0.30, 0.055), (0.245, 0.075), (0.215, 0.12), (0.185, 0.28), (0.180, 0.40), (0.205, 0.46), (0.235, 0.475), (0.235, 0.505), (0.17, 0.53)], "h_pierre", sides=120, res=5,
          seed=12, eclats=([(0.315, 0.03), (0.235, 0.49), (0.215, 0.12), (0.185, 0.28)], 20))
    lathe(B, (0, 0, 0.70), [(0.12, 0), (0.15, 0.02), (0.11, 0.05), (0.10, 0.075), (0.14, 0.095)], "h_bronze", sides=48)
    coupe = [(0.12, 0), (0.25, 0.025), (0.36, 0.085), (0.425, 0.165), (0.445, 0.235), (0.455, 0.262), (0.492, 0.272), (0.500, 0.290), (0.490, 0.306), (0.440, 0.306), (0.420, 0.275), (0.36, 0.215), (0.20, 0.17), (0.002, 0.165)]
    lathe(B, (0, 0, 0.785), coupe, "h_bronze", sides=80)
    for k in range(20):   # godrons
        a = 2 * math.pi * k / 20
        d = Vector((math.cos(a), math.sin(a), 0))
        rod(B, [d * 0.235 + Vector((0, 0, 0.808)), d * 0.352 + Vector((0, 0, 0.862)), d * 0.426 + Vector((0, 0, 0.950)), d * 0.448 + Vector((0, 0, 1.025))], [0.010, 0.018, 0.024, 0.012], "h_bronze", sides=10)
    return B


def build_foyer():
    """Grille basse et chenets du feu de forge. Charbons et bûches : hub_embers.py. Feu à 0,11 m."""
    B = HubProp("foyer", (1.0, 0.50, 0.16))
    B.tex = 1024
    for y in (-0.41, 0.41):
        box(B, (1.50, 0.045, 0.055), (0, y, 0.030), "f_fer", "root", bevel=0.008)
    for sx in (-1, 1):
        box(B, (0.045, 0.82, 0.055), (sx * 0.73, 0, 0.030), "f_fer", "root", bevel=0.008)
        # Chenets : pied en volute, hampe torsadée, bouton de bronze
        rod(B, [(sx * 0.62, -0.50, 0.012), (sx * 0.62, -0.45, 0.06), (sx * 0.62, -0.41, 0.10)], [0.012, 0.016, 0.018], sides=12)
        loft(B, [(sx * 0.62, -0.41, 0.06 + 0.03 * i) for i in range(9)], [0.016] * 9, "f_fer", "root", sides=12, power=5, twist=2 * math.pi)
        lathe(B, (sx * 0.62, -0.41, 0.295), [(0.014, 0), (0.030, 0.012), (0.034, 0.030), (0.022, 0.052), (0.003, 0.060)], "h_bronze", sides=24, res=2)
    for i in range(13):
        rod(B, [(-0.66 + 0.11 * i, -0.40, 0.045), (-0.66 + 0.11 * i, 0.40, 0.045)], 0.010, sides=8, res=1)
    return B


# --- Râtelier d'hast ---------------------------------------------------------------------------------------------------
def pole(B, x, tip, seed):
    """Hampe de frêne qui penche vers l'arrière, douille rivetée, talon ferré ; `tip` pose le fer dans l'axe de la hampe."""
    lean = math.degrees(math.atan2(0.26, 1.50))
    def shaft():
        lathe(B, (0, 0, 0.05), [(0.0165, 0), (0.0185, 0.25), (0.0175, 1.2), (0.0160, 1.86)], "h_frene", sides=18, wobble=0.01, seed=seed)
        lathe(B, (0, 0, 0.0), [(0.004, 0), (0.013, 0.03), (0.021, 0.06), (0.021, 0.12), (0.018, 0.125)], "f_fer", sides=18, res=1)
        for i in range(7):
            torus(B, 0.0185, 0.0028, (0, 0, 0.98 + 0.012 * i), "h_cuir", "root", U=18, V=6)
        lathe(B, (0, 0, 1.80), [(0.0205, 0), (0.0225, 0.01), (0.0195, 0.05), (0.0165, 0.17), (0.0130, 0.20)], "h_acier", sides=20, res=2)
        for z in (1.83, 1.88):
            sphere(B, 0.006, (0, -0.021, z), "h_bronze", "root", u=8, v=5)
        tip(1.98)
    under(B, be.mtx((x, -0.17, 0.115), (-lean, 0, 0)), shaft)


def build_lances():
    """Râtelier de 2,2 m face à -Y : épieu, pertuisane, hallebarde, vouge et corsèque. Traverse à encoches, socle percé."""
    B = HubProp("lances", (1.0, 0.72, 0.38))
    for sx in (-1, 1):
        box(B, (0.10, 0.62, 0.085), (sx * 1.02, -0.02, 0.045), "h_bois", "root", bevel=0.012)
        loft(B, [(sx * 1.02, 0.06, z) for z in (0.08, 0.12, 0.9, 1.60, 1.66)], [(0.048, 0.055), (0.052, 0.060), (0.045, 0.052), (0.048, 0.056), (0.042, 0.050)], "h_bois_v", "root", sides=24, power=6)
        lathe(B, (sx * 1.02, 0.06, 1.655), [(0.040, 0), (0.048, 0.012), (0.026, 0.032), (0.038, 0.062), (0.024, 0.092), (0.003, 0.122)], "h_bronze", sides=24)
        rod(B, [(sx * 1.02, -0.26, 0.085), (sx * 1.02, -0.14, 0.22), (sx * 1.02, 0.01, 0.44)], [(0.026, 0.030), (0.022, 0.026), (0.026, 0.030)], "h_bois_v", sides=16)
        for z in (0.14, 1.44):
            box(B, (0.112, 0.128, 0.035), (sx * 1.02, 0.06, z), "f_fer", "root", bevel=0.005)
    plank(B, (2.0, 0.24, 0.055), (0, -0.14, 0.095), bevel=0.012, seed=5)
    box(B, (2.02, 0.050, 0.085), (0, 0.085, 1.48), "h_bois", "root", bevel=0.010)
    xs = [-0.76, -0.38, 0.0, 0.38, 0.76]
    for i in range(6):   # dents de la traverse : les hampes se calent entre elles
        x = -0.95 + 0.38 * i
        loft(B, [(x, 0.10, 1.48), (x, 0.03, 1.48), (x, -0.035, 1.485), (x, -0.075, 1.50)], [(0.13 if i in (0, 5) else 0.145, 0.036), (0.135, 0.034), (0.10, 0.030), (0.05, 0.022)], "h_bois", "root", sides=20, power=5, up=(0, 0, 1))
    for x in xs:
        lathe(B, (x, -0.17, 0.118), [(0.024, 0), (0.036, 0.002), (0.036, 0.012), (0.024, 0.014)], "f_fer", sides=24, res=1, caps=False)
    flat = lambda z, t=0.0: be.mtx((0, t, z), (90, 0, 0))

    def leaf(z, long, wide, ears=False):
        loft(B, [(0, 0, z - 0.02), (0, 0, z + 0.03), (0, 0, z + long * 0.28), (0, 0, z + long * 0.62), (0, 0, z + long * 0.90), (0, 0, z + long)],
             [(0.012, 0.012), (0.014, 0.012), (wide, 0.011), (wide * 0.72, 0.009), (wide * 0.24, 0.005), (0.0015, 0.001)], "h_acier", "root", sides=16, power=1.15, res=5)
        if ears:
            for s in (-1, 1):
                rod(B, [(0, 0, z - 0.03), (s * 0.07, 0, z - 0.015), (s * 0.105, 0, z + 0.05), (s * 0.108, 0, z + 0.11)], [(0.014, 0.009), (0.013, 0.008), (0.010, 0.006), (0.001, 0.001)], "h_acier", sides=12)

    def boar(z):
        leaf(z, 0.34, 0.040)
        rod(B, [(-0.085, 0, z - 0.045), (0, 0, z - 0.055), (0.085, 0, z - 0.045)], [0.006, 0.011, 0.006], "h_bronze", sides=12)

    def halberd(z):
        spike(B, (0, 0, z - 0.02), (0, 0, z + 0.36), 0.014, "h_acier", "root", sides=8, power=4)
        edge = [(0.0, -0.115), (0.075, -0.095), (0.150, -0.145), (0.178, -0.02), (0.160, 0.105), (0.085, 0.052), (0.0, 0.060)]
        prism(B, edge, 0.013, "h_acier", "root", flat(z - 0.02), bevel=0.002, edge_thin=[2, 3, 4])
        prism(B, [(-0.150, -0.055), (-0.060, 0.030), (0.0, 0.045), (0.0, -0.075), (-0.070, -0.040)], 0.012, "h_acier", "root", flat(z - 0.02), bevel=0.002)
        cyl(B, 0.012, 0.016, (0.095, 0, z - 0.03), "h_bronze", "root", rot=(90, 0, 0), sides=16, bevel=0.002)

    def glaive(z):
        path = [(0.0, z - 0.02), (0.004, z + 0.06), (0.012, z + 0.20), (0.004, z + 0.34), (-0.030, z + 0.44)]
        loft(B, [(x, 0, h) for x, h in path], [(0.014, 0.011), (0.034, 0.009), (0.042, 0.008), (0.030, 0.006), (0.0015, 0.001)], "h_acier", "root", sides=16, power=1.3, res=5)
        prism(B, [(-0.02, -0.02), (-0.075, 0.035), (-0.020, 0.030)], 0.010, "h_acier", "root", flat(z + 0.05), bevel=0.001)

    for i, tip in enumerate((boar, lambda z: leaf(z, 0.42, 0.058, True), halberd, glaive, lambda z: leaf(z, 0.30, 0.030, True))):
        pole(B, xs[i], tip, 60 + i)
    # Fanion d'exercice noué à la pertuisane
    loft(B, [(-0.385, 0.075, 1.74), (-0.40, 0.055, 1.66), (-0.375, 0.050, 1.55), (-0.41, 0.045, 1.43)], [(0.012, 0.012), (0.034, 0.008), (0.042, 0.006), (0.030, 0.003)], "h_drap", "root", sides=16, res=4)
    return B


# --- Armoire du vestiaire -----------------------------------------------------------------------------------------------
def build_armoire():
    """1,9 m × 1 m × 2,9 m, face à -Y : deux battants à remplage d'ogives, pentures forgées, corniche crénelée, étoile du parvis."""
    B = HubProp("armoire", (1.0, 0.72, 0.38))
    B.tex = 2048
    f = -0.47   # nu de la façade
    for w, d, z, h in ((2.02, 1.10, 0.0, 0.11), (1.95, 1.04, 0.11, 0.06)):
        rbox(B, (w, d, h), (0, 0, z + h / 2), "h_bois", "root", bevel=0.014)
    for sx in (-1, 1):   # flancs : trois planches debout et leurs traverses
        for i in range(3):
            box(B, (0.045, 0.298, 2.44), (sx * 0.905, -0.30 + 0.302 * i, 1.39), "h_bois_v", "root", bevel=0.006)
        for z in (0.26, 1.40, 2.52):
            box(B, (0.030, 0.90, 0.13), (sx * 0.940, 0, z), "h_bois", "root", bevel=0.008)
        # Pilastre d'angle : demi-colonne sur base, chapiteau de bronze
        loft(B, [(sx * 0.895, f, z) for z in (0.17, 0.2, 2.58, 2.61)], [(0.062, 0.062)] * 4, "h_bois_v", "root", sides=24, power=6)
        lathe(B, (sx * 0.895, f - 0.055, 0.17), [(0.058, 0), (0.060, 0.03), (0.046, 0.05), (0.050, 0.07), (0.034, 0.10), (0.032, 1.2), (0.032, 2.18), (0.040, 2.20)], "h_bois_v", sides=28, res=2)
        lathe(B, (sx * 0.895, f - 0.055, 2.36), [(0.036, 0), (0.043, 0.01), (0.036, 0.025), (0.046, 0.075), (0.064, 0.115), (0.066, 0.13)], "h_bronze", sides=28, res=2)
    box(B, (1.80, 0.03, 2.44), (0, 0.46, 1.39), "h_bois_v", "root", bevel=0.004)
    box(B, (1.72, 0.05, 0.09), (0, f, 0.215), "h_bois", "root", bevel=0.008)
    box(B, (1.72, 0.05, 0.10), (0, f, 2.56), "h_bois", "root", bevel=0.008)
    box(B, (1.70, 0.02, 2.36), (0, f + 0.045, 1.39), "h_noir", "root", bevel=0.0)
    up = lambda x, y, z: be.mtx((x, y, z), (90, 0, 0))
    for s in (-1, 1):
        cx = s * 0.417
        for i in range(3):   # fond du battant en planches
            plank(B, (0.268, 0.030, 2.24), (cx - 0.272 + 0.272 * i, f - 0.004, 1.385), kind="h_bois_v", bevel=0.005, seed=70 + i + 3 * (s > 0))
        for x in (-0.372, 0.372):
            box(B, (0.082, 0.034, 2.24), (cx + x, f - 0.034, 1.385), "h_bois_v", "root", bevel=0.007)
        for z in (0.312, 1.36, 2.455):
            box(B, (0.665, 0.034, 0.100), (cx, f - 0.034, z), "h_bois", "root", bevel=0.007)
        for z0, h in ((0.372, 0.92), (1.42, 0.97)):   # remplage : deux lancettes sous une ogive, trilobe au sommet
            for dx in (-0.158, 0.158):
                pts = [(cx + dx + x, f - 0.036, z0 + z) for x, z in arch(0.285, h * 0.80, 12)]
                rod(B, pts + [pts[0]], 0.0115, "h_bois_v", sides=10, res=1)
            for r, dx, dz in ((0.052, 0.0, 0.0), (0.036, -0.215, 0.028), (0.036, 0.215, 0.028)):
                torus(B, r, 0.0085, (cx + dx, f - 0.036, z0 + h * 0.86 + dz), "h_bois", "root", rot=(90, 0, 0), U=32, V=8)
            sphere(B, 0.017, (cx, f - 0.036, z0 + h * 0.86), "h_bronze", "root", scale=(1, 0.6, 1), u=16, v=10)
        # Pentures : trois bandes qui s'ouvrent en volutes, clouées, sur gonds
        for z in (0.312, 1.36, 2.455):
            y = f - 0.057
            x0 = s * 0.822
            loft(B, [(x0, y, z), (x0 - s * 0.10, y, z), (x0 - s * 0.36, y, z), (x0 - s * 0.56, y, z), (x0 - s * 0.68, y, z)], [(0.004, 0.030), (0.004, 0.026), (0.004, 0.018), (0.004, 0.013), (0.003, 0.003)], "f_fer", "root", sides=16, power=5, up=(0, 0, 1))
            for k in (-1, 1):
                for at, r in ((0.16, 0.034), (0.40, 0.026)):
                    pts = [(x0 - s * (at + 0.055 * t + math.cos(5.2 * t) * r * (1 - 0.6 * t) - r), y, z + k * (0.014 + math.sin(min(5.2 * t, 5.2)) * r * (1 - 0.6 * t) * 0.9 + 0.020 * t)) for t in [j / 10 for j in range(11)]]
                    rod(B, pts, [0.0075 - 0.0040 * j / 10 for j in range(11)], sides=8, res=2)
            for at in (0.05, 0.22, 0.34, 0.50):
                sphere(B, 0.0095, (x0 - s * at, y - 0.006, z), "f_fer", "root", scale=(1, 0.7, 1), u=10, v=6)
            cyl(B, 0.016, 0.105, (s * 0.838, f - 0.050, z), "f_fer", "root", sides=16, bevel=0.003)
        # Anneau de tirage sur rosace
        cyl(B, 0.036, 0.010, (s * 0.070, f - 0.057, 1.52), "h_bronze", "root", rot=(90, 0, 0), sides=28, bevel=0.003)
        sphere(B, 0.013, (s * 0.070, f - 0.070, 1.535), "h_bronze", "root", u=12, v=8)
        torus(B, 0.038, 0.0055, (s * 0.070, f - 0.074, 1.496), "h_bronze", "root", rot=(84, 0, 0), U=32, V=8)
    lathe(B, (0, f - 0.040, 0.27), [(0.020, 0), (0.021, 0.02), (0.017, 0.05), (0.017, 2.18), (0.021, 2.21), (0.020, 2.23)], "h_bois_v", sides=20, res=1)
    # Corniche : moulures, dents, crête d'ogives entre deux fleurons, étoile au milieu
    for w, d, z, h in ((1.94, 1.03, 2.61, 0.055), (2.02, 1.08, 2.665, 0.045), (2.10, 1.13, 2.710, 0.060)):
        rbox(B, (w, d, h), (0, 0, z + h / 2), "h_bois", "root", bevel=0.012)
    for i in range(21):
        box(B, (0.048, 0.030, 0.038), (-0.94 + 0.094 * i, -0.535, 2.688), "h_bois", "root", bevel=0.004)
    for i in range(8):
        x = -0.735 + 0.21 * i
        if abs(x) > 0.13:
            rod(B, [(x + px, -0.50, 2.765 + pz) for px, pz in arch(0.185, 0.150, 10)[1:]], 0.0105, "h_bois_v", sides=10, res=1)
            sphere(B, 0.017, (x, -0.50, 2.932), "h_bronze", "root", u=12, v=8)
    for s in (-1, 1):
        rbox(B, (0.15, 0.15, 0.09), (s * 0.935, -0.455, 2.815), "h_bois", "root", bevel=0.010)
        lathe(B, (s * 0.935, -0.455, 2.86), [(0.050, 0), (0.056, 0.012), (0.026, 0.036), (0.046, 0.075), (0.052, 0.10), (0.030, 0.145), (0.017, 0.20), (0.003, 0.27)], "h_bronze", sides=28)
    prism(B, arch(0.36, 0.34, 14), 0.055, "h_bois_v", "root", up(0, -0.49, 2.765), bevel=0.010)
    under(B, be.mtx((0, -0.527, 2.915), (90, 0, 0)), lambda: [prism(B, [(0, -0.013), (0.100 if k % 2 == 0 else 0.060, 0), (0, 0.013)], 0.009, "h_bronze", "root", Matrix.Rotation(k * math.pi / 4, 4, "Z"), bevel=0.0) for k in range(8)])
    lathe(B, (0, -0.49, 3.10), [(0.020, 0), (0.030, 0.012), (0.014, 0.034), (0.024, 0.060), (0.003, 0.115)], "h_bronze", sides=20)
    return B


# --- Lutrin du guide de combat --------------------------------------------------------------------------------------------
def build_lutrin():
    """Pied tourné sur trois griffes, pupitre incliné vers -Y, grand livre ouvert, signet ; tablette de bougeoir à x -0,48, 1,215 m."""
    B = HubProp("lutrin", (1.0, 0.72, 0.38))
    B.tex = 1024
    for k in range(3):
        a = math.radians(-90 + 120 * k)
        c, n = math.cos(a), math.sin(a)
        rod(B, [(c * 0.03, n * 0.03, 0.20), (c * 0.15, n * 0.15, 0.17), (c * 0.25, n * 0.25, 0.07), (c * 0.31, n * 0.31, 0.030), (c * 0.345, n * 0.345, 0.034)], [(0.030, 0.042), (0.028, 0.036), (0.024, 0.028), (0.030, 0.026), (0.016, 0.016)], "h_bois_v", sides=18)
    lathe(B, (0, 0, 0.12), [(0.030, 0), (0.060, 0.02), (0.066, 0.06), (0.050, 0.10), (0.036, 0.14), (0.052, 0.18), (0.036, 0.22), (0.031, 0.46), (0.040, 0.62), (0.062, 0.68), (0.045, 0.73), (0.034, 0.77), (0.040, 0.90), (0.075, 0.97)], "h_bois_v", sides=36)
    lathe(B, (0, 0, 0.785), [(0.062, 0), (0.069, 0.008), (0.069, 0.024), (0.060, 0.032)], "h_bronze", sides=36, res=1, caps=False)
    tilt = 22.0
    def ink(strokes, s, top, kind="h_encre"):
        """Traits de plume : rubans plats posés sur la page. strokes : (u0, y0, u1, y1, largeur), u de 0 (dos) à 1 (tranche)."""
        bm = bmesh.new()
        for u0, y0, u1, y1, w in strokes:
            dx, dy = (u1 - u0) * 0.318, y1 - y0
            n = max(1e-6, math.hypot(dx, dy))
            ox, oy = -dy / n * w / 2, dx / n * w / 2
            at = lambda u, y, k: bm.verts.new((s * (0.002 + 0.318 * u + k * ox), y + k * oy, top(u) + 0.0007))
            quad = [at(u0, y0, 1), at(u0, y0, -1), at(u1, y1, -1), at(u1, y1, 1)]
            bm.faces.new(quad if s < 0 else quad[::-1])
        bmesh.ops.recalc_face_normals(bm, faces=bm.faces)
        for f in bm.faces:
            if f.normal.z < 0:
                f.normal_flip()
        B.add_bm(bm, kind, "root", 0.0)
    def script(s, top):
        """Page manuscrite : mots de jambages, hampes et liaisons ; lettrine à droite, place du croquis à gauche."""
        rnd, pen = random.Random(12 + s), []
        read = lambda u: u if s > 0 else 1 - u   # on lit de gauche à droite : vers la tranche à droite, vers le dos à gauche
        for j in range(17):
            y, left = 0.140 - 0.0225 * j, 0.13 if s > 0 else 0.10
            if s < 0 and 4 <= j <= 12:
                continue
            if s > 0 and j < 3:
                left += 0.17
            u, end = left, 0.88 - (rnd.uniform(0.15, 0.45) if j in (7, 16) else rnd.uniform(0.0, 0.03))
            while u < end:
                for _ in range(rnd.randint(2, 8)):
                    if u > end:
                        break
                    kind, h = rnd.random(), 0.0075
                    up = 0.0065 if kind < 0.18 else 0.0
                    down = 0.0055 if 0.18 <= kind < 0.30 else 0.0
                    for _ in range(rnd.choice((1, 2, 2, 3))):
                        pen.append((read(u), y - down, read(u + 0.004), y + h + up, 0.0019))
                        pen.append((read(u), y + 0.0008, read(u + 0.013), y + h, 0.0008))
                        up = down = 0.0
                        u += 0.0125
                    u += 0.004
                u += 0.022
        ink(pen, s, top)
        if s > 0:   # lettrine : cadre d'or, lettre peinte en bleu ardoise
            ink([(0.13, 0.121, 0.27, 0.121, 0.058)], s, lambda u: top(u) - 0.0004, "h_drap")
            ink([(0.145, 0.095, 0.205, 0.147, 0.0055), (0.205, 0.147, 0.255, 0.095, 0.0035), (0.165, 0.112, 0.238, 0.112, 0.003), (0.13, 0.0925, 0.27, 0.0925, 0.002), (0.13, 0.1495, 0.27, 0.1495, 0.002), (0.133, 0.092, 0.133, 0.150, 0.002), (0.267, 0.092, 0.267, 0.150, 0.002)], s, lambda u: top(u) + 0.0003, "h_page")
    def figure():
        """Croquis de la page de gauche : une épée au trait, sa coupe en arc fléché, et ses hachures."""
        top = lambda t: 0.0318 + 0.012 + 0.040 * math.sin(min(1.0, t * 3.0) * math.pi / 2) * (1 - 0.72 * t ** 1.5)
        pen, a = [], math.radians(146)
        o, d, n = (0.115, -0.108), (-math.cos(a), math.sin(a)), (math.sin(a), math.cos(a))
        P = lambda l, w: ((o[0] + d[0] * l + n[0] * w) / 0.318, o[1] + d[1] * l + n[1] * w)
        line = lambda p, q, w: pen.append((*P(*p), *P(*q), w))
        for w in (-1, 1):
            line((0.045, 0.0075 * w), (0.175, 0.0062 * w), 0.0013)
            line((0.175, 0.0062 * w), (0.198, 0.0), 0.0013)
            line((0.0, 0.0032 * w), (0.040, 0.0032 * w), 0.0011)
            line((0.040, 0.026 * w), (0.046, 0.0), 0.0034)
        line((0.05, 0.0), (0.150, 0.0), 0.0007)
        for k in range(6):
            line((0.004 + 0.006 * k, -0.0032), (0.007 + 0.006 * k, 0.0032), 0.0008)
        for k in range(15):
            line((0.055 + 0.008 * k, 0.001), (0.059 + 0.008 * k, 0.0062), 0.0006)
        for k in range(8):   # pommeau
            b, c = 2 * math.pi * k / 8, 2 * math.pi * (k + 1) / 8
            line((-0.006 + 0.006 * math.cos(b), 0.006 * math.sin(b)), (-0.006 + 0.006 * math.cos(c), 0.006 * math.sin(c)), 0.0012)
        arc = [(0.172 * math.cos(b), 0.172 * math.sin(b)) for b in [math.radians(-6 - 2.6 * k) for k in range(13)]]
        for i, (p, q) in enumerate(zip(arc[:-1], arc[1:])):
            line(p, q, 0.0006 + 0.0016 * i / 12)
        for w in (-1, 1):
            line(arc[-1], (arc[-1][0] + 0.010 - 0.004 * w, arc[-1][1] + 0.010 * (1 + 0.5 * w)), 0.0016)
        ink(pen, -1, top)
    def desk():
        box(B, (0.80, 0.60, 0.035), (0, 0, 0.0), "h_bois", "root", bevel=0.010)
        for sx in (-1, 1):
            box(B, (0.035, 0.62, 0.055), (sx * 0.40, 0, 0.004), "h_bois", "root", bevel=0.010)
        box(B, (0.80, 0.030, 0.062), (0, -0.300, 0.026), "h_bois", "root", bevel=0.008)   # rebord qui retient le livre
        rod(B, [(-0.36, -0.318, 0.026), (0.36, -0.318, 0.026)], 0.005, "h_bronze", sides=8, res=1)
        # Livre : reliure de cuir, deux blocs de pages bombés vers le dos, manuscrit à la plume et croquis de coupe
        box(B, (0.665, 0.455, 0.012), (0, -0.045, 0.026), "h_cuir", "root", bevel=0.004)
        for s in (-1, 1):
            bm = bmesh.new()
            rows = []
            for i in range(15):
                t = i / 14
                h = 0.012 + 0.040 * math.sin(min(1.0, t * 3.0) * math.pi / 2) * (1 - 0.72 * t ** 1.5)
                rows.append([bm.verts.new((s * (0.002 + 0.318 * t), y, z)) for y, z in ((-0.262, 0.031), (-0.262, 0.031 + h), (0.172, 0.031 + h), (0.172, 0.031))])
            for lo, hi in zip(rows[:-1], rows[1:]):
                for k in range(3):
                    bm.faces.new((lo[k], hi[k], hi[k + 1], lo[k + 1]))
            bm.faces.new(rows[-1])
            B.add_bm(bm, "h_page", "root", 0.0, recalc=True)
            top = lambda t: 0.0318 + 0.012 + 0.040 * math.sin(min(1.0, t * 3.0) * math.pi / 2) * (1 - 0.72 * t ** 1.5)
            script(s, top)
        figure()
        loft(B, [(0.0, 0.18, 0.045), (0.004, 0.05, 0.050), (0.010, -0.16, 0.052), (0.014, -0.285, 0.060), (0.020, -0.322, 0.040), (0.026, -0.330, -0.05), (0.020, -0.326, -0.12)], [(0.009, 0.0012)] * 7, "h_drap", "root", sides=8, res=4)
    under(B, be.mtx((0, -0.02, 1.155), (tilt, 0, 0)), desk)
    rod(B, [(-0.36, 0.10, 1.185), (-0.42, 0.13, 1.175), (-0.48, 0.14, 1.190)], [0.012, 0.010, 0.012], sides=12)
    cyl(B, 0.115, 0.020, (-0.48, 0.14, 1.205), "h_bois", "root", sides=40, bevel=0.006)
    torus(B, 0.116, 0.004, (-0.48, 0.14, 1.205), "h_bronze", "root", U=44, V=8)
    return B


BUILDS = {k[6:]: v for k, v in list(globals().items()) if k.startswith("build_")}



def ember_png(size=256, cells=46):
    """Braise vue de près : croûte sombre, cœur clair dans les fentes (Voronoï raccordable). Facteur de l'émission."""
    import numpy as np
    seeds = np.random.default_rng(5).random((cells, 2))
    v, u = np.mgrid[0:size, 0:size] / size
    d = np.sort(np.stack([np.hypot((u - x + 0.5) % 1 - 0.5, (v - y + 0.5) % 1 - 0.5) for x, y in seeds]), 0)
    gap = np.clip(1 - (d[1] - d[0]) * 11, 0, 1) ** 1.6
    heat = 0.10 + 0.22 * np.clip(1 - d[0] * 7, 0, 1) + 0.9 * gap
    rgb = np.stack([heat, heat ** 1.25, heat ** 1.7], -1)
    raw = (np.clip(rgb, 0, 1) * 255 + 0.5).astype(np.uint8)
    return png(b"".join(b"\0" + r.tobytes() for r in raw), size)


def png(rows, size):
    """PNG carré 8 bits RVB ; rows = lignes précédées de leur filtre (une seule ligne : répétée)."""
    rows = rows if len(rows) == size * (size * 3 + 1) else rows * size
    chunk = lambda k, x: struct.pack(">I", len(x)) + k + x + struct.pack(">I", zlib.crc32(k + x))
    return b"\x89PNG\r\n\x1a\n" + chunk(b"IHDR", struct.pack(">IIBBBBB", size, size, 8, 2, 0, 0, 0)) + chunk(b"IDAT", zlib.compress(rows, 9)) + chunk(b"IEND", b"")


def put_image(glb, data, name, mime="image/png"):
    """Ajoute une image au GLB et rend l'indice de sa texture."""
    while len(glb.bin) % 4:
        glb.bin.append(0)
    g = glb.gltf
    g["bufferViews"].append({"buffer": 0, "byteOffset": len(glb.bin), "byteLength": len(data)})
    glb.bin += data
    g.setdefault("samplers", []).append({"wrapS": 10497, "wrapT": 10497})
    g.setdefault("images", []).append({"bufferView": len(g["bufferViews"]) - 1, "mimeType": mime, "name": name})
    at = len(g["images"]) - 1
    entry = {"extensions": {"EXT_texture_webp": {"source": at}}} if mime == "image/webp" else {"source": at}
    g.setdefault("textures", []).append({**entry, "sampler": len(g["samplers"]) - 1})
    return len(g["textures"]) - 1


def put_embers(glb, key, bed):
    """Charbons, lit et bûches de hub_embers.py : une surface de plus dans le maillage, avec ses trois cartes."""
    tex = {k: {"index": put_image(glb, data, "{}_{}".format(key, k), "image/webp")} for k, data in bed.images().items()}
    glb.gltf["materials"].append({
        "name": key[4:] + "_lueur", "pbrMetallicRoughness": {"baseColorTexture": tex["charbon"], "metallicFactor": 0.0, "roughnessFactor": 0.88},
        "normalTexture": tex["braise_normal"], "emissiveTexture": tex["braise"], "emissiveFactor": [1.0, 1.0, 1.0]})
    pos, nor, uv, tri = bed.mesh()
    glb.gltf["meshes"][0]["primitives"].append({
        "attributes": {"POSITION": glb.add(pos.tolist(), "VEC3", with_bounds=True), "NORMAL": glb.add(nor.tolist(), "VEC3"), "TEXCOORD_0": glb.add(uv.tolist(), "VEC2")},
        "indices": glb.add([(int(i),) for i in tri], "SCALAR", glb_rest_pose.USHORT), "material": len(glb.gltf["materials"]) - 1})


def make_static(path):
    """Sans squelette (sinon Unreal en fait un SkeletalMesh), braises posées, et fer sombre sous sa lueur : clair, il blanchit au feu."""
    glb = glb_rest_pose.Glb(*glb_rest_pose.read_glb(path))
    glb_unskin.unskin(glb)
    key = os.path.splitext(os.path.basename(path))[0]
    for i, m in enumerate(glb.gltf["materials"]):
        if m["name"].endswith("_lueur"):
            # Le maître d'Unreal multiplie couleur et lueur par leurs textures (noire par défaut) : blanches ici, jamais absentes
            white = {"index": put_image(glb, png(b"\0" + b"\xff" * 12, 4), key + "_blanc")}
            m["pbrMetallicRoughness"].update(baseColorFactor=[0.03, 0.02, 0.015, 1], roughnessFactor=0.9, baseColorTexture=white)
            if "stele" in m["name"]:   # cœur de l'étoile : lueur froide des Astres
                m["emissiveFactor"], m["extensions"], m["emissiveTexture"] = [0.16, 0.42, 0.50], {}, white
            else:   # fer sorti du feu : orange clair
                m["emissiveFactor"], m["extensions"] = [1.0, 0.25, 0.010], {}
                m["emissiveTexture"] = {"index": put_image(glb, ember_png(), key + "_braise")}
            # UV refaites à plat, en mètres : 1 carreau de braise = 18 cm
            for mesh in glb.gltf["meshes"]:
                for p in mesh["primitives"]:
                    if p.get("material") == i:
                        at = glb.read(p["attributes"]["POSITION"])
                        p["attributes"]["TEXCOORD_0"] = glb.add([(x / 0.18, z / 0.18) for x, _, z in at], "VEC2")
    if key[4:] in hub_embers.BEDS:
        put_embers(glb, key, hub_embers.BEDS[key[4:]]())
    glb.write(path)


def main():
    os.makedirs(OUT, exist_ok=True)
    wanted = [a for a in sys.argv[1:] if a in BUILDS] or list(BUILDS)
    for key in wanted:
        bpy.ops.wm.read_factory_settings(use_empty=True)
        ep._IMAGES.clear()
        bpy.context.scene.render.fps = be.FPS
        B = BUILDS[key]()
        rig = be.make_rig([("root", (0, 0, 0), None)])
        if "--preview" in sys.argv:
            forge.preview(B, rig, {}, ["face@"])
        else:
            path = os.path.join(OUT, "hub_" + key + ".glb")
            be.finish(B, rig, {}, path)
            make_static(path)


if __name__ == "__main__":
    main()
