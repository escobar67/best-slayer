"""Autel du Pacte, Marchand Louche et Coffre de la Faille en géométrie procédurale (Blender, sans service payant).

Demande du contrôle qualité AAA (23/12) : remplacer les formes simples de `BSMatchMarker` (Altar, Merchant, Chest) par
des modèles lisibles à 15 m, forteresse gothique et machines, sombres et mats, avec les matières CC0 de la Fonderie
(assets/textures/pbr : mur_grand_appareil, mur_chateau, porte_fer_forge, metal_plaques_rouille). L'or est réservé au
coffre. Les parties lumineuses (filet de l'autel, yeux et lanternes du Marchand, fente du coffre) restent des formes
du jeu, posées par `BSMatchMarker` dans les creux prévus ici : elles gardent leur couleur et leur animation.

Partis pris (pas l'autel-table à bougies, ni l'étal sous tente, ni le coffre de pirate) :
- Autel : une presse à sceller. Deux montants de pierre cerclés de fer se referment comme les mâchoires d'une presse
  au-dessus de la dalle ; l'offrande flotte là où la presse frapperait. Volant denté et vis de pression derrière.
- Marchand : colporteur qui porte sa boutique. Un bâti de fer haut sur son dos sert d'auvent (toile déchirée, lanternes),
  son comptoir est une malle cerclée de fer ; un bras mécanique pose sur le comptoir une balance de fer.
- Coffre : châsse gothique de fonte (toit en bâtière, pignons à pinacles), ferrures, faîtage et serrure en or.

Usage :  python3 unreal/tools/blender/event_props.py [autel|marchand|coffre ...] [--preview]
Sortie : unreal/tools/props/prp_<id>.glb (mètres, origine au sol, avant vers +Z glTF = Blender -Y).
Ateliers repris de tools/blender (boss_forge, build_enemies, pbr_bake) sans les modifier.
"""
import math
import os
import random
import sys

import bpy
from mathutils import Vector

HERE = os.path.dirname(os.path.abspath(__file__))
REPO = os.path.abspath(os.path.join(HERE, "..", "..", ".."))
sys.path.insert(0, os.path.join(REPO, "tools", "blender"))
import boss_forge as forge  # noqa: E402
import build_enemies as be  # noqa: E402
import pbr_bake  # noqa: E402
from boss_forge import band, bolt, cable, chain, gear, loft, rbox, rivet_line, spike  # noqa: E402
from build_enemies import _mix, _range, _set, between, box, cyl, prism, rag, sphere, srgb, torus  # noqa: E402

OUT = os.path.join(REPO, "unreal", "tools", "props")
PBR = os.path.join(REPO, "assets", "textures", "pbr")

# --- Matières scannées de la Fonderie ---------------------------------------------------------------------------------
# genre : (dossier, maille m, valeur sRGB visée, teinte sRGB, désaturation, rugosité min/max, métal, relief m)
# Valeurs visées : pierre comme MI_Fonderie_Pierre (#3A3D44), fond des alcôves (#22272E), fer sombre et mat.
SCANS = {
    "f_pierre": ("mur_grand_appareil", 1.7, 0.20, (0.227, 0.239, 0.267), 0.80, 0.74, 0.97, 0.0, 0.012),
    "f_pierre_sombre": ("mur_chateau", 1.2, 0.16, (0.133, 0.153, 0.180), 0.85, 0.80, 0.98, 0.0, 0.010),
    "f_fer": ("porte_fer_forge", 0.9, 0.15, (0.30, 0.30, 0.31), 0.75, 0.50, 0.82, 0.70, 0.004),
    "f_rouille": ("metal_plaques_rouille", 1.1, 0.21, (0.30, 0.285, 0.275), 0.55, 0.62, 0.95, 0.35, 0.004),
}
# couleur de repli, rouille peinte (0 : le scan la porte déjà), usure d'arête
be.KINDS.update({
    "f_pierre": ((0.25, 0.26, 0.28), 0.0, 0.55),
    "f_pierre_sombre": ((0.16, 0.17, 0.19), 0.0, 0.45),
    "f_fer": ((0.19, 0.19, 0.20), 0.0, 1.0),
    "f_rouille": ((0.21, 0.20, 0.19), 0.0, 0.8),
    "wood": ((0.30, 0.25, 0.20), 0.0, 0.5),
    "wood_dark": ((0.19, 0.155, 0.13), 0.0, 0.5),
    "canvas": ((0.18, 0.165, 0.14), 0.0, 0.1),
    "coat": ((0.07, 0.065, 0.065), 0.0, 0.15),   # presque noir : le personnage se détache de l'étal
    "scarf": ((0.30, 0.29, 0.27), 0.0, 0.1),
    "hat": ((0.12, 0.11, 0.10), 0.0, 0.3),
    "porcelaine": ((0.56, 0.52, 0.43), 0.0, 0.15),
    "skin": ((0.36, 0.31, 0.27), 0.0, 0.1),
    "glass_dark": ((0.22, 0.17, 0.12), 0.0, 0.2),
    "gold": ((0.85, 0.70, 0.30), 0.0, 1.0),
})
pbr_bake.SURF.update({
    "coat": (0.90, 0.0, "cloth"), "scarf": (0.92, 0.0, "cloth"), "hat": (0.80, 0.0, "leather"), "porcelaine": (0.55, 0.0, "smooth"), "skin": (0.75, 0.0, "leather"),
    "glass_dark": (0.18, 0.0, "smooth"), "gold": (0.50, 1.0, "metal"),
})
for _k, _s in SCANS.items():
    pbr_bake.SURF[_k] = ((_s[5] + _s[6]) / 2, _s[7], "scan")
pbr_bake.BUMP["scan"] = 0.01


def _lin(x):
    return ((x + 0.055) / 1.055) ** 2.4 if x > 0.04045 else x / 12.92


def _scan_mean(folder):
    """Valeur linéaire moyenne de l'albédo (pour ramener le scan à la valeur visée)."""
    from PIL import Image
    im = Image.open(os.path.join(PBR, folder, "albedo.jpg")).convert("L").resize((128, 128))
    data = list(im.getdata())
    return sum(_lin(v / 255.0) for v in data) / len(data)


_IMAGES = {}


def _scan_tex(nt, kind, name, color=True):
    """Texture du scan en projection boîte (coordonnées objet ÷ maille), carte `name` (albedo, rough, height...)."""
    folder, tile = SCANS[kind][0], SCANS[kind][1]
    path = os.path.join(PBR, folder, name + ".jpg")
    if not os.path.exists(path):
        return None
    key = (path, color)
    if key not in _IMAGES:
        img = bpy.data.images.load(path, check_existing=False)
        img.colorspace_settings.name = "sRGB" if color else "Non-Color"
        _IMAGES[key] = img
    coord = nt.nodes.new("ShaderNodeTexCoord")
    mp = nt.nodes.new("ShaderNodeMapping")
    mp.inputs["Scale"].default_value = (1.0 / tile,) * 3
    nt.links.new(coord.outputs["Object"], mp.inputs["Vector"])
    tex = nt.nodes.new("ShaderNodeTexImage")
    tex.image = _IMAGES[key]
    tex.projection = "BOX"
    tex.projection_blend = 0.25
    nt.links.new(mp.outputs[0], tex.inputs["Vector"])
    return tex.outputs["Color"]


def _scan_albedo(nt, kind):
    folder, _, value, tint, desat = SCANS[kind][:5]
    col = _scan_tex(nt, kind, "albedo")
    bw = nt.nodes.new("ShaderNodeRGBToBW")
    nt.links.new(col, bw.inputs[0])
    col = _mix(nt, "MIX", desat, col, bw.outputs[0])
    # ramené à la valeur visée, teinté (teinte normalisée à sa luminance)
    t = [_lin(c) for c in tint]
    tl = 0.2126 * t[0] + 0.7152 * t[1] + 0.0722 * t[2]
    k = _lin(value) / max(_scan_mean(folder), 1e-4)
    return _mix(nt, "MULTIPLY", 1.0, col, tuple(min(4.0, k * c / tl) for c in t) + (1.0,))


_bake_material = be.bake_material


def bake_material(mat, kind, image, glow_color):
    """Texture peinte : scan de la Fonderie pour les genres f_*, atelier des ennemis pour les autres."""
    if kind not in SCANS:
        return _bake_material(mat, kind, image, glow_color)
    _, _, edge = be.KINDS[kind]
    mat.use_nodes = True
    nt = mat.node_tree
    nt.nodes.clear()
    out = nt.nodes.new("ShaderNodeOutputMaterial")
    emit = nt.nodes.new("ShaderNodeEmission")
    img = nt.nodes.new("ShaderNodeTexImage")
    img.image = image
    nt.nodes.active = img
    nt.links.new(emit.outputs[0], out.inputs["Surface"])
    geo = nt.nodes.new("ShaderNodeNewGeometry")
    col = _scan_albedo(nt, kind)
    # usure claire des arêtes, crasse des creux, lumière peinte (comme build_enemies.bake_material)
    if edge > 0:
        bev = nt.nodes.new("ShaderNodeBevel")
        bev.inputs["Radius"].default_value = 0.018
        bev.samples = 8
        dot = nt.nodes.new("ShaderNodeVectorMath")
        dot.operation = "DOT_PRODUCT"
        nt.links.new(bev.outputs["Normal"], dot.inputs[0])
        nt.links.new(geo.outputs["Normal"], dot.inputs[1])
        wear = _range(nt, dot.outputs["Value"], 0.985, 0.80, 0.0, min(1.0, 0.55 * edge))
        col = _mix(nt, "SCREEN", wear, col, srgb((0.30, 0.29, 0.27)))
    ao = nt.nodes.new("ShaderNodeAmbientOcclusion")
    ao.only_local = True
    ao.samples = 12
    ao.inputs["Distance"].default_value = 0.14
    col = _mix(nt, "MULTIPLY", 1.0, col, _range(nt, ao.outputs["AO"], 0.0, 1.0, 0.42, 1.0))
    sep = nt.nodes.new("ShaderNodeSeparateXYZ")
    nt.links.new(geo.outputs["Normal"], sep.inputs[0])
    col = _mix(nt, "MULTIPLY", 1.0, col, _range(nt, sep.outputs["Z"], -1.0, 1.0, 0.78, 1.10))
    # bas sali : suie et poussière du sol de la Fonderie, sur les 50 premiers centimètres
    pos = nt.nodes.new("ShaderNodeSeparateXYZ")
    nt.links.new(geo.outputs["Position"], pos.inputs[0])
    col = _mix(nt, "MULTIPLY", 1.0, col, _range(nt, pos.outputs["Z"], 0.0, 0.5, 0.62, 1.0))
    _set(nt, emit.inputs["Color"], col)


be.bake_material = bake_material

_orm = pbr_bake._orm
_height = pbr_bake._height


def orm(nt, kind):
    """Rugosité et métal tirés des cartes du scan ; crasse des creux plus rugueuse."""
    if kind not in SCANS:
        return _orm(nt, kind)
    _, _, _, _, _, rmin, rmax, metal0, _ = SCANS[kind]
    m = pbr_bake._masks(nt, kind)
    r = _scan_tex(nt, kind, "rough", color=False)
    rough = _range(nt, r, 0.0, 1.0, rmin, rmax) if r is not None else (rmin + rmax) / 2
    rough = pbr_bake._math(nt, "ADD", rough, _range(nt, m["ao"], 0.35, 1.0, 0.12, 0.0))
    rough = pbr_bake._math(nt, "MINIMUM", rough, 1.0)
    metal = metal0
    mt = _scan_tex(nt, kind, "metal", color=False)
    if mt is not None and metal0 > 0:
        metal = _range(nt, mt, 0.0, 1.0, metal0 * 0.4, metal0)
    # arêtes usées du fer : métal nu
    if metal0 > 0 and m["wear"] != 0.0:
        rough = pbr_bake._lerp(nt, m["wear"], rough, 0.42)
        metal = pbr_bake._lerp(nt, m["wear"], metal, 0.9)
    comb = nt.nodes.new("ShaderNodeCombineColor")
    _set(nt, comb.inputs[0], _range(nt, m["ao"], 0.0, 1.0, 0.35, 1.0))
    _set(nt, comb.inputs[1], rough)
    _set(nt, comb.inputs[2], metal)
    return comb.outputs[0]


def height(nt, kind):
    """Relief : carte de hauteur du scan, sinon sa luminance."""
    if kind not in SCANS:
        return _height(nt, kind)
    h = _scan_tex(nt, kind, "height", color=False)
    if h is None:
        bw = nt.nodes.new("ShaderNodeRGBToBW")
        nt.links.new(_scan_tex(nt, kind, "albedo", color=False), bw.inputs[0])
        h = bw.outputs[0]
    return h


pbr_bake._orm = orm
pbr_bake._height = height


class Prop(forge.Boss):
    """Accessoire d'événement : préfixe prp, cartes PBR cuites (comme l'épave du convoi)."""
    prefix = "prp"
    tex = 2048
    max_tris = 16000
    glow_strength = 1.0
    # Penché : (z0, k) ; au-dessus de z0, y recule de (z - z0) * k (vers l'avant, -Y). None : droit.
    lean = None

    def leaned(self, p):
        """Point (x, y, z) tel que la posture penchée le déplace."""
        x, y, z = p
        if self.lean and z > self.lean[0]:
            y -= (z - self.lean[0]) * self.lean[1]
        return Vector((x, y, z))

    def add_bm(self, bm, kind, bone, bevel=0.0, recalc=True, smooth=False):
        if self.lean:
            for v in bm.verts:
                v.co = self.leaned(v.co)
        return super().add_bm(bm, kind, bone, bevel, recalc, smooth)


def arch(w, h, n=8):
    """Profil d'arc brisé (ogive) plein, base au sol, dans le plan XY (Y vers le haut)."""
    pts = [(w / 2, 0.0), (w / 2, h - w * 0.75)]
    r = w * 0.85
    cy = h - w * 0.75
    # arc droit : centre décalé à gauche, de l'épaulement jusqu'à la pointe
    cx = w / 2 - r
    a0 = 0.0
    a1 = math.acos((0 - cx) / r)
    for i in range(1, n + 1):
        a = a0 + (a1 - a0) * i / n
        pts.append((cx + r * math.cos(a), cy + r * math.sin(a) * (w * 0.75) / (r * math.sin(a1))))
    for x, y in reversed(pts[1:-1]):
        pts.append((-x, y))
    pts.append((-w / 2, 0.0))
    return pts


def blind_arch(B, x, y, z, w, h, kind_frame, kind_back, depth=0.04):
    """Arcade aveugle sur une façade -Y : fond en creux et chambranle en relief."""
    keep = B.xf
    m = be.mtx((x, y, z), (90, 0, 0))
    prism(B, arch(w, h), depth * 0.6, kind_back, "root", m, bevel=0.0)
    outer = arch(w + 0.06, h + 0.05)
    # chambranle : deux montants et l'ogive en segments
    box(B, (0.035, depth, h - w * 0.75), (x - w / 2 - 0.015, y - depth * 0.4, z + (h - w * 0.75) / 2), kind_frame,
        "root", bevel=0.006)
    box(B, (0.035, depth, h - w * 0.75), (x + w / 2 + 0.015, y - depth * 0.4, z + (h - w * 0.75) / 2), kind_frame,
        "root", bevel=0.006)
    top = [p for p in outer if p[1] > h - w * 0.75 - 0.01]
    for a, b in zip(top[:-1], top[1:]):
        if a[1] < 0.01 or b[1] < 0.01:
            continue
        between(B, (x + a[0], y - depth * 0.4, z + a[1]), (x + b[0], y - depth * 0.4, z + b[1]), 0.02, kind_frame,
                "root", sides=4, bevel=0.0)
    B.xf = keep


# --- Autel du Pacte ---------------------------------------------------------------------------------------------------
def build_autel():
    """Presse à sceller : socle à deux marches, bloc à arcades aveugles, dalle cerclée, deux montants-mâchoires."""
    B = Prop("autel_pacte", (0.62, 0.78, 0.81))
    rnd = random.Random(5)
    # Socle : deux marches en blocs appareillés (joints visibles), angles chanfreinés
    for (w, d, z0, hgt) in ((2.50, 1.90, 0.0, 0.18), (2.00, 1.40, 0.18, 0.17)):
        n = 4 if w > 2.2 else 3
        for i in range(n):
            bw = w / n
            for j in range(2):
                bd = d / 2
                box(B, (bw - 0.012, bd - 0.012, hgt), (-w / 2 + bw * (i + 0.5), -d / 2 + bd * (j + 0.5),
                    z0 + hgt / 2 - rnd.uniform(0, 0.008)), "f_pierre", "root", bevel=0.02)
    # Bloc central : contreforts aux angles, arcades aveugles sur la face et les flancs
    box(B, (1.10, 0.62, 0.70), (0, 0, 0.70), "f_pierre", "root", bevel=0.02)
    for sx in (-1, 1):
        for sy in (-1, 1):
            box(B, (0.16, 0.16, 0.66), (sx * 0.56, sy * 0.30, 0.68), "f_pierre", "root", bevel=0.015, taper=(0.8, 0.8))
            spike(B, (sx * 0.56, sy * 0.30, 1.0), (sx * 0.56, sy * 0.30, 1.12), 0.06, "f_pierre", "root", sides=4,
                  power=8)
    for i in (-1, 0, 1):
        blind_arch(B, i * 0.33, -0.312, 0.42, 0.20, 0.50, "f_pierre", "f_pierre_sombre")
    for sx in (-1, 1):
        keep = B.xf
        B.xf = be.mtx((0, 0, 0), (0, 0, 90 * sx))
        blind_arch(B, 0.0, -0.552, 0.42, 0.22, 0.50, "f_pierre", "f_pierre_sombre")
        B.xf = keep
    # Dalle du pacte : chanfreinée, cerclée de fer, rainure en façade pour le filet lumineux du jeu (x 0, y -0.45)
    box(B, (1.50, 0.88, 0.12), (0, 0.0, 1.10), "f_pierre", "root", bevel=0.03)
    box(B, (1.36, 0.06, 0.035), (0, -0.425, 1.10), "f_pierre_sombre", "root", bevel=0.0)
    for sx in (-1, 1):
        for sy in (-1, 1):   # cornières de fer aux angles de la dalle
            box(B, (0.16, 0.012, 0.15), (sx * 0.68, sy * 0.446, 1.10), "f_fer", "root", bevel=0.0)
            box(B, (0.012, 0.16, 0.15), (sx * 0.756, sy * 0.37, 1.10), "f_fer", "root", bevel=0.0)
            bolt(B, (sx * 0.70, sy * 0.455, 1.10), 0.014, "f_fer", "root", axis="y")
    band(B, (0, 0, 1.0), 0.58, 0.33, 0.06, "f_rouille", "root", power=8, sides=24)
    # Montants-mâchoires : pierre en tambours cerclés de fer, profonds, qui se referment au-dessus de la dalle et
    # finissent par deux mors de fonte plats, face à face (40 cm d'écart) : la presse qui scelle le pacte
    for sx in (-1, 1):
        base = Vector((sx * 1.04, 0.30, 0.35))
        path = [base, base + Vector((0, 0, 0.55)), base + Vector((0, 0, 1.15)), Vector((sx * 0.98, 0.29, 2.05)),
                Vector((sx * 0.84, 0.27, 2.55)), Vector((sx * 0.66, 0.26, 2.78))]
        radii = [(0.19, 0.255), (0.17, 0.235), (0.16, 0.225), (0.145, 0.20), (0.12, 0.17), (0.10, 0.15)]
        loft(B, path, radii, "f_pierre", "root", sides=16, power=5, res=3, bevel=0.0)
        # rainure de façade où le jeu pose le trait lumineux (x -3 cm Unreal = y 0.03 Blender)
        box(B, (0.05, 0.03, 1.04), (sx * 1.04, 0.055, 0.95), "f_pierre_sombre", "root", bevel=0.0)
        for z, r in ((0.45, (0.205, 0.27)), (1.05, (0.185, 0.25)), (1.62, (0.175, 0.24))):
            band(B, (sx * 1.04, 0.30, z), r[0], r[1], 0.07, "f_fer", "root", power=5, sides=16)
        band(B, (sx * 0.93, 0.285, 2.30), 0.155, 0.21, 0.06, "f_fer", "root", power=5, sides=16, rot=(0, 18 * sx, 0))
        # contrefort à l'arrière du montant : le profil prend de l'épaisseur
        box(B, (0.22, 0.42, 0.95), (sx * 1.04, 0.62, 0.82), "f_pierre", "root", rot=(-14, 0, 0), bevel=0.02,
            taper=(0.8, 0.45))
        # sabot de fer au pied du montant, boulonné dans la marche
        box(B, (0.46, 0.60, 0.06), (sx * 1.04, 0.30, 0.38), "f_rouille", "root", bevel=0.01)
        for bx in (-1, 1):
            for by in (-1, 1):
                bolt(B, (sx * 1.04 + bx * 0.18, 0.30 + by * 0.25, 0.42), 0.022, "f_fer", "root", axis="z")
        # mors : bloc de fonte plat, face intérieure à 20 cm de l'axe, cerclé et boulonné sur la pointe du montant
        box(B, (0.46, 0.34, 0.26), (sx * 0.43, 0.26, 2.78), "f_fer", "root", bevel=0.02)
        box(B, (0.03, 0.30, 0.22), (sx * 0.215, 0.26, 2.78), "f_rouille", "root", bevel=0.004)
        for bz in (-1, 1):
            bolt(B, (sx * 0.50, 0.085, 2.78 + bz * 0.07), 0.024, "f_fer", "root", axis="y")
        # chaîne du mors à l'angle de la dalle (le pacte retenu)
        chain(B, [(sx * 0.52, 0.09, 2.66), (sx * 0.62, -0.20, 1.95), (sx * 0.68, -0.36, 1.24)], "f_fer", "root",
              link=0.075, wire=0.014)
        # piton d'ancrage scellé dans la dalle au bout de la chaîne
        box(B, (0.12, 0.12, 0.025), (sx * 0.68, -0.36, 1.172), "f_rouille", "root", bevel=0.004)
        torus(B, 0.04, 0.012, (sx * 0.68, -0.36, 1.215), "f_fer", "root", rot=(0, 90, 0), U=12, V=5)
    # Machine de la presse : volant denté haut derrière les mors, vis qui descend entre eux jusqu'au plateau
    gy, gz = 0.72, 1.60
    gear(B, 0.68, 24, 0.09, (0, gy, gz), "f_fer", "root", rot=(90, 0, 0), depth=0.11)
    cyl(B, 0.53, 0.10, (0, gy, gz), "f_fer", "root", rot=(90, 0, 0), sides=24)
    for k in range(6):   # rayons du volant
        a = math.radians(k * 60 + 15)
        between(B, (0, gy - 0.06, gz), (math.cos(a) * 0.48, gy - 0.06, gz + math.sin(a) * 0.48), 0.04, "f_rouille",
                "root", sides=6)
    cyl(B, 0.12, 0.30, (0, gy - 0.02, gz), "f_fer", "root", rot=(90, 0, 0), sides=12)
    # stèle de pierre derrière le volant et axe de fonte qui la traverse : le volant est porté
    box(B, (0.56, 0.18, 2.10), (0, gy + 0.22, 0.35 + 1.05), "f_pierre", "root", bevel=0.025, taper=(0.7, 1.0))
    spike(B, (0, gy + 0.22, 2.45), (0, gy + 0.22, 2.68), 0.15, "f_pierre", "root", sides=4, power=8)
    cyl(B, 0.10, 0.16, (0, gy - 0.18, gz), "f_fer", "root", rot=(90, 0, 0), sides=12)          # moyeu saillant
    band(B, (0, gy - 0.12, gz), 0.115, 0.115, 0.04, "f_rouille", "root", axis="y", sides=14)
    box(B, (0.64, 0.24, 0.10), (0, gy + 0.22, 0.40), "f_rouille", "root", bevel=0.01)
    cyl(B, 0.075, 0.40, (0, gy + 0.11, gz), "f_fer", "root", rot=(90, 0, 0), sides=12)
    box(B, (0.30, 0.04, 0.30), (0, gy + 0.115, gz), "f_rouille", "root", bevel=0.01)   # palier boulonné
    for bx_ in (-1, 1):
        for bz_ in (-1, 1):
            bolt(B, (bx_ * 0.11, gy + 0.09, gz + bz_ * 0.11), 0.02, "f_fer", "root", axis="y")
    # bâti : traverse de fonte sur les montants, vis, plateau de presse au-dessus de l'offrande
    box(B, (1.60, 0.30, 0.16), (0, 0.30, 3.02), "f_fer", "root", bevel=0.02)
    for sx in (-1, 1):
        between(B, (sx * 0.72, 0.30, 2.94), (sx * 0.72, 0.30, 2.82), 0.06, "f_fer", "root", sides=8)
        spike(B, (sx * 0.80, 0.30, 3.10), (sx * 0.80, 0.30, 3.34), 0.06, "f_fer", "root", sides=4, power=6)
    cyl(B, 0.055, 0.62, (0, 0.26, 2.75), "f_fer", "root", sides=10)   # vis de pression
    for z in [2.48 + 0.036 * i for i in range(14)]:   # filet serré : une vis, pas un ressort
        cyl(B, 0.068, 0.016, (0, 0.26, z), "f_rouille", "root", sides=10, bevel=0.0)
    box(B, (0.60, 0.40, 0.10), (0, 0.20, 2.43), "f_fer", "root", bevel=0.015)
    box(B, (0.50, 0.30, 0.03), (0, 0.20, 2.365), "f_rouille", "root", bevel=0.004)
    # croisillon de manœuvre au sommet de la vis, chaîne de transmission vers le volant
    for a in (0, 90):
        box(B, (0.70, 0.05, 0.05), (0, 0.26, 3.16), "f_fer", "root", rot=(0, 0, a), bevel=0.008)
    chain(B, [(0.08, 0.40, 3.10), (0.30, gy - 0.05, gz + 0.66)], "f_fer", "root", link=0.07, wire=0.013)
    return B


# --- Marchand Louche --------------------------------------------------------------------------------------------------
def lantern(B, top):
    """Lanterne de fer pendue : cage à 4 montants, verre sombre (le jeu pose la flamme dedans)."""
    x, y, z = top
    cyl(B, 0.02, 0.06, (x, y, z), "f_fer", "root", sides=6)
    cyl(B, 0.11, 0.07, (x, y, z - 0.07), "f_fer", "root", sides=8, r2=0.03)
    cyl(B, 0.10, 0.02, (x, y, z - 0.31), "f_fer", "root", sides=8)
    for k in range(4):
        a = math.radians(45 + 90 * k)
        between(B, (x + math.cos(a) * 0.085, y + math.sin(a) * 0.085, z - 0.10),
                (x + math.cos(a) * 0.085, y + math.sin(a) * 0.085, z - 0.31), 0.012, "f_fer", "root", sides=4)
    spike(B, (x, y, z - 0.32), (x, y, z - 0.42), 0.03, "f_fer", "root", sides=6)


def bottle(B, loc, h, r, kind="glass_dark"):
    x, y, z = loc
    loft(B, [(x, y, z), (x, y, z + h * 0.62), (x, y, z + h * 0.78), (x, y, z + h)],
         [r, r, r * 0.35, r * 0.3], kind, "root", sides=10)
    cyl(B, r * 0.33, h * 0.12, (x, y, z + h + h * 0.04), "wood_dark", "root", sides=6, bevel=0.0)


def build_marchand():
    """Colporteur qui porte sa boutique : malle-comptoir devant lui, bâti-auvent sur le dos, bras mécanique."""
    B = Prop("marchand_louche", (1.0, 0.72, 0.38))
    rnd = random.Random(9)
    # --- Malle-comptoir : planches, cerclages de fer, coins renforcés, plateau de fer (avant : y négatif)
    cx, cy, w, d, h = 0.0, -0.20, 2.10, 0.62, 0.86
    for i in range(6):
        z = 0.04 + (i + 0.5) * (h - 0.08) / 6
        box(B, (w - 0.08, 0.035, (h - 0.08) / 6 - 0.01), (cx, cy - d / 2 + 0.02, z), "wood", "root",
            rot=(rnd.uniform(-0.8, 0.8), 0, 0), bevel=0.006)
        box(B, (0.035, d - 0.08, (h - 0.08) / 6 - 0.01), (cx - w / 2 + 0.02, cy, z), "wood", "root", bevel=0.006)
        box(B, (0.035, d - 0.08, (h - 0.08) / 6 - 0.01), (cx + w / 2 - 0.02, cy, z), "wood", "root", bevel=0.006)
    box(B, (w - 0.06, d - 0.06, h - 0.04), (cx, cy + 0.02, h / 2), "wood_dark", "root", bevel=0.0)
    box(B, (w + 0.14, d + 0.20, 0.07), (cx, cy - 0.02, h + 0.035), "f_fer", "root", bevel=0.012)
    for bx in (-0.70, 0.0, 0.70):   # cerclages verticaux rivetés
        box(B, (0.07, 0.012, h), (cx + bx, cy - d / 2 - 0.004, h / 2), "f_rouille", "root", bevel=0.0)
        rivet_line(B, (cx + bx, cy - d / 2 - 0.01, 0.1), (cx + bx, cy - d / 2 - 0.01, h - 0.1), 5, (0, -1, 0),
                   "f_fer", "root", r=0.014)
    for sx in (-1, 1):
        for z in (0.08, h - 0.06):
            box(B, (0.16, 0.16, 0.14), (cx + sx * (w / 2 - 0.06), cy - d / 2 + 0.06, z), "f_fer", "root", bevel=0.01)
        spike(B, (cx + sx * (w / 2 - 0.02), cy - d / 2 + 0.02, h + 0.07), (cx + sx * (w / 2 + 0.02), cy - d / 2 - 0.02,
              h + 0.24), 0.03, "f_fer", "root", sides=4)
    # serrure de fer (pas d'or chez le Marchand)
    box(B, (0.14, 0.03, 0.18), (cx, cy - d / 2 - 0.012, h - 0.20), "f_fer", "root", bevel=0.01)
    # Marchandise : fioles, coffret de fer, crâne de machine, balance tenue par le bras mécanique
    for k, (x, hh) in enumerate(((-0.95, 0.24), (-0.84, 0.18), (-0.74, 0.28), (-0.63, 0.16))):
        bottle(B, (x, cy - 0.12 + 0.05 * (k % 2), h + 0.07), hh, 0.045 + 0.01 * (k % 2))
    box(B, (0.30, 0.22, 0.16), (0.55, cy - 0.05, h + 0.15), "f_rouille", "root", rot=(0, 0, 14), bevel=0.012)
    box(B, (0.31, 0.23, 0.04), (0.55, cy - 0.05, h + 0.24), "f_fer", "root", rot=(0, 0, 14), bevel=0.008)
    # registre de cuir ouvert et sablier de fer (pas de boule : elle se confondrait avec le Pétard)
    for k in range(3):
        box(B, (0.30 - 0.02 * k, 0.22 - 0.02 * k, 0.045), (0.86, cy - 0.08, h + 0.095 + 0.045 * k), "leather", "root",
            rot=(0, 0, -8 + 9 * k), bevel=0.008)
    for z0, z1 in ((h + 0.25, h + 0.37), (h + 0.49, h + 0.37)):
        loft(B, [(0.62, cy + 0.12, z0), (0.62, cy + 0.12, (z0 + z1) / 2), (0.62, cy + 0.12, z1)], [0.06, 0.04, 0.012],
             "glass_dark", "root", sides=10)
    for z in (h + 0.24, h + 0.50):
        cyl(B, 0.08, 0.02, (0.62, cy + 0.12, z), "f_fer", "root", sides=10)
    for k in range(3):
        a = math.radians(120 * k + 30)
        between(B, (0.62 + math.cos(a) * 0.07, cy + 0.12 + math.sin(a) * 0.07, h + 0.24),
                (0.62 + math.cos(a) * 0.07, cy + 0.12 + math.sin(a) * 0.07, h + 0.50), 0.01, "f_fer", "root", sides=4)
    # balance de fer : pied, fléau, deux plateaux (le bras mécanique la tient)
    bx, by = -0.48, cy - 0.12   # tendue à côté du masque, à hauteur de poitrine, au-dessus du comptoir
    zb = 1.42   # fléau tenu en l'air par la pince, plateaux au-dessus du comptoir
    torus(B, 0.03, 0.008, (bx, by, zb + 0.06), "f_fer", "root", rot=(90, 0, 0), U=10, V=4)
    between(B, (bx, by, zb), (bx, by, zb + 0.05), 0.012, "f_fer", "root", sides=6)
    between(B, (bx - 0.26, by, zb - 0.02), (bx + 0.26, by, zb + 0.02), 0.016, "f_fer", "root", sides=6)
    for sx, zz in ((-1, zb - h - 0.02), (1, zb - h + 0.02)):
        for k in range(3):
            a = math.radians(120 * k)
            between(B, (bx + sx * 0.26, by, h + zz), (bx + sx * 0.26 + math.cos(a) * 0.07, by + math.sin(a) * 0.07,
                    h + zz - 0.24), 0.004, "f_fer", "root", sides=3, bevel=0.0)
        cyl(B, 0.08, 0.02, (bx + sx * 0.26, by, h + zz - 0.25), "f_rouille", "root", sides=12, r2=0.06)
    # --- Le Marchand, derrière la malle : silhouette étroite et haute, épaules carrées, cape qui tombe jusqu'au sol
    mx, my = -0.05, 0.42
    # penché sur sa malle : tout le haut du corps avance (la tête passe au-dessus du bord arrière du comptoir)
    B.lean = (1.05, 0.30)
    # manteau d'une seule masse souple : long, évasé au sol, épaules rondes
    loft(B, [(mx, my + 0.03, 0.0), (mx, my, 0.50), (mx, my - 0.02, 1.00), (mx, my - 0.05, 1.30), (mx, my - 0.07, 1.50),
             (mx, my - 0.08, 1.60)],
         [(0.36, 0.30), (0.27, 0.22), (0.21, 0.17), (0.25, 0.18), (0.29, 0.19), (0.12, 0.10)], "coat", "root",
         sides=20, power=2.2, res=3)
    # plis du manteau : côtes d'étoffe qui cassent la masse lisse du bas
    for k, (dx, top) in enumerate(((-0.17, 0.95), (-0.06, 0.80), (0.07, 0.90), (0.18, 0.75))):
        between(B, (mx + dx * 1.35, my - 0.30 + abs(dx) * 0.35, 0.03), (mx + dx, my - 0.19 + abs(dx) * 0.3, top), 0.028,
                "coat", "root", sides=6, r2=0.012)
    # bandoulière de cuir en travers du buste, sacoche à la hanche
    between(B, (mx + 0.20, my - 0.15, 1.55), (mx - 0.20, my - 0.20, 1.06), 0.03, "leather", "root", sides=6)
    box(B, (0.16, 0.08, 0.14), (mx - 0.24, my - 0.20, 1.00), "leather", "root", bevel=0.015)
    # pèlerine : cloche d'étoffe sur les épaules, qui tombe jusqu'aux coudes et arrondit la silhouette
    loft(B, [(mx, my - 0.07, 1.64), (mx, my - 0.06, 1.52), (mx, my - 0.03, 1.36), (mx, my, 1.18)],
         [(0.15, 0.13), (0.30, 0.22), (0.37, 0.28), (0.40, 0.31)], "coat", "root", sides=20, power=2.2, res=2,
         caps=(False, False))
    loft(B, [(mx, my - 0.07, 1.52), (mx, my - 0.06, 1.68)], [(0.17, 0.15), (0.15, 0.13)], "scarf", "root", sides=14,
         caps=(False, False))
    # écharpe de laine grise : pan qui tombe sur la poitrine (pas de rouge : réservé au corps à corps)
    rag(B, 0.13, 0.42, (mx + 0.07, my - 0.22, 1.55), "scarf", "root", rot=(10, 0, 4), teeth=2, curl=0.04, seed=3)
    # ceinture de cuir à boucle de fer
    band(B, (mx, my - 0.02, 1.02), 0.205, 0.165, 0.06, "leather", "root", sides=16)
    box(B, (0.07, 0.02, 0.07), (mx, my - 0.19, 1.02), "f_fer", "root", bevel=0.005)
    # tête droite sous un masque de porcelaine lisse : seule tache claire du personnage, lisible de loin
    hy, hz = my - 0.14, 1.76
    sphere(B, 0.12, (mx, hy, hz), "coat", "root", scale=(0.95, 1.0, 1.12))
    forge.sph_plate(B, (mx, hy - 0.01, hz), (0.125, 0.13, 0.155), (-160, -20), (-60, 45), 0.014, "porcelaine",
                    "root", nu=12, nv=6)
    for sx in (-1, 1):   # fentes des yeux (le jeu y pose deux lueurs)
        box(B, (0.05, 0.02, 0.016), (mx + sx * 0.045, hy - 0.135, hz + 0.02), "f_pierre_sombre", "root",
            rot=(0, sx * 8, 0), bevel=0.0)
    box(B, (0.005, 0.01, 0.10), (mx + 0.025, hy - 0.137, hz - 0.06), "f_pierre_sombre", "root", rot=(0, 14, 0),
        bevel=0.0)
    # arête de nez en bec court : le masque prend un profil
    spike(B, (mx, hy - 0.125, hz - 0.005), (mx, hy - 0.30, hz - 0.13), 0.04, "porcelaine", "root", sides=6,
          power=1.6, bend=(0, -0.01, 0.03))
    for sx in (-1, 1):   # orbites creuses autour des fentes
        sphere(B, 0.03, (mx + sx * 0.045, hy - 0.125, hz + 0.02), "f_pierre_sombre", "root", scale=(1.3, 0.4, 0.9))
    # chapeau : large bord relevé devant, calotte haute et tordue, ruban de cuir
    cyl(B, 0.46, 0.03, (mx, hy + 0.01, hz + 0.15), "hat", "root", rot=(-12, 4, 0), sides=28, scale=(1.0, 0.92, 1.0))
    loft(B, [(mx, hy + 0.01, hz + 0.15), (mx, hy + 0.02, hz + 0.27), (mx + 0.03, hy + 0.04, hz + 0.40),
             (mx + 0.10, hy + 0.08, hz + 0.48)], [0.16, 0.15, 0.12, 0.05], "hat", "root", sides=14, res=2)
    band(B, (mx, hy + 0.01, hz + 0.19), 0.162, 0.162, 0.045, "leather", "root", sides=14)
    # bras de chair (gauche du modèle, +X) : manche, main gantée posée sur la malle
    between(B, (mx + 0.30, my - 0.06, 1.46), (mx + 0.40, my - 0.30, 1.12), 0.075, "coat", "root", sides=10, r2=0.065)
    between(B, (mx + 0.40, my - 0.30, 1.12), (mx + 0.36, my - 0.60, h + 0.12), 0.065, "coat", "root", sides=10, r2=0.055)
    sphere(B, 0.055, (mx + 0.35, my - 0.64, h + 0.10), "leather", "root", scale=(1.1, 1.3, 0.6))
    # bras mécanique (droite, -X) : épaule de fer, pistons, coude à engrenage, pince fermée sur le fléau de la balance
    # le bras sort d'un bâti de fer sur le dos, au-dessus de l'épaule : il dépasse de la silhouette du manteau
    # en grue : coude levé haut au-dessus du chapeau, avant-bras qui redescend vers la balance (rien de braqué)
    # coude bas, devant le buste : le bras passe par-dessus l'épaule puis tend la balance à hauteur de poitrine
    sh, el = B.leaned((mx - 0.30, my + 0.16, 1.86)), Vector((mx - 0.40, my - 0.36, 1.30))
    # caisson dorsal à piston : on voit d'où part le bras
    box(B, (0.34, 0.24, 0.46), (mx - 0.14, my + 0.24, 1.62), "f_rouille", "root", bevel=0.015)
    cyl(B, 0.05, 0.30, (mx - 0.24, my + 0.24, 1.92), "f_fer", "root", sides=10)
    wr = Vector((bx, by + 0.02, zb + 0.12))
    between(B, (mx - 0.20, my + 0.22, 1.80), (mx - 0.30, my + 0.16, 1.86), 0.06, "f_fer", "root", sides=8)  # potence
    B.lean = None   # le bras part de l'épaule penchée (sh) ; la suite est posée telle quelle
    sphere(B, 0.13, tuple(sh), "f_fer", "root")
    band(B, tuple(sh), 0.135, 0.135, 0.05, "f_rouille", "root", sides=14, rot=(0, 90, 0))
    box(B, (0.22, 0.24, 0.06), (sh.x, sh.y, sh.z + 0.12), "f_rouille", "root", rot=(0, 18, 0), bevel=0.01)
    between(B, sh, el, 0.065, "f_fer", "root", sides=8)
    for off in (-0.07, 0.07):   # deux vérins le long du bras
        between(B, sh + Vector((0.0, off, -0.04)), el + Vector((0.0, off, 0.04)), 0.032, "f_rouille", "root", sides=8)
        between(B, sh + Vector((0.0, off, -0.04)), sh.lerp(el, 0.55) + Vector((0.0, off, 0.0)), 0.045, "f_fer", "root",
                sides=8)
    gear(B, 0.12, 12, 0.04, tuple(el), "f_rouille", "root", rot=(0, 90, 0), depth=0.24)
    cyl(B, 0.06, 0.28, tuple(el), "f_fer", "root", rot=(0, 90, 0), sides=10)
    between(B, el, wr, 0.05, "f_fer", "root", sides=8)
    for off in (-0.06, 0.06):
        between(B, el + Vector((0, off, -0.05)), wr + Vector((0.0, off, 0.0)), 0.026, "f_rouille", "root", sides=6)
    cyl(B, 0.06, 0.08, tuple(wr), "f_fer", "root", sides=8)
    for s_ in (-1, 1):   # deux doigts de la pince qui enserrent l'anneau du fléau
        between(B, (wr.x + s_ * 0.03, wr.y, wr.z - 0.02), (wr.x + s_ * 0.025, wr.y, zb + 0.045), 0.012, "f_fer",
                "root", sides=4)
    # --- Bâti-auvent sur le dos : deux montants qui montent derrière lui et portent l'auvent incliné vers le client
    pole_back = [(-0.98, 0.60), (0.98, 0.60)]
    pole_front = [(-0.92, -0.74), (0.92, -0.74)]
    for (x, y) in pole_back:
        between(B, (x, y, 0.0), (x, y, 2.80), 0.045, "f_fer", "root", sides=8)
        sphere(B, 0.06, (x, y, 2.83), "f_fer", "root", u=8, v=6)   # pommeau rond : pas de pointe de plus
        box(B, (0.14, 0.14, 0.06), (x, y, 0.03), "f_rouille", "root", bevel=0.01)
    for (x, y) in pole_front:
        between(B, (x, y, 0.0), (x, y, 2.34), 0.04, "f_fer", "root", sides=8)
        sphere(B, 0.055, (x, y, 2.37), "f_fer", "root", u=8, v=6)
        box(B, (0.12, 0.12, 0.05), (x, y, 0.025), "f_rouille", "root", bevel=0.01)
        # potence de la lanterne
        between(B, (x, y, 2.28), (x * 1.0, y - 0.0, 2.28), 0.02, "f_fer", "root", sides=6)
    for (xb, yb), (xf, yf) in zip(pole_back, pole_front):   # longerons de l'auvent
        between(B, (xb, yb, 2.74), (xf, yf, 2.30), 0.035, "f_fer", "root", sides=6)
    between(B, (-0.98, 0.60, 2.74), (0.98, 0.60, 2.74), 0.03, "f_fer", "root", sides=6)
    between(B, (-0.92, -0.74, 2.30), (0.92, -0.74, 2.30), 0.03, "f_fer", "root", sides=6)
    # toile de l'auvent en lés jointifs, bord déchiré court qui pend devant (au-dessus du chapeau)
    slope = math.degrees(math.atan2(2.74 - 2.30, 1.34))
    for i in range(5):
        x = -0.78 + 0.39 * i
        box(B, (0.41, 1.42, 0.05), (x, -0.07, 2.53), "canvas", "root", rot=(slope, 0, 0), bevel=0.0)
        rag(B, 0.40, 0.10 + 0.03 * (i % 2), (x, -0.76, 2.31), "canvas", "root", rot=(0, 0, 0), teeth=3, curl=0.02,
            seed=i, rows=2)
    for sx in (-1, 1):   # joues de planche le long des longerons : l'auvent se ferme de profil
        box(B, (0.04, 1.44, 0.14), (sx * 0.965, -0.07, 2.47), "wood_dark", "root", rot=(slope, 0, 0), bevel=0.008)
    # bordure de planche en tête d'auvent : le toit a une épaisseur de profil
    box(B, (1.96, 0.05, 0.10), (0, -0.755, 2.30), "wood_dark", "root", bevel=0.01)
    box(B, (1.96, 0.05, 0.08), (0, 0.615, 2.74), "wood_dark", "root", bevel=0.01)
    for i in range(4):   # coutures : lattes de fer entre les lés
        between(B, (-0.585 + 0.39 * i, 0.60, 2.765), (-0.585 + 0.39 * i, -0.74, 2.325), 0.014, "f_fer", "root", sides=4)
    # lanternes aux potences (le jeu y pose ses flammes : x ±0.92, y -0.74, z ≈ 2.08)
    for (x, y) in pole_front:
        lantern(B, (x, y - 0.0, 2.26))
    # enseigne pendue sous l'auvent : plaque de fer découpée (une main ouverte), à deux chaînes
    chain(B, [(-0.73, -0.62, 2.34), (-0.73, -0.62, 2.26)], "f_fer", "root", link=0.05, wire=0.01)
    chain(B, [(-0.37, -0.62, 2.34), (-0.37, -0.62, 2.26)], "f_fer", "root", link=0.05, wire=0.01)
    hand = [(-0.22, 0.0), (0.22, 0.0), (0.22, 0.16), (0.16, 0.30), (0.10, 0.16), (0.06, 0.34), (0.0, 0.18), (-0.06, 0.36),
            (-0.10, 0.17), (-0.17, 0.31), (-0.22, 0.14)]
    prism(B, hand, 0.02, "f_rouille", "root", be.mtx((-0.55, -0.62, 1.90), (90, 0, 0)), bevel=0.004)
    # caisses de marchandise empilées sur le côté (x +1.6) et sac
    for k, (size, loc, rz) in enumerate((((0.56, 0.56, 0.54), (1.62, 0.15, 0.27), 14),
                                         ((0.42, 0.42, 0.38), (1.58, 0.12, 0.73), -18))):
        box(B, size, loc, "wood_dark", "root", rot=(0, 0, rz), bevel=0.02)
        for z in (-0.35, 0.35):
            band(B, (loc[0], loc[1], loc[2] + z * size[2]), size[0] / 2 + 0.01, size[1] / 2 + 0.01, 0.04, "f_fer",
                 "root", power=10, sides=16, rot=(0, 0, rz))
    # rouleaux d'étoffe couchés, liés de cuir (pas de sac rond : il se confondrait avec le Pétard)
    for k, (y, z) in enumerate(((0.05, 0.13), (0.33, 0.13), (0.19, 0.37))):
        cyl(B, 0.13, 0.80, (-1.42, y, z), "canvas", "root", rot=(0, 90, 6 * (k - 1)), sides=12)
        for dx in (-0.25, 0.25):
            band(B, (-1.42 + dx, y, z), 0.135, 0.135, 0.04, "leather", "root", axis="x", sides=12)
    return B


# --- Coffre de la Faille ----------------------------------------------------------------------------------------------
def build_coffre():
    """Châsse gothique de fonte : caisse sur plinthe moulurée, toit en bâtière à pignons, or sur les angles, la serrure
    et la crête seulement. Fente entre la caisse et le toit (z 0.57 à 0.595) : le jeu y pose la lumière d'or qui fuit ;
    fenêtres des arcades : le jeu y pose des filets violets (la Faille)."""
    B = Prop("coffre_faille", (1.0, 0.79, 0.24))
    B.tex = 1024
    B.max_tris = 9000
    W, D, z0, z1 = 0.96, 0.62, 0.10, 0.57   # caisse
    # socle de pierre et plinthe de fonte moulurée, pleine : la caisse repose dessus sans jour
    box(B, (W + 0.20, D + 0.20, 0.10), (0, 0, 0.05), "f_pierre_sombre", "root", bevel=0.02)
    box(B, (W + 0.08, D + 0.08, 0.035), (0, 0, z0 + 0.0175), "f_fer", "root", bevel=0.01)
    box(B, (W + 0.03, D + 0.03, 0.03), (0, 0, z0 + 0.05), "f_rouille", "root", bevel=0.008)
    # caisse : âme de fonte, panneaux à arcades aveugles
    box(B, (W, D, z1 - z0 - 0.06), (0, 0, (z0 + z1) / 2 + 0.03), "f_fer", "root", bevel=0.012)
    for i in (-1, 1):
        blind_arch(B, i * 0.27, -D / 2 - 0.002, z0 + 0.10, 0.15, 0.30, "f_rouille", "f_pierre_sombre", depth=0.025)
    # panneau plat au centre : appui de la serrure et du moraillon
    box(B, (0.20, 0.02, 0.36), (0, -D / 2 - 0.006, z0 + 0.25), "f_rouille", "root", bevel=0.006)
    for sx in (-1, 1):
        keep = B.xf
        B.xf = be.mtx((0, 0, 0), (0, 0, 90 * sx))
        blind_arch(B, 0.0, -W / 2 - 0.002, z0 + 0.10, 0.16, 0.30, "f_rouille", "f_pierre_sombre", depth=0.025)
        B.xf = keep
    # cornières d'or aux angles, bandeau haut de fonte
    for sx in (-1, 1):
        for sy in (-1, 1):
            box(B, (0.06, 0.06, z1 - z0 - 0.06), (sx * (W / 2 - 0.012), sy * (D / 2 - 0.012), (z0 + z1) / 2 + 0.03),
                "gold", "root", bevel=0.008)
    box(B, (W + 0.02, D + 0.02, 0.03), (0, 0, z1 - 0.015), "f_rouille", "root", bevel=0.006)
    # serrure d'or en façade, sous la fente (le jeu y pose un éclat d'or : x 35 cm Unreal)
    loft(B, [(0, -D / 2 - 0.018, z1 - 0.24), (0, -D / 2 - 0.045, z1 - 0.24)], [(0.105, 0.15), (0.098, 0.142)], "gold",
         "root", sides=12, power=3, up=(0, 0, 1))
    box(B, (0.025, 0.02, 0.07), (0, -D / 2 - 0.05, z1 - 0.25), "f_pierre_sombre", "root", bevel=0.0)
    # moraillon : patte de fonte qui descend du couvercle sur la serrure (on lit un couvercle qui s'ouvre)
    box(B, (0.07, 0.025, 0.18), (0, -D / 2 - 0.055, z1 - 0.04), "f_fer", "root", bevel=0.006)
    # charnières : deux grosses pentures à l'arrière, de la caisse au couvercle
    for sx in (-1, 1):
        box(B, (0.10, 0.03, 0.16), (sx * 0.28, D / 2 + 0.012, z1 - 0.04), "f_fer", "root", bevel=0.006)
        cyl(B, 0.025, 0.14, (sx * 0.28, D / 2 + 0.03, z1 + 0.012), "f_rouille", "root", rot=(0, 90, 0), sides=10)
    # toit en bâtière de fonte rugueuse, posé 2,5 cm au-dessus de la caisse (fente lumineuse), écailles en relief
    zr = z1 + 0.025
    ridge = 0.06   # couvercle bas (~16°) : on lit un couvercle de coffre, pas un toit de chapelle
    # lèvre du couvercle : cadre de fonte qui déborde de la caisse, sous les rampants
    box(B, (W + 0.08, D + 0.08, 0.05), (0, 0, zr + 0.025), "f_fer", "root", bevel=0.008)
    a = math.degrees(math.atan2(ridge, D / 2 + 0.04))
    for sy in (-1, 1):
        box(B, (W + 0.06, math.hypot(D / 2 + 0.04, ridge) + 0.02, 0.035),
            (0, sy * (D / 4 + 0.02), zr + ridge / 2 + 0.01), "f_rouille", "root", rot=(-a * sy, 0, 0), bevel=0.01)
        # pentures de fonte du faîtage à l'avant-toit
        for sx in (-1, 1):
            box(B, (0.05, math.hypot(D / 2 + 0.04, ridge), 0.012), (sx * 0.30, sy * (D / 4 + 0.02), zr + ridge / 2 + 0.035),
                "f_fer", "root", rot=(-a * sy, 0, 0), bevel=0.0)
    for sx in (-1, 1):   # pignons gothiques : triangle plein, fleuron d'or au sommet
        tri = [(-D / 2 - 0.04, 0.0), (D / 2 + 0.04, 0.0), (0.0, ridge + 0.04)]
        prism(B, tri, 0.05, "f_fer", "root", be.mtx((sx * (W / 2 + 0.01), 0, zr), (90, 0, 90)), bevel=0.006)
        top = zr + ridge + 0.03
        x = sx * (W / 2 + 0.01)
        between(B, (x, 0, top), (x, 0, top + 0.10), 0.016, "gold", "root", sides=6)
        for sy in (-1, 1):   # feuilles recourbées du fleuron
            spike(B, (x, 0, top + 0.06), (x, sy * 0.07, top + 0.10), 0.02, "gold", "root", sides=4,
                  bend=(0, sy * 0.01, 0.03))
        sphere(B, 0.03, (x, 0, top + 0.13), "gold", "root", u=8, v=6)
        spike(B, (x, 0, top + 0.15), (x, 0, top + 0.22), 0.018, "gold", "root", sides=4)
    # pas de crête : le couvercle reste bas, seuls les deux fleurons d'or marquent les angles
    return B


BUILDS = {"autel": ("prp_autel_pacte", build_autel), "marchand": ("prp_marchand_louche", build_marchand),
          "coffre": ("prp_coffre_faille", build_coffre)}


def main():
    os.makedirs(OUT, exist_ok=True)
    wanted = [a for a in sys.argv[1:] if a in BUILDS] or list(BUILDS)
    for key in wanted:
        name, fn = BUILDS[key]
        bpy.ops.wm.read_factory_settings(use_empty=True)
        _IMAGES.clear()
        bpy.context.scene.render.fps = be.FPS
        B = fn()
        rig = be.make_rig([("root", (0, 0, 0), None)])
        if "--preview" in sys.argv:
            forge.preview(B, rig, {}, ["face@"])
        else:
            be.finish(B, rig, {}, os.path.join(OUT, name + ".glb"))


if __name__ == "__main__":
    main()
