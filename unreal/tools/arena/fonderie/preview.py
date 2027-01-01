"""Aperçu de la Fonderie d'Unreal sans Unreal : mêmes modules, mêmes poses (placements.cpp), mêmes matières (fonderie_look.py),
mêmes lumières en unités physiques, même exposition, même brouillard et même étalonnage (arena_render.json), rendus par Cycles
depuis la caméra de jeu.

  pip install bpy numpy pillow scipy OpenEXR
  python3 preview.py <dossier> [vue ...] [--taille 960x540] [--ech 48] [--debordement]

Ce que l'aperçu ne prouve pas : Lumen (rebonds approchés), MegaLights, VSM, le bruit temporel et les performances. À voir sur le PC.
"""
import argparse
import gzip
import json
import math
import os
import random
import subprocess
import sys
import tempfile

import bpy
import numpy as np
from mathutils import Matrix, Vector

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
import fonderie_look as look   # noqa: E402
sys.path.insert(0, os.path.join(HERE, "..", "foule"))
import foule   # noqa: E402

REPO = os.path.normpath(os.path.join(HERE, "..", "..", "..", ".."))
PBR = os.path.join(REPO, "assets", "textures", "pbr")
KIT = os.path.join(REPO, "unreal", "BestSlayer", "SourceAssets", "Fonderie", "kit_fonderie.glb.gz")


def load(*p):
    with open(os.path.join(REPO, *p), encoding="utf-8") as f:
        return json.load(f)


ARENA = load("assets", "data", "arena_fonderie.json")
RENDER = load("unreal", "BestSlayer", "Data", "arena_render.json")
RENDER.update(RENDER["kit"])   # valeurs du décor modélisé (FBSArenaRenderCalibration::Load)
GRADE = load("assets", "data", "arena_grade.json")["profiles"]["fonderie"]
LIGHT = ARENA["lighting_peint"]
LIGHT["moon_rotation_deg"][1] = RENDER.get("moon_yaw_deg", LIGHT["moon_rotation_deg"][1])

DEBORDEMENT = "--debordement" in sys.argv
if DEBORDEMENT:   # comme ABSPvpArena::BuildCourt : cour, îlots et décor calmé
    court = load("assets", "data", "arena_debordement.json")
    tame = court["decor_tame"]
    ARENA.update({k: court[k] for k in ("half", "wall", "plinths", "islands", "floor")})
    LIGHT["brazier_energy"] *= tame["forge_mult"]
    ARENA["alcoves"]["light_energy"] *= tame["alcove_mult"]
    ARENA["boss_door"]["light_energy"] *= tame["door_mult"]
    fill = tame["arch_fill"]
    RENDER.update(alcove_color=tame["alcove_color"], door_color=tame["door_color"], door_sill_energy=RENDER["door_sill_energy"] * tame["door_mult"],
                  bay_fill_color=fill["color"], bay_fill_cd=fill["energy"] * RENDER["alcove_cd_per_energy"], bay_fill_range_m=fill["range_m"])

SANS_ENNEMIS = "--sans-ennemis" in sys.argv   # contrôle : masque des ennemis (contraste avec le fond)
CHAMP = 102.0   # largeur du champ de la caméra de jeu (degrés) ; cartes/vues_arenes.py le resserre
SANS_REFLETS = "--sans-reflets" in sys.argv   # contrôle : l'écart avec et sans reflets des lampes doit rester faible

# vue : position du héros (x, z de Godot), lacet du regard (degrés, 0 = nord, 90 = est), tangage, figurants
VIEWS = {
    "centre_nord": ((0, 3), 0, -10, True), "centre_sud": ((0, -3), 180, -10, True), "centre_est": ((-3, 0), 90, -10, True),
    "centre_ouest": ((3, 0), 270, -10, True), "sud_nord": ((-3, 19), 10, -10, False), "machines_ouest": ((-15.5, 7), 285, -6, False),
    "machines_est": ((14, 6), 75, -6, False), "haut_fourneau": ((-4, -14), 0, -6, False), "porte": ((4, -13.5), 4, -6, False),
    "depart": ((0, 9), 0, -10, True), "dalle": ((-12.2, -13.4), -52, -26, False),
    "forge": ((-9.5, -18), -35, -8, False), "presse": ((18.5, -4), 90, -2, False), "ciel": ((0, 14), 20, 4, False), "sol": ((-15, 12), 215, -28, False), "lune": ((-10, -4), 105, 19, False),
}

if DEBORDEMENT:
    VIEWS = {"depart": ((-25, 2), 90, -10, True), "bord": ((-22, 26), 215, -10, False), "coin": ((-31, -31), 315, -14, False), "sol": ((-33, 12), 200, -28, False), "fanal": ((-16, 4), 262, -6, False),
             "envois": ((-16, 4), 262, -10, False)}


def lin(c):
    return c / 12.92 if c <= 0.04045 else ((c + 0.055) / 1.055) ** 2.4


def rgb(h):
    h = h.lstrip("#")
    return tuple(lin(int(h[i:i + 2], 16) / 255.0) for i in (0, 2, 4))


# =====================================================================================================================
# Petit langage de nœuds : S = prise de Blender avec opérateurs
# =====================================================================================================================
class S:
    tree = None

    def __init__(self, socket):
        self.s = socket

    @staticmethod
    def node(kind, inputs=(), **props):
        n = S.tree.nodes.new(kind)
        for k, v in props.items():
            setattr(n, k, v)
        for k, v in dict(inputs).items():
            S.put(n.inputs[k], v)
        return n

    @staticmethod
    def put(socket, v):
        if isinstance(v, S):
            S.tree.links.new(v.s, socket)
        elif isinstance(v, (tuple, list)):
            socket.default_value = tuple(v) + ((1.0,) if len(v) == 3 and len(socket.default_value) == 4 else ())
        else:
            socket.default_value = v

    @staticmethod
    def math(op, *a, clamp=False):
        return S(S.node("ShaderNodeMath", dict(enumerate(a)), operation=op, use_clamp=clamp).outputs[0])

    def __add__(self, o): return S.math("ADD", self, o)
    def __radd__(self, o): return S.math("ADD", o, self)
    def __sub__(self, o): return S.math("SUBTRACT", self, o)
    def __rsub__(self, o): return S.math("SUBTRACT", o, self)
    def __mul__(self, o): return S.math("MULTIPLY", self, o)
    __rmul__ = __mul__
    def __truediv__(self, o): return S.math("DIVIDE", self, o)
    def sat(self): return S.math("ADD", self, 0.0, clamp=True)


def step(a, b, x):
    return S(S.node("ShaderNodeMapRange", {0: x, 1: a, 2: b, 3: 0.0, 4: 1.0}, interpolation_type="SMOOTHSTEP").outputs[0])


def cmul(a, b):
    n = S.node("ShaderNodeVectorMath", {0: a, 1: b}, operation="MULTIPLY")
    return S(n.outputs[0])


def cscale(a, k):
    n = S.node("ShaderNodeVectorMath", {0: a}, operation="SCALE")
    S.put(n.inputs["Scale"], k)
    return S(n.outputs[0])


def cmix(a, b, t):
    n = S.node("ShaderNodeMix", data_type="RGBA", clamp_factor=True)
    S.put(n.inputs[0], t)
    S.put(n.inputs[6], a)
    S.put(n.inputs[7], b)
    return S(n.outputs[2])


def lum(c):
    return S(S.node("ShaderNodeRGBToBW", {0: c}).outputs[0])


def vec(x, y, z=0.0):
    return S(S.node("ShaderNodeCombineXYZ", {0: x, 1: y, 2: z}).outputs[0])


def split(v):
    n = S.node("ShaderNodeSeparateXYZ", {0: v})
    return [S(o) for o in n.outputs]


def noise(v, scale, detail=3.0, rough=0.55, warp=0.0):
    return S(S.node("ShaderNodeTexNoise", {"Vector": v, "Scale": scale, "Detail": detail, "Roughness": rough, "Distortion": warp}).outputs[0])


def tex(name, kind, uv, color):
    path = os.path.join(PBR, name, kind + ".jpg")
    img = bpy.data.images.load(path, check_existing=True)
    img.colorspace_settings.name = "sRGB" if color else "Non-Color"
    return S(S.node("ShaderNodeTexImage", {0: uv}, image=img).outputs[0])


USURE = os.path.join(REPO, "unreal", "BestSlayer", "SourceAssets", "Usure")


def planche(name, uv):
    """Planche d'usure (usure/usure.py) : ses trois voies."""
    img = bpy.data.images.load(os.path.join(USURE, name + ".png"), check_existing=True)
    img.colorspace_settings.name = "Non-Color"
    return split(S(S.node("ShaderNodeTexImage", {0: uv}, image=img).outputs[0]))


def usure_lire(uv, zone):
    """usure.HLSL > lire : fissure, éclat, pente (x, y vers le haut de l'image)."""
    r, g, b = planche("relief", uv)
    k = step(0.0, 0.45, zone)
    deep, edge = (1.0 - 2.0 * b).sat(), S.math("MAXIMUM", 1.0 - zone, 0.3)
    crack = S.math("MAXIMUM", step(edge, edge + 0.30, deep), S.math("MINIMUM", deep, 0.3) * 1.1 * step(0.0, 0.5, zone))
    return (crack, step(1.15 - zone, 1.30 - zone, (2.0 * b - 1.0).sat()), (r * 2.0 - 1.0) * k, (1.0 - g * 2.0) * k)


def casser(uv, uv_gravats, zone):
    """usure.HLSL > casser : fond de gravats, ton à multiplier, pente (x, y vers le haut de l'image)."""
    img = bpy.data.images.load(os.path.join(USURE, "casse.png"), check_existing=True)
    img.colorspace_settings.name, img.alpha_mode = "Non-Color", "CHANNEL_PACKED"
    t = S.node("ShaderNodeTexImage", {0: uv}, image=img)
    r, g, b = split(S(t.outputs[0]))
    a = S(t.outputs[1])
    gr, gg, gb = planche("gravats", uv_gravats)
    k = step(0.25, 0.55, zone)
    bed = step(0.50, 0.80, b) * k
    tone = (1.0 + k * (2.0 * a - 1.0)) * (1.0 + bed * (1.3 * gb - 0.75)) * (1.0 + 0.16 * k * step(0.15, 0.38, b) * (1.0 - bed)) * (1.0 + 0.24 * (2.0 * gb - 1.0) * (1.0 - bed))
    part = 0.16 + 0.84 * bed
    return bed, tone, (r * 2.0 - 1.0) * k + (gr * 2.0 - 1.0) * part, (1.0 - g * 2.0) * k + (1.0 - gg * 2.0) * part


def penche(name, uv, force, keep, px, py):
    """Carte de relief d'une photo, plus la pente de l'usure, dans le même repère."""
    r, g, _ = split(tex(name, "normal", uv, False))
    x, y = (r * 2.0 - 1.0) * force * keep + px, (g * 2.0 - 1.0) * force * keep + py
    k = S.math("SQRT", x * x + y * y + 1.0)
    c = vec(x / k * 0.5 + 0.5, y / k * 0.5 + 0.5, S.math("DIVIDE", 0.5, k) + 0.5)
    return S(S.node("ShaderNodeNormalMap", {"Strength": 1.0, "Color": c}, uv_map="UVMap").outputs[0])


def uvs(i):
    return S(S.node("ShaderNodeUVMap", uv_map=("UVMap", "UVMap.001", "UVMap.002")[i]).outputs[0])


def principled(color, rough, metal, normal=None, glow=None):
    n = S.node("ShaderNodeBsdfPrincipled", {"Base Color": color, "Roughness": rough, "Metallic": metal})
    if normal is not None:
        S.put(n.inputs["Normal"], normal)
    if glow is not None:
        S.put(n.inputs["Emission Color"], glow[0])
        S.put(n.inputs["Emission Strength"], glow[1])
    S.tree.links.new(n.outputs[0], S.tree.nodes.new("ShaderNodeOutputMaterial").inputs[0])


def masks():
    """uv1 = (occlusion, usure), uv2 = (mousse, ton). Le glTF retourne v : 1 - v dans Blender."""
    a, b, c, d = *split(uvs(1))[:2], *split(uvs(2))[:2]
    return a, 1.0 - b, c, 1.0 - d


def surface(m, slot):
    mean, _ = look.TEXTURES[m["tex"]]
    ao, sharp, clean, tone = masks()
    uv = cscale(uvs(0), m["tile"])
    pos = S(S.node("ShaderNodeNewGeometry").outputs["Position"])
    nz = split(S(S.node("ShaderNodeNewGeometry").outputs["Normal"]))[2]
    px, py, pz = split(pos)
    d = cmul(tex(m["tex"], "albedo", uv, True), tuple(1 / c for c in mean))
    grey = lum(d)
    d = cmix(vec(grey, grey, grey), d, m["sat"])
    macro = noise(pos, 0.35, 4.0)
    c = cscale(cmul(d, m["albedo"]), (0.45 + 1.1 * macro) * (0.80 + 0.40 * tone))
    joint = 0.0
    if m["course"]:
        # assises : rangs de hauteur fixe, blocs décalés d'un rang à l'autre, ton et joint propres à chaque bloc (même calcul que SURFACE)
        cu, cv, _ = split(uvs(0))
        ry = cv / m["course"]
        row = S.math("FLOOR", ry)
        rx = cu / (m["course"] * 1.9) + S.math("FRACT", S.math("SINE", row * 12.9898) * 43758.5453)
        col = S.math("FLOOR", rx)
        fx, fy = rx - col, ry - row
        dx = S.math("MINIMUM", fx, 1.0 - fx) * m["course"] * 1.9
        dy = S.math("MINIMUM", fy, 1.0 - fy) * m["course"]
        joint = (1.0 - step(0.012, 0.045, S.math("MINIMUM", dx, dy) / math.sqrt(m["course"] / 0.62))) * (1.0 - S.math("ABSOLUTE", nz))
        block = S.math("FRACT", S.math("SINE", row * 78.233 + col * 37.719) * 43758.5453)
        c = cscale(c, (0.72 + 0.56 * block) * (1.0 - joint * 0.72))
    nx, ny = [S.math("ABSOLUTE", v) for v in split(S(S.node("ShaderNodeNewGeometry").outputs["Normal"]))[:2]]
    side = step(0.35, 0.65, nx / (nx + ny + 1e-4))
    U = look.USURE
    crack_k, rust_k, run_k, per_m = look.damage(slot)
    worn = 1.0 - sharp
    ox, oy = S.math("FRACT", tone * 37.31), S.math("FRACT", tone * 71.93)
    cu, cv, _ = split(uvs(0))
    zone = ((step(U["wall_calm"], U["wall_torn"], noise(pos, 0.23, 4.0)) + 0.35 * worn + 0.45 * step(0.62, 0.95, oy)) * crack_k).sat()
    crack, chip, sx, sy = usure_lire(vec(cu * per_m + ox, cv * per_m - oy), zone)
    bed, tone_k, kx, ky = casser(vec(cu / U["casse_m"] + ox, cv / U["casse_m"] - oy), vec(cu * 0.42, cv * 0.42), ((step(U["casse_from"], U["casse_to"], noise(pos, 0.17, 4.0)) + 0.25 * worn) * crack_k).sat())
    sx, sy = sx * (1.0 - bed) + kx, sy * (1.0 - bed) + ky
    along = px + (py - px) * side
    runs = planche("taches", vec(along * 0.24, pz * 0.19))[0] * (1.0 - S.math("ABSOLUTE", nz)) * step(0.30, 0.62, noise(pos, 0.13, 4.0)) * run_k
    c = cmul(c, cmix((1.0, 1.0, 1.0), U["run"], runs.sat()))
    eat = ((step(0.36, 0.64, noise(pos, 0.41, 4.0)) + 0.5 * worn) * rust_k).sat()
    rust = step(1.0 - eat, 1.25 - eat, planche("taches", vec(cu * 0.62 + ox, cv * 0.62 - oy))[1])
    dirt, k = m["dirt"]
    spot = noise(pos, 2.2, 5.0, 0.65)
    c = cmix(c, cscale(dirt, 0.4 + 0.9 * grey), step(0.25, 0.75, (1.0 - clean) * 1.1 + (spot - 0.5) * 0.9 * step(0.0, 0.2, 1.0 - clean)) * k)
    wear, k = m["wear"]
    c = cmix(c, cscale(wear, grey), (1.0 - sharp) * step(0.30, 0.62, spot) * k)
    c = cmix(c, cscale(cscale(U["rust"], sum(m["albedo"]) / 3.0 * (0.55 + 0.9 * grey)), 0.6 + 0.8 * spot), rust)
    c = cmix(c, cscale(wear, U["wall_fresh"] * (0.55 + 0.45 * grey)), chip)
    c = cscale(c, 1.0 - crack * U["wall_crack"])
    c = cscale(cmix(c, cscale(wear, U["casse_fond"] * (0.55 + 0.45 * grey)), bed), tone_k)
    chip = S.math("MAXIMUM", chip, bed)
    c = cscale(c, 0.35 + 0.65 * ao)
    r = tex(m["tex"], "rough", uv, False)
    rough = (m["rough"][0] + (m["rough"][1] - m["rough"][0]) * r + (0.12 * (1.0 - ao))).sat()
    rough = rough + (0.95 - rough) * S.math("MAXIMUM", rust, S.math("MAXIMUM", chip, crack))
    H = look.HAZE
    haze = step(H["near"], H["far"], S.math("MAXIMUM", S.math("ABSOLUTE", px), S.math("ABSOLUTE", py))) * (1.0 - (1.0 - H["top"]) * step(H["low_m"], H["high_m"], pz))
    c = cscale(c, 1.0 - haze)
    n = penche(m["tex"], uv, m["normal"], 1.0 - 0.6 * chip, sx * U["wall_bump"], sy * U["wall_bump"])
    principled(c, rough, m["metal"] * (1.0 - haze) * (1.0 - rust), n, (rgb(RENDER["fog_color"]), haze * H["gain"]))


def mould(px, py):
    """Moule du Contremaître incrusté (même calcul que build_fonderie_kit.mould_code) : plaque, arête, rainure, crasse, creux."""
    m = look.MOULD
    qy = S.math("ABSOLUTE", py)
    iron = run = None
    for x, y, hx, hy, deg, r, flare in [m["runner"]] + list(m["parts"]):
        ca, sa = math.cos(math.radians(deg)), math.sin(math.radians(deg))
        ox, oy = px - x, qy - y
        lx, ly = ox * ca + oy * sa, oy * ca - ox * sa
        ax = S.math("ABSOLUTE", lx) - (hx - r)
        along = S.math("MAXIMUM", S.math("MINIMUM", lx / hx, 1.0), -1.0)
        ay = S.math("ABSOLUTE", ly) - (1.0 + along * flare) * hy + r
        ux, uy = S.math("MAXIMUM", ax, 0.0), S.math("MAXIMUM", ay, 0.0)
        d = S.math("SQRT", ux * ux + uy * uy) + S.math("MINIMUM", S.math("MAXIMUM", ax, ay), 0.0) - r
        side = S.math("GREATER_THAN", ax, ay)
        go = lx + (ly - lx) * side
        if iron is None:
            iron, run = d, go
        else:
            run = run + (go - run) * S.math("LESS_THAN", d, iron)
            iron = S.math("MINIMUM", iron, d)
    slot = None
    for x, y, hx, hy, deg in m["slots"]:
        ca, sa = math.cos(math.radians(deg)), math.sin(math.radians(deg))
        ox, oy = px - x, qy - y
        d = S.math("MAXIMUM", S.math("ABSOLUTE", ox * ca + oy * sa) - hx, S.math("ABSOLUTE", oy * ca - ox * sa) - hy)
        slot = d if slot is None else S.math("MINIMUM", slot, d)
    near = lambda half, soft, x: 1.0 - step(half - soft, half + soft, S.math("ABSOLUTE", x))
    hold = m["calm"] + (1.0 - m["calm"]) * step(m["calm_from"], m["calm_to"], S.math("SQRT", px * px + py * py))
    pitch, inset, radius = m["bolt"]
    bx, by = (S.math("FRACT", run / pitch + 0.5) - 0.5) * pitch, iron + inset
    bolt = S.math("SQRT", bx * bx + by * by)
    pitch, half, reach = m["lug"]
    iron = S.math("MINIMUM", iron, S.math("MAXIMUM", S.math("ABSOLUTE", S.math("FRACT", run / pitch) - 0.5) * pitch - half, S.math("ABSOLUTE", iron - reach * 0.5) - reach * 0.6))
    plate = (1.0 - step(-0.008, 0.008, iron)) * hold
    head = (1.0 - step(radius - 0.005, radius + 0.005, bolt)) * hold
    inside = S.math("LESS_THAN", iron, 0.0)
    lip = S.math("MAXIMUM", near(m["lip_half"], 0.004, iron), near(0.011, 0.003, slot - 0.012) * inside)
    lip = S.math("MAXIMUM", lip * (0.45 + 0.55 * step(0.38, 0.56, noise(vec(px + 0.6, py + 0.6), 1.7, 3.0))) * hold, head * 0.75)
    dent = near(m["groove_half"] * 0.9, m["groove_half"] * 0.2, iron + m["groove_at"])
    groove = S.math("MAXIMUM", S.math("MAXIMUM", dent, 1.0 - step(-0.004, 0.004, slot)), near(0.017, 0.005, bolt - radius - 0.012)) * hold
    grime = (1.0 - step(0.0, 0.16, iron)) * (1.0 - inside) * hold
    return plate, lip, groove, grime


def floor(joint):
    f = look.court_floor(ARENA) if DEBORDEMENT else look.FLOOR
    mean, _ = look.TEXTURES[f["tex"]]
    ao, sharp, clean, tone = masks()
    pos = S(S.node("ShaderNodeNewGeometry").outputs["Position"])
    px, py, _ = split(pos)
    flat = vec(px, py)
    uv = cscale(uvs(0), f["tile"])
    d = cmul(tex(f["tex"], "albedo", uv, True), tuple(1 / c for c in mean))
    grey = lum(d)
    d = cmix(vec(grey, grey, grey), d, f["sat"])
    macro = noise(flat, 0.16, 4.0)
    c = cscale(cmul(d, f["albedo"]), (1.0 - f["tone"] + 2 * f["tone"] * tone) * (0.55 + 0.9 * macro) * (1.0 + f["drift"] * 2.0 * (noise(vec(px + 200.0, py + 200.0), 0.047, 4.0) - 0.5)))
    # usure : dalles brisées ou seulement ébréchées, chacune lit un autre endroit du scan (la parallaxe des fissures n'est pas dans l'aperçu)
    spot = noise(flat, 3.1, 5.0, 0.65)
    worn = 1.0 - sharp
    torn = 1.0 - f["crack_share"]
    zone = f["harm"][0] + (f["harm"][1] - f["harm"][0]) * step(torn, torn + 0.35, S.math("FRACT", tone * 23.57))
    zone = (zone * (0.60 + 0.80 * noise(vec(px + 6.2, py + 6.2), 0.31, 4.0)) + 0.30 * worn).sat()
    cu, cv, _ = split(uvs(0))
    crack, chip, sx, sy = usure_lire(vec(cu * f["crack_tile"] + S.math("FRACT", tone * 37.31), cv * f["crack_tile"] - S.math("FRACT", tone * 71.93)), zone)
    rust = grease = pale = 0.0
    if joint:
        crack = chip = sx = sy = S.math("MULTIPLY", tone, 0.0)
    else:
        c = cmix(c, cscale(f["wear"], f["fresh"] * (0.55 + 0.45 * grey)), chip * f["chip"])
        c = cscale(c, 1.0 - crack * (1.0 - f["crack_dark"]))
        c = cmix(c, cscale(f["wear"], f["fresh"] * (0.55 + 0.45 * grey)), step(0.12, 0.45, S.math("SQRT", sx * sx + sy * sy)) * (1.0 - crack) * (1.0 - 0.6 * chip) * 0.6)
        share = 1.0 - f["casse_share"]
        torn_k = step(share, share + 0.25, S.math("FRACT", tone * 51.91)) * (0.65 + 0.9 * noise(vec(px + 3.3, py + 3.3), 0.19, 4.0)) * step(f["casse_calm"][0], f["casse_calm"][1], S.math("SQRT", px * px + py * py))
        ku, kv = cu + 7.0 * S.math("FRACT", tone * 37.31), cv - 7.0 * S.math("FRACT", tone * 71.93)
        bed, tone_k, kx, ky = casser(vec(ku / f["casse_m"], kv / f["casse_m"]), vec(ku * 0.42, kv * 0.42), torn_k.sat())
        c = cscale(cmix(c, cscale(f["wear"], f["casse_fond"] * (0.55 + 0.45 * grey)), bed), tone_k)
        sx, sy = sx * (1.0 - bed) + kx * (1.0 / f["lip"]), sy * (1.0 - bed) + ky * (1.0 / f["lip"])
        chip = S.math("MAXIMUM", chip, bed)
        _, flake, stain = planche("taches", cscale(vec(py, -1.0 * px), 0.155))
        where = noise(vec(px + 20.0, py + 20.0), 0.12, 4.0)
        grease = step(0.50, 0.74, stain) * step(0.44, 0.60, where)
        pale = (1.0 - step(0.20, 0.44, stain)) * (1.0 - step(0.40, 0.54, where))
        c = cscale(c, (1.0 - f["grease"] * grease) * (1.0 + f["pale"] * pale))
        rust = step(0.35, 0.75, flake * step(0.42, 0.62, noise(vec(px + 35.0, py + 35.0), 0.22, 4.0))) * 0.85
    c = cmix(c, cscale(f["wear"], grey), worn * step(0.35, 0.6, spot) * f["edge_wear"])
    # mousse des bords, suie autour des îlots et des feux
    edge = S.math("MAXIMUM", S.math("ABSOLUTE", px), S.math("ABSOLUTE", py))
    c = cmix(c, f["moss"], step(0.52, 0.7, spot * 0.5 + noise(flat, 0.45, 3.0) * 0.6) * step(f["moss_from"], f["moss_to"], edge) * 0.8)
    plate = groove = lip = 0.0
    if not DEBORDEMENT:
        plate, lip, groove, grime = mould(px, py)
        c = cscale(c, 1.0 - 0.45 * grime)
        c = cmix(c, cscale(cscale(vec(*look.MOULD["iron"]), 0.7 + 0.6 * macro), 0.75 + 0.5 * spot), plate)
        c = cmix(c, cscale(look.MOULD["rust"], 0.6 + 0.8 * spot), plate * rust)
        c = cscale(cmix(c, look.MOULD["lip"], lip), 1.0 - groove * look.MOULD["groove"])
    soot = 0.0
    spots = [(i["pos"], max(i["size"][0], i["size"][2]) * 0.5) for i in ARENA["islands"]["items"]]
    for (gx, gz), r in spots:
        dist = S.math("SQRT", S.math("POWER", px + gz, 2.0) + S.math("POWER", py + gx, 2.0))
        soot = S.math("MAXIMUM", soot, 1.0 - step(r * 0.7, r + 2.0, dist + (macro - 0.5) * 2.0))
    c = cmix(c, f["soot"], soot * 0.62 * (0.5 + 0.5 * spot))
    if joint:
        c = cmix(f["joint"], cscale(f["moss"], 0.8), step(0.45, 0.7, noise(flat, 0.6, 3.0)) * step(f["joint_moss_from"], f["joint_moss_to"], edge))
    # humidité : film satiné par plaques ; flaques rares, seulement vers les bords
    ring = step(f["puddle_from"], f["puddle_to"], edge)
    wet = step(0.38, 0.60, noise(flat, 0.21, 4.0, 0.6)) * f["wet_amount"] * (f["wet_centre"] + (1.0 - f["wet_centre"]) * ring)
    pud = step(0.600, 0.612, noise(vec(px + 17.0, py + 5.0), 0.30, 3.0) * (0.75 + 0.25 * ring) + (spot - 0.5) * 0.03) * step(0.35, 0.45, ring)
    c = cscale(c, (1.0 - wet * (1.0 - pud) * (1.0 - f["wet_dark"])) * (0.35 + 0.65 * ao))
    r = tex(f["tex"], "rough", uv, False)
    rough = f["rough"][0] + (f["rough"][1] - f["rough"][0]) * r
    ra, rb, rc = (S.math("FRACT", tone * k) for k in (37.31, 71.93, 113.17))   # hasards propres à la dalle
    rough = rough * (1.0 - f["slab_gloss"] + 1.5 * f["slab_gloss"] * rc)
    rough = rough + (f["rough_wet"] - rough) * wet
    rough = (rough + (f["puddle_rough"] - rough) * pud + (crack + chip) * f["harm_rough"] + 0.12 * pale - 0.05 * grease + (1.0 - sharp) * f["wear_rough"]).sat()
    if not DEBORDEMENT:
        dry = 1.0 - pud
        rough = rough + (look.MOULD["rough"] + 0.16 * spot - rough) * (plate * dry)
        rough = rough + (look.MOULD["lip_rough"] - rough) * (lip * dry)
        rough = rough + (0.9 - rough) * (groove * dry)
    bump = S.node("ShaderNodeBump", {"Strength": 0.7, "Distance": 0.014, "Height": 1.0 - groove})
    calm = (1.0 - pud) * (1.0 - plate) * f["lip"]
    S.put(bump.inputs["Normal"], penche(f["tex"], uv, f["normal"], 1.0 - pud, sx * calm, sy * calm))
    lean = cscale(vec(ra - 0.5, rb - 0.5), 2.0 * f["slab_tilt"] * (1.0 - pud))
    n = S.node("ShaderNodeVectorMath", {0: S(bump.outputs[0]), 1: lean}, operation="ADD")
    principled(c, rough, 0.0, S(S.node("ShaderNodeVectorMath", {0: S(n.outputs[0])}, operation="NORMALIZE").outputs[0]))


def emit(color, strength, alpha=None):
    e = S(S.node("ShaderNodeEmission", {0: color, 1: strength}).outputs[0])
    out = S.tree.nodes.new("ShaderNodeOutputMaterial")
    if alpha is None:
        S.put(out.inputs[0], e)
        return
    t = S(S.node("ShaderNodeBsdfTransparent").outputs[0])
    S.put(out.inputs[0], S(S.node("ShaderNodeMixShader", {0: alpha, 1: t, 2: e}).outputs[0]))


def add_emit(color, strength):
    """Émission additive (flammes)."""
    e = S(S.node("ShaderNodeEmission", {0: color, 1: strength}).outputs[0])
    t = S(S.node("ShaderNodeBsdfTransparent").outputs[0])
    S.put(S.tree.nodes.new("ShaderNodeOutputMaterial").inputs[0], S(S.node("ShaderNodeAddShader", {0: e, 1: t}).outputs[0]))


def material(name):
    mat = bpy.data.materials.get("F_" + name)
    if mat:
        return mat
    mat = bpy.data.materials.new("F_" + name)
    mat.use_nodes = True
    S.tree = mat.node_tree
    S.tree.nodes.clear()
    F = ARENA["forges"]
    u, v, _ = split(uvs(0)) if name not in look.SURFACES else (0, 0, 0)
    if name in look.SURFACES:
        surface(look.SURFACES[name], name)
    elif name in ("Dalle", "Joint", "DalleCour", "JointCour"):
        floor(name.startswith("Joint"))
    elif name in look.EMISSIVES:
        h, nits = look.court_emissives(court)["TubeCalme" if name == "Tube" else name] if DEBORDEMENT else look.EMISSIVES[name]
        emit(rgb(h), nits)
    elif name == "Gueule":
        fu = F["furnace"]
        n = noise(vec(u * 3.0, v * 1.1), 1.0, 4.0, 0.6, 0.6)
        hot = ((1.0 - step(0.0, 0.55, v)) * 0.5 + step(0.35, 0.7, n + 0.25 - v * 0.45) * 0.55).sat()
        side = step(0.0, 0.16, u) * step(0.0, 0.16, 1.0 - u) * step(0.0, 0.30, 1.0 - v)
        hot = hot * (0.15 + 0.85 * side)
        c = cmix(cmix(rgb(fu["molten_deep"]), rgb(fu["mouth_color"]), step(0.0, 0.6, hot)), rgb(fu["molten_core"]), step(0.6, 1.0, hot))
        emit(c, (0.1 + 1.1 * hot * hot) * fu["mouth_energy"] * RENDER["molten_nits_per_energy"] * RENDER["furnace_mouth_scale"])
    elif name in ("Braise", "Coulee", "Lueur"):
        pos = S(S.node("ShaderNodeNewGeometry").outputs["Position"])
        n = noise(pos, {"Braise": 5.0, "Lueur": 1.5}.get(name, 2.6), 5.0, 0.65, 1.2)
        hot, deep = (rgb(F["ember_color"]), rgb("#3A1405")) if name != "Coulee" else (rgb(F["furnace"]["mouth_color"]), rgb(F["furnace"]["molten_deep"]))
        k = step(0.38, 0.72, n)
        c = cmix(deep, hot, k)
        c = cmix(c, rgb(F["furnace"]["molten_core"]), step(0.62, 0.86, n))
        nits = {"Braise": RENDER["ember_emissive"], "Lueur": look.GLOW_NITS, "Gueule": F["furnace"]["mouth_energy"] * RENDER["molten_nits_per_energy"] * RENDER["furnace_mouth_scale"],
                "Coulee": F["furnace"]["run_energy"] * RENDER["molten_nits_per_energy"]}[name]
        emit(c, (0.05 + 0.95 * k) * nits * 0.35)
    elif name == "Flamme":
        # même recette que FLAMME_CODE (build_fonderie_kit.py), à un instant fixe ; v : 0 au pied dans Blender
        up = v
        x = (u - 0.5) * 2.0
        rnd = S(S.node("ShaderNodeObjectInfo").outputs["Random"])
        t = rnd * 40.0
        w = noise(vec(u * 2.2 + t, up * 1.6 - t), 1.0, 2.0) - 0.5
        n = noise(vec(u * 4.5 + w * 2.0 + t, up * 2.4 - t * 1.7), 1.0, 4.0, 0.6)
        body = 1.0 - S.math("ABSOLUTE", x + w * up * 2.3) / (1.0 - up * 0.62)
        a = step(0.0, 0.55, body - up * 0.55 + (n - 0.5) * 2.1) * (1.0 - step(0.72, 1.0, up)) * step(0.0, 0.06, up)
        core = step(0.45, 0.95, a * (1.15 - up))
        c = cmix(cmix(rgb(F["flame_deep"]), rgb(F["flame_colors"][0]), step(0.05, 0.6, a)), rgb(F["flame_colors"][1]), core)
        add_emit(c, a * look.EFFECTS["flame_nits"] * (0.35 + 0.65 * core))
    elif name == "Vapeur":
        layer = S.math("FLOOR", u * 0.9999)
        u = u - layer
        t = S(S.node("ShaderNodeObjectInfo").outputs["Random"]) * 50.0 + layer * 7.3
        w = noise(vec(u * 1.5 + t, v * 1.2 - t), 1.0, 2.0) - 0.5
        n = noise(vec(u * 2.6 + w * 1.4 + t, v * 2.4 - t), 1.0, 5.0, 0.6)
        x = (u - 0.5) * 2.0 - 0.35 * v
        wide = 0.22 + 0.55 * v
        a = (1.0 - step(0.0, 1.0, S.math("ABSOLUTE", x + w * 0.9) / wide)) * step(0.28, 0.80, n) * step(0.0, 0.10, v) * (1.0 - step(0.35, 1.0, v))
        d = S(S.node("ShaderNodeBsdfDiffuse", {0: look.EFFECTS["steam_albedo"]}).outputs[0])
        tr = S(S.node("ShaderNodeBsdfTranslucent", {0: look.EFFECTS["steam_albedo"]}).outputs[0])
        b = S(S.node("ShaderNodeMixShader", {0: 0.5, 1: d, 2: tr}).outputs[0])
        t0 = S(S.node("ShaderNodeBsdfTransparent").outputs[0])
        S.put(S.tree.nodes.new("ShaderNodeOutputMaterial").inputs[0], S(S.node("ShaderNodeMixShader", {0: a * look.EFFECTS["steam_alpha"], 1: t0, 2: b}).outputs[0]))
    else:
        emit((1, 0, 1), 1.0)
    return mat


# =====================================================================================================================
# Ciel (même fonction que CIEL_CODE), scène, lumières
# =====================================================================================================================
def sky_image(w=4096, h=2048):
    sk = ARENA["sky"]
    ang = math.radians(LIGHT["moon_rotation_deg"][0]), math.radians(LIGHT["moon_rotation_deg"][1])
    sun = np.array([math.cos(ang[0]) * math.sin(ang[1]), -math.sin(ang[0]), math.cos(ang[0]) * math.cos(ang[1])])
    # équirectangulaire de Blender : le centre regarde +X de Blender = -z de Godot (nord), u croissant vers -Y
    jj, ii = np.mgrid[0:h, 0:w]
    lon = -((ii + 0.5) / w - 0.5) * 2 * math.pi
    lat = ((jj + 0.5) / h - 0.5) * math.pi
    bx, by, bz = np.cos(lat) * np.cos(lon), np.cos(lat) * np.sin(lon), np.sin(lat)
    d = np.stack((-by, bz, -bx), -1)   # Blender (x, y, z) = (-gz, -gx, gy)
    fr = lambda x: x - np.floor(x)

    def nz(p):
        i, f = np.floor(p), fr(p)
        f = f * f * (3 - 2 * f)
        hh = lambda a, b: fr(np.sin((i[..., 0] + a) * 41.37 + (i[..., 1] + b) * 289.13) * 16743.17)
        return (hh(0, 0) * (1 - f[..., 0]) + hh(1, 0) * f[..., 0]) * (1 - f[..., 1]) + (hh(0, 1) * (1 - f[..., 0]) + hh(1, 1) * f[..., 0]) * f[..., 1]

    def fbm(p):
        """Nuages : bruit et bourrelets (|2 b - 1| : creux fins, dômes pleins), chaque octave tournée pour ne pas voir la grille."""
        s, a = 0.0, .5
        for _ in range(6):
            b = nz(p)
            s = s + a * (b * (1 - look.SKY["puff"]) + np.abs(b * 2 - 1) * look.SKY["puff"])
            p = np.stack((p[..., 0] * 1.62 - p[..., 1] * 1.21, p[..., 0] * 1.21 + p[..., 1] * 1.62), -1) + 3.7
            a *= look.SKY["rough"]
        return s

    def ss(a, b, x):
        t = np.clip((x - a) / (b - a), 0, 1)
        return t * t * (3 - 2 * t)
    mix = lambda a, b, t: a + (b - a) * t[..., None]
    C = {k: np.array(rgb(sk[k])) for k in ("zenith", "horizon", "cloud_lit", "cloud_dark", "ground", "sun_glow")}
    alt = d[..., 1]
    col = mix(C["horizon"], C["zenith"], ss(-.02, .55, alt))
    col = mix(col, C["ground"], 1 - ss(-.15, 0, alt))
    cuv = np.stack((d[..., 0], d[..., 2]), -1) / np.maximum(alt + look.SKY["flatten"], .04)[..., None] * sk["cloud_scale"] * look.SKY["scale"] + np.array([sk["cloud_offset"], sk["cloud_offset"] * .37])
    wc, ws, st, er = math.cos(math.radians(look.SKY["wind_deg"])), math.sin(math.radians(look.SKY["wind_deg"])), look.SKY["stretch"], look.SKY["erode"]
    cuv = np.stack(((cuv[..., 0] * wc + cuv[..., 1] * ws) / st, cuv[..., 1] * wc - cuv[..., 0] * ws), -1)   # le vent étire les bancs
    warp = np.stack((nz(cuv * .9 + 4.0), nz(cuv * .9 + 9.0)), -1) - .5
    cuv = cuv + warp * look.SKY["warp"]
    n, n2 = fbm(cuv), fbm(cuv * 2.3 + 11)
    thr = look.SKY["cut"] - sk["cover"] * .3
    body = n * (1.1 - er) + n2 * er
    c = ss(thr, thr + sk["cover_softness"] * look.SKY["soft"], body)
    toward = np.maximum(d @ sun, 0)
    c = c * (1 - look.SKY["moon_clear"] * ss(math.cos(math.radians(15)), math.cos(math.radians(3)), toward + (n - .5) * .03))
    # relief : différence de densité vers le soleil (ventres sombres, crêtes claires)
    s2 = np.array([sun[0], sun[2]]) / math.hypot(sun[0], sun[2]) * .22
    s2 = np.array([(s2[0] * wc + s2[1] * ws) / st, s2[1] * wc - s2[0] * ws])
    relief = np.clip((n - fbm(cuv + s2)) * look.SKY["relief"] + .5, 0, 1)
    belly = ss(thr + look.SKY["belly"][0], thr + look.SKY["belly"][1], body)   # nuage épais : ventre sombre
    lit = (.15 + .85 * relief) * (1 - look.SKY["belly"][2] * belly) * look.SKY["lit"] + toward ** 4 * .4
    col = mix(col, mix(C["cloud_dark"], C["cloud_lit"], np.clip(lit, 0, 1)), c * ss(-.01, .12, alt)) * look.SKY["gain"]
    col = col + C["sun_glow"] * (sk["sun_strength"] * (toward ** 420 * 1.1 + toward ** 24 * .8 + toward ** 5 * .25) * (1 - c * .5) * ss(-.01, .12, alt))[..., None]
    # liseré : bords minces des nuages traversés par la lune ; disque voilé, mers sombres
    col = col + C["cloud_lit"] * (look.SKY["edge"] * 4 * c * (1 - c) * (.25 + toward ** 3) * ss(-.01, .12, alt))[..., None]
    r = np.degrees(np.arccos(np.clip(d @ sun, -1, 1))) / look.SKY["moon_deg"]
    disc = (1 - ss(.93, 1.0, r)) * (1 - .72 * ss(.42, .62, nz(d[..., [0, 1]] * 75.0) * .65 + nz(d[..., [0, 1]] * 170.0) * .35)) * (1 - .35 * np.clip(r, 0, 1) ** 4)
    col = col + np.array(rgb(LIGHT["moon_color"])) * (look.SKY["moon_nits"] * disc * (1 - .85 * c))[..., None]
    return np.concatenate((col, np.ones((h, w, 1))), -1).astype(np.float32)


def import_glb(path):
    before = set(bpy.data.objects)
    bpy.ops.import_scene.gltf(filepath=path)
    return [o for o in bpy.data.objects if o not in before]


# Le Fantassin du jeu (Tripo, épée, lames), exporté par la même commande que pour Unreal ; chr_fantassin_anim.glb est l'ancien modèle.
HERO_GLB = os.path.expanduser("~/.cache/best-slayer/chr_fantassin_tripo_jeu.glb")
HERO_CLIP = "ual__Sword_Idle"


def hero_glb():
    if not os.path.exists(HERO_GLB):
        raise SystemExit("Fantassin du jeu absent. Après « godot --headless --path . --import » :\n"
                         "  godot --headless --path . -s unreal/tools/export_fantassin_glb.gd -- " + HERO_GLB)
    return HERO_GLB


def pose(objects, clip):
    """Fige l'armature sur la première image d'un clip du GLB (sinon : pose de repos, bras écartés)."""
    action = next((x for x in bpy.data.actions if x.name.startswith(clip)), None)
    rig = next((o for o in objects if o.type == "ARMATURE"), None)
    if not action or not rig:
        raise SystemExit("clip {} absent du modèle du héros".format(clip))
    data = rig.animation_data_create()
    for track in list(data.nla_tracks):
        data.nla_tracks.remove(track)
    data.action = action
    if len(action.slots):
        data.action_slot = action.slots[0]
    bpy.context.scene.frame_set(int(action.frame_range[0]))


def build_scene():
    bpy.ops.wm.read_factory_settings(use_empty=True)
    sc = bpy.context.scene
    tmp = tempfile.mkdtemp()
    glb, js = os.path.join(tmp, "kit.glb"), os.path.join(tmp, "p.json")
    with open(glb, "wb") as f:
        f.write(gzip.open(KIT).read())
    subprocess.run(["bash", os.path.join(HERE, "placements.sh"), js] + ["debordement"] * DEBORDEMENT, check=True)
    with open(js) as f:
        plan = json.load(f)
    if DEBORDEMENT:   # comme FBSDebordementLayout::Quiets : ni vapeur ni feu près des Fanaux (x de Godot = y d'Unreal)
        fanal = court["layout"]["fanal_x"] * 100
        near = {"vapeur": tame["steam_clear_m"], "flamme": tame["forge_cold_m"], "escarbilles": tame["forge_cold_m"], "Brazier": tame["forge_cold_m"]}
        for part in ("placements", "lights"):
            plan[part] = [p for p in plan[part] if math.hypot(p[1], abs(p[2]) - fanal) >= near.get(p[0], 0) * 100]
    kit = {o.name.split(".")[0]: o for o in import_glb(glb) if o.type == "MESH"}
    for o in kit.values():
        for i, m in enumerate(o.data.materials):
            if m.name.split(".")[0] not in ("Ciel", "Cendres", "Escarbilles"):
                o.data.materials[i] = material(m.name.split(".")[0])
        o.hide_render = True
    rng = random.Random(7)
    grains, froid = [], []
    for name, x, y, z, yaw, sx, sy, sz in plan["placements"]:
        M = Matrix.Translation((x / 100, -y / 100, z / 100)) @ Matrix.Rotation(-math.radians(yaw), 4, "Z") @ Matrix.Diagonal((sx, sy, sz, 1))
        if name == "ciel":
            continue
        if name in ("cendres", "escarbilles"):
            grains.append((name, M))
            continue
        o = bpy.data.objects.new("P_" + name, kit[name].data)
        if DEBORDEMENT and math.hypot(x, abs(y) - fanal) < tame["forge_cold_m"] * 100:   # comme ABSPvpArena::CoolForges
            for i, m in enumerate(kit[name].data.materials):
                if m.name in ("F_Gueule", "F_Braise", "F_Coulee"):
                    froid.append((o, i))
        o.matrix_world = M
        sc.collection.objects.link(o)
        if name.startswith(("chateau", "cheminee")) or name in ("flamme", "vapeur"):
            o.visible_shadow = False
    for o, i in froid:
        o.material_slots[i].link = "OBJECT"
        o.material_slots[i].material = material("Charbon")
    # porte du boss : modèle du jeu, Y du maillage vers la cour
    d = ARENA["boss_door"]
    x = -ARENA["half"] + 8 * (d["bay"] + 0.5)
    door = import_glb(os.path.join(REPO, "assets", "models", "environment", "env_porte_forge.glb"))
    P = Matrix.Translation((ARENA["half"] + d["z"], x, 0))   # côté nord : x du mur = -x de Godot
    P = P @ Matrix.Rotation(math.radians(90), 4, "Z")
    for o in door:
        if o.parent is None:
            o.matrix_world = P @ o.matrix_world
        if o.type == "MESH":
            for i, m in enumerate(o.data.materials):
                o.data.materials[i] = material("Rouille" if "ouill" in (m.name if m else "") else "Acier")
            if len(o.data.uv_layers) < 3:
                for _ in range(3 - len(o.data.uv_layers)):
                    o.data.uv_layers.new()
                for a, val in ((1, (0.9, 0.0)), (2, (1.0, 0.5))):
                    o.data.uv_layers[a].data.foreach_set("uv", val * len(o.data.loops))
                for a, n in enumerate(("UVMap", "UVMap.001", "UVMap.002")):
                    o.data.uv_layers[a].name = n
    lights(sc, plan["lights"])
    world(sc)
    return sc, grains, rng


def lights(sc, plan):
    def point(loc, color, cd, radius, shadow, reach, gloss):
        L = bpy.data.lights.new("L", "POINT")
        L.energy, L.color, L.shadow_soft_size = 4 * math.pi * cd, color, radius
        L.use_shadow = shadow
        # portée d'Unreal : fenêtre (1 - (d/R)^4)^2 sur la chute en 1/d²
        L.use_nodes = True
        S.tree = L.node_tree
        S.tree.nodes.clear()
        ray = S(S.node("ShaderNodeLightPath").outputs["Ray Length"])
        q = S.math("POWER", ray / reach, 4.0)
        win = S.math("POWER", (1.0 - q).sat(), 2.0)
        out = S.tree.nodes.new("ShaderNodeOutputLight")
        S.put(out.inputs[0], S(S.node("ShaderNodeEmission", {0: (1, 1, 1), 1: win}).outputs[0]))
        o = bpy.data.objects.new("L", L)
        o.location = loc
        o.visible_camera = o.visible_glossy = False
        sc.collection.objects.link(o)
        if gloss > 0:   # reflets : part `light_specular` (L->SpecularScale), par une lampe jumelle vue des seuls reflets
            G = L.copy()
            G.energy = L.energy * gloss
            g = bpy.data.objects.new("LReflets", G)
            g.location = loc
            g.visible_camera = g.visible_diffuse = g.visible_transmission = g.visible_volume_scatter = False
            sc.collection.objects.link(g)
    al, R = ARENA["alcoves"], RENDER
    fire = R["fire_source_radius_cm"] / 100
    fires = 0.0 if SANS_REFLETS else ARENA["forges"]["light_specular"]
    if SANS_REFLETS:
        al = dict(al, light_specular=0.0)
    spec = {
        "Brazier": (R["fire_color"], LIGHT["brazier_energy"] * R["brazier_cd_per_energy"], fire, True, LIGHT["brazier_range"]),
        "Focal": (R["fire_color"], LIGHT["focal_energy"] * R["focal_cd_per_energy"], fire, True, LIGHT["focal_range"]),
        "Alcove": (R["alcove_color"], al["light_energy"] * R["alcove_cd_per_energy"], 0.1, False, R.get("alcove_range_m", al["light_range"])),
        "Door": (R["door_color"], ARENA["boss_door"]["light_energy"] * R["door_cd_per_energy"], 0.1, False, al["light_range"]),
        "DoorSill": (R["door_color"], R["door_sill_energy"] * R["door_cd_per_energy"], 0.1, False, 5.0),
        "CourtFill": (R["bay_fill_color"], R["court_fill_cd"], 0.3, True, R["court_fill_range_m"]),
        "BayFill": (R["bay_fill_color"], R["bay_fill_cd"], 0.3, False, R["bay_fill_range_m"]),
    }
    for kind, x, y, z in plan:
        c, cd, rad, sh, reach = spec[kind]
        if cd > 0:
            point((x / 100, -y / 100, z / 100), rgb(c), cd, rad, sh, reach, {"Brazier": fires, "Focal": fires, "CourtFill": 0.0, "BayFill": 0.0}.get(kind, al["light_specular"]))
    sun = bpy.data.lights.new("Lune", "SUN")
    sun.energy = LIGHT["moon_energy"] * R["moon_lux_per_energy"]
    sun.color = rgb(LIGHT["moon_color"])
    sun.angle = math.radians(2 * 1.75)
    rx, ry = (math.radians(a) for a in LIGHT["moon_rotation_deg"][:2])
    g = Vector((-math.cos(rx) * math.sin(ry), math.sin(rx), -math.cos(rx) * math.cos(ry)))   # sens de la lumière, Godot
    o = bpy.data.objects.new("Lune", sun)
    o.rotation_mode = "QUATERNION"
    o.rotation_quaternion = Vector((-g.z, -g.x, g.y)).to_track_quat("-Z", "Y")
    sc.collection.objects.link(o)
    # part spéculaire de la lune (Moon->SpecularScale) : une lampe pour le diffus, une pour les reflets
    o.visible_glossy = False
    shine = sun.copy()
    shine.energy = sun.energy * R["moon_specular_scale"]
    p = bpy.data.objects.new("LuneReflets", shine)
    p.rotation_mode = "QUATERNION"
    p.rotation_quaternion = o.rotation_quaternion
    p.visible_diffuse = False
    sc.collection.objects.link(p)
    # contre-lumière des personnages seulement (presentation.json > character_fill, BSArenaStage::SpawnCharacterFill)
    cf = json.load(open(os.path.join(REPO, "unreal", "BestSlayer", "Data", "presentation.json"), encoding="utf-8"))["character_fill"]
    fill = bpy.data.lights.new("Personnages", "SUN")
    own = RENDER.get("character_fill_lux", -1.0)   # réglage de l'arène, sinon valeur commune (FBSArenaStage::ResolveCharacterFillLux)
    fill.energy, fill.color, fill.angle, fill.use_shadow = own if own >= 0 else cf["lux"], rgb(cf["color"]), 0.01, False
    q = bpy.data.objects.new("Personnages", fill)
    pitch = math.radians(cf["pitch_deg"])
    flat = Vector((g.z, g.x, 0)).normalized()   # opposée à la lune
    q.rotation_mode = "QUATERNION"
    q.rotation_quaternion = (flat * math.cos(pitch) + Vector((0, 0, math.sin(pitch)))).to_track_quat("-Z", "Y")
    CAST = bpy.data.collections.new("Figurants")
    q.light_linking.receiver_collection = CAST
    sc.collection.objects.link(q)
    # appoint dans le sens de la lune (character_key_lux), personnages seuls
    key = fill.copy()
    key.energy = RENDER.get("character_key_lux", 0.0)
    q2 = bpy.data.objects.new("PersonnagesFace", key)
    q2.rotation_mode = "QUATERNION"
    q2.rotation_quaternion = (-flat * math.cos(pitch) + Vector((0, 0, math.sin(pitch)))).to_track_quat("-Z", "Y")
    q2.light_linking.receiver_collection = CAST
    sc.collection.objects.link(q2)


def world(sc):
    img = bpy.data.images.new("ciel", 4096, 2048, float_buffer=True, is_data=True)
    img.pixels.foreach_set(sky_image().ravel())
    img.pack()
    w = sc.world = bpy.data.worlds.new("w")
    w.use_nodes = True
    S.tree = w.node_tree
    S.tree.nodes.clear()
    env = S(S.node("ShaderNodeTexEnvironment", image=img).outputs[0])
    cam = S(S.node("ShaderNodeLightPath").outputs["Is Camera Ray"])
    k = LIGHT["physique"]["sky_energy"] * RENDER["sky_light_per_energy"]
    bg = S(S.node("ShaderNodeBackground", {0: env, 1: k + (1.0 - k) * cam}).outputs[0])
    S.put(S.tree.nodes.new("ShaderNodeOutputWorld").inputs[0], bg)


def camera(hero, yaw, pitch):
    """Caméra de jeu : champ 102° en largeur, pivot 1,6 m, recul 3,9 m, épaule 1,1 m."""
    a = math.radians(yaw)
    fwd = Vector((math.cos(a), -math.sin(a), 0))
    right = Vector((-math.sin(a), -math.cos(a), 0))
    p = math.radians(pitch)
    look_dir = fwd * math.cos(p) + Vector((0, 0, math.sin(p)))
    pivot = Vector((-hero[1], -hero[0], 1.6)) + right * 1.1
    return pivot - look_dir * 3.9, look_dir, right


def place_grains(sc, grains, eye, view, right):
    """Cendres et escarbilles à un instant : même mouvement que GRAINS_CODE, dépliés face à la caméra."""
    up = right.cross(view)
    for o in [o for o in bpy.data.objects if o.name.startswith("G_")]:
        bpy.data.objects.remove(o)
    specs = {a["node"]: a for a in LIGHT["atmosphere"]}
    rng = random.Random(3)
    for kind, mat, spec in (("cendres", "G_Cendre", specs["Cendres"]), ("escarbilles", "G_Etincelle", specs["Escarbilles"])):
        V, F = [], []
        for name, M in grains:
            if name != kind:
                continue
            for _ in range(320 if kind == "cendres" else 20):
                r = [rng.random() for _ in range(4)]
                if kind == "cendres":
                    p = Vector((rng.uniform(-26, 26), rng.uniform(-26, 26), rng.uniform(0, 12)))
                    s = spec["size"] * (0.5 + 0.7 * r[2])
                else:
                    age = r[0]
                    rise = spec["drift"][1] * spec["lifetime"] * age * (0.6 + 0.8 * r[1])
                    p = M.translation + Vector((math.sin(age * 9 + r[2] * 6) * 0.5 * age + (r[2] - .5) * 1.6 * age, math.cos(age * 8 + r[3] * 6) * 0.5 * age + (r[3] - .5) * 1.6 * age, rise))
                    s = spec["size"] * (1 - age) * (0.5 + 0.6 * r[3])
                b = len(V)
                h = s * 0.5
                V += [p + right * (h * x) + up * (h * y) for x, y in ((-1, -1), (1, -1), (1, 1), (-1, 1))]
                F.append((b, b + 1, b + 2, b + 3))
        me = bpy.data.meshes.new("G_" + kind)
        me.from_pydata(V, [], F)
        me.uv_layers.new(name="UVMap").data.foreach_set("uv", [0, 0, 1, 0, 1, 1, 0, 1] * len(F))
        m = bpy.data.materials.get(mat)
        if not m:
            m = bpy.data.materials.new(mat)
            m.use_nodes = True
            S.tree = m.node_tree
            S.tree.nodes.clear()
            q = split(uvs(0))
            disc = 1.0 - step(0.35, 1.0, S.math("SQRT", S.math("POWER", q[0] * 2.0 - 1.0, 2.0) + S.math("POWER", q[1] * 2.0 - 1.0, 2.0)))
            if kind == "cendres":
                d = S(S.node("ShaderNodeBsdfDiffuse", {0: rgb(spec["color"])}).outputs[0])
                t0 = S(S.node("ShaderNodeBsdfTransparent").outputs[0])
                S.put(S.tree.nodes.new("ShaderNodeOutputMaterial").inputs[0], S(S.node("ShaderNodeMixShader", {0: disc * spec["alpha"], 1: t0, 2: d}).outputs[0]))
            else:
                emit(rgb(spec["color"]), look.EFFECTS["spark_nits"], disc)
        me.materials.append(m)
        o = bpy.data.objects.new("G_" + kind, me)
        o.visible_shadow = False
        sc.collection.objects.link(o)


def marks(sc, hero, yaw, shown):
    """Repères d'arrivée (BSMatchMarker.cpp > Spawn, Crest) : Pétard de vague, Meute adverse, envoi allié, juste avant la sortie."""
    for o in [o for o in bpy.data.objects if o.get("repere")]:
        bpy.data.objects.remove(o)
    if not shown:
        return
    pal = dict(load("assets", "data", "pvp.json")["modes"]["debordement"]["colors"], petard="#FF8C1A")   # BSVfxDanger::Arrival
    a = math.radians(yaw)

    def cone(at, size, z, up, color, glow, disc=False, lean=(0, 0)):
        bpy.ops.mesh.primitive_cone_add(vertices=32, radius1=0.5, radius2=0.5 if disc else 0, depth=1)
        o = bpy.context.object
        o["repere"] = True
        o.scale = [v / 100 for v in size]
        o.rotation_euler = (math.radians(lean[0]) + (0 if up else math.pi), math.radians(lean[1]), 0)
        o.location = (-at[1], -at[0], z / 100)
        m = bpy.data.materials.new("Repere")
        m.use_nodes = True
        S.tree = m.node_tree
        S.tree.nodes.clear()
        emit(rgb(color), glow * 0.42)
        o.data.materials.append(m)

    for d, s, color, sign in ((9, -5.0, pal["petard"], None), (9, 0.6, pal["enemy"], "adverse"), (11, 1.6, pal["enemy"], "adverse"), (10.5, -0.8, pal["enemy"], "adverse"), (12.5, 0.4, pal["enemy"], "adverse"), (9, 5.6, pal["ally"], "allie")):
        at = (hero[0] + math.sin(a) * d + math.cos(a) * s, hero[1] - math.cos(a) * d + math.sin(a) * s)
        for dx, dy, size, z, k, lean in ((0, 0, (26, 26, 150), 75, 9, (4, -5)), (24, 26, (17, 17, 92), 46, 7, (-9, 11)), (-22, -24, (15, 15, 70), 35, 7, (10, -14))):
            cone((at[0] + dx / 100, at[1] + dy / 100), size, z, True, color, k * 1.4, lean=lean)
        if sign == "adverse":
            cone(at, (58, 58, 46), 263, True, color, 2.6)
            cone(at, (58, 58, 46), 217, False, color, 2.6)
        elif sign:
            cone(at, (56, 56, 34), 261, True, color, 2.6, True)
            cone(at, (56, 56, 50), 219, False, color, 2.6)


def actors(sc, hero, yaw, foes):
    """Héros et ennemis du jeu, à l'échelle : lisibilité des silhouettes et des pieds sur le sol."""
    for o in [o for o in bpy.data.objects if o.get("figurant")]:
        o.hide_render = True

    def put(path, height, at, face, key):
        got = [o for o in bpy.data.objects if o.get("figurant") == key]
        if not got:
            got = import_glb(path)
            if key == "hero":
                pose(got, HERO_CLIP)
            for o in got:
                o["figurant"] = key
                if o.type == "MESH":
                    bpy.data.collections["Figurants"].objects.link(o)
        for o in got:
            o.hide_render = o.type != "MESH" or o.name.startswith("Icosphere")
        dg = bpy.context.evaluated_depsgraph_get()
        roots = [o for o in got if o.parent is None]
        for o in roots:
            if "base" not in o:
                o["base"] = [c for row in o.matrix_world for c in row]
            b = o["base"]
            o.matrix_world = Matrix((b[0:4], b[4:8], b[8:12], b[12:16]))
        dg.update()
        zs = [(o.evaluated_get(dg).matrix_world @ Vector(c)).z for o in got if not o.hide_render for c in o.evaluated_get(dg).bound_box]
        k = height / (max(zs) - min(zs))
        T = Matrix.Translation((-at[1], -at[0], -min(zs) * k)) @ Matrix.Rotation(math.radians(90 - face), 4, "Z") @ Matrix.Scale(k, 4)
        for o in roots:
            o.matrix_world = T @ o.matrix_world
    mod = os.path.join(REPO, "assets", "models")
    put(hero_glb(), 1.86, hero, yaw, "hero")
    if foes:
        a = math.radians(yaw)
        f, r = (math.sin(a), -math.cos(a)), (math.cos(a), math.sin(a))
        at = lambda d, s: (hero[0] + f[0] * d + r[0] * s, hero[1] + f[1] * d + r[1] * s)
        for name, h, d, s in (("faucheur", 2.0, 7, 3.6), ("tireur", 1.7, 13, -4.5), ("tank", 2.6, 11, 1.0), ("petard", 1.1, 6, -3.2)):
            own = os.path.join(REPO, "unreal", "tools", "props", "enm_{}_tripo_rig.glb".format(name))   # refaits pour Unreal
            put(own if os.path.exists(own) else os.path.join(mod, "enemies", os.path.basename(own)), h, at(d, s), yaw + 180, name)


# =====================================================================================================================
# Image : brouillard, exposition, courbe du film d'Unreal, étalonnage
# =====================================================================================================================
def film(x):
    """Courbe du film d'Unreal (FilmSlope .88, FilmToe .55, FilmShoulder .26, FilmBlackClip 0, FilmWhiteClip .04), en AP1."""
    A = np.array([[0.61312, 0.33952, 0.04737], [0.07019, 0.91636, 0.01345], [0.02062, 0.10957, 0.86961]])
    L = np.array([0.27223, 0.67408, 0.05369])
    c = np.maximum(x @ A.T, 0)
    y = c @ L
    c = np.maximum(y[..., None] + (c - y[..., None]) * 0.96, 1e-6)
    slope, toe, sh, white = .88, .55, .26, .04
    ts, ss = 1 - toe, 1 + white - sh
    bt = .18 / ts - 1
    tm = math.log10(.18) - .5 * math.log((1 + bt) / (1 - bt)) * (ts / slope)
    sm = (1 - toe) / slope - tm
    shm = sh / slope - sm
    lc = np.log10(c)
    st = slope * (lc + sm)
    toe_c = np.where(lc < tm, 2 * ts / (1 + np.exp(-2 * slope / ts * (lc - tm))), st)
    sh_c = np.where(lc > shm, 1 + white - 2 * ss / (1 + np.exp(2 * slope / ss * (lc - shm))), st)
    t = np.clip((lc - tm) / (shm - tm), 0, 1)
    t = (3 - 2 * (1 - t if shm < tm else t)) * (1 - t if shm < tm else t) ** 2
    o = np.maximum(toe_c + (sh_c - toe_c) * t, 0)
    y = o @ L
    o = y[..., None] + (o - y[..., None]) * 0.93
    return np.clip(o @ np.linalg.inv(A).T, 0, 1)


def develop(exr, png, eye, fwd, right):
    import OpenEXR
    from PIL import Image
    from scipy.ndimage import gaussian_filter
    ch = {}
    for p in OpenEXR.File(exr).parts:
        for k, v in p.channels.items():
            ch[k] = v.pixels
    img = ch["ViewLayer.Combined"][..., :3].astype(np.float64)
    z = ch["ViewLayer.Depth.Z"].astype(np.float64)
    h, w = z.shape
    # brouillard de hauteur exponentiel d'Unreal, couleur explicite
    up = np.array(right.cross(fwd))
    t = math.tan(math.radians(CHAMP / 2))
    xs, ys = np.meshgrid((np.arange(w) + .5) / w * 2 - 1, (1 - (np.arange(h) + .5) / h * 2) * h / w)
    ray = np.array(fwd)[None, None] + np.array(right)[None, None] * (xs * t)[..., None] + up[None, None] * (ys * t)[..., None]
    n = np.linalg.norm(ray, axis=-1)
    sky = z > 1e5
    dist = np.where(sky, RENDER.get("fog_sky_distance_m", 900.0), z * (1.0 if z[~sky].min() < 0 else n * 1.0))
    dens = LIGHT["fog_density"] * RENDER["fog_density_scale"]
    fall = RENDER["fog_height_falloff"] * 0.1   # par mètre
    dz = ray[..., 2] / n * dist
    k = fall * dz
    height = np.where(np.abs(k) < 1e-3, math.log(2) * 1.0, (1 - np.exp2(-np.clip(k, -30, 60))) / np.where(np.abs(k) < 1e-3, 1, k))
    height = np.where(np.abs(k) < 1e-3, math.log(2), height)
    f = np.exp2(-dens * 0.1 * dist * np.exp2(-fall * eye.z) * height)
    f = np.maximum(f, 1 - RENDER.get("fog_max_opacity", 1.0))[..., None]
    fog = np.array(rgb(RENDER.get("fog_color", GRADE.get("fog_color", "#3B3E44")))) * RENDER.get("fog_luminance", 1.0)
    img = img * f + fog * (1 - f)
    img *= 2 ** RENDER["exposure_ev100"]
    # halo : somme de flous, dosée comme BloomIntensity
    b = np.minimum(img, 60)
    glow = sum(np.stack([gaussian_filter(b[..., c], w * s) for c in range(3)], -1) * k for s, k in ((.003, .35), (.012, .14), (.04, .05)))
    img = img + glow * LIGHT["glow_intensity"] * RENDER.get("bloom_scale", 1.0) * 0.35
    img = img * (1 - LIGHT["vignette_alpha"] * 1.25 * 0.35 * ((xs ** 2 + ys ** 2)[..., None]))
    # contraste et saturation du post-traitement (autour de 0,18), puis courbe du film et sRGB
    y = (img @ np.array([.2722, .6741, .0537]))[..., None]
    img = np.maximum(y + (img - y) * RENDER.get("grade_saturation", 1.0), 0)
    img = (img / .18) ** RENDER.get("grade_contrast", 1.0) * .18
    o = film(img)
    o = np.where(o <= .0031308, o * 12.92, 1.055 * np.maximum(o, 1e-9) ** (1 / 2.4) - .055)
    stops = GRADE.get("s_stops")
    if stops and RENDER.get("grade_curve", 0.0) > 0:
        g = np.empty_like(o)
        for c in range(3):
            g[..., c] = np.interp(o[..., c], [s[0] for s in stops], [int(s[1][1 + 2 * c:3 + 2 * c], 16) / 255 for s in stops])
        o = o + (g - o) * RENDER["grade_curve"]
    Image.fromarray((np.clip(o, 0, 1) * 255 + .5).astype(np.uint8)).save(png)
    Y = o @ np.array([.2126, .7152, .0722])
    q = Y[int(h * .62):, int(w * .30):int(w * .95)]
    s = lambda a: (a.max(-1) - a.min(-1)) / np.maximum(a.max(-1), 1e-6)
    return "luminance {:.3f}, noirs (< 0,03) {:.1%}, sol proche {:.3f}, saturation du ciel {}".format(
        Y.mean(), (Y < .03).mean(), q.mean(), "{:.2f}".format(float(s(o[sky]).mean())) if sky.mean() > .002 else "hors champ")


def horde(sc, grains, co, a):
    from PIL import Image
    import OpenEXR
    sc.view_layers[0].use_pass_object_index = True
    sc.view_layers[0].use_pass_position = bool(a.fond)
    sc.view_layers[0].use_pass_diffuse_color = sc.view_layers[0].use_pass_glossy_color = True
    crowd = foule.Crowd(ARENA["half"])
    if foule.rim("fonderie"):   # le contour remplace l'appoint fixe (BSArenaStage::SpawnCharacterFill)
        for o in [o for o in bpy.data.objects if o.name.startswith("Personnages")]:
            bpy.data.objects.remove(o)
    for name in a.vues or foule.MAIN:
        eye, fwd, right = camera(*foule.spot(name), foule.PITCH)
        co.location, co.rotation_mode, co.rotation_quaternion = eye, "QUATERNION", fwd.to_track_quat("-Z", "Y")
        crowd.show(name)
        foule.follow_lights(crowd, fwd, foule.rim("fonderie"), lambda c: rgb(c))
        place_grains(sc, grains, eye, fwd, right)
        exr, png = os.path.join(tempfile.mkdtemp(), "v.exr"), os.path.join(a.dossier, "foule_fonderie_{}.png".format(name))
        sc.render.filepath, c = exr, sc.cycles

        def numbers():
            full = c.samples, c.use_denoising, c.max_bounces
            c.samples, c.use_denoising, c.max_bounces = 1, False, 0
            bpy.ops.render.render(write_still=True)
            c.samples, c.use_denoising, c.max_bounces = full
            return next(np.array(v.pixels) for p in OpenEXR.File(exr).parts for k, v in p.channels.items() if "Index" in k and "aterial" not in k)
        index, boss_seen = crowd.seen(numbers)
        bpy.ops.render.render(write_still=True)
        develop(exr, png, eye, fwd, right)
        ch = {k: v.pixels for p in OpenEXR.File(exr).parts for k, v in p.channels.items()}
        own = sum(next(v for k, v in ch.items() if w in k)[..., :3] for w in ("Diffuse Color", "Glossy Color"))
        m = foule.measure(np.asarray(Image.open(png).convert("RGB"), "f") / 255, index, own, crowd.who, crowd.ranks, boss_seen, crowd.ghost)
        foule.record(os.path.join(a.dossier, "mesures.json"), "fonderie_" + name, m)
        if a.fond:
            at = np.dstack([next(v for k, v in ch.items() if k.endswith("Position." + c)) for c in "XYZ"])
            foule.backdrop(a.fond, crowd, np.asarray(Image.open(png).convert("RGB"), "f") / 255, at, index, eye, fwd, *foule.spot(name))
        print(foule.tell("fonderie " + name, m), flush=True)


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("dossier")
    ap.add_argument("vues", nargs="*")
    ap.add_argument("--taille", default="960x540")
    ap.add_argument("--ech", type=int, default=48)
    ap.add_argument("--blend")
    ap.add_argument("--debordement", action="store_true", help="grande cour du PvP (sans son mobilier : mur central, Fanaux, bannières)")
    ap.add_argument("--sans-reflets", action="store_true", help="sans les reflets des lampes (contrôle R40)")
    ap.add_argument("--foule", action="store_true", help="30 ennemis, un boss et le héros (vues de foule.py), avec la mesure de l'image")
    ap.add_argument("--fond", help="avec --foule : fond d'une mêlée pour aaa-preview (BS_FOND), dernière vue demandée")
    ap.add_argument("--sans-ennemis", action="store_true", help="sans les ennemis (mesure de leur contraste avec le fond)")
    a = ap.parse_args()
    sc, grains, _ = build_scene()
    w, h = (int(v) for v in a.taille.split("x"))
    sc.render.engine = "CYCLES"
    c = sc.cycles
    c.samples, c.use_denoising, c.denoiser = a.ech, True, "OPENIMAGEDENOISE"
    c.max_bounces, c.diffuse_bounces, c.glossy_bounces, c.transparent_max_bounces = 4, 3, 2, 12
    c.caustics_reflective = c.caustics_refractive = False
    c.sample_clamp_indirect = 3.0
    c.use_light_tree = True
    sc.render.resolution_x, sc.render.resolution_y = w, h
    sc.render.use_persistent_data = True
    if hasattr(sc.render.image_settings, "media_type"):   # Blender 5
        sc.render.image_settings.media_type = "MULTI_LAYER_IMAGE"
    sc.render.image_settings.file_format = "OPEN_EXR_MULTILAYER"
    sc.view_layers[0].use_pass_z = True
    cam = bpy.data.cameras.new("cam")
    cam.sensor_width, cam.angle, cam.clip_end = 36, math.radians(CHAMP), 3000
    co = bpy.data.objects.new("cam", cam)
    sc.collection.objects.link(co)
    sc.camera = co
    os.makedirs(a.dossier, exist_ok=True)
    if a.foule:
        horde(sc, grains, co, a)
        return
    for name in a.vues or VIEWS:
        hero, yaw, pitch, foes = VIEWS[name]
        eye, fwd, right = camera(hero, yaw, pitch)
        co.location = eye
        co.rotation_mode = "QUATERNION"
        co.rotation_quaternion = fwd.to_track_quat("-Z", "Y")
        actors(sc, hero, yaw, foes and not SANS_ENNEMIS)
        marks(sc, hero, yaw, name == "envois")
        place_grains(sc, grains, eye, fwd, right)
        exr = os.path.join(tempfile.mkdtemp(), "v.exr")
        sc.render.filepath = exr
        bpy.ops.render.render(write_still=True)
        print(name, ":", develop(exr, os.path.join(a.dossier, name + ".png"), eye, fwd, right), flush=True)


if __name__ == "__main__":
    main()
