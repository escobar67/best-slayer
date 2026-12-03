"""Cuisson PBR des boss et accessoires (audit visuel 2026-12-03, lot 7 : « le boss a un aspect plastique »).

La texture peinte (`build_enemies.bake_material`) porte déjà la couleur, la rouille, l'usure des arêtes et la saleté des
creux. Ce qui manquait, c'est la matière : tout le modèle avait la même rugosité et presque aucun métal, d'où le reflet
uniforme « plastique ». Ce module cuit, sur les mêmes UV, deux cartes en plus :
  - ORM (R = occlusion locale, G = rugosité, B = métal, convention glTF) : métal nu brillant sur les arêtes usées,
    rouille et suie mates, peinture semi-mate, tissu et pierre sans métal, saleté plus rugueuse dans les creux ;
  - normale (espace tangent) : arêtes arrondies (nœud Biseau), tôle martelée, rayures, piqûres de rouille, trame du tissu,
    grain du cuir et de la pierre.
Les masques (rouille, usure) reprennent exactement les bruits de `bake_material` (mêmes nœuds, mêmes réglages, mêmes
coordonnées objet) : la rouille peinte et la rouille mate tombent au même endroit.

Appelé par `build_enemies.finish` quand le Builder a `pbr = True` (boss et accessoires des boss).
"""
import bpy

import build_enemies as be
from build_enemies import _mix, _range, _set, srgb

# Matière de chaque genre : (rugosité, métal, relief). Relief : metal, paint, cloth, leather, stone, rubber, smooth, wet.
# « paint » = métal peint : la peinture est mate et non métallique, l'arête usée laisse voir le métal nu.
SURF = {
    "iron": (0.58, 0.60, "metal"),
    "iron_dark": (0.62, 0.52, "metal"),
    "steel": (0.40, 0.75, "metal"),
    "bronze": (0.44, 0.85, "metal"),
    "bomb": (0.52, 0.55, "metal"),
    "plate": (0.56, 0.45, "metal"),
    "plate_dark": (0.62, 0.40, "metal"),
    "plate_light": (0.52, 0.50, "metal"),
    "brass": (0.36, 0.92, "metal"),
    "copper": (0.40, 0.92, "metal"),
    "gold": (0.30, 1.00, "metal"),
    "hazard": (0.62, 0.15, "paint"),
    "hazard_y": (0.62, 0.15, "paint"),
    "helmet": (0.50, 0.20, "paint"),
    "leather": (0.68, 0.0, "leather"),
    "cloth_red": (0.92, 0.0, "cloth"),
    "cloth_tan": (0.92, 0.0, "cloth"),
    "rope": (0.90, 0.0, "cloth"),
    "gauge": (0.30, 0.0, "smooth"),
    "mask": (0.45, 0.0, "smooth"),
    "glass": (0.08, 0.0, "smooth"),
    "stone": (0.86, 0.0, "stone"),
    "stone_dark": (0.82, 0.0, "stone"),
    "asteroid": (0.88, 0.0, "stone"),
    "bone": (0.70, 0.0, "stone"),
    "soot": (0.95, 0.0, "stone"),
    "rubber": (0.80, 0.0, "rubber"),
    "slime": (0.16, 0.0, "wet"),
    "wood": (0.82, 0.0, "wood"),
    "wood_dark": (0.85, 0.0, "wood"),
    "canvas": (0.93, 0.0, "cloth"),
    "glow": (0.40, 0.0, "smooth"),
}
# Rouille et usure : rugosité et métal visés (le masque de `bake_material` dit où).
RUST_ROUGH, RUST_METAL = 0.92, 0.05
WEAR_ROUGH, WEAR_METAL = 0.30, 1.0
# Intensité du relief cuit (m de hauteur apparente, à l'échelle du modèle construit : ×2 à ×3 en jeu).
BUMP = {"metal": 0.0035, "paint": 0.0030, "cloth": 0.0025, "leather": 0.0025, "stone": 0.0060, "rubber": 0.0015,
        "smooth": 0.0, "wet": 0.0010, "wood": 0.0045}
BEVEL_RADIUS = 0.012


def _noise(nt, coord, scale, detail, rough=0.5, scale_xyz=None):
    n = nt.nodes.new("ShaderNodeTexNoise")
    n.inputs["Scale"].default_value = scale
    n.inputs["Detail"].default_value = detail
    n.inputs["Roughness"].default_value = rough
    if scale_xyz is not None:
        m = nt.nodes.new("ShaderNodeMapping")
        m.inputs["Scale"].default_value = scale_xyz
        nt.links.new(coord, m.inputs["Vector"])
        nt.links.new(m.outputs[0], n.inputs["Vector"])
    else:
        nt.links.new(coord, n.inputs["Vector"])
    return n.outputs["Fac"]


def _math(nt, op, a, b=0.0):
    n = nt.nodes.new("ShaderNodeMath")
    n.operation = op
    n.use_clamp = op in ("ADD", "SUBTRACT", "MULTIPLY")
    _set(nt, n.inputs[0], a)
    _set(nt, n.inputs[1], b)
    return n.outputs[0]


def _lerp(nt, fac, a, b):
    """a + (b - a) * fac (scalaires ou sorties de nœuds)."""
    n = nt.nodes.new("ShaderNodeMix")
    n.data_type = "FLOAT"
    _set(nt, n.inputs["Factor"], fac)
    _set(nt, n.inputs["A"], a)
    _set(nt, n.inputs["B"], b)
    return n.outputs["Result"]


def _masks(nt, kind):
    """Masques partagés avec la texture peinte : rouille (0-1), usure d'arête (0-1), occlusion locale (0-1)."""
    _, rust, edge = be.KINDS[kind]
    coord = nt.nodes.new("ShaderNodeTexCoord").outputs["Object"]
    geo = nt.nodes.new("ShaderNodeNewGeometry")
    out = {"coord": coord, "rust": 0.0, "wear": 0.0}
    if rust > 0:
        n2 = _noise(nt, coord, 3.0, 8.0, 0.65)
        out["rust"] = _range(nt, n2, 0.50, 0.62, 0.0, min(1.0, rust * 2.2))
    if edge > 0:
        bev = nt.nodes.new("ShaderNodeBevel")
        bev.inputs["Radius"].default_value = 0.018
        bev.samples = 8
        dot = nt.nodes.new("ShaderNodeVectorMath")
        dot.operation = "DOT_PRODUCT"
        nt.links.new(bev.outputs["Normal"], dot.inputs[0])
        nt.links.new(geo.outputs["Normal"], dot.inputs[1])
        out["wear"] = _range(nt, dot.outputs["Value"], 0.985, 0.80, 0.0, min(1.0, 0.9 * edge))
    ao = nt.nodes.new("ShaderNodeAmbientOcclusion")
    ao.only_local = True
    ao.samples = 12
    ao.inputs["Distance"].default_value = 0.14
    out["ao"] = ao.outputs["AO"]
    return out


def _orm(nt, kind):
    """Sortie couleur (R occlusion, G rugosité, B métal) pour le genre `kind`."""
    rough0, metal0, style = SURF.get(kind, (0.7, 0.0, "smooth"))
    m = _masks(nt, kind)
    coord = m["coord"]
    # Rugosité : base, taches larges (traces de graisse, zones polies), grain fin
    blot = _noise(nt, coord, 4.5, 3.0)
    grain = _noise(nt, coord, 40.0, 2.0)
    rough = _math(nt, "ADD", rough0, _range(nt, blot, 0.3, 0.7, -0.10, 0.10))
    rough = _math(nt, "ADD", rough, _range(nt, grain, 0.3, 0.7, -0.05, 0.05))
    metal = metal0
    if style in ("metal", "paint"):
        # Rouille : mate, non métallique ; usure d'arête : métal nu, poli par les chocs
        rough = _lerp(nt, m["rust"], rough, RUST_ROUGH)
        metal = _lerp(nt, m["rust"], metal, RUST_METAL)
        rough = _lerp(nt, m["wear"], rough, WEAR_ROUGH)
        metal = _lerp(nt, m["wear"], metal, WEAR_METAL)
    # Saleté accumulée dans les creux : plus rugueuse
    rough = _math(nt, "ADD", rough, _range(nt, m["ao"], 0.35, 1.0, 0.18, 0.0))
    rough = _math(nt, "MINIMUM", _math(nt, "MAXIMUM", rough, 0.04), 1.0)
    comb = nt.nodes.new("ShaderNodeCombineColor")
    _set(nt, comb.inputs[0], _range(nt, m["ao"], 0.0, 1.0, 0.35, 1.0))
    _set(nt, comb.inputs[1], rough)
    _set(nt, comb.inputs[2], metal)
    return comb.outputs[0]


def _height(nt, kind):
    """Hauteur du relief fin (0-1 environ) selon la matière."""
    _, _, style = SURF.get(kind, (0.7, 0.0, "smooth"))
    m = _masks(nt, kind)
    coord = m["coord"]
    if style in ("metal", "paint"):
        vor = nt.nodes.new("ShaderNodeTexVoronoi")
        vor.feature = "SMOOTH_F1"
        vor.inputs["Scale"].default_value = 7.0
        nt.links.new(coord, vor.inputs["Vector"])
        dents = _range(nt, vor.outputs["Distance"], 0.0, 0.6, 0.0, 0.6)            # tôle martelée
        scratch = _noise(nt, coord, 30.0, 6.0, 0.7, scale_xyz=(1.0, 1.0, 14.0))     # rayures étirées
        scratch = _range(nt, scratch, 0.62, 0.70, 0.0, -0.5)
        pits = _range(nt, _noise(nt, coord, 70.0, 2.0), 0.55, 0.75, 0.0, -0.8)       # piqûres de rouille
        h = _math(nt, "ADD", dents, scratch)
        return _math(nt, "ADD", h, _math(nt, "MULTIPLY", pits, m["rust"]) if m["rust"] != 0.0 else 0.0)
    if style == "cloth":
        a = nt.nodes.new("ShaderNodeTexWave")
        a.inputs["Scale"].default_value = 90.0
        a.bands_direction = "X"
        nt.links.new(coord, a.inputs["Vector"])
        b = nt.nodes.new("ShaderNodeTexWave")
        b.inputs["Scale"].default_value = 90.0
        b.bands_direction = "Y"
        nt.links.new(coord, b.inputs["Vector"])
        return _math(nt, "MULTIPLY", _math(nt, "ADD", a.outputs["Fac"], b.outputs["Fac"]), 0.5)
    if style == "wood":   # fibres le long de Y, comme le veinage peint (build_enemies.bake_material)
        fib = _noise(nt, coord, 1.0, 6.0, 0.6, scale_xyz=(38.0, 1.2, 38.0))
        fine = _noise(nt, coord, 1.0, 3.0, 0.5, scale_xyz=(160.0, 4.0, 160.0))
        return _math(nt, "ADD", fib, _math(nt, "MULTIPLY", fine, 0.4))
    if style == "leather":
        vor = nt.nodes.new("ShaderNodeTexVoronoi")
        vor.inputs["Scale"].default_value = 55.0
        nt.links.new(coord, vor.inputs["Vector"])
        return vor.outputs["Distance"]
    if style in ("stone", "rubber"):
        return _noise(nt, coord, 18.0 if style == "stone" else 60.0, 6.0, 0.6)
    if style == "wet":
        return _noise(nt, coord, 5.0, 2.0)
    return 0.0


def _material_pass(mat, kind, image, mode):
    """Remplace l'arbre du matériau par la passe `mode` (« orm » ou « normal ») ciblant `image`."""
    nt = mat.node_tree
    nt.nodes.clear()
    out = nt.nodes.new("ShaderNodeOutputMaterial")
    img = nt.nodes.new("ShaderNodeTexImage")
    img.image = image
    nt.nodes.active = img
    if mode == "orm":
        emit = nt.nodes.new("ShaderNodeEmission")
        nt.links.new(emit.outputs[0], out.inputs["Surface"])
        if kind == "glow":
            emit.inputs["Color"].default_value = (1.0, SURF["glow"][0], 0.0, 1.0)
        else:
            _set(nt, emit.inputs["Color"], _orm(nt, kind))
        return
    bsdf = nt.nodes.new("ShaderNodeBsdfPrincipled")
    nt.links.new(bsdf.outputs[0], out.inputs["Surface"])
    if kind == "glow":
        return
    _, _, style = SURF.get(kind, (0.7, 0.0, "smooth"))
    bev = nt.nodes.new("ShaderNodeBevel")   # arêtes arrondies : l'arête accroche la lumière, comme une vraie pièce
    bev.inputs["Radius"].default_value = BEVEL_RADIUS
    bev.samples = 8
    normal = bev.outputs["Normal"]
    height = _height(nt, kind)
    if BUMP.get(style, 0.0) > 0.0 and height != 0.0:
        bump = nt.nodes.new("ShaderNodeBump")
        bump.inputs["Strength"].default_value = 1.0
        bump.inputs["Distance"].default_value = BUMP[style]
        _set(nt, bump.inputs["Height"], height)
        nt.links.new(bev.outputs["Normal"], bump.inputs["Normal"])
        normal = bump.outputs["Normal"]
    nt.links.new(normal, bsdf.inputs["Normal"])


def bake_maps(body, kinds, size):
    """Cuit les cartes ORM et normale de `body` (UV déjà posées). `kinds` : genre de chaque emplacement de matériau.
    Renvoie (image_orm, image_normale), empaquetées."""
    scene = bpy.context.scene
    images = {}
    for mode in ("orm", "normal"):
        image = bpy.data.images.new("%s_%s" % (body.name, mode), size, size, alpha=False)
        image.colorspace_settings.name = "Non-Color"
        if mode == "normal":
            image.generated_color = (0.5, 0.5, 1.0, 1.0)
        for slot, kind in zip(body.material_slots, kinds):
            _material_pass(slot.material, kind, image, mode)
        bpy.ops.object.bake(type="EMIT" if mode == "orm" else "NORMAL", normal_space="TANGENT", margin=6,
                            use_clear=True)
        image.pack()
        images[mode] = image
        print("PBR %s %s cuite" % (body.name, mode))
    return images["orm"], images["normal"]


def wire_material(mat, orm, normal):
    """Branche ORM (G rugosité, B métal) et normale sur le Principled du matériau peint final (export glTF)."""
    nt = mat.node_tree
    bsdf = nt.nodes["Principled BSDF"]
    t_orm = nt.nodes.new("ShaderNodeTexImage")
    t_orm.image = orm
    sep = nt.nodes.new("ShaderNodeSeparateColor")
    nt.links.new(t_orm.outputs["Color"], sep.inputs[0])
    nt.links.new(sep.outputs[1], bsdf.inputs["Roughness"])
    nt.links.new(sep.outputs[2], bsdf.inputs["Metallic"])
    t_n = nt.nodes.new("ShaderNodeTexImage")
    t_n.image = normal
    nm = nt.nodes.new("ShaderNodeNormalMap")
    nt.links.new(t_n.outputs["Color"], nm.inputs["Color"])
    nt.links.new(nm.outputs["Normal"], bsdf.inputs["Normal"])
