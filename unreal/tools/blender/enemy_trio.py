"""Tank, Tireur et Pétard refaits pour Unreal : pièces neuves, matières séparées, cartes cuites ; squelette et clips du jeu gardés.

La silhouette, les os et les animations viennent du GLB du jeu Godot (assets/models/enemies/enm_<id>_tripo_rig.glb), qui ne
change pas : les clips sont recopiés octet pour octet. Chaque usure a une cause :
- Tank : un portier de four. Son bouclier EST la porte du four, arrachée avec ses gonds : émail blanc dehors, briques au dos,
  laitier figé en bas. Les coups de lame sont à hauteur de tête, les phalanges droites sont polies à force de cogner.
- Tireur : une cuve à vitriol sur six pattes de fonte émaillée. L'acide a mangé sa bouche et coulé sous le col ; son soufflet
  de cuir est rapiécé, son manomètre reste bloqué.
- Pétard : une marmite de forge rescellée à la hâte. Émail orange cuit autour du hublot, colliers de cuivre, mèche de chanvre
  dont le bout a déjà brûlé une fois ; godillots dépareillés.

Usage :  python3 unreal/tools/blender/enemy_trio.py [tank|tireur|petard ...] [--brut]
         --brut : sans cuisson (couleurs unies), pour juger les formes ; écrit dans $BS_BRUT ou /tmp.
Sortie : unreal/tools/props/enm_<id>_tripo_rig.glb (même nom que le modèle du jeu : l'asset Unreal est remplacé sur place).
Contrôle : unreal/tools/check_trio.py (os, clips, silhouette, triangles, poids).
"""
import json
import math
import os
import random
import struct
import sys

import bpy
from mathutils import Vector

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path[:0] = [HERE, os.path.dirname(HERE)]
import enemy_bestiary as eb  # noqa: E402  (branche les matières scannées et les genres communs)
from enemy_bestiary import be, forge, Foe, cloth, ep, round_about, strap, turned, weld  # noqa: E402
from boss_forge import chain, loft, rbox, shell, sph_plate  # noqa: E402
from build_enemies import _mix, _range, _set, between, box, cyl, mirror, sphere, srgb, torus  # noqa: E402
from glb_webp_to_png import CHUNK_BIN, CHUNK_JSON, GLB_MAGIC, pad4, read_glb  # noqa: E402

GAME = os.path.join(ep.REPO, "assets", "models", "enemies", "enm_%s_tripo_rig.glb")
pb = ep.pbr_bake
MATTER = os.path.join(os.path.dirname(HERE), "matieres")
_noise, _math, _lerp = pb._noise, pb._math, pb._lerp

# --- Matières ---------------------------------------------------------------------------------------------------------
# base, base2 : deux tons de la matière ; dessous : ce que l'éclat découvre (couleur, rugosité, métal) ; eclat : part écaillée ;
# rouille : halo autour des éclats et taches ; arete : usure des arêtes ; coule : coulures verticales (couleur, force) ;
# grain : relief (martele, coule_fonte, emaille, cuir, toile, brique, corde, bois) ; relief en mètres.
LOOK = {
    # Tank
    "t_fer": dict(base=(.455, .385, .345), base2=(.330, .270, .240), rough=.50, metal=.72, dessous=((.72, .68, .63), .34, 1.0), eclat=.05, rouille=.38, arete=1.0, coule=((.17, .12, .10), .35), grain="martele", relief=.0040),
    "t_noir": dict(base=(.270, .240, .228), base2=(.190, .165, .155), rough=.60, metal=.60, dessous=((.42, .40, .39), .42, 1.0), eclat=.03, rouille=.22, arete=.8, coule=((.09, .07, .06), .3), grain="martele", relief=.0030),
    "t_acier": dict(base=(.60, .570, .545), base2=(.460, .425, .400), rough=.38, metal=.90, dessous=((.74, .73, .71), .26, 1.0), eclat=.02, rouille=.16, arete=.9, coule=((.24, .17, .13), .3), grain="martele", relief=.0028),
    "t_bronze": dict(base=(.60, .445, .255), base2=(.440, .315, .180), rough=.42, metal=.88, dessous=((.80, .64, .38), .28, 1.0), eclat=.02, rouille=0, arete=.95, coule=((.20, .24, .17), .45), grain="martele", relief=.0024),
    "t_email": dict(base=(.715, .665, .590), base2=(.620, .560, .480), rough=.30, metal=.0, dessous=((.225, .145, .110), .82, .25), eclat=.23, rouille=.75, arete=.75, coule=((.40, .23, .13), .55), grain="emaille", relief=.0050),
    "t_rouge": dict(base=(.600, .115, .085), base2=(.440, .080, .060), rough=.36, metal=.0, dessous=((.30, .26, .24), .46, .85), eclat=.15, rouille=.35, arete=.9, coule=((.13, .06, .05), .4), grain="emaille", relief=.0030),
    "t_drap": dict(base=(.580, .095, .075), base2=(.400, .060, .054), rough=.93, metal=0, dessous=((.60, .20, .15), .95, 0), eclat=.10, rouille=0, arete=.35, coule=((.14, .05, .045), .45), grain="toile", relief=.0026),
    "t_maille": dict(base=(.245, .235, .235), base2=(.150, .140, .140), rough=.48, metal=.85, dessous=((.50, .49, .47), .34, 1.0), eclat=.10, rouille=.20, arete=.3, coule=((.10, .08, .07), .2), grain="maille", relief=.0070),
    "t_brique": dict(base=(.520, .365, .255), base2=(.300, .200, .150), rough=.94, metal=0, dessous=((.640, .500, .380), .96, 0), eclat=.22, rouille=0, arete=.9, coule=((.10, .07, .06), .5), grain="brique", relief=.0060),
    "t_laitier": dict(base=(.115, .105, .110), base2=(.060, .052, .055), rough=.26, metal=.15, dessous=((.30, .235, .20), .6, .1), eclat=.10, rouille=0, arete=.55, coule=((.05, .04, .04), .1), grain="coule_fonte", relief=.0060),
    "cuir": dict(base=(.330, .205, .125), base2=(.200, .120, .075), rough=.66, metal=0, dessous=((.540, .390, .260), .82, 0), eclat=.07, rouille=0, arete=1.0, coule=((.10, .06, .04), .35), grain="cuir", relief=.0024),
    "suie": dict(base=(.050, .044, .044), base2=(.035, .030, .030), rough=.96, metal=0, dessous=((.09, .08, .075), .96, 0), eclat=.05, rouille=0, arete=.1, coule=((.03, .03, .03), .1), grain="brique", relief=.0020),
}
LOOK.update({
    # Tireur
    "s_soufflet": dict(base=(.330, .275, .245), base2=(.225, .180, .165), rough=.58, metal=0, dessous=((.56, .44, .33), .85, 0), eclat=.05, rouille=0, arete=1.0, coule=((.12, .09, .08), .35), grain="cuir", relief=.0022),
    "s_cuivre": dict(base=(.560, .345, .225), base2=(.330, .430, .360), rough=.48, metal=.80, dessous=((.86, .58, .40), .28, 1.0), eclat=.02, rouille=0, arete=1.0, coule=((.36, .50, .43), .65), grain="martele", relief=.0024),
    "s_ivoire": dict(base=(.760, .720, .640), base2=(.655, .600, .510), rough=.28, metal=0, dessous=((.235, .155, .120), .82, .25), eclat=.21, rouille=.80, arete=.95, coule=((.44, .25, .13), .60), grain="emaille", relief=.0040),
    "s_acide": dict(base=(.420, .610, .090), base2=(.270, .410, .070), rough=.22, metal=0, dessous=((.190, .220, .080), .6, 0), eclat=.18, rouille=0, arete=.2, coule=((.62, .82, .16), .8), grain="emaille", relief=.0040),
    "s_croute": dict(base=(.520, .580, .210), base2=(.330, .380, .130), rough=.34, metal=0, dessous=((.70, .72, .42), .7, 0), eclat=.12, rouille=0, arete=.5, coule=((.20, .23, .08), .3), grain="coule_fonte", relief=.0030),
    # Pétard
    "p_orange": dict(base=(.815, .450, .098), base2=(.665, .345, .076), rough=.27, metal=0, dessous=((.230, .165, .140), .72, .45), eclat=.23, rouille=.50, arete=.8, coule=((.22, .10, .06), .55), grain="emaille", relief=.0036),
    "p_fer": dict(base=(.390, .320, .285), base2=(.265, .215, .195), rough=.52, metal=.68, dessous=((.70, .64, .58), .36, 1.0), eclat=.06, rouille=.55, arete=.95, coule=((.40, .20, .10), .45), grain="martele", relief=.0030),
    "p_cuivre": dict(base=(.560, .395, .235), base2=(.400, .265, .160), rough=.42, metal=.85, dessous=((.88, .68, .42), .28, 1.0), eclat=.02, rouille=0, arete=1.0, coule=((.20, .13, .09), .4), grain="martele", relief=.0018),
    "p_meche": dict(base=(.640, .530, .360), base2=(.480, .370, .240), rough=.95, metal=0, dessous=((.74, .64, .46), .95, 0), eclat=.12, rouille=0, arete=.4, coule=((.28, .20, .13), .4), grain="corde", relief=.0020),
})
for _k, _v in LOOK.items():
    be.KINDS[_k] = (_v["base"], 0.0, 1.0)
    pb.SURF[_k] = (_v["rough"], _v["metal"], _k)
    pb.BUMP[_k] = _v["relief"]
# Fers du Tank seul : gris froid, à peine plus clairs que ceux des deux autres, presque sans rouille ; ce sont ses arêtes d'acier poli qui le
# détachent, et l'émail pâle du bouclier tranche. Plus clair, le corps se lisait comme du plâtre rosé.
TANK = {
    "t_fer": dict(base=(.408, .418, .432), base2=(.284, .292, .304), dessous=((.82, .84, .87), .28, 1.0), rouille=.20, arete=1.35, coule=((.125, .115, .115), .32)),
    "t_noir": dict(base=(.244, .251, .262), base2=(.170, .176, .186), dessous=((.64, .66, .69), .36, 1.0), rouille=.14, arete=1.1, coule=((.07, .065, .065), .3)),
    "t_acier": dict(base=(.622, .636, .654), base2=(.470, .482, .498), rough=.36, dessous=((.86, .88, .91), .24, 1.0), rouille=.10, arete=1.2),
    "t_maille": dict(base=(.252, .258, .267), base2=(.150, .154, .161)),
}
COMMUN = {k: dict(LOOK[k]) for k in TANK}
RUST_A, RUST_B = (.420, .215, .110), (.235, .110, .065)
# Marques propres au corps en cours : (effet, centre, rayon, force) ; coupes (p, q, demi-largeur) ; plan de suie (normale, distance, bord)
Foe.quality = 88
STORY = {"zones": [], "coupes": [], "plan": None}


def _pos(nt):
    return nt.nodes.new("ShaderNodeNewGeometry").outputs["Position"]


def _vec(nt, op, a, b=None, out=0):
    n = nt.nodes.new("ShaderNodeVectorMath")
    n.operation = op
    _set(nt, n.inputs[0], a)
    if b is not None:
        _set(nt, n.inputs[1] if op != "SCALE" else n.inputs["Scale"], b)
    return n.outputs[out]


def _zone(nt, effect, coord):
    """Masque 0 à 1 des marques `effect` : des taches au bord déchiré, posées là où l'histoire les met."""
    out = 0.0
    rough_edge = _range(nt, _noise(nt, coord, 11.0, 6.0, .65), .25, .75, -.5, .5)
    for name, at, radius, force in STORY["zones"]:
        if name != effect:
            continue
        far = _vec(nt, "DISTANCE", _pos(nt), tuple(at), out=1)
        far = _math(nt, "DIVIDE", far, radius)
        n = nt.nodes.new("ShaderNodeMath")   # sans borne : le bruit déplace le bord
        n.operation = "ADD"
        _set(nt, n.inputs[0], far)
        _set(nt, n.inputs[1], _math_free(nt, "MULTIPLY", rough_edge, .55))
        out = _math(nt, "MAXIMUM", out, _range(nt, n.outputs[0], 1.0, .55, 0.0, force))
    return out


def _math_free(nt, op, a, b):
    n = nt.nodes.new("ShaderNodeMath")
    n.operation = op
    _set(nt, n.inputs[0], a)
    _set(nt, n.inputs[1], b)
    return n.outputs[0]


def _cuts(nt):
    """Entailles de lame : distance au segment, fond clair, lèvre relevée."""
    out = 0.0
    p = _pos(nt)
    for a, b, half in STORY["coupes"]:
        a, b = Vector(a), Vector(b)
        ab = b - a
        t = _math(nt, "MULTIPLY", _math_free(nt, "DIVIDE", _vec(nt, "DOT_PRODUCT", _vec(nt, "SUBTRACT", p, tuple(a)), tuple(ab), out=1), ab.length_squared), 1.0)
        near = _vec(nt, "ADD", _vec(nt, "SCALE", tuple(ab), t), tuple(a))
        far = _vec(nt, "DISTANCE", p, near, out=1)
        # la lame entre fort et ressort en filant
        wide = _math_free(nt, "MULTIPLY", _range(nt, t, 0.0, 1.0, 1.0, .25), half)
        out = _math(nt, "MAXIMUM", out, _range(nt, _math_free(nt, "DIVIDE", far, wide), 1.0, .45, 0.0, 1.0))
    return out


def surface(nt, kind):
    """Couleur, rugosité, métal, hauteur et occlusion d'une matière : les trois cartes lisent les mêmes masques."""
    k = LOOK[kind]
    scale = STORY.get("echelle", 1.0)   # un petit corps porte un grain plus fin
    coord = _vec(nt, "SCALE", nt.nodes.new("ShaderNodeTexCoord").outputs["Object"], scale)
    geo = nt.nodes.new("ShaderNodeNewGeometry")
    ao = nt.nodes.new("ShaderNodeAmbientOcclusion")
    ao.only_local, ao.samples = True, 12
    ao.inputs["Distance"].default_value = .11 / scale
    ao = ao.outputs["AO"]
    big, mid, fine = _noise(nt, coord, 4.0, 4.0, .55), _noise(nt, coord, 11.0, 9.0, .68), _noise(nt, coord, 60.0, 3.0, .6)
    bev = nt.nodes.new("ShaderNodeBevel")
    bev.inputs["Radius"].default_value, bev.samples = .014 / scale, 8
    edge = _range(nt, _vec(nt, "DOT_PRODUCT", bev.outputs["Normal"], geo.outputs["Normal"], out=1), .985, .80, 0.0, 1.0)
    edge = _math(nt, "MULTIPLY", edge, _range(nt, mid, .34, .58, .12, 1.0))
    edge = _math(nt, "MULTIPLY", edge, _range(nt, ao, .45, .8, 0.0, k["arete"]))
    cut = _cuts(nt)
    polish, soot, acid = (_zone(nt, n, coord) for n in ("poli", "suie", "acide"))
    if STORY["plan"] and kind == STORY["plan"][3]:   # bas de porte noyé : la limite suit un bain incliné, pas une règle
        normal, dist, soft, _ = STORY["plan"]
        side = _math_free(nt, "SUBTRACT", _vec(nt, "DOT_PRODUCT", _pos(nt), normal, out=1), dist)
        side = _math_free(nt, "ADD", side, _range(nt, _noise(nt, coord, 6.0, 7.0, .6), .25, .75, -.09, .09))
        soot = _math(nt, "MAXIMUM", soot, _range(nt, side, soft, 0.0, 0.0, .95))
    # éclats : plus nombreux aux arêtes et sous les coups
    push = _math_free(nt, "ADD", _math_free(nt, "MULTIPLY", edge, .20), _math_free(nt, "MULTIPLY", polish, .10))
    chip_n = _math_free(nt, "ADD", mid, push)
    top = .66 - .30 * k["eclat"]
    chip = _range(nt, chip_n, top, top + .018, 0.0, 1.0) if k["eclat"] else 0.0
    halo = _range(nt, chip_n, top - .075, top, 0.0, k["rouille"]) if k["rouille"] else 0.0
    blot = _range(nt, _noise(nt, coord, 3.2, 8.0, .66), .54, .66, 0.0, k["rouille"]) if k["rouille"] else 0.0
    rust = _math(nt, "MAXIMUM", _math(nt, "MULTIPLY", halo, _range(nt, big, .35, .6, .25, 1.0)), _math(nt, "MULTIPLY", blot, _range(nt, ao, .95, .55, .35, 1.0)))
    run = _noise(nt, coord, 1.0, 5.0, .6, scale_xyz=(17.0, 17.0, 1.1))
    run = _math(nt, "MULTIPLY", _range(nt, run, .52, .70, 0.0, k["coule"][1]), _range(nt, big, .3, .6, .3, 1.0))

    col = _mix(nt, "MIX", _range(nt, big, .32, .66, 0.0, 1.0), srgb(k["base"]), srgb(k["base2"]))
    col = _mix(nt, "MULTIPLY", 1.0, col, _range(nt, fine, .3, .7, .86, 1.10))
    col = _mix(nt, "MIX", run, col, srgb(k["coule"][0]))
    under, u_rough, u_metal = k["dessous"]
    col = _mix(nt, "MIX", chip, col, srgb(under))
    col = _mix(nt, "MIX", rust, col, _mix(nt, "MIX", _range(nt, fine, .35, .65, 0.0, 1.0), srgb(RUST_A), srgb(RUST_B)))
    bare = _math(nt, "MAXIMUM", edge, _math(nt, "MULTIPLY", polish, .85))
    bright = tuple(min(1.0, c * (1.12 if k["metal"] > .3 else 1.0)) for c in (under if k["metal"] > .3 or k["eclat"] < .12 else (.44, .40, .37)))
    if k["grain"] not in ("toile", "cuir", "brique", "corde"):
        bare = _math(nt, "MAXIMUM", bare, cut)
    col = _mix(nt, "MIX", _math(nt, "MULTIPLY", bare, .82), col, srgb(bright))
    col = _mix(nt, "MIX", _math(nt, "MULTIPLY", acid, .85), col, _mix(nt, "MIX", _range(nt, mid, .4, .6, 0.0, 1.0), srgb((.235, .270, .110)), srgb((.120, .115, .060))))
    col = _mix(nt, "MIX", soot, col, srgb((.062, .053, .050)))
    # crasse des creux, un peu de brun ; dessus légèrement plus clair (comme les autres ennemis)
    col = _mix(nt, "MULTIPLY", 1.0, col, _mix(nt, "MIX", _range(nt, ao, .25, .95, 1.0, 0.0), (1, 1, 1, 1), srgb((.50, .43, .39))))
    sep = nt.nodes.new("ShaderNodeSeparateXYZ")
    nt.links.new(geo.outputs["Normal"], sep.inputs[0])
    col = _mix(nt, "MULTIPLY", 1.0, col, _range(nt, sep.outputs["Z"], -1.0, 1.0, .74, 1.14))

    rough = _math(nt, "ADD", k["rough"], _range(nt, big, .3, .7, -.08, .10))
    rough = _math(nt, "ADD", rough, _range(nt, fine, .3, .7, -.05, .05))
    metal = k["metal"]
    for mask, r, m in ((run, min(1.0, k["rough"] + .12), k["metal"] * .5), (chip, u_rough, u_metal), (rust, .92, .05), (bare, .30 if k["metal"] or k["eclat"] else k["rough"], 1.0 if k["grain"] not in ("toile", "cuir", "brique", "corde") else 0.0),
                       (acid, .30, .15), (soot, .93, .05)):
        rough, metal = _lerp(nt, mask, rough, r), _lerp(nt, mask, metal, m)
    rough = _math(nt, "ADD", rough, _range(nt, ao, .35, 1.0, .20, 0.0))
    rough = _math(nt, "MINIMUM", _math(nt, "MAXIMUM", rough, .16), 1.0)

    # relief : le grain de la matière, creusé par les éclats, les coups et l'acide
    grain = k["grain"]
    if grain in ("martele", "coule_fonte"):
        vor = nt.nodes.new("ShaderNodeTexVoronoi")
        vor.feature, vor.inputs["Scale"].default_value = "SMOOTH_F1", 17.0 if grain == "martele" else 9.0
        nt.links.new(coord, vor.inputs["Vector"])
        h = _range(nt, vor.outputs["Distance"], 0.0, .6, 0.0, .55)
        h = _math_free(nt, "ADD", h, _range(nt, _noise(nt, coord, 30.0, 6.0, .7, scale_xyz=(1, 1, 14)), .60, .70, 0.0, -.35))
    elif grain in ("toile", "corde"):
        waves = []
        for axis in ("X", "Z") if grain == "toile" else ("DIAGONAL",):
            w = nt.nodes.new("ShaderNodeTexWave")
            w.bands_direction, w.inputs["Scale"].default_value, w.inputs["Distortion"].default_value = axis, 48.0, 1.2
            nt.links.new(coord, w.inputs["Vector"])
            waves.append(w.outputs["Fac"])
        h = _math_free(nt, "MULTIPLY", waves[0], waves[-1])
    elif grain == "maille":
        vor = nt.nodes.new("ShaderNodeTexVoronoi")
        vor.feature, vor.inputs["Scale"].default_value, vor.inputs["Randomness"].default_value = "F1", 46.0, .25
        nt.links.new(coord, vor.inputs["Vector"])
        h = _range(nt, _math_free(nt, "ABSOLUTE", _math_free(nt, "SUBTRACT", vor.outputs["Distance"], .30), 0.0), 0.0, .22, 1.0, 0.0)
    elif grain == "cuir":
        vor = nt.nodes.new("ShaderNodeTexVoronoi")
        vor.inputs["Scale"].default_value = 70.0
        nt.links.new(coord, vor.inputs["Vector"])
        h = _math_free(nt, "ADD", _range(nt, vor.outputs["Distance"], 0.0, .6, 0.0, .5), _range(nt, _noise(nt, coord, 9.0, 5.0), .3, .7, 0.0, .5))
    elif grain == "emaille":
        h = _range(nt, big, .3, .7, 0.0, .22)
    else:
        h = _range(nt, _noise(nt, coord, 26.0, 7.0, .65), .3, .7, 0.0, .8)
    h = _math_free(nt, "ADD", h, _math_free(nt, "MULTIPLY", chip, -.45))
    h = _math_free(nt, "ADD", h, _math_free(nt, "MULTIPLY", rust, _range(nt, fine, .3, .7, 0.0, .30)))
    h = _math_free(nt, "ADD", h, _math_free(nt, "MULTIPLY", acid, _range(nt, _noise(nt, coord, 24.0, 6.0, .7), .35, .65, -1.4, .2)))
    h = _math_free(nt, "ADD", h, _math_free(nt, "MULTIPLY", cut, -2.0))
    return col, rough, metal, h, ao


_bake, _orm, _height = be.bake_material, pb._orm, pb._height


def bake_material(mat, kind, image, glow_color):
    if kind not in LOOK:
        return _bake(mat, kind, image, glow_color)
    mat.use_nodes = True
    nt = mat.node_tree
    nt.nodes.clear()
    out, emit, img = (nt.nodes.new(n) for n in ("ShaderNodeOutputMaterial", "ShaderNodeEmission", "ShaderNodeTexImage"))
    img.image = image
    nt.nodes.active = img
    nt.links.new(emit.outputs[0], out.inputs["Surface"])
    _set(nt, emit.inputs["Color"], surface(nt, kind)[0])


def orm(nt, kind):
    if kind not in LOOK:
        return _orm(nt, kind)
    _, rough, metal, _, ao = surface(nt, kind)
    comb = nt.nodes.new("ShaderNodeCombineColor")
    for i, v in enumerate((_range(nt, ao, 0.0, 1.0, .30, 1.0), rough, metal)):
        _set(nt, comb.inputs[i], v)
    return comb.outputs[0]


def height(nt, kind):
    return surface(nt, kind)[3] if kind in LOOK else _height(nt, kind)


be.bake_material, pb._orm, pb._height = bake_material, orm, height


# --- Pièces -----------------------------------------------------------------------------------------------------------

def normal_of(fn, u, v, out=(0, 0, 0)):
    """Normale de la surface fn, tournée à l'opposé du point `out` (l'intérieur du corps)."""
    e = .004
    du = Vector(fn(min(u + e, 1), v)) - Vector(fn(max(u - e, 0), v))
    dv = Vector(fn(u, min(v + e, 1))) - Vector(fn(u, max(v - e, 0)))
    n = du.cross(dv).normalized()
    return n if n.dot(Vector(fn(u, v)) - Vector(out)) >= 0 else -n


def plaque(B, fn, nu, nv, thick, kind, bone, rolls="", roll=.012, roll_kind=None, inner=(0, 0, 0), studs=(), stud=.015, stud_kind="t_acier"):
    """Tôle épaisse. rolls : bords ourlés (b bas, h haut, g gauche, d droite) ; studs : rivets en (u, v)."""
    shell(B, fn, nu, nv, thick, kind, bone, bevel=min(thick * .22, .005))
    line = {"b": lambda t: fn(t, 0), "h": lambda t: fn(t, 1), "g": lambda t: fn(0, t), "d": lambda t: fn(1, t)}
    for side in rolls:
        n = nu if side in "bh" else nv
        loft(B, [line[side](k / n) for k in range(n + 1)], [roll] * (n + 1), roll_kind or kind, bone, sides=6)
    for u, v in studs:
        n = normal_of(fn, u, v, inner)
        dome(B, Vector(fn(u, v)) + n * thick * .5, n, stud, stud_kind, bone)


def dome(B, at, n, r, kind, bone):
    """Tête de rivet : un vrai galbe bas, huit pans."""
    n = Vector(n).normalized()
    loft(B, [Vector(at) - n * r * .2, Vector(at) + n * r * .28, Vector(at) + n * r * .62], [r, r * .88, r * .38], kind, bone, sides=7, up=(0, 0, 1) if abs(n.z) < .9 else (0, 1, 0))


def around(a0, a1, rows, c=(0, 0), keel=0.0, keel_at=-90.0, keel_w=16.0, power=2.0):
    """fn(u, v) d'une tôle autour de Z : rows = [(z, rx, ry[, dy])] de bas en haut ; keel : arête saillante."""
    e = 2.0 / power

    def fn(u, v):
        k = v * (len(rows) - 1)
        i = min(int(k), len(rows) - 2)
        f = k - i
        p = [x + (y - x) * f for x, y in zip(rows[i], rows[i + 1])]
        a = a0 + (a1 - a0) * u
        c_, s_ = math.cos(math.radians(a)), math.sin(math.radians(a))
        more = 1 + keel * math.exp(-((a - keel_at) / keel_w) ** 2)
        return (c[0] + math.copysign(abs(c_) ** e, c_) * p[1] * more, c[1] + (p[3] if len(p) > 3 else 0) + math.copysign(abs(s_) ** e, s_) * p[2] * more, p[0])
    return fn


def poly(pts, u):
    """Point d'une ligne brisée, chaque segment pris à parts égales (nu multiple du nombre de segments = plis francs)."""
    k = min(max(u, 0.0), 1.0) * (len(pts) - 1)
    i = min(int(k), len(pts) - 2)
    return tuple(a + (b - a) * (k - i) for a, b in zip(pts[i], pts[i + 1]))


def galbe(pts, u, plis=()):
    """Point d'une courbe tendue qui passe par `pts` (tôle emboutie) ; `plis` : indices où l'arête reste vive."""
    n = len(pts) - 1
    k = min(max(u, 0.0), 1.0) * n
    i = min(int(k), n - 1)
    f = k - i
    p0 = pts[i - 1] if i > 0 and i not in plis else tuple(2 * a - b for a, b in zip(pts[i], pts[i + 1]))
    p3 = pts[i + 2] if i + 2 <= n and i + 1 not in plis else tuple(2 * b - a for a, b in zip(pts[i], pts[i + 1]))
    return tuple(.5 * (2 * b + (c - a) * f + (2 * a - 5 * b + 4 * c - d) * f * f + (3 * b - a - 3 * c + d) * f ** 3) for a, b, c, d in zip(p0, pts[i], pts[i + 1], p3))


def bombe(pts, rows, c=(0, 0), plis=()):
    """Comme `facet`, mais galbée dans les deux sens : aucune facette plate sur les grandes tôles."""
    rows = [tuple(q) + (0,) * (4 - len(q)) for q in rows]

    def fn(u, v):
        x, y = galbe(pts, u, plis)
        z, rx, ry, dy = galbe(rows, v)
        return (c[0] + x * rx, c[1] + dy + y * ry, z)
    return fn


def facet(pts, rows, c=(0, 0)):
    """fn(u, v) d'une tôle pliée : profil brisé `pts` (x, y) mis à l'échelle par les lignes (z, rx, ry[, dy])."""
    def fn(u, v):
        x, y = poly(pts, u)
        z, rx, ry, dy = poly([tuple(q) + (0,) * (4 - len(q)) for q in rows], v)
        return (c[0] + x * rx, c[1] + dy + y * ry, z)
    return fn


FRONT = [(-1.0, .20), (-1.0, -.36), (-.74, -.80), (-.26, -.99), (0, -1.10), (.26, -.99), (.74, -.80), (1.0, -.36), (1.0, .20)]
BACK = [(1.0, .10), (.95, .60), (.52, .97), (-.52, .97), (-.95, .60), (-1.0, .10)]
SHIN = [(-1.0, .22), (-1.0, -.30), (-.56, -.84), (0, -1.16), (.56, -.84), (1.0, -.30), (1.0, .22)]


def fist(B, bone, c, along, out, size, kind="t_noir", plates="t_acier", seed=0):
    """Gantelet refermé sur l'axe `along` ; `out` : du poignet vers les phalanges."""
    c, along, out = Vector(c), Vector(along).normalized(), Vector(out).normalized()
    out = (out - along * out.dot(along)).normalized()
    side = along.cross(out)
    s = size
    loft(B, [c - out * .75 * s, c - out * .25 * s, c + out * .20 * s], [(.52 * s, .40 * s), (.60 * s, .46 * s), (.54 * s, .36 * s)], kind, bone, sides=14, power=4, up=tuple(side), res=2)
    for k in range(4):
        o = c + along * (.46 - .31 * k) * s
        w = (.165, .175, .17, .15)[k] * s
        path = [o + out * .12 * s + side * .34 * s, o + out * .52 * s + side * .34 * s, o + out * .80 * s + side * .05 * s, o + out * .62 * s - side * .30 * s, o + out * .22 * s - side * .34 * s]
        loft(B, path, [w, w * 1.05, w, w * .92, w * .7], kind, bone, sides=8, res=2, up=tuple(along), power=3)
        for q, f in ((.30, .40), (.66, .28)):   # deux lames d'acier par doigt
            p = o + out * q * s + side * f * s
            d = (out * (.9 if q < .5 else .55) - side * (.0 if q < .5 else .8)).normalized()
            loft(B, [p - d * .17 * s, p + d * .17 * s], [(w * 1.08, .05 * s)] * 2, plates, bone, sides=8, power=4, up=tuple(d.cross(along)), bevel=.004)
        dome(B, o + out * .56 * s + side * .47 * s, side + out * .5, .085 * s, plates, bone)
    loft(B, [c - along * .55 * s - out * .3 * s - side * .1 * s, c - along * .30 * s + out * .1 * s - side * .48 * s, c + along * .1 * s + out * .42 * s - side * .52 * s], [.18 * s, .18 * s, .12 * s], kind, bone, sides=8, res=3, up=tuple(along), power=3)
    # dos de la main : une plaque bombée
    loft(B, [c - out * .62 * s + side * .42 * s, c - out * .1 * s + side * .54 * s, c + out * .22 * s + side * .46 * s], [(.40 * s, .05 * s), (.52 * s, .06 * s), (.46 * s, .05 * s)], plates, bone, sides=10, power=5, up=tuple(side), res=2)


def drips(B, pts, r, kind, bone, seed=0, out=(1, 0, 0)):
    """Coulées figées : chaque point donne une goutte de longueur propre."""
    g = random.Random(seed)
    for p in pts:
        p, L, w = Vector(p), g.uniform(.5, 1.6) * r * 7, r * g.uniform(.7, 1.3)
        o = Vector(out)
        loft(B, [p + Vector((0, 0, w)), p + o * w * .4, p + Vector((g.uniform(-.2, .2) * w, g.uniform(-.4, .4) * w, -L * .55)) + o * w * .3, p + Vector((0, 0, -L * .9)) + o * w * .35, p + Vector((0, 0, -L)) + o * w * .2],
             [w * .6, w * 1.1, w * .62, w * .85, w * .25], kind, bone, sides=7, res=2)


# --- Tank -------------------------------------------------------------------------------------------------------------

def build_tank():
    B = Foe("tank", (1.0, .13, .05))
    rng = random.Random(4)
    # cuirasse : plastron à carène, dossière, trois lames de ventre
    body = [(1.415, .372, .285), (1.47, .420, .322), (1.60, .452, .335), (1.68, .405, .285), (1.745, .280, .190)]
    chest = bombe(FRONT, body, plis=(4,))
    plaque(B, chest, 32, 12, .034, "t_fer", "torso", rolls="hbgd", roll=.015, roll_kind="t_bronze", inner=(0, 0, 1.55), studs=[(u, .13) for u in (.07, .19, .31, .69, .81, .93)] + [(u, .80) for u in (.19, .81)])
    back = bombe(BACK, body)
    plaque(B, back, 20, 8, .034, "t_fer", "torso", rolls="hb", roll=.014, inner=(0, 0, 1.55), studs=[(u, .12) for u in (.1, .3, .7, .9)])
    # lame de sternum : une seconde épaisseur, soudée là où il prend les coups
    sternum = lambda u, v: Vector(chest(.375 + .25 * u, .16 + .62 * v - .20 * abs(2 * u - 1) * (1 - v))) + Vector((0, -.024, 0))  # noqa: E731
    plaque(B, sternum, 8, 8, .022, "t_acier", "torso", inner=(0, 0, 1.55), studs=[(.10, .82), (.90, .82), (.10, .30), (.90, .30)], stud=.013, stud_kind="t_noir")
    # tôle de renfort boulonnée à droite, d'un autre fer : une réparation
    patch = lambda u, v: Vector(chest(.135 + .20 * u + .02 * v, .30 + .36 * v)) + normal_of(chest, .135 + .20 * u, .30 + .36 * v, (0, 0, 1.55)) * .024  # noqa: E731
    plaque(B, patch, 6, 6, .018, "t_noir", "torso", inner=(0, 0, 1.5), studs=[(.1, .12), (.9, .12), (.1, .88), (.9, .88), (.5, .1), (.5, .9)], stud=.013)
    for k, (z, rx, ry) in enumerate(((1.250, .285, .215), (1.310, .295, .225), (1.372, .318, .245))):
        plaque(B, bombe(FRONT, [(z - .040, rx * 1.05, ry * 1.05), (z + .040, rx * .96, ry * .96)], plis=(4,)), 32, 2, .018, "t_noir" if k % 2 else "t_fer", "torso" if k else "hips", rolls="b", roll=.008)
    loft(B, [(0, 0, 1.18), (0, 0, 1.45)], [(.262, .20), (.29, .22)], "t_maille", "torso", sides=18)
    # gorgerin : un collier de fonte sous le casque
    plaque(B, around(-180, 180, [(1.695, .315, .215), (1.745, .235, .185), (1.785, .222, .180)], c=(0, .0)), 30, 4, .024, "t_noir", "torso", rolls="h", roll=.013, roll_kind="t_bronze")
    # cheminée dorsale : le four qu'il gardait lui chauffe encore le dos
    rbox(B, (.36, .20, .46), (0, .385, 1.575), "t_fer", "torso", rot=(6, 0, 0), power=7, taper=.86, sides=20)
    rbox(B, (.25, .05, .30), (0, .485, 1.555), "suie", "torso", rot=(6, 0, 0), power=8, sides=16)
    box(B, (.20, .02, .235), (0, .500, 1.555), "glow", "torso", rot=(6, 0, 0), bevel=0)
    for k in range(5):
        box(B, (.245, .055, .021), (0, .517 - .004 * k, 1.455 + .049 * k), "t_noir", "torso", rot=(-32, 0, rng.uniform(-1.5, 1.5)), bevel=.004)
    for e in (-1, 1):
        rbox(B, (.045, .06, .34), (.14 * e, .505, 1.555), "t_bronze", "torso", rot=(6, 0, 0), power=6, sides=10)
        for z in (1.43, 1.555, 1.68):
            dome(B, (.14 * e, .540 - .1 * (z - 1.555), z), (0, 1, 0), .013, "t_acier", "torso")
        forge.pipe(B, [(.17 * e, .36, 1.42), (.25 * e, .42, 1.36), (.30 * e, .34, 1.27), (.27 * e, .20, 1.20)], .026, "cuir", "torso", sides=8, flange="t_bronze", res=4)
    rbox(B, (.30, .15, .05), (0, .36, 1.82), "t_noir", "torso", rot=(6, 0, 0), power=6)
    # ceinture : cuir sanglé, plaques de bronze, boucle de porte
    B_ = lambda a, z, r=0.0: (math.cos(math.radians(a)) * (.335 + r), math.sin(math.radians(a)) * (.262 + r), z)  # noqa: E731
    loft(B, [B_(a, 1.175) for a in range(-90, 271, 15)], [(.050, .017)] * 25, "cuir", "hips", sides=8, power=6, up=(0, -1, 0))
    for a in range(-150, 180, 30):
        if abs(a + 90) > 20:
            p = Vector(B_(a, 1.175, .016))
            box(B, (.026, .085, .078), tuple(p), "t_bronze", "hips", rot=(0, 0, a), bevel=.007)
            dome(B, Vector(B_(a, 1.175, .03)), (math.cos(math.radians(a)), math.sin(math.radians(a)), 0), .017, "t_acier", "hips")
    rbox(B, (.20, .055, .135), (0, -.292, 1.175), "t_bronze", "hips", power=7, sides=18)
    rbox(B, (.125, .03, .075), (0, -.322, 1.175), "t_noir", "hips", power=6, sides=14)
    between(B, (-.045, -.335, 1.175), (.06, -.342, 1.18), .012, "t_acier", "hips")
    loft(B, [(0, 0, 1.19), (0, .0, 1.06), (0, .01, .90)], [(.29, .22), (.30, .225), (.20, .17)], "t_maille", "hips", sides=20, res=2)
    # un gond de rechange pend à sa hanche droite, au bout d'une chaîne
    chain(B, [(-.28, -.215, 1.13), (-.315, -.262, .985)], "t_acier", "hips", link=.040, wire=.0085, sides=(8, 4))
    cyl(B, .024, .16, (-.32, -.268, .90), "t_bronze", "hips", rot=(6, 10, 0), sides=12, bevel=.004)
    cyl(B, .036, .035, (-.312, -.262, .975), "t_bronze", "hips", rot=(6, 10, 0), sides=12, bevel=.005)
    # casque : heaume à arête, ventaille en étrave, un seul trait rouge
    H = Vector((0, -.145, 1.848))
    plaque(B, lambda u, v: _dome(H, (.178, .205, .180), -180 + 360 * u, -2 + 90 * v, .10), 30, 9, .016, "t_fer", "head", inner=tuple(H))
    loft(B, [H + Vector((0, math.sin(a) * -.212, math.cos(a) * .188)) for a in (math.radians(d) for d in range(-75, 82, 12))], [(.012, .020)] * 14, "t_bronze", "head", sides=6, up=(1, 0, 0))
    visor = lambda u, v: _visor(H, u, v)  # noqa: E731
    plaque(B, visor, 22, 9, .017, "t_fer", "head", rolls="h", roll=.0085, roll_kind="t_bronze", inner=tuple(H))
    brow = lambda u, v: H + Vector((math.sin(math.radians(-88 + 176 * u)) * (.186 + .012 * v), -math.cos(math.radians(-88 + 176 * u)) * (.222 + .03 * (1 - v) + .035 * (1 - abs(2 * u - 1)) * (1 - v)), .040 + .052 * v - .034 * (1 - abs(2 * u - 1)) * (1 - v)))  # noqa: E731
    plaque(B, brow, 22, 3, .018, "t_acier", "head", rolls="b", roll=.009, inner=tuple(H), studs=[(u, .75) for u in (.08, .2, .8, .92)], stud=.010)
    loft(B, [H + Vector((math.sin(a) * .160, -math.cos(a) * .190, .008 - .03 * math.cos(a))) for a in (math.radians(d) for d in range(-62, 63, 12))], [(.011, .020)] * 11, "glow", "head", sides=4, up=(0, 0, 1))
    loft(B, [H + Vector((0, 0, -.12)), H + Vector((0, 0, .08))], [(.145, .165), (.150, .175)], "suie", "head", sides=16)
    for s in (-1, 1):
        cyl(B, .034, .03, tuple(H + Vector((.186 * s, -.03, .028))), "t_bronze", "head", rot=(0, 90, 0), sides=14, bevel=.005)
        for k in range(4):   # ouïes d'un seul côté de l'étrave, percées à la main
            p = Vector(visor(.5 + s * (.13 + .055 * (k % 2)), .30 + .13 * k))
            sphere(B, .0115, tuple(p + Vector((.006 * s, -.010, 0))), "suie", "head", u=7, v=5, scale=(1, .5, 1.5))

    # épaulières : la droite large et basse, comme un capot ; la gauche courte, pour laisser passer la porte
    hood = [(-1.0, -.42), (-1.0, .16), (-.66, .74), (-.20, 1.0), (.20, 1.0), (.66, .74), (1.0, .16), (1.0, -.42)]

    def pauldron(s, x0, x1, ry, rz, z, drop, lames, bone):
        L = x1 - x0
        for k in range(lames):
            a, b = k / lames, min(1.0, (k + 1.30) / lames)
            lift = .020 * (lames - 1 - k)

            def fn(u, v, a=a, b=b, lift=lift):
                t = a + (b - a) * v
                y, h = galbe(hood, u)
                wide = .74 + .24 * math.sin(math.pi * min(1.0, .06 + .80 * t))   # la tôle s'ouvre puis se referme : un galbe, pas un tuyau
                gonfle = lift + .016 * math.sin(math.pi * v)
                return (s * (x0 + L * t - .05 * max(0.0, h - .6)), .01 + y * (ry * wide + gonfle), z - drop * t * t + h * (rz * (.86 + .14 * wide) + gonfle))
            plaque(B, fn, 28, 4, .026, "t_fer" if k != 1 else "t_noir", bone, rolls="hgd" if k == lames - 1 else "h", roll=.014, roll_kind="t_bronze" if k == lames - 1 else None, inner=(s * (x0 + x1) / 2, 0, z - .1),
                   studs=[(u, .62) for u in (.07, .215, .40, .60, .785, .93)], stud=.016)
        # joue du bout : un pan incliné, fendu d'une nervure d'acier
        zc = z - drop

        def cheek(u, v):
            y, h = galbe(hood, u)
            k = .20 + .80 * v
            return (s * (x1 + .085 * math.sqrt(max(0.0, 1 - k ** 2.2))), .01 + y * ry * .90 * k, zc + (h - .1) * rz * .97 * k + .1 * rz)
        plaque(B, cheek, 28, 5, .022, "t_fer", bone, inner=(0, 0, z))
        core = lambda u, v: cheek(u, .0) if v > .5 else (cheek(u, 0)[0] + s * .004, .01, zc + .20 * rz)  # noqa: E731
        shell(B, core, 28, 2, .012, "t_noir", bone)
        box(B, (.045, .062, rz * 1.02), (s * (x1 + .080), .01, zc + .33 * rz), "t_acier", bone, bevel=.010)
        for q in (-.02, .68):
            dome(B, (s * (x1 + .102), .01, zc + q * rz), (s, 0, 0), .016, "t_noir", bone)
    pauldron(-1, .270, .800, .315, .300, 1.715, .085, 3, "arm_R")
    pauldron(1, .270, .580, .255, .240, 1.720, .030, 2, "arm_L")

    # bras droit : maille, bielle rouge, coude à éventail, canon d'avant-bras et poing nu d'émail
    S_, C_, P_ = Vector((-.50, .02, 1.66)), Vector((-.585, .03, 1.29)), Vector((-.665, -.36, 1.045))
    loft(B, [S_, S_.lerp(C_, .5), C_], [.155, .145, .120], "t_maille", "arm_R", sides=16, res=3)
    cyl(B, .058, .20, tuple(S_.lerp(C_, .60) + Vector((-.125, -.03, 0))), "t_rouge", "arm_R", rot=(0, 13, 0), sides=18, bevel=.006)
    for q in (.36, .84):
        cyl(B, .066, .035, tuple(S_.lerp(C_, q) + Vector((-.125, -.03, 0))), "t_bronze", "arm_R", rot=(0, 13, 0), sides=18, bevel=.006)
    between(B, S_.lerp(C_, .9) + Vector((-.125, -.03, 0)), C_ + Vector((-.125, -.03, -.06)), .024, "t_acier", "arm_R", sides=10)
    strap(B, round_about(S_.lerp(C_, .62), .128, .130, 16, rot=(0, 12, 0)), .040, "arm_R", kind="cuir", buckle=5, up=(0, 0, 1), res=1)
    sphere(B, .098, tuple(C_), "t_noir", "forearm_R", u=18, v=12)
    plaque(B, lambda u, v: _dome(C_ + Vector((-.01, .035, 0)), (.135, .150, .140), 20 + 220 * u, -52 + 118 * v, .0), 18, 8, .017, "t_acier", "forearm_R", rolls="gd", roll=.008, inner=tuple(C_), studs=[(.5, .5)], stud=.030, stud_kind="t_bronze")
    ax = (P_ - C_).normalized()
    canon = [C_.lerp(P_, t) for t in (.12, .28, .55, .80, .92)]
    loft(B, canon, [(.105, .105), (.158, .150), (.172, .160), (.146, .138), (.160, .152)], "t_fer", "forearm_R", sides=24, power=4.5, res=2, up=(-1, 0, 0))
    for t, r in ((.22, .158), (.90, .164)):
        q = C_.lerp(P_, t)
        loft(B, [q - ax * .016, q + ax * .016], [r, r], "t_bronze", "forearm_R", sides=24, bevel=.005, up=(-1, 0, 0), power=4.5)
    for e in (-1, 1):   # deux tubes de pression rouges, bridés sur le canon
        o = Vector((-.115, 0, .072 * e)) if e else Vector()
        o = ax.cross(Vector((0, 0, 1))).normalized() * -.150 + Vector((0, 0, .055 * e))
        between(B, C_.lerp(P_, .32) + o, C_.lerp(P_, .78) + o, .036, "t_rouge", "forearm_R", sides=14, bevel=.006)
        for t in (.31, .55, .79):
            q = C_.lerp(P_, t) + o
            loft(B, [q - ax * .013, q + ax * .013], [.043, .043], "t_bronze", "forearm_R", sides=14, up=(-1, 0, 0), bevel=.004)
    fist(B, "forearm_R", P_ + ax * .085, (.10, .55, .83), ax, .195)

    # bras gauche : il tient la porte par sa poignée de tirage
    S2, C2, P2 = Vector((.440, .02, 1.66)), Vector((.505, .13, 1.33)), Vector((.560, -.09, 1.105))
    loft(B, [S2, S2.lerp(C2, .5), C2], [.135, .128, .108], "t_maille", "arm_L", sides=14, res=3)
    strap(B, round_about(S2.lerp(C2, .55), .116, .118, 14, rot=(-10, -8, 0)), .036, "arm_L", kind="cuir", buckle=9, up=(0, 0, 1), res=1)
    plaque(B, lambda u, v: _dome(C2 + Vector((0, .03, 0)), (.120, .130, .125), -20 + 220 * u, -50 + 110 * v, 0), 16, 7, .016, "t_acier", "arm_L", rolls="gd", roll=.007, inner=tuple(C2), studs=[(.5, .5)], stud=.026, stud_kind="t_bronze")
    a2 = (P2 - C2).normalized()
    loft(B, [C2.lerp(P2, t) for t in (.05, .30, .65, .92)], [.092, .130, .126, .108], "t_fer", "arm_L", sides=18, res=3, up=(1, 0, 0))
    cyl(B, .040, .15, tuple(C2.lerp(P2, .5) + Vector((-.105, -.02, .02))), "t_rouge", "arm_L", rot=(48, 0, 0), sides=14, bevel=.005)
    for t in (.26, .88):
        q = C2.lerp(P2, t)
        loft(B, [q - a2 * .013, q + a2 * .013], [.132 if t < .5 else .118] * 2, "t_bronze", "arm_L", sides=18, up=(1, 0, 0), bevel=.004)
    fist(B, "arm_L", P2 + a2 * .055, (0, .25, .95), a2, .150)

    def leg(s):
        th, sn = ("thigh_L", "shin_L") if s > 0 else ("thigh_R", "shin_R")
        hip, knee, ank = Vector((.205 * s, .01, .985)), Vector((.268 * s, -.03, .615)), Vector((.300 * s, .02, .165))
        loft(B, [hip, hip.lerp(knee, .45), knee], [.150, .150, .138], "t_maille", th, sides=16, res=3)
        # genou plein : la boule de maille ferme la cuisse et la genouillère, quel que soit le pli
        sphere(B, 1.0, tuple(knee + Vector((0, 0, .02))), "t_maille", th, u=16, v=10, scale=(.136, .138, .140))
        sphere(B, 1.0, tuple(knee + Vector((0, -.015, .010))), "t_noir", sn, u=20, v=12, scale=(.147, .156, .146))
        cuisse = around(-172, -8, [(.66, .128, .128, -.02), (.78, .155, .152), (.94, .160, .155)], c=(.24 * s, 0), keel=.08, power=2.2)
        plaque(B, cuisse, 16, 6, .020, "t_fer", th, rolls="b", roll=.010, inner=(.24 * s, 0, .8), studs=[(.1, .3), (.9, .3)])
        # tassettes : une grande devant, une derrière, pendues par des lanières
        for a0, a1, z0, z1, k in ((-104, -12, .78, 1.155, 0), (18, 96, .84, 1.145, 1)):
            way = -1 if k == 0 else 1
            prof = [(-.98, .02), (-.80, .74), (-.12, 1.0), (.62, .86), (1.0, .30), (1.02, -.04)]
            prof = [(x * s, y * way) for x, y in prof][::int(s)]
            low = .055 if k == 0 else .03
            base = facet(prof, [(z0, .196, .300), (z0 + .09, .190, .285), (z1, .135, .212)], c=(.200 * s, 0))
            tas = lambda u, v, base=base, low=low: Vector(base(u, v)) - Vector((0, 0, low * (1 - v) * (1 - abs(2 * u - 1))))  # noqa: E731
            plaque(B, tas, 20, 7, .024, "t_fer" if k == 0 else "t_noir", th, rolls="bgd", roll=.012, roll_kind="t_bronze" if k == 0 else None, inner=(.2 * s, 0, 1), studs=[(.1, .12), (.9, .12), (.3, .12), (.7, .12)], stud=.014)
            mid = Vector(tas(.5, .5)) + normal_of(tas, .5, .5, (.19 * s, 0, 1)) * .018
            strap(B, [Vector(tas(.5, 1.0)) + Vector((0, 0, .055)), Vector(tas(.5, .92)) + normal_of(tas, .5, .92, (.19 * s, 0, 1)) * .018, mid + Vector((0, 0, .03))], .042, th, kind="cuir", buckle=1, up=tuple(normal_of(tas, .5, .5, (.19 * s, 0, 1))), res=3)
        # genou : coque d'acier et pointe de bronze
        plaque(B, lambda u, v: _dome(knee + Vector((0, -.015, .01)), (.150, .160, .150), -190 + 200 * u, -48 + 88 * v, .04), 18, 8, .021, "t_acier", sn, rolls="bh", roll=.010, inner=tuple(knee), studs=[(.10, .5), (.90, .5)], stud=.020, stud_kind="t_bronze")
        loft(B, [knee + Vector((0, -.150, -.085)), knee + Vector((0, -.195, .0)), knee + Vector((0, -.166, .080))], [(.030, .016), (.052, .034), (.024, .014)], "t_bronze", sn, sides=8, power=1.5, res=3)
        # grève en cloche : deux coques, charnière dehors, lanières au mollet
        c = (.290 * s, .0)
        rows = [(.150, .196, .205, .0), (.235, .158, .168), (.36, .164, .172), (.49, .190, .192), (.585, .160, .160)]
        front = facet(SHIN, rows, c=c)
        plaque(B, front, 24, 10, .024, "t_fer", sn, rolls="bh", roll=.012, roll_kind="t_bronze", inner=(c[0], 0, .35), studs=[(.05, v) for v in (.2, .5, .8)] + [(.95, v) for v in (.2, .5, .8)])
        plaque(B, facet(BACK, [(z, rx * .97, ry * .95) for z, rx, ry, *_ in rows], c=c), 20, 6, .018, "t_noir", sn, inner=(c[0], 0, .35))
        for z, r in ((.28, .166), (.45, .182)):
            strap(B, round_about((c[0], .002, z), r, r * 1.04, 18, rot=(0, 0, 0), a0=8, a1=172), .036, sn, kind="cuir", buckle=5, up=(0, 0, 1), res=1)
        # soleret : cinq lames qui se chevauchent, pointe d'acier usée
        for k, (y, z, w, h) in enumerate(((-.005, .145, .150, .105), (-.085, .118, .158, .092), (-.160, .095, .155, .076), (-.225, .074, .140, .060))):
            sph_plate(B, (.306 * s, y, .022), (w * 1.12, .118, (z + .028) * 1.12), (-180, 0), (0, 84), .015, "t_fer" if k % 2 == 0 else "t_noir", sn, nu=14, nv=6, bevel=.003)
        loft(B, [(.302 * s, -.225, .050), (.304 * s, -.275, .044), (.306 * s, -.305, .026)], [(.140, .052), (.104, .040), (.014, .014)], "t_acier", sn, sides=12, power=2.6, res=3, up=(0, 0, 1))
        loft(B, [(.302 * s, .165, .075), (.302 * s, .06, .10)], [(.112, .072), (.140, .098)], "t_noir", sn, sides=14, power=3.2, up=(0, 0, 1), bevel=.01)
        loft(B, [(.302 * s, .185, .016), (.302 * s, .0, .016), (.303 * s, -.19, .016), (.305 * s, -.285, .014)], [(.125, .018), (.176, .018), (.166, .018), (.056, .012)], "cuir", sn, sides=14, power=3.5, res=2, up=(0, 0, 1))
    mirror(leg)

    # pagne : deux épaisseurs de laine rouge, ourlet brûlé, un rapiéçage cousu
    def pan(wide, long, y, z0, waves, phase, sign, narrow=.12):
        def fn(u, v):
            x = (u - .5) * wide * (1 - narrow * v)
            fold = math.sin(u * math.pi * waves + phase) * (.007 + .030 * v)
            return (x + .012 * math.sin(3 * v + phase), y + sign * (.030 * v + .045 * v * v) + fold - sign * .035 * (2 * u - 1) ** 2, z0 - long * v)
        return fn
    front = pan(.315, .67, -.318, 1.165, 5, .4, -1)
    cloth(B, front, "rag", "t_drap", nu=26, nv=16, tear=.20, seed=6, thick=.012)
    cloth(B, pan(.250, .56, -.286, 1.165, 4, 1.9, -1), "rag", "cuir", nu=16, nv=9, tear=.14, seed=2)
    for u0, v0, du, dv in ((.60, .42, .24, .13),):
        q = lambda u, v: Vector(front(u0 + du * u, v0 + dv * v)) + Vector((0, -.012, 0))  # noqa: E731
        shell(B, q, 6, 4, .007, "cuir", "rag")
        for k in range(6):
            for v in (0, 1):
                p = Vector(q((k + .5) / 6, v))
                between(B, p + Vector((-.006, -.006, -.014)), p + Vector((.006, -.006, .014)), .0032, "t_email", "rag", sides=4, bevel=0)
    cloth(B, pan(.330, .78, .300, 1.165, 5, 2.2, 1), "hips", "t_drap", nu=24, nv=14, tear=.22, seed=15, thick=.012)

    # LA PORTE DU FOUR. u : de l'avant vers l'arrière ; v : du bas vers le haut
    def door(u, v, out=0.0):
        front_edge = -.455 + .125 * v + .035 * math.sin(math.pi * v) + .13 * max(0, (v - .70) / .30) ** 2 + .05 * max(0, (.15 - v) / .15) ** 2
        rear = .600 - .045 * v
        y = front_edge + (rear - front_edge) * u
        top = 2.105 - .150 * u - .28 * max(0, u - .42) ** 1.2 - .15 * max(0, (.24 - u) / .24) ** 1.5
        low = .450 + .05 * max(0, u - .8) / .2 + .10 * max(0, (.22 - u) / .22) ** 1.5
        z = low + (top - low) * v
        bulge = .150 * (1 - (2 * u - 1) ** 2)
        return Vector((.655 + out + bulge + .095 * (1 - v) ** 1.5 - .04 * v, y, z))
    inner = (.0, 0, 1.2)
    shell(B, lambda u, v: door(u, v), 30, 34, .040, "t_email", "shield", bevel=.006)
    # cadre de fonte, boulonné ; un coin a sauté, l'émail y est à nu
    ring = [door(k / 16, 0, .004) for k in range(17)] + [door(1, k / 20, .004) for k in range(1, 21)] + [door(1 - k / 16, 1, .004) for k in range(1, 17)] + [door(0, 1 - k / 20, .004) for k in range(1, 21)]
    loft(B, ring, [(.028, .034)] * len(ring), "t_noir", "shield", sides=8, power=3.5, up=(1, 0, 0))
    # deux pentures forgées et leurs gonds arrachés, à l'arrière
    for v, e in ((.27, .0), (.70, .02)):
        us = [.06 + .97 * k / 14 for k in range(15)]
        loft(B, [door(min(u, 1.0), v + e * u, .036) + Vector((0, .05 * max(0, u - 1), 0)) for u in us], [(.018 + .034 * (u > .02), .012) if k else (.004, .008) for k, u in enumerate(us)], "t_bronze", "shield", sides=8, power=5, up=(1, 0, 0), res=1)
        for u in (.13, .27, .41, .55, .69, .83, .95):
            p = door(u, v + e * u, .050)
            dome(B, p, (1, .5 * (2 * u - 1), 0), .020, "t_acier", "shield")
        h = door(1.0, v + e, .010) + Vector((0, .040, 0))
        cyl(B, .040, .13, tuple(h), "t_noir", "shield", sides=14, bevel=.007)
        cyl(B, .020, .20, tuple(h + Vector((0, 0, .014))), "t_acier", "shield", rot=(3, 2, 0), sides=10, bevel=.004)
        for k in (-1, 1):   # morceau de maçonnerie resté pris dans le gond
            loft(B, [h + Vector((-.02, .02, .03 * k)), h + Vector((-.03, .085, .038 * k))], [(.030, .010), (.022, .006)], "t_noir", "shield", sides=8, power=4, up=(0, 0, 1))
    # barre de fermeture en travers, tordue
    loft(B, [door(.12, .52, .062), door(.30, .50, .075), door(.52, .50, .070), door(.70, .47, .064)], [(.024, .016), (.028, .018), (.028, .018), (.030, .018)], "t_fer", "shield", sides=8, power=5, up=(1, 0, 0), res=4)
    for u, v in ((.20, .515), (.60, .49)):
        rbox(B, (.060, .10, .11), tuple(door(u, v, .055)), "t_noir", "shield", rot=(0, 0, 90 * (0) + 25 * (1 - 2 * u)), power=6, sides=12)
        dome(B, door(u, v, .090), (1, 0, 0), .017, "t_bronze", "shield")
    # regard : la petite fenêtre par où il surveillait le feu
    w0, w1, v0, v1 = .30, .50, .795, .905
    frame = [door(w0, v0, .034), door(w1, v0, .034), door(w1, v1, .034), door(w0, v1, .034), door(w0, v0, .034)]
    for a, b in zip(frame, frame[1:]):
        between(B, a, b, .026, "t_bronze", "shield", sides=8, bevel=.004)
    shell(B, lambda u, v: door(w0 + (w1 - w0) * u, v0 + (v1 - v0) * v, .024), 4, 4, .006, "suie", "shield")
    for u in (.35, .40, .45):
        between(B, door(u, v0, .040), door(u, v1, .040), .0095, "t_acier", "shield", sides=6, bevel=0)
    # laitier : le bain où la porte a trempé, sa crête et ses gouttes
    crest = [(u, .115 + .26 * u + .022 * math.sin(9 * u + 1)) for u in [k / 22 for k in range(23)]]
    loft(B, [door(min(max(u, .02), .98), v, .024) for u, v in crest], [(.013 * rng.uniform(.6, 1.7), .013 * rng.uniform(.7, 1.3)) for _ in crest], "t_laitier", "shield", sides=7, res=2, up=(1, 0, 0))
    drips(B, [door(u, .115 + .26 * u, .024) for u in (.10, .19, .24, .37, .45, .58, .63, .76, .88)], .017, "t_laitier", "shield", seed=5)
    drips(B, [door(u, .0, .0) for u in (.14, .22, .47, .55, .81)], .014, "t_laitier", "shield", seed=9)
    # dos : briques réfractaires, deux manquent ; poignée de tirage gainée de cuir
    rows, cols = 11, 6
    for r in range(rows):
        for c_ in range(cols):
            if (r, c_) in ((8, 1), (3, 4), (0, 0)):
                continue
            u = (c_ + (.75 if r % 2 else .35)) / (cols + .15)
            v = (r + .55) / (rows + .1)
            if not .05 < u < .95:
                continue
            p = door(u, v, -.052 + rng.uniform(-.006, .006))
            yaw = math.degrees(math.atan2(door(u + .02, v).x - door(u - .02, v).x, door(u + .02, v).y - door(u - .02, v).y))
            box(B, (.045, .158 * (.62 if u > .88 or u < .12 else 1), .128), tuple(p), "t_brique", "shield", rot=(rng.uniform(-1.5, 1.5), 0, -yaw), bevel=.007)
    for v in (.34, .76):
        loft(B, [door(k / 10, v, -.085) for k in range(1, 10)], [(.022, .012)] * 9, "t_noir", "shield", sides=8, power=5, up=(1, 0, 0))
    g0, g1 = door(.34, .335, -.09), door(.34, .56, -.09)
    grip = Vector((.575, -.115, 1.09))
    forge.pipe(B, [g0, Vector((grip.x + .02, grip.y, .93)), grip, Vector((grip.x + .02, grip.y, 1.26)), g1], .022, "t_acier", "shield", sides=10, res=4)
    for z in range(6):
        torus(B, .027, .010, (grip.x, grip.y, 1.02 + .030 * z), "cuir", "shield", U=12, V=5)
    # chaîne de contrepoids rompue, au coin haut
    chain(B, [door(.90, .93, .05), door(.915, .80, .07), door(.90, .74, .075)], "t_acier", "shield", link=.042, wire=.009, sides=(8, 4))

    STORY["plan"] = (tuple(Vector((0, -.52, 1.0)).normalized()), .735, .045, "t_email")
    STORY["zones"] = [("poli", P_ + ax * .19, .13, .9), ("suie", (0, .50, 1.80), .26, .85), ("suie", (0, .56, 1.42), .16, .6), ("poli", door(.10, .60, 0), .15, .45), ("suie", (0, -.42, .46), .22, .95), ("suie", (0, .42, .42), .20, .9),
                      ("poli", (.302, -.31, .04), .11, .9), ("suie", door(.40, .85, -.05), .30, .7)]
    cut = lambda u0, v0, u1, v1, w: (door(u0, v0, .02), door(u1, v1, .02), w)  # noqa: E731
    STORY["coupes"] = [cut(.10, .93, .28, .74, .011), cut(.55, .84, .80, .60, .013), cut(.62, .86, .84, .66, .008), cut(.16, .64, .34, .42, .009), cut(.52, .62, .70, .56, .007), cut(.74, .50, .90, .36, .010),
                       (chest(.68, .74), chest(.86, .40), .009), ((-.34, -.16, 2.00), (-.62, -.20, 1.96), .009)]
    return B


def _dome(c, radii, az, el, lip):
    a, e = math.radians(az), math.radians(el)
    k = 1 + lip * max(0.0, 1 - (el + 2) / 20.0) ** 2 if lip else 1.0
    return Vector((c[0] + math.cos(a) * math.cos(e) * radii[0] * k, c[1] + math.sin(a) * math.cos(e) * radii[1] * k, c[2] + math.sin(e) * radii[2]))


def _visor(H, u, v):
    a = math.radians(-96 + 192 * u)
    nose = max(0.0, 1 - abs(2 * u - 1) * 1.7)
    z = -.150 + .135 * v - .026 * nose * v
    swell = math.sin(math.pi * min(1, .25 + .7 * v))
    return H + Vector((math.sin(a) * (.150 + .038 * swell), -math.cos(a) * (.165 + .050 * swell) - .085 * nose ** 1.4 * (.35 + .65 * swell), z))


# --- Tireur -----------------------------------------------------------------------------------------------------------

def build_tireur():
    B = Foe("tireur", (.50, 1.0, .07))
    rng = random.Random(8)

    # soufflet : onze plis de cuir ciré entre le cadre et la plaque arrière ; il s'affaisse d'un côté
    def skin(a, y):
        t = (y + .47) / 1.07
        w = .385 + .095 * math.sin(math.pi * min(1, .15 + t * .85)) - .02 * t
        low, high = .455, 1.300 + .165 * math.sin(math.pi * min(1.0, max(0, .10 + .72 * t))) - .05 * t
        c, s = math.cos(a), math.sin(a)
        e = 2 / 2.5
        mid = (low + high) / 2 - .06
        x = math.copysign(abs(c) ** e, c) * w * (1 - .30 * max(0.0, s) ** 2)
        z = mid + math.copysign(abs(s) ** e, s) * ((high - mid) if s > 0 else (mid - low))
        return Vector((x, y, z))

    def bellow(u, v, out=0.0):
        a, y = 2 * math.pi * u, -.45 + 1.02 * v
        k = v * 11
        pleat = abs((k % 1) * 2 - 1)   # 1 au fond du pli, 0 sur la crête
        p, m = skin(a, y), skin(a, y)
        m = Vector((0, y, .90))
        sag = .014 * math.sin(3 * a + 1.7 * math.floor(k)) + (.018 * max(0, -math.sin(a)) * math.sin(math.pi * v))
        return p + (p - m).normalized() * (.026 - .066 * pleat ** 1.4 + sag + out)
    shell(B, bellow, 44, 44, 0, "s_soufflet", "body")
    # le cuir rejoint le cadre devant et la porte derrière, froncé
    for v0, way, scale, dz in ((.0, -1, .62, -.03), (1.0, 1, .60, -.02)):
        rim = lambda u, v, v0=v0, way=way, scale=scale, dz=dz: (lambda p: Vector((p.x * (1 - (1 - scale) * v), p.y + way * .030 * math.sin(math.pi * v / 2), .88 + dz + (p.z - .88 - dz) * (1 - (1 - scale) * v))))(bellow(u, v0))  # noqa: E731
        shell(B, rim, 44, 3, 0, "s_soufflet", "body")
    # pièces de cuir cousues sur trois plis crevés
    for u0, v0 in ((.055, .30), (.40, .62), (.17, .78)):
        q = lambda u, v, u0=u0, v0=v0: bellow(u0 + .075 * u, v0 + .115 * v, .012)  # noqa: E731
        shell(B, q, 6, 8, .007, "cuir", "body")
        for k in range(5):
            for u in (0, 1):
                p = Vector(q(u, (k + .5) / 5))
                d = (Vector(q(.6, .5)) - Vector(q(.4, .5))).normalized() * .013
                between(B, p - d, p + d, .0032, "s_ivoire", "body", sides=4, bevel=0)
    # cerclages de cuivre dans les plis, colliers de serrage au-dessus
    for v, wide in ((.273, .034), (.727, .034)):
        ring = [bellow(k / 36, v, .040) for k in range(37)]
        loft(B, ring, [(wide, .010)] * 37, "s_cuivre", "body", sides=6, power=6, up=(0, 0, 1))
        for k in range(0, 36, 3):
            p = ring[k]
            dome(B, p + (p - Vector((0, p.y, .9))).normalized() * .008, p - Vector((0, p.y, .9)), .013, "t_acier", "body")
    # épine de cuivre du cadre au couvercle
    loft(B, [(0, -.475, 1.285), (0, -.30, 1.385), (0, -.10, 1.452), (0, .05, 1.470)], [(.050, .012)] * 4, "s_cuivre", "body", sides=8, power=6, up=(0, -.3, 1), res=3)
    for y, z in ((-.42, 1.325), (-.27, 1.408), (-.13, 1.454)):
        for s in (-1, 1):
            dome(B, (.032 * s, y, z), (0, -.4, 1), .011, "t_acier", "body")

    # cadre à huit pans : la culasse où tout est boulonné
    hexa = [(-.165, 1.300), (.165, 1.300), (.405, .800), (.395, .650), (.235, .470), (-.235, .470), (-.395, .650), (-.405, .800)]
    fr = lambda x, z, out=0.0: Vector((x, -.475 + .10 * (z - .9) - out, z))  # noqa: E731
    for k in range(8):
        a, b = hexa[k], hexa[(k + 1) % 8]
        loft(B, [fr(*a), fr(*b)], [(.050, .040)] * 2, "s_cuivre", "body", sides=8, power=6, up=(0, -1, 0), bevel=.008)
        rbox(B, (.095, .100, .095), tuple(fr(*a)), "s_cuivre", "body", rot=(0, 45 * (k % 2), 0), power=5, sides=12)
        dome(B, fr(*a, .050), (0, -1, 0), .024, "t_acier", "body")
        for t in (.33, .67):
            dome(B, fr(a[0] + (b[0] - a[0]) * t, a[1] + (b[1] - a[1]) * t, .040), (0, -1, 0), .012, "t_acier", "body")

    def front_plate(u, v):
        k = u * 8
        i = int(k) % 8
        f = k - int(k)
        x, z = hexa[i][0] + (hexa[(i + 1) % 8][0] - hexa[i][0]) * f, hexa[i][1] + (hexa[(i + 1) % 8][1] - hexa[i][1]) * f
        w = .30 + .70 * v
        return fr(x * w, .885 + (z - .885) * w, .055 * (1 - v))
    shell(B, front_plate, 32, 4, .018, "t_fer", "body")
    for k in range(8):   # nervures rayonnantes
        loft(B, [front_plate(k / 8, .08) + Vector((0, -.012, 0)), front_plate(k / 8, .92) + Vector((0, -.012, 0))], [(.013, .016), (.017, .012)], "s_cuivre", "body", sides=6, power=4, up=(0, -1, 0))

    # canon : manchon, joints, tulipe d'émail à dix pans, rongée par ce qu'elle crache
    C = lambda a, r, y: Vector((math.cos(a) * r, y, .898 + math.sin(a) * r))  # noqa: E731
    tube = lambda rows, sides, kind, bone, thick=0.0, turn=0.0, nv=None: shell(  # noqa: E731
        B, lambda u, v: C(2 * math.pi * u + turn, poly(rows, v)[1], poly(rows, v)[0]), sides, nv or len(rows) - 1, thick, kind, bone)
    tube([(-.50, .205), (-.535, .205), (-.545, .185), (-.60, .180), (-.61, .165)], 28, "s_cuivre", "body")
    for k in range(8):
        a = math.pi * (k + .5) / 4
        cyl(B, .017, .05, tuple(C(a, .188, -.545)), "t_acier", "body", rot=(90, 0, 0), sides=6, bevel=.004)
    tube([(-.60, .150), (-.61, .162), (-.665, .166), (-.675, .152)], 20, "s_ivoire", "body")
    tube([(-.672, .160), (-.678, .176), (-.700, .176), (-.706, .160)], 20, "s_cuivre", "body")
    box(B, (.07, .055, .05), (0, -.689, 1.085), "s_cuivre", "body", bevel=.01)
    cyl(B, .012, .09, (0, -.689, 1.088), "t_acier", "body", rot=(0, 90, 0), sides=8, bevel=.003)

    def tulip(u, v):
        a = 2 * math.pi * u
        k = u * 10
        flat = 1 - .035 * math.sin(math.pi * (k % 1))
        r = poly([(.150,), (.192,), (.212,), (.205,)], v)[0]
        return C(a, r * flat, -.700 - .185 * v)
    shell(B, tulip, 40, 6, .020, "s_ivoire", "body")
    for k in range(10):   # douves serties
        loft(B, [tulip(k / 10, v) + (tulip(k / 10, v) - Vector((0, tulip(k / 10, v).y, .898))).normalized() * .004 for v in (.02, .35, .7, 1)], [(.008, .009), (.012, .011), (.012, .011), (.008, .008)], "s_cuivre", "body", sides=6, up=(0, 0, 1))
    tube([(-.880, .186), (-.80, .165), (-.72, .105), (-.68, .055), (-.675, .012)], 30, "s_acide", "body")
    # lèvre mobile : son bord bas est mangé, dentelé
    bite = [rng.uniform(0, 1) for _ in range(40)]

    def lip(u, v):
        a = 2 * math.pi * u
        gone = max(0.0, -math.sin(a) - .05) * (.35 + .65 * bite[int(u * 39.99)])
        k = u * 10
        return C(a, (.206 + .022 * math.sin(math.pi * min(1, v * 1.1))) * (1 - .035 * math.sin(math.pi * (k % 1))), -.872 - (.102 - .058 * gone) * v)
    shell(B, lip, 40, 5, .026, "s_ivoire", "lip")
    tube([(-.900, .190), (-.885, .176)], 30, "s_acide", "lip")
    loft(B, [C(2 * math.pi * k / 30, .183, -.905 + .012 * max(0, -math.sin(2 * math.pi * k / 30))) for k in range(31)], [.0085] * 31, "glow", "lip", sides=5, up=(0, 1, 0))
    drips(B, [C(a, .222, -.925 + .02 * math.sin(9 * a)) for a in (-2.15, -1.85, -1.62, -1.40, -1.05)], .012, "s_croute", "lip", seed=3, out=(0, -.4, 0))
    drips(B, [C(a, .196, y) for a, y in ((-1.9, -.86), (-1.5, -.80), (-1.25, -.72), (-1.7, -.66))], .013, "s_croute", "body", seed=12, out=(0, 0, 0))
    # la goutte prête à partir, tenue par trois griffes
    sphere(B, .050, (0, -.800, .898), "glow", "body", u=14, v=10)
    for k in range(3):
        a = math.radians(90 + 120 * k)
        loft(B, [C(a, .120, -.735), C(a, .082, -.790), C(a, .048, -.838)], [.012, .010, .005], "s_cuivre", "body", sides=6, res=3, up=(0, -1, 0))

    # bielles : elles poussent la culasse quand il souffle
    for s in (-1, 1):
        a, b, c = Vector((.520 * s, -.420, .800)), Vector((.560 * s, .165, .590)), Vector((.548 * s, .020, .985))
        for p, q in ((a, b), (a, c)):
            between(B, p, q, .019, "t_acier", "body", sides=10)
            between(B, p.lerp(q, .34), p.lerp(q, .74), .030, "s_cuivre", "body", sides=12, bevel=.005)
        for p, r in ((a, .046), (b, .042), (c, .036)):
            cyl(B, r, .062, tuple(p), "s_cuivre", "body", rot=(0, 90, 0), sides=14, bevel=.008)
            dome(B, p + Vector((.032 * s, 0, 0)), (s, 0, 0), r * .5, "t_acier", "body")

    # bonbonnes : l'acide à gauche, l'eau à droite ; la gauche a fui sur ses sangles
    for s in (-1, 1):
        o = Vector((.480 * s, .400, 0))
        turned([(.700, .030), (.712, .078), (.745, .094), (1.000, .094), (1.012, .086)], 20, "s_ivoire" if s > 0 else "t_fer", "body", B, at=tuple(o))
        turned([(1.000, .101), (1.020, .101), (1.045, .090), (1.085, .058), (1.095, .030), (1.120, .026), (1.120, .001)], 20, "s_cuivre", "body", B, at=tuple(o))
        for z in (.790, .930):
            strap(B, round_about(tuple(o + Vector((0, 0, z))), .100, .100, 18), .032, "body", kind="cuir", buckle=(0 if s > 0 else 9), up=(0, 0, 1), res=1)
        rbox(B, (.10, .09, .22), (.405 * s, .400, .86), "t_fer", "body", power=5)
        top, bot = [o + Vector((0, 0, 1.115)), o + Vector((-.01 * s, .01, 1.20)), Vector((.36 * s, .36, 1.315)), Vector((.21 * s, .28, 1.435))], [o + Vector((0, 0, .705)), o + Vector((-.01 * s, -.02, .585)), Vector((.42 * s, .20, .505)), Vector((.30 * s, .10, .52))]
        for line in (top, bot):
            fine = forge._resample([(p.x, p.y, p.z, 0, 0) for p in line], 9)
            loft(B, [p[:3] for p in fine], [.0225 if k % 2 else .0165 for k in range(len(fine))], "cuir" if line is bot else "t_noir", "body", sides=8)
        cyl(B, .030, .03, tuple(line[-1]), "s_cuivre", "body", sides=12, bevel=.005)
    drips(B, [(.48 + .098 * math.cos(a), .40 + .098 * math.sin(a), .965) for a in (-.5, .2, .9)], .009, "s_croute", "body", seed=21, out=(.5, 0, 0))

    # couvercle et manomètre bloqué
    octo = [(math.cos(math.radians(22.5 + 45 * k)), math.sin(math.radians(22.5 + 45 * k))) for k in range(9)]
    for z0, z1, r, kind in ((1.405, 1.445, 1.0, "s_cuivre"), (1.440, 1.476, .80, "t_fer"), (1.470, 1.492, .42, "s_cuivre")):
        loft(B, [(0, .190, z0), (0, .190, z1)], [(.285 * r, .300 * r), (.270 * r, .285 * r)], kind, "body", sides=8, bevel=.007, up=(0, -1, 0))
    for x, y in octo[:8]:
        dome(B, (x * .250, .190 + y * .262, 1.444), (0, 0, 1), .017, "t_acier", "body")
    for s in (-1, 1):
        forge.spike(B, (.185 * s, .345, 1.440), (.185 * s, .345, 1.575), .022, "s_cuivre", "body", sides=10)
        torus(B, .019, .007, (.185 * s, .345, 1.485), "t_acier", "body", U=12, V=5)
    loft(B, [(0, .207, 1.480), (0, .207, 1.515), (0, .207, 1.545)], [(.060, .050), (.045, .040), (.062, .040)], "s_cuivre", "valve", sides=12, power=4)
    for s in (-1, 1):
        between(B, (.055 * s, .207, 1.535), (.066 * s, .207, 1.640), .0105, "t_acier", "valve", sides=8)
        cyl(B, .019, .022, (.071 * s, .207, 1.637), "s_cuivre", "valve", rot=(0, 90, 0), sides=10, bevel=.004)
    cyl(B, .061, .046, (0, .207, 1.637), "s_cuivre", "valve", rot=(82, 0, 0), sides=20, bevel=.006)
    cyl(B, .050, .010, (0, .182, 1.634), "s_ivoire", "valve", rot=(82, 0, 0), sides=18, bevel=0)
    torus(B, .054, .009, (0, .181, 1.634), "t_acier", "valve", rot=(82, 0, 0), U=20, V=6)
    between(B, (-.006, .174, 1.628), (.030, .172, 1.661), .0042, "s_croute", "valve", sides=4, bevel=0)

    # porte arrière en arche, ses lames et sa trappe
    def arch(u, w, h, y, z0):
        pts = [(-1, 0), (-1, .62), (-.86, .82), (-.50, .97), (0, 1), (.50, .97), (.86, .82), (1, .62), (1, 0)]
        x, z = poly(pts, u)
        return Vector((x * w, y, z0 + z * h))
    shell(B, lambda u, v: Vector((0, .600, .80)).lerp(arch(u, .285, .80, .585, .465), v), 32, 4, .035, "t_fer", "body")
    loft(B, [arch(k / 32, .262, .755, .628, .480) for k in range(33)] + [arch(0, .262, .755, .628, .480)], [(.034, .030)] * 34, "s_cuivre", "body", sides=8, power=5, up=(0, 1, 0))
    for k in range(9):
        dome(B, arch((k + .5) / 9, .262, .755, .660, .480), (0, 1, 0), .013, "t_acier", "body")
    rbox(B, (.36, .035, .37), (0, .612, .735), "suie", "body", power=8)
    for k in range(6):
        box(B, (.355, .060, .016), (0, .640, .575 + .062 * k), "t_fer" if k != 2 else "t_acier", "body", rot=(-38, 0, 0 if k != 4 else 3.5), bevel=.004)
    rbox(B, (.19, .035, .095), (0, .632, 1.055), "s_cuivre", "body", power=6)
    rbox(B, (.14, .02, .055), (0, .652, 1.055), "s_ivoire", "body", power=6)
    for z in (.60, .95):
        cyl(B, .022, .11, (-.300, .600, z), "s_cuivre", "body", sides=10, bevel=.004)
    loft(B, [(.235, .66, .74), (.235, .70, .77), (.235, .70, .87), (.235, .66, .90)], [.012] * 4, "t_acier", "body", sides=8, res=3)

    # châssis, et le robinet de vidange qui goutte
    loft(B, [(0, -.42, .455), (0, .0, .430), (0, .56, .455)], [(.27, .060), (.33, .075), (.29, .060)], "t_noir", "body", sides=14, power=5, up=(0, 0, 1), res=2)
    for y in (-.33, .0, .42):
        loft(B, [(-.355, y, .485), (.355, y, .485)], [(.040, .042)] * 2, "s_cuivre", "body", sides=10, power=5, up=(0, 0, 1), bevel=.007)
    cyl(B, .040, .07, (.06, -.16, .350), "s_cuivre", "body", sides=14, bevel=.006)
    cyl(B, .010, .11, (.06, -.16, .355), "t_acier", "body", rot=(0, 90, 25), sides=8, bevel=.003)

    # six pattes de fonte émaillée. L'os de chaque patte est au sol, sous la hanche
    for name, side, hy, ky, ay, fy, fx in (("leg_F", 1, -.330, -.520, -.700, -.800, .640), ("leg_M", 1, .000, -.010, -.015, -.020, .700), ("leg_B", 1, .420, .600, .755, .835, .640)):
        for s, tag in ((1, "L"), (-1, "R")):
            bone = name + tag
            hip, knee = Vector((.345 * s, hy, .490)), Vector(((fx - .125) * s, ky, .590))
            ank, foot = Vector(((fx - .010) * s, ay, .165)), Vector((fx * s, fy, .0))
            fwd = (Vector((knee.x, knee.y, 0)) - Vector((hip.x, hip.y, 0))).normalized()
            side_ = Vector((-fwd.y, fwd.x, 0))
            for e in (-1, 1):   # cuisse : deux flasques et un vérin entre elles
                loft(B, [hip + side_ * .036 * e, hip.lerp(knee, .5) + side_ * .042 * e + Vector((0, 0, .022)), knee + side_ * .042 * e], [(.046, .012), (.036, .012), (.046, .012)], "t_fer", bone, sides=8, power=5, up=tuple(side_), res=2, bevel=.003)
            between(B, hip + Vector((0, 0, -.045)), knee + Vector((0, 0, -.05)), .014, "t_acier", bone, sides=8)
            between(B, hip.lerp(knee, .25) + Vector((0, 0, -.045)), hip.lerp(knee, .65) + Vector((0, 0, -.05)), .024, "s_cuivre", bone, sides=10)
            for p, r, w in ((hip, .054, .115), (knee, .058, .125), (ank, .044, .105)):
                loft(B, [p - side_ * w / 2, p + side_ * w / 2], [r, r], "s_cuivre" if r > .05 else "t_noir", bone, sides=14, up=(0, 0, 1), bevel=.007)
                for e in (-1, 1):
                    dome(B, p + side_ * e * w / 2, side_ * e, r * .55, "t_acier", bone)
            d = (ank - knee).normalized()
            out = side_.cross(d).normalized()
            out = out if out.dot(fwd) > 0 else -out
            # tibia : coque d'émail à quatre pans, bords roulés
            loft(B, [knee + d * .015 + out * .018, knee + d * .10 + out * .026, knee.lerp(ank, .62) + out * .018, knee.lerp(ank, .90) + out * .006], [(.068, .048), (.090, .066), (.074, .056), (.052, .042)], "s_ivoire", bone, sides=8, power=4.5, up=tuple(out), res=2, bevel=.005)
            for t, w in ((.13, .095), (.80, .068)):
                p = knee.lerp(ank, t) + out * (.024 if t < .5 else .012)
                loft(B, [p - d * .012, p + d * .012], [(w, w * .76)] * 2, "s_cuivre", bone, sides=12, power=4.5, up=tuple(out), bevel=.003)
            between(B, knee.lerp(ank, .12) - out * .058, knee.lerp(ank, .92) - out * .046, .012, "t_acier", bone, sides=8)
            # pied : sabot à trois doigts, semelle de cuir cloutée
            loft(B, [ank + Vector((0, 0, .02)), ank.lerp(foot, .45) + Vector((0, 0, .02)), Vector((foot.x, foot.y, .050))], [(.040, .040), (.054, .054), (.088, .080)], "t_fer", bone, sides=10, power=3.5, up=tuple(fwd), bevel=.004)
            for a in (-48, 0, 48):
                q = Vector((fwd.x * math.cos(math.radians(a)) - fwd.y * math.sin(math.radians(a)), fwd.x * math.sin(math.radians(a)) + fwd.y * math.cos(math.radians(a)), 0))
                base = Vector((foot.x, foot.y, .034))
                loft(B, [base, base + q * .072 + Vector((0, 0, .002)), base + q * .138 + Vector((0, 0, -.018))], [(.044, .032), (.042, .030), (.026, .014)], "s_cuivre", bone, sides=8, power=3.5, up=(0, 0, 1), res=2)
            loft(B, [Vector((foot.x, foot.y, .0)), Vector((foot.x, foot.y, .020))], [(.094, .086), (.098, .090)], "cuir", bone, sides=14, up=tuple(fwd))
    STORY["zones"] = [("acide", (0, -.95, .70), .17, .95), ("acide", (.05, -.72, .73), .13, .8), ("acide", (0, -.50, .62), .16, .75), ("acide", (.50, .40, .90), .13, .8), ("acide", (.06, -.16, .33), .09, .9),
                      ("acide", (.64, -.80, .05), .12, .7), ("acide", (-.64, -.80, .06), .10, .6), ("suie", (0, .64, .92), .20, .55), ("poli", (.235, .70, .82), .08, 1), ("acide", (.10, -.15, .46), .14, .6)]
    return B


# --- Pétard -----------------------------------------------------------------------------------------------------------

def build_petard():
    B = Foe("petard", (1.0, .47, .08))
    STORY["echelle"] = 1.5
    rng = random.Random(3)
    rows = [(.243, .050), (.262, .118), (.300, .176), (.360, .222), (.440, .253), (.530, .262), (.610, .250), (.690, .214), (.770, .160), (.840, .115), (.900, .088)]

    def pot(a, z, out=0.0):
        """Marmite battue à la main : ronde de loin, cabossée de près."""
        r = rows[-1][1]
        for (z0, r0), (z1, r1) in zip(rows, rows[1:]):
            if z <= z1:
                f = max(0.0, (z - z0) / (z1 - z0))
                r = r0 + (r1 - r0) * f
                break
        dent = .006 * math.sin(3 * a + 9 * z) * math.sin(14 * z + a) - .016 * math.exp(-(((a + 2.35) / .28) ** 2 + ((z - .70) / .05) ** 2)) - .014 * math.exp(-(((a - .5) / .30) ** 2 + ((z - .36) / .05) ** 2))
        r += dent + out
        return Vector((math.cos(a) * r, math.sin(a) * r, z))
    shell(B, lambda u, v: pot(2 * math.pi * u, .243 + .312 * v), 48, 16, 0, "p_orange", "body")
    shell(B, lambda u, v: pot(2 * math.pi * u, .540 + .360 * v, .006), 48, 18, 0, "p_fer", "body")
    # soudures : la couture devant et derrière, à l'arc et à la va-vite
    weld(B, [pot(math.radians(-90 + 2.2 * math.sin(20 * z)), z, .009) for z in (.79, .82, .85, .88)], .0062, "body", seed=1)
    weld(B, [pot(math.radians(90 + 2 * math.sin(25 * z)), z, .009) for z in (.59, .64, .69, .74, .79, .84, .88)], .0066, "body", seed=2)
    weld(B, [pot(math.radians(90 + 1.4 * math.sin(30 * z)), z, .004) for z in (.29, .33, .37)], .0055, "body", seed=5)
    # ceinture : un feuillard de tonneau serré par quatre étriers
    belt = [pot(2 * math.pi * k / 40, .560, .014) for k in range(41)]
    loft(B, belt, [(.026, .008)] * 41, "p_cuivre", "body", sides=6, power=6, up=(0, 0, 1))
    for k in range(20):
        a = 2 * math.pi * (k + .5) / 20
        if min(abs(math.degrees(a) - q) for q in (0, 180, 360)) > 14:
            dome(B, pot(a, .560, .022), (math.cos(a), math.sin(a), 0), .0085, "t_acier", "body")
    for a in (-128, -52, 52, 128):
        q = math.radians(a)
        p, n = pot(q, .560, .026), Vector((math.cos(q), math.sin(q), 0))
        rbox(B, (.018, .040, .086), tuple(p), "t_fer", "body", rot=(0, 0, a), power=6, sides=12)
        cyl(B, .0085, .105, tuple(p + n * .012), "t_acier", "body", rot=(0, 0, 0), sides=8, bevel=.002)
        for e in (-1, 1):
            cyl(B, .0155, .014, tuple(p + n * .012 + Vector((0, 0, .046 * e))), "t_acier", "body", sides=6, bevel=.003)

    def on(a, z, out=0.0):
        """Repère posé sur la marmite : point, normale, droite, haut."""
        q = math.radians(a)
        p = pot(q, z, out)
        n = (pot(q, z + .02) - pot(q, z - .02)).normalized()
        side = Vector((-math.sin(q), math.cos(q), 0))
        nn = side.cross(n).normalized()
        return p, nn, side, n

    def disc(a, z, r, out, kind, thick=.012, sides=22, bone="body", dome_=0.0):
        p, n, sx, up = on(a, z, 0)
        loft(B, [p + n * out, p + n * (out + thick)] + ([p + n * (out + thick + dome_)] if dome_ else []), [r, r] + ([r * .45] if dome_ else []), kind, bone, sides=sides, up=tuple(up))

    def ring(a, z, r, out, wire, kind, n_=26, bone="body"):
        p, n, sx, up = on(a, z, 0)
        loft(B, [p + n * out + (sx * math.cos(2 * math.pi * k / n_) + up * math.sin(2 * math.pi * k / n_)) * r for k in range(n_ + 1)], [wire] * (n_ + 1), kind, bone, sides=7, up=tuple(n))
    # yeux : deux oculaires dépareillés ; une paupière de tôle tombe sur le droit
    for a, r in ((-114, .041), (-66, .047)):
        disc(a, .735, r + .010, -.030, "p_cuivre", thick=.044)
        ring(a, .735, r + .003, .016, .0085, "p_cuivre")
        disc(a, .735, r - .004, .008, "glow", thick=.004, dome_=.006)
        p, n, sx, up = on(a, .735, 0)
        for k in range(4):
            q = math.radians(45 + 90 * k)
            dome(B, p + n * .021 + (sx * math.cos(q) + up * math.sin(q)) * (r + .004), n, .0065, "t_acier", "body")
        disc(a, .735, .010, .016, "suie", thick=.004, sides=10)
    p, n, sx, up = on(-114, .735, 0)
    lid = lambda u, v: p + n * (.018 + .017 * math.sin(math.pi * u) * v + .004) + sx * (.052 * (2 * u - 1)) * (1 - .25 * v) + up * (.052 * math.sin(math.pi * (.12 + .76 * u)) * v + .008 - .012 * u)  # noqa: E731
    shell(B, lid, 12, 4, .007, "p_fer", "body")
    p, n, sx, up = on(-66, .735, 0)
    between(B, p + n * .020 - sx * .040 + up * .012, p + n * .022 + sx * .038 - up * .016, .0030, "suie", "body", sides=4, bevel=0)
    # bouche : un regard de chaudière en demi-lune, cinq barreaux, un tordu
    def mouth(u, k=1.0):
        t = math.pi * u
        return on(-90 - 23 * k * math.cos(t), .606 + .074 * k * math.sin(t), 0)
    pts = [mouth(k / 16) for k in range(17)]
    loft(B, [p + n * .012 for p, n, *_ in pts] + [on(-90 + 23 - 46 * k / 8, .606, 0)[0] + on(-90 + 23 - 46 * k / 8, .606)[1] * .012 for k in range(1, 9)], [(.0115, .016)] * 25, "p_cuivre", "body", sides=8, power=3, up=(0, -1, 0))
    shell(B, lambda u, v: on(-90, .620, -.012)[0].lerp(mouth(u)[0] + mouth(u)[1] * .009, v), 16, 3, .004, "suie", "body")
    shell(B, lambda u, v: on(-90, .614, 0)[0].lerp(mouth(u, .55)[0], v) + Vector((0, -.0155, -.002)), 12, 2, .001, "glow", "body")
    for k, a in enumerate((-105, -97.5, -90, -82.5, -75)):
        h = .074 * math.sqrt(max(0, 1 - ((a + 90) / 23) ** 2))
        lo, hi = on(a, .604, .022)[0], on(a + (4 if k == 3 else 0), .606 + h, .020)[0]
        loft(B, [lo, lo.lerp(hi, .5) + Vector((.006 if k == 3 else 0, -.008, 0)), hi], [.0068, .0062, .0068], "t_acier", "body", sides=6, res=2)
    # hublot du foyer
    disc(-90, .415, .094, -.034, "p_cuivre", thick=.052, sides=30)
    ring(-90, .415, .083, .022, .0135, "p_cuivre", 30)
    disc(-90, .415, .071, .014, "glow", thick=.005, dome_=.006, sides=26)
    p, n, sx, up = on(-90, .415, 0)
    for d in (sx, up):
        loft(B, [p + n * .020 - d * .078, p + n * .044, p + n * .020 + d * .078], [.0082, .0088, .0082], "p_cuivre", "body", sides=8, res=3)
    dome(B, p + n * .050, n, .015, "t_acier", "body")
    for k in range(10):
        q = 2 * math.pi * (k + .5) / 10
        dome(B, p + n * .032 + (sx * math.cos(q) + up * math.sin(q)) * .083, n, .0088, "t_acier", "body")
    cyl(B, .014, .055, tuple(p + n * .012 + sx * .103), "p_cuivre", "body", sides=10, bevel=.003)
    # dos : évent à deux fentes et rustine rivée
    for z, w, h, kind in ((.690, 24, .046, "p_cuivre"), (.395, 22, .056, "t_fer")):
        plate = lambda u, v, z=z, w=w, h=h: on(90 - w + 2 * w * u, z - h + 2 * h * v, .013)[0]  # noqa: E731
        shell(B, plate, 10, 6, .012, kind, "body", bevel=.003)
        for u, v in ((.1, .12), (.9, .12), (.1, .88), (.9, .88)) + (((.5, .1), (.5, .9)) if z < .5 else ()):
            dome(B, Vector(plate(u, v)) + on(90 - w + 2 * w * u, z)[1] * .006, on(90 - w + 2 * w * u, z)[1], .0095, "t_acier", "body")
    for a in (83.5, 96.5):
        p, n, sx, up = on(a, .690, .0205)
        loft(B, [p - up * .026, p + up * .026], [(.0095, .004)] * 2, "suie", "body", sides=10, up=tuple(n))
        loft(B, [p - up * .015 + n * .002, p + up * .010 + n * .002], [(.0042, .004)] * 2, "glow", "body", sides=6, up=tuple(n))
    # anses coupées, sur les flancs hauts
    for a in (-22, 202):
        p, n, sx, up = on(a, .705, .010)
        rbox(B, (.075, .014, .040), tuple(p), "p_cuivre", "body", rot=(math.degrees(math.asin(max(-1, min(1, n.z)))) * 1, 0, a + 90), power=6, sides=14)
        for e in (-1, 1):
            dome(B, p + sx * .027 * e + n * .008, n, .0085, "t_acier", "body")
    # goulot : collier de cuivre à vis, resserré deux fois
    turned([(.872, .104), (.880, .112), (.915, .108), (.922, .096)], 26, "p_cuivre", "body", B)
    turned([(.905, .090), (.925, .080), (.930, .058), (.955, .054), (.958, .040), (.940, .036)], 22, "t_acier", "body", B)
    for k in range(8):
        a = 2 * math.pi * (k + .5) / 8
        dome(B, (math.cos(a) * .111, math.sin(a) * .111, .897), (math.cos(a), math.sin(a), 0), .0095, "t_acier", "body")
    rbox(B, (.030, .046, .040), (.112, -.045, .897), "t_fer", "body", rot=(0, 0, -22), power=6, sides=10)
    cyl(B, .0075, .085, (.124, -.050, .897), "t_acier", "body", rot=(90, 0, -22), sides=8, bevel=.002)
    # mèche : trois torons de chanvre ; le bout a déjà brûlé une fois
    spine = forge._resample([(0, .022, .925, 0, 0), (.004, .020, .975, 0, 0), (-.006, .014, 1.030, 0, 0), (-.042, .008, 1.066, 0, 0), (-.090, .004, 1.072, 0, 0)], 9)
    for k in range(3):
        line = []
        for i, q in enumerate(spine):
            t = (Vector(spine[min(i + 1, len(spine) - 1)][:3]) - Vector(spine[max(i - 1, 0)][:3])).normalized()
            e1 = Vector((0, 1, 0))
            e2 = t.cross(e1).normalized()
            a = 2 * math.pi * (k / 3 + i / 9.0)
            line.append(Vector(q[:3]) + (e1 * math.cos(a) + e2 * math.sin(a)) * .0125)
        cut = len(line) - 7
        loft(B, line[:cut + 1], [.0135] * (cut + 1), "p_meche", "fuse", sides=7)
        loft(B, line[cut:], [.0132 - .0011 * j for j in range(len(line) - cut)], "suie", "fuse", sides=7)
        tip = line[-1]
        loft(B, [tip, tip + Vector((-.016, .006 * (k - 1), .010 - .008 * k))], [.0055, .0015], "p_meche", "fuse", sides=4)
    sphere(B, .0125, tuple(Vector(spine[-1][:3]) + Vector((-.002, 0, 0))), "glow", "fuse", u=8, v=6)
    for z in (.965, .978):
        torus(B, .0245, .0045, (.003, .020, z), "p_cuivre", "fuse", U=12, V=5)

    # bras : tuyau, rotule, pince à trois griffes
    for s, bone in ((1, "arm_L"), (-1, "arm_R")):
        o = Vector((.262 * s, 0, .534))
        ringpts = [o + Vector((0, math.cos(2 * math.pi * k / 24) * .066, math.sin(2 * math.pi * k / 24) * .066)) for k in range(25)]
        loft(B, ringpts, [(.017, .013)] * 25, "p_cuivre", "body", sides=8, power=4, up=(s, 0, 0))
        loft(B, [o + Vector((-.045 * s, 0, 0)), o + Vector((.010 * s, 0, 0))], [.060, .058], "t_noir", "body", sides=20, up=(0, 0, 1))
        for k in range(8):
            q = 2 * math.pi * (k + .5) / 8
            dome(B, o + Vector((.013 * s, math.cos(q) * .066, math.sin(q) * .066)), (s, 0, 0), .0085, "t_acier", "body")
        sphere(B, .040, tuple(o + Vector((.018 * s, 0, 0))), "t_acier", bone, u=16, v=10)
        e, w = o + Vector((.082 * s, 0, 0)), o + Vector((.188 * s, 0, 0))
        between(B, o + Vector((.03 * s, 0, 0)), e, .020, "t_fer", bone, sides=10)
        for q, r in ((e, .031), (w, .027)):
            cyl(B, r, .050, tuple(q), "p_cuivre", bone, rot=(90, 0, 0), sides=16, bevel=.005)
            for f in (-1, 1):
                dome(B, q + Vector((0, .025 * f, 0)), (0, f, 0), r * .55, "t_acier", bone)
        between(B, e, w, .0165, "t_fer", bone, sides=12)
        strap(B, [e.lerp(w, t) + Vector((0, math.cos(9 * t) * .0195, math.sin(9 * t) * .0195)) for t in [k / 14 for k in range(4, 12)]], .020, bone, kind="cuir", up=(0, 0, 1), res=1, thick=.004)
        for a in (90, -30, 210) if s > 0 else (-90, 30, 150):
            q = Vector((0, math.cos(math.radians(a)), math.sin(math.radians(a))))
            X = Vector((s, 0, 0))
            loft(B, [w + X * .010, w + X * .034 + q * .032, w + X * .064 + q * .036, w + X * .090 + q * .014], [(.013, .010), (.0155, .0115), (.012, .009), (.004, .003)], "t_acier" if s > 0 else "t_fer", bone, sides=8, power=3, res=3, up=(0, 1, 0) if abs(q.z) > .6 else (0, 0, 1))
            dome(B, w + X * .034 + q * .043, q, .007, "p_cuivre", bone)

    # jambes de chaîne de vélo, godillots dépareillés
    for s, bone in ((1, "leg_L"), (-1, "leg_R")):
        x = .122 * s
        hip, knee, ank = Vector((x, .0, .292)), Vector((x + .006 * s, -.028, .205)), Vector((x, .012, .118))
        for q, r, w in ((hip, .027, .062), (knee, .030, .066), (ank, .025, .056)):
            cyl(B, r, w, tuple(q), "p_cuivre", bone, rot=(0, 90, 0), sides=16, bevel=.004)
            for f in (-1, 1):
                dome(B, q + Vector((w / 2 * f, 0, 0)), (f, 0, 0), r * .58, "t_acier", bone)
        for a, b in ((hip, knee), (knee, ank)):
            for f in (-1, 1):
                loft(B, [a + Vector((.019 * f, 0, 0)), a.lerp(b, .5) + Vector((.019 * f, 0, 0)), b + Vector((.019 * f, 0, 0))], [(.020, .006), (.0125, .006), (.020, .006)], "t_fer", bone, sides=8, power=4, up=(1, 0, 0), res=2)
        between(B, ank, (x, .018, .07), .022, "t_fer", bone, sides=10)
        kind = "cuir" if s > 0 else "p_fer"
        # empeigne : talon, cou-de-pied, bout rond
        loft(B, [(x, .092, .050), (x, .055, .066), (x, .000, .072), (x * 1.02, -.055, .058), (x * 1.04, -.120, .052), (x * 1.05, -.178, .040), (x * 1.05, -.196, .030)],
             [(.030, .026), (.056, .050), (.060, .056), (.063, .044), (.074, .046), (.054, .032), (.018, .012)], kind, bone, sides=18, power=2.4, res=3, up=(0, 0, 1))
        turned([(.095, .050), (.118, .047), (.128, .051), (.133, .046)], 18, kind, bone, B, at=(x, .022, 0), thick=.006)
        loft(B, [(x, .098, .013), (x, .040, .013), (x * 1.02, -.040, .013), (x * 1.04, -.125, .021), (x * 1.05, -.192, .044)], [(.040, .013), (.064, .013), (.066, .013), (.082, .013), (.030, .012)], "suie", bone, sides=20, power=3, res=3, up=(0, 0, 1))
        for y in (.075, .035, -.05, -.09, -.13, -.17):   # crampons
            w = .062 if y > 0 else .080 if y > -.15 else .056
            for f in (-1, 1):
                box(B, (.018, .020, .020), (x * 1.02 + (w - .004) * f, y, .012 + max(0, -y - .08) * .30), "suie", bone, bevel=.003)
        if s > 0:   # l'un est une botte de cuir ferrée au bout
            sph_plate(B, (x * 1.05, -.135, .020), (.079, .070, .066), (-185, 5), (0, 78), .006, "t_acier", bone, nu=14, nv=6)
            for y, z, w in ((-.020, .108, .054), (-.052, .100, .058)):
                strap(B, [(x - w, y + .012, .052), (x - w * .72, y, z - .010), (x, y - .006, z + .006), (x + w * .72, y, z - .010), (x + w, y + .012, .052)], .019, bone, kind="cuir", buckle=3, up=(0, -.3, 1), res=2, thick=.005)
        else:   # l'autre une coque de fonte à clavettes
            for y in (-.030, -.075):
                loft(B, [(x * 1.03 + math.cos(math.radians(a)) * .072, y, .036 + math.sin(math.radians(a)) * (.076 if y > -.05 else .068)) for a in range(-10, 191, 20)], [(.009, .005)] * 11, "p_cuivre", bone, sides=6, power=5, up=(0, -1, 0))
            dome(B, (x * 1.04, -.125, .098), (0, -.25, 1), .014, "t_acier", bone)
    STORY["zones"] = [("suie", tuple(pot(math.radians(-90), .520, 0)), .070, .85), ("suie", (0, -.245, .60), .045, .7), ("suie", tuple(pot(math.radians(90), .745, 0)), .075, .85), ("suie", (0, 0, .93), .07, .55),
                      ("poli", (.12, -.18, .06), .06, 1), ("poli", (-.47, 0, .53), .06, .8), ("suie", (0, 0, .235), .12, .6)]
    STORY["coupes"] = [(pot(math.radians(-35), .50, .0), pot(math.radians(-12), .40, .0), .006), (pot(math.radians(-150), .48), pot(math.radians(-138), .38), .005), (pot(math.radians(-40), .70, .006), pot(math.radians(-25), .63, .006), .005)]
    return B


BUILDS = {"tank": build_tank, "tireur": build_tireur, "petard": build_petard}


# --- Squelette et clips du jeu ------------------------------------------------------------------------------------------

def game_rig(key):
    """Os du GLB du jeu : noms, parents, positions (tous droits au repos)."""
    gltf, _ = read_glb(GAME % key)
    nodes = gltf["nodes"]
    parent = {c: i for i, n in enumerate(nodes) for c in n.get("children", [])}
    joints = gltf["skins"][0]["joints"]
    at = lambda i: Vector(nodes[i].get("translation", (0, 0, 0))) + (at(parent[i]) if parent.get(i) in joints else Vector())  # noqa: E731
    out, done = [], set()

    def add(i):
        if i in done:
            return
        up = parent.get(i)
        if up in joints:
            add(up)
        done.add(i)
        p = at(i)
        out.append((nodes[i]["name"], (p.x, -p.z, p.y), nodes[up]["name"] if up in joints else None))
    for i in joints:
        add(i)
    return out


def graft(key, path):
    """Recopie les clips du GLB du jeu dans le modèle neuf : mêmes temps, mêmes valeurs, retrouvés par nom d'os."""
    old, old_bin = read_glb(GAME % key)
    new, binary = read_glb(path)
    index = {n.get("name"): i for i, n in enumerate(new["nodes"])}
    binary, views, accessors = pad4(binary), {}, {}

    def accessor(i):
        nonlocal binary
        if i in accessors:
            return accessors[i]
        a = dict(old["accessors"][i])
        k = a["bufferView"]
        if k not in views:
            v = dict(old["bufferViews"][k])
            start = v.get("byteOffset", 0)
            v["byteOffset"], v["buffer"] = len(binary), 0
            binary = pad4(binary + old_bin[start:start + v["byteLength"]])
            new["bufferViews"].append(v)
            views[k] = len(new["bufferViews"]) - 1
        a["bufferView"] = views[k]
        new["accessors"].append(a)
        accessors[i] = len(new["accessors"]) - 1
        return accessors[i]
    new["animations"] = []
    for clip in old["animations"]:
        new["animations"].append({"name": clip["name"], "samplers": [{**s, "input": accessor(s["input"]), "output": accessor(s["output"])} for s in clip["samplers"]],
                                  "channels": [{"sampler": c["sampler"], "target": {**c["target"], "node": index[old["nodes"][c["target"]["node"]]["name"]]}} for c in clip["channels"]]})
    # échelles de repos écrites comme dans le jeu (os que les clips étirent)
    for n in old["nodes"]:
        if "scale" in n and n["name"] in index:
            new["nodes"][index[n["name"]]]["scale"] = n["scale"]
    new["buffers"][0]["byteLength"] = len(binary)
    js = pad4(json.dumps(new, separators=(",", ":")).encode("utf-8"), b" ")
    with open(path, "wb") as f:
        f.write(struct.pack("<III", GLB_MAGIC, 2, 28 + len(js) + len(binary)))
        f.write(struct.pack("<II", len(js), CHUNK_JSON) + js + struct.pack("<II", len(binary), CHUNK_BIN) + binary)


def hidden(bm, tree, faces, rays=64):
    """Faces que rien ne peut voir, l'intérieur des tôles fermées : moins de 3 % de ciel libre autour d'elles."""
    golden = math.pi * (3 - math.sqrt(5))
    dirs = [Vector((math.cos(golden * k) * math.sqrt(1 - z * z), math.sin(golden * k) * math.sqrt(1 - z * z), z)) for k in range(rays) for z in (1 - (2 * k + 1) / rays,)]
    out = []
    for f in faces:
        n = f.normal
        if n.length < .5:
            continue
        c, look = f.calc_center_median(), [d for d in dirs if d.dot(n) > .10]
        # le centre ET le tour : une grande face à moitié sous une autre se voit encore
        if all(sum(tree.ray_cast(o + n * .002, d, 3.0)[0] is None for d in look) < .03 * len(look) for o in [c] + [c.lerp(v.co, .9) for v in f.verts]):
            out.append(f)
    return out


def light_copy(B, body, budget):
    """Modèle du jeu : la copie allégée du modèle fin. Les faces cachées partent, puis les triangles vont là où la forme tourne."""
    import bmesh
    from mathutils.bvhtree import BVHTree
    low = body.copy()
    low.data = body.data.copy()
    bpy.context.scene.collection.objects.link(low)
    bm = bmesh.new()
    bm.from_mesh(low.data)
    deform, groups = bm.verts.layers.deform.active, {}
    for f in bm.faces:   # chaque os se juge seul : une pièce voisine peut bouger et découvrir
        groups.setdefault(max(f.verts[0][deform].items(), key=lambda q: q[1])[0], []).append(f)
    lost = []
    for faces in groups.values():
        index, verts, polys = {}, [], []
        for f in faces:
            row = []
            for v in f.verts:
                if v not in index:
                    index[v] = len(verts)
                    verts.append(v.co.copy())
                row.append(index[v])
            polys.append(row)
        lost += hidden(bm, BVHTree.FromPolygons(verts, polys), faces)
    whole = {i for i, m in enumerate(low.data.materials) if m.name[2:].split(".")[0] in getattr(B, "whole", ())}   # genres gardés entiers
    bmesh.ops.delete(bm, geom=[f for f in lost if f.material_index not in whole], context="FACES")
    bm.to_mesh(low.data)
    bm.free()
    glow = {i for i, m in enumerate(low.data.materials) if m.name.startswith("k_glow")}
    count = lambda: sum(len(p.vertices) - 2 for p in low.data.polygons)  # noqa: E731
    full = count()
    for _ in range(3):
        n = count()
        if n <= budget:
            break
        mod = low.modifiers.new("moins", "DECIMATE")
        mod.ratio = budget / n * .995
        mesh = bpy.data.meshes.new_from_object(low.evaluated_get(bpy.context.evaluated_depsgraph_get()))
        low.modifiers.clear()
        low.data = mesh
    print("ALLÉGÉ %s : %d -> %d (cachées retirées) -> %d" % (B.id, sum(len(p.vertices) - 2 for p in body.data.polygons), full, count()), glow)
    return low


def charts(ob, wide=68):
    """Dépliage en peu de morceaux : chaque morceau grandit tant que ses faces regardent du même côté. Le dépliage automatique
    de Blender en faisait 3 800, et les marges mangeaient les trois quarts de la carte."""
    import bmesh
    import heapq
    bm = bmesh.new()
    bm.from_mesh(ob.data)
    bm.faces.ensure_lookup_table()
    limit, chart, tie = math.cos(math.radians(wide)), {}, 0
    for seed in sorted(bm.faces, key=lambda f: -f.calc_area()):
        if seed.index in chart:
            continue
        me, total, heap = seed.index, Vector(), [(0.0, 0, seed)]
        while heap:
            _, _, f = heapq.heappop(heap)
            if f.index in chart or (total.length and f.normal.length and f.normal.dot(total.normalized()) < limit):
                continue
            chart[f.index] = me
            total += f.normal * max(f.calc_area(), 1e-8)
            for e in f.edges:
                for g in e.link_faces:
                    if g.index not in chart and g.normal.dot(total.normalized()) >= limit:
                        tie += 1
                        heapq.heappush(heap, (-g.normal.dot(total.normalized()), tie, g))
    for e in bm.edges:
        e.seam = len({chart[f.index] for f in e.link_faces}) != 1 or len(e.link_faces) != 2
    bm.to_mesh(ob.data)
    bm.free()
    print("MORCEAUX", len(set(chart.values())))


def shrink_small(ob, limit=.055, scale=.6):
    """Rivets et maillons : personne ne lit leur matière de près, ils laissent leur place aux grandes tôles."""
    import bmesh
    bm = bmesh.new()
    bm.from_mesh(ob.data)
    uv, seen = bm.loops.layers.uv.active, set()
    for seed in bm.faces:
        if seed in seen:
            continue
        stack, piece = [seed], []
        seen.add(seed)
        while stack:
            f = stack.pop()
            piece.append(f)
            for e in f.edges:
                for g in e.link_faces:
                    if g not in seen:
                        seen.add(g)
                        stack.append(g)
        pts = [v.co for f in piece for v in f.verts]
        if max(max(p[i] for p in pts) - min(p[i] for p in pts) for i in range(3)) < limit:
            for f in piece:
                for c in f.loops:
                    c[uv].uv *= scale
    bm.to_mesh(ob.data)
    bm.free()


def fill(image, mask, size, steps=24):
    """Points que la cuisson a manqués et marges : la couleur du voisin le plus proche."""
    import numpy as np
    px = np.empty(size * size * 4, np.float32)
    image.pixels.foreach_get(px)
    px = px.reshape(size, size, 4)
    ok = mask.copy()
    for _ in range(steps):
        if ok.all():
            break
        near = ok.copy()
        for axis, way in ((0, 1), (0, -1), (1, 1), (1, -1)):
            got = np.roll(ok, way, axis) & ~near
            px[got] = np.roll(px, way, axis)[got]
            near |= got
        ok = near
    image.pixels.foreach_set(px.ravel())
    image.update()
    image.pack()


with open(os.path.join(MATTER, "masques.json"), encoding="utf-8") as _f:
    SLOT = {key: {kind: 1 + "ABCl".index(slot[0]) for slot, kinds in rule["genres"].items() for kind in kinds} for key, rule in json.load(_f).items() if isinstance(rule, dict) and "genres" in rule}


def write_kinds(B, image, mask, size):
    """Emplacement de matière de chaque point (1 à 3 = A à C, 4 = laissé tel quel), lu par matieres/cuire_masques.py."""
    import numpy as np
    from PIL import Image
    fill(image, mask, size)
    px = np.empty(size * size * 4, np.float32)
    image.pixels.foreach_get(px)
    slot = np.round(px.reshape(size, size, 4)[::-1, :, 0] * 255).astype(np.uint8)
    folder = os.path.join(os.environ.get("BS_SORTIE", MATTER), "genres")
    os.makedirs(folder, exist_ok=True)
    Image.fromarray(slot[::2, ::2], "L").save(os.path.join(folder, B.id + ".png"), optimize=True)


def finish(B, rig, path):
    """Cuit le modèle fin (~80 000 triangles) sur la copie légère : couleur, rugosité et métal, normale."""
    import numpy as np
    scene = bpy.context.scene
    bpy.ops.object.select_all(action="DESELECT")
    for ob in B.parts:
        ob.select_set(True)
    bpy.context.view_layer.objects.active = B.parts[0]
    bpy.ops.object.join()
    high = bpy.context.view_layer.objects.active
    high.data.shade_smooth()
    high.data.set_sharp_from_angle(angle=math.radians(27))
    low = light_copy(B, high, B.max_tris)
    low.name = low.data.name = "enm_%s" % B.id
    low.data.shade_smooth()
    low.data.set_sharp_from_angle(angle=math.radians(62))
    bpy.ops.object.select_all(action="DESELECT")
    low.select_set(True)
    bpy.context.view_layer.objects.active = low
    charts(low)
    bpy.ops.object.mode_set(mode="EDIT")
    bpy.ops.mesh.select_all(action="SELECT")
    bpy.ops.uv.unwrap(method="ANGLE_BASED", margin=0)
    bpy.ops.uv.select_all(action="SELECT")
    bpy.ops.uv.average_islands_scale()
    bpy.ops.object.mode_set(mode="OBJECT")
    shrink_small(low)
    bpy.ops.object.mode_set(mode="EDIT")
    bpy.ops.uv.select_all(action="SELECT")
    bpy.ops.uv.pack_islands(margin=.0012, rotate=True, margin_method="FRACTION", shape_method="CONCAVE")
    bpy.ops.object.mode_set(mode="OBJECT")
    kinds = [s.material.name[2:].split(".")[0] for s in high.material_slots]
    glow = [k == "glow" for k in kinds]
    size = B.tex
    # matière du modèle léger : une seule image cible
    wanted = [1 if glow[p.material_index] else 0 for p in low.data.polygons]
    low.data.materials.clear()
    target = bpy.data.materials.new("cible")
    target.use_nodes = True
    node = target.node_tree.nodes.new("ShaderNodeTexImage")
    target.node_tree.nodes.active = node
    low.data.materials.append(target)
    for p in low.data.polygons:
        p.material_index = 0
    scene.render.engine, scene.cycles.device, scene.cycles.samples = "CYCLES", "CPU", B.samples
    high.select_set(True)
    images = {}

    def pass_(name, kind, colour, prepare):
        image = bpy.data.images.new("%s_%s" % (B.id, name), size, size, alpha=False)
        if not colour:
            image.colorspace_settings.name = "Non-Color"
        node.image = image
        for slot, k in zip(high.material_slots, kinds):
            prepare(slot.material, k, image)
        bpy.ops.object.bake(type=kind, normal_space="TANGENT", use_selected_to_active=True, cage_extrusion=.012, max_ray_distance=.034, margin=0, use_clear=True)
        images[name] = image
        print("CUIT", B.id, name, flush=True)

    def flat(mat, k, image, value=1.0):
        mat.use_nodes = True
        nt = mat.node_tree
        nt.nodes.clear()
        out, emit = nt.nodes.new("ShaderNodeOutputMaterial"), nt.nodes.new("ShaderNodeEmission")
        emit.inputs["Color"].default_value = (value, value, value, 1)
        nt.links.new(emit.outputs[0], out.inputs["Surface"])
    keep, scene.cycles.samples = scene.cycles.samples, 1
    pass_("masque", "EMIT", False, flat)
    pass_("genre", "EMIT", False, lambda m, k, i: flat(m, k, i, SLOT[B.id].get(k, 0) / 255))
    scene.cycles.samples = keep
    px = np.empty(size * size * 4, np.float32)
    images["masque"].pixels.foreach_get(px)
    mask = px.reshape(size, size, 4)[:, :, 0] > .95
    pass_("peint", "EMIT", True, lambda m, k, i: bake_material(m, k, i, B.glow_color))
    pass_("orm", "EMIT", False, lambda m, k, i: pb._material_pass(m, k, i, "orm"))
    pass_("normal", "NORMAL", False, lambda m, k, i: pb._material_pass(m, k, i, "normal"))
    for name in ("peint", "orm", "normal"):
        fill(images[name], mask, size)
    write_kinds(B, images["genre"], mask, size)
    print("COUVERT %s : %.0f %% de la carte" % (B.id, 100 * mask.mean()))
    bpy.data.objects.remove(high)
    low.data.materials.clear()
    peint, lueur = bpy.data.materials.new(B.id + "_peint"), bpy.data.materials.new(B.id + "_lueur")
    peint.use_nodes = lueur.use_nodes = True
    bsdf, tex = peint.node_tree.nodes["Principled BSDF"], peint.node_tree.nodes.new("ShaderNodeTexImage")
    tex.image = images["peint"]
    peint.node_tree.links.new(tex.outputs["Color"], bsdf.inputs["Base Color"])
    pb.wire_material(peint, images["orm"], images["normal"])
    lb = lueur.node_tree.nodes["Principled BSDF"]
    lb.inputs["Base Color"].default_value = lb.inputs["Emission Color"].default_value = srgb(B.glow_color)
    lb.inputs["Emission Strength"].default_value = B.glow_strength
    low.data.materials.append(peint)
    low.data.materials.append(lueur)
    for p, w in zip(low.data.polygons, wanted):
        p.material_index = w
    low.parent = rig
    low.modifiers.new("Armature", "ARMATURE").object = rig
    bpy.ops.object.select_all(action="DESELECT")
    low.select_set(True)
    rig.select_set(True)
    bpy.ops.export_scene.gltf(filepath=path, export_format="GLB", use_selection=True, export_image_format="WEBP", export_image_quality=B.quality,
                              export_animations=False, export_yup=True, export_tangents=False)


def rough_cut(B, rig, path):
    """Formes seules : couleurs unies, sans cuisson."""
    for ob in B.parts:
        ob.data.set_sharp_from_angle(angle=math.radians(27))
        kind = ob.data.materials[0].name[2:].split(".")[0]
        m = ob.data.materials[0]
        m.use_nodes = True
        b = m.node_tree.nodes["Principled BSDF"]
        look = LOOK.get(kind) or {"base": be.KINDS[kind][0], "rough": .7, "metal": 0}
        b.inputs["Base Color"].default_value = srgb(look["base"] if kind != "glow" else B.glow_color)
        b.inputs["Roughness"].default_value, b.inputs["Metallic"].default_value = look["rough"], look["metal"] * .7
        if kind == "glow":
            b.inputs["Emission Color"].default_value, b.inputs["Emission Strength"].default_value = srgb(B.glow_color), 3
    bpy.ops.object.select_all(action="DESELECT")
    for ob in B.parts:
        ob.select_set(True)
    bpy.context.view_layer.objects.active = B.parts[0]
    bpy.ops.object.join()
    body = bpy.context.view_layer.objects.active
    count = {}
    for p in body.data.polygons:
        k = body.data.materials[p.material_index].name
        count[k] = count.get(k, 0) + len(p.vertices) - 2
    print("BRUT", B.id, sum(count.values()), sorted(count.items(), key=lambda q: -q[1]))
    body.parent = rig
    body.modifiers.new("Armature", "ARMATURE").object = rig
    body.select_set(True)
    rig.select_set(True)
    bpy.ops.export_scene.gltf(filepath=path, export_format="GLB", use_selection=True, export_animations=False, export_yup=True)


def main():
    args = sys.argv[1:]
    wanted = [a for a in args if a in BUILDS] or list(BUILDS)
    for key in wanted:
        bpy.ops.wm.read_factory_settings(use_empty=True)
        ep._IMAGES.clear()
        STORY.update(zones=[], coupes=[], plan=None, echelle=1.0)
        for kind in TANK:
            LOOK[kind].update(COMMUN[kind], **(TANK[kind] if key == "tank" else {}))
            pb.SURF[kind] = (LOOK[kind]["rough"], LOOK[kind]["metal"], kind)
        bpy.context.scene.render.fps = be.FPS
        B = BUILDS[key]()
        rig = be.make_rig(game_rig(key))
        known = {b.name for b in rig.data.bones}
        lost = {g.name for ob in B.parts for g in ob.vertex_groups} - known
        if lost:
            raise SystemExit("%s : os inconnus du jeu %s" % (key, sorted(lost)))
        if "--brut" in args:
            path = os.path.join(os.environ.get("BS_BRUT", "/tmp"), key + "_brut.glb")
            rough_cut(B, rig, path)
        else:
            path = os.path.join(os.environ.get("BS_SORTIE", eb.OUT), "enm_%s_tripo_rig.glb" % key)
            finish(B, rig, path)
            eb.light_up(path)
        graft(key, path)
        print("ÉCRIT", path, os.path.getsize(path) // 1024, "Ko")


if __name__ == "__main__":
    main()
