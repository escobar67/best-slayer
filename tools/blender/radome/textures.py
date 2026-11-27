"""Textures du Radôme 12 cuites dans Blender (2026-11-26) : matériaux procéduraux (nœuds Cycles) cuits en jeux PBR
tuilables (albédo sRGB, normale OpenGL, rugosité), 1024 px (2048 pour le dôme et le béton), d'après la planche design/art/PNG/arene_radome_12_jour.png.

Chaque matériau est un graphe de nœuds Blender (bruit, Voronoï, briques, rampes de couleur) ; l'albédo, la rugosité et
la hauteur sont cuits en émission sur un plan (aucune lumière ne se mélange à la couleur), puis numpy rend l'image
tuilable (fondu avec sa copie décalée d'une demi-tuile) et calcule la normale depuis la hauteur.

Lancement (bpy en module Python, sans interface) :
    python3 tools/blender/radome/textures.py [nom ...]      # tous si aucun nom
Sortie : assets/textures/radome/<nom>_albedo.png, <nom>_normal.png, <nom>_rough.png
"""
import os
import sys

import bpy
import numpy as np

ROOT = os.path.abspath(os.path.join(os.path.dirname(__file__), "..", "..", ".."))
OUT = os.path.join(ROOT, "assets", "textures", "radome")
SIZE = 1024
BAKE = 2048  # cuisson plus grande, réduite ensuite (anticrénelage)
## Surfaces vues de près (dôme, béton) : 2048 px (rendu « AAA », 2026-11-27), cuites en 4096
SIZES = {"panel": 2048, "concrete": 2048}


# --- Outils de graphe --------------------------------------------------------------------------------------------

class G:
    """Petit constructeur de graphe : G(nt).noise(scale=4) etc. Chaque méthode renvoie la sortie utile."""

    def __init__(self, nt):
        self.nt = nt
        self.coord = nt.nodes.new("ShaderNodeTexCoord").outputs["UV"]

    def node(self, kind, **props):
        n = self.nt.nodes.new(kind)
        for k, v in props.items():
            if k in n.inputs:
                n.inputs[k].default_value = v
            else:
                setattr(n, k, v)
        return n

    def link(self, a, b):
        self.nt.links.new(a, b)

    def vec(self, scale=(1, 1, 1), offset=(0, 0, 0)):
        m = self.node("ShaderNodeMapping")
        m.inputs["Scale"].default_value = scale
        m.inputs["Location"].default_value = offset
        self.link(self.coord, m.inputs["Vector"])
        return m.outputs["Vector"]

    def warp(self, scale=3.0, amount=0.15, base=None):
        """Coordonnées déformées par un bruit (casse la régularité des Voronoï)."""
        n = self.node("ShaderNodeTexNoise", **{"Scale": scale, "Detail": 4.0})
        self.link(base if base is not None else self.coord, n.inputs["Vector"])
        off = self.node("ShaderNodeVectorMath", operation="SCALE")
        self.link(n.outputs["Color"], off.inputs[0])
        off.inputs["Scale"].default_value = amount
        add = self.node("ShaderNodeVectorMath", operation="ADD")
        self.link(base if base is not None else self.coord, add.inputs[0])
        self.link(off.outputs["Vector"], add.inputs[1])
        return add.outputs["Vector"]

    def speckle(self, scale, threshold):
        """Points fins (granulats, gravier) : 1 là où un bruit très fin dépasse le seuil."""
        return self.math("GREATER_THAN", self.noise(scale, 2.0, 0.5), threshold)

    def noise(self, scale=4.0, detail=8.0, rough=0.55, vec=None, distortion=0.0):
        n = self.node("ShaderNodeTexNoise", **{"Scale": scale, "Detail": detail, "Roughness": rough,
                                               "Distortion": distortion})
        self.link(vec if vec is not None else self.coord, n.inputs["Vector"])
        return n.outputs["Fac"]

    def voronoi(self, scale=10.0, feature="F1", out="Distance", vec=None, randomness=1.0):
        n = self.node("ShaderNodeTexVoronoi", feature=feature, **{"Scale": scale, "Randomness": randomness})
        self.link(vec if vec is not None else self.coord, n.inputs["Vector"])
        return n.outputs[out]

    def ramp(self, fac, stops):
        """stops : [(position, (r, g, b, a)), ...] ; renvoie la couleur."""
        r = self.node("ShaderNodeValToRGB")
        el = r.color_ramp.elements
        el[0].position, el[0].color = stops[0]
        el[1].position, el[1].color = stops[-1]
        for pos, col in stops[1:-1]:
            e = el.new(pos)
            e.color = col
        self.link(fac, r.inputs["Fac"])
        return r.outputs["Color"]

    def math(self, op, a, b=0.0, clamp=False):
        m = self.node("ShaderNodeMath", operation=op, use_clamp=clamp)
        for i, v in enumerate((a, b)):
            if isinstance(v, (int, float)):
                m.inputs[i].default_value = v
            else:
                self.link(v, m.inputs[i])
        return m.outputs["Value"]

    def mix(self, fac, a, b, blend="MIX"):
        m = self.node("ShaderNodeMix", data_type="RGBA", blend_type=blend)
        for sock, v in ((m.inputs[0], fac), (m.inputs[6], a), (m.inputs[7], b)):
            if isinstance(v, (int, float)):
                sock.default_value = v
            elif isinstance(v, tuple):
                sock.default_value = v
            else:
                self.link(v, sock)
        return m.outputs[2]


def rgb(r, g, b):
    return (r, g, b, 1.0)


# --- Matériaux (chacun renvoie albédo, rugosité, hauteur) ------------------------------------------------------

def concrete(g):
    """Béton coffré gris froid : pores, joints de banches, coulures, nuances."""
    base = g.noise(5.0, 10.0, 0.6)
    big = g.noise(1.2, 4.0, 0.5)
    col = g.ramp(base, [(0.3, rgb(0.34, 0.35, 0.35)), (0.5, rgb(0.45, 0.46, 0.46)), (0.75, rgb(0.55, 0.55, 0.54))])
    grain = g.noise(180.0, 2.0, 0.5)
    col = g.mix(0.35, col, g.ramp(grain, [(0.3, rgb(0.3, 0.3, 0.3)), (0.7, rgb(0.62, 0.62, 0.6))]), "OVERLAY")
    col = g.mix(g.math("MULTIPLY", big, 0.5), col, rgb(0.3, 0.3, 0.29), "MULTIPLY")
    streak = g.noise(3.0, 6.0, 0.6, vec=g.vec((6.0, 0.4, 1.0)))
    col = g.mix(g.math("GREATER_THAN", streak, 0.62), col, rgb(0.26, 0.26, 0.24))
    pores = g.voronoi(90.0)
    pore = g.math("LESS_THAN", pores, 0.12)
    col = g.mix(g.math("MULTIPLY", pore, 0.7), col, rgb(0.18, 0.18, 0.17))
    brick = g.node("ShaderNodeTexBrick", offset=0.0, **{"Scale": 2.0, "Mortar Size": 0.004, "Brick Width": 1.0,
                                                         "Row Height": 0.5})
    g.link(g.coord, brick.inputs["Vector"])
    joint = g.math("SUBTRACT", 1.0, brick.outputs["Fac"])
    col = g.mix(g.math("MULTIPLY", joint, 0.6), col, rgb(0.2, 0.2, 0.19))
    # trous de banches en grille régulière, efflorescences blanchâtres, fissures fines
    tie = g.node("ShaderNodeTexBrick", offset=0.5, **{"Scale": 8.0, "Mortar Size": 0.0, "Brick Width": 1.0, "Row Height": 1.0})
    g.link(g.coord, tie.inputs["Vector"])
    tie_d = g.voronoi(8.0, randomness=0.0)
    hole = g.math("LESS_THAN", tie_d, 0.028)
    col = g.mix(g.math("MULTIPLY", hole, 0.8), col, rgb(0.2, 0.2, 0.19))
    eff = g.math("MULTIPLY", g.math("GREATER_THAN", g.noise(2.0, 6.0, 0.6, vec=g.vec((3.0, 0.6, 1.0), (2, 5, 0))), 0.6), 0.35)
    col = g.mix(eff, col, rgb(0.66, 0.66, 0.63))
    crack = g.math("MULTIPLY", g.math("LESS_THAN", g.voronoi(1.8, feature="DISTANCE_TO_EDGE", vec=g.warp(5.0, 0.06)), 0.0035),
                   g.math("GREATER_THAN", g.noise(1.2, 3.0, 0.5, vec=g.vec(offset=(6, 1, 0))), 0.55))
    col = g.mix(g.math("MULTIPLY", crack, 0.55), col, rgb(0.16, 0.16, 0.15))
    rough = g.math("ADD", 0.82, g.math("MULTIPLY", base, 0.15))
    height = g.math("SUBTRACT", g.math("ADD", g.math("MULTIPLY", base, 0.4), g.math("MULTIPLY", grain, 0.25)),
                    g.math("ADD", g.math("ADD", g.math("MULTIPLY", pore, 0.5), joint), g.math("ADD", hole, crack)))
    return col, rough, height


def asphalt(g):
    """Asphalte usé : liant sombre, granulats clairs et sombres, raccords plus clairs, fissures fines ramifiées."""
    tone = g.noise(2.0, 6.0, 0.5)
    col = g.ramp(tone, [(0.3, rgb(0.17, 0.17, 0.17)), (0.7, rgb(0.25, 0.245, 0.24))])
    light = g.speckle(260.0, 0.62)
    dark = g.speckle(220.0, 0.64)
    col = g.mix(g.math("MULTIPLY", light, 0.8), col, rgb(0.46, 0.45, 0.43))
    col = g.mix(g.math("MULTIPLY", dark, 0.8), col, rgb(0.07, 0.07, 0.07))
    patch = g.noise(0.8, 3.0, 0.4)
    col = g.mix(g.math("MULTIPLY", g.math("GREATER_THAN", patch, 0.62), 0.45), col, rgb(0.31, 0.31, 0.3))
    crack = g.voronoi(2.2, feature="DISTANCE_TO_EDGE", vec=g.warp(4.0, 0.08))
    crackl = g.math("LESS_THAN", crack, 0.0025)
    cr = g.math("MULTIPLY", crackl, g.math("GREATER_THAN", g.noise(1.5, 2.0, 0.5), 0.5))
    col = g.mix(cr, col, rgb(0.05, 0.05, 0.05))
    rough = g.math("ADD", 0.78, g.math("MULTIPLY", tone, 0.15))
    height = g.math("SUBTRACT", g.math("ADD", g.math("MULTIPLY", light, 0.5), g.math("MULTIPLY", tone, 0.3)),
                    g.math("ADD", g.math("MULTIPLY", dark, 0.3), cr))
    return col, rough, height


def panel(g):
    """Peinture blanc cassé des panneaux du dôme : écaillures sur apprêt rouillé, crasse, coulures, lichen."""
    base = g.noise(3.0, 8.0, 0.55)
    col = g.ramp(base, [(0.3, rgb(0.66, 0.64, 0.58)), (0.6, rgb(0.78, 0.76, 0.7)), (0.85, rgb(0.84, 0.82, 0.77))])
    grime = g.noise(4.0, 10.0, 0.6, vec=g.vec((3.0, 0.35, 1.0)))
    col = g.mix(g.math("MULTIPLY", g.math("GREATER_THAN", grime, 0.58), 0.6), col, rgb(0.42, 0.4, 0.34))
    chip_n = g.noise(9.0, 12.0, 0.7, distortion=0.4)
    chip = g.math("GREATER_THAN", chip_n, 0.64)
    rust = g.ramp(g.noise(20.0, 6.0, 0.6), [(0.3, rgb(0.33, 0.18, 0.09)), (0.7, rgb(0.5, 0.3, 0.15))])
    col = g.mix(chip, col, rust)
    lichen = g.math("GREATER_THAN", g.noise(6.0, 8.0, 0.6, vec=g.vec(offset=(3, 7, 1))), 0.7)
    col = g.mix(g.math("MULTIPLY", lichen, 0.5), col, rgb(0.55, 0.5, 0.28))
    # colonies de lichen rondes (taches jaune-vert à bord net, comme sur la planche)
    colony = g.math("LESS_THAN", g.voronoi(7.0, vec=g.warp(9.0, 0.03)), 0.16)
    colony = g.math("MULTIPLY", colony, g.math("GREATER_THAN", g.noise(1.5, 3.0, 0.5, vec=g.vec(offset=(1, 9, 2))), 0.5))
    col = g.mix(g.math("MULTIPLY", colony, 0.75), col, rgb(0.6, 0.58, 0.3))
    # fines rayures horizontales et auréoles d'eau
    scratch = g.math("GREATER_THAN", g.noise(1.0, 2.0, 0.5, vec=g.vec((90.0, 1.5, 1.0))), 0.72)
    col = g.mix(g.math("MULTIPLY", scratch, 0.25), col, rgb(0.9, 0.89, 0.85))
    ring = g.math("LESS_THAN", g.math("ABSOLUTE", g.math("SUBTRACT", g.voronoi(3.0, vec=g.warp(6.0, 0.05, g.vec(offset=(4, 4, 0)))), 0.3)), 0.006)
    ring = g.math("MULTIPLY", ring, g.math("GREATER_THAN", g.noise(3.0, 4.0, 0.5), 0.5))
    col = g.mix(g.math("MULTIPLY", ring, 0.15), col, rgb(0.45, 0.42, 0.36))
    rough = g.math("ADD", g.math("MULTIPLY", chip, 0.25), 0.62)
    height = g.math("SUBTRACT", g.math("ADD", g.math("ADD", g.math("MULTIPLY", base, 0.2), g.math("MULTIPLY", g.noise(120.0, 2.0, 0.5), 0.15)),
                                         g.math("MULTIPLY", colony, 0.25)),
                    g.math("ADD", g.math("MULTIPLY", chip, 0.6), g.math("MULTIPLY", scratch, 0.15)))
    return col, rough, height


def rust(g):
    """Acier rouillé de la charpente et des conduites : rouille orangée, piqûres sombres, restes de peinture."""
    base = g.noise(6.0, 12.0, 0.65, distortion=0.3)
    col = g.ramp(base, [(0.25, rgb(0.2, 0.11, 0.06)), (0.5, rgb(0.4, 0.22, 0.11)), (0.75, rgb(0.55, 0.32, 0.15))])
    pits = g.math("LESS_THAN", g.voronoi(80.0), 0.12)
    col = g.mix(g.math("MULTIPLY", pits, 0.7), col, rgb(0.08, 0.05, 0.04))
    paint = g.math("GREATER_THAN", g.noise(2.5, 6.0, 0.6), 0.62)
    col = g.mix(paint, col, rgb(0.28, 0.29, 0.28))
    rough = g.math("ADD", 0.7, g.math("MULTIPLY", base, 0.25))
    height = g.math("SUBTRACT", base, g.math("MULTIPLY", pits, 0.8))
    return col, rough, height


def tundra(g):
    """Toundra de haute latitude : herbe sèche, mousse, gravier, plaques de neige."""
    grass_n = g.noise(25.0, 10.0, 0.7, distortion=0.6)
    grass = g.ramp(grass_n, [(0.3, rgb(0.24, 0.21, 0.12)), (0.55, rgb(0.42, 0.37, 0.22)), (0.8, rgb(0.5, 0.45, 0.3))])
    moss = g.ramp(g.noise(12.0, 8.0, 0.6), [(0.3, rgb(0.18, 0.22, 0.12)), (0.7, rgb(0.3, 0.34, 0.18))])
    col = g.mix(g.math("GREATER_THAN", g.noise(2.0, 4.0, 0.5), 0.55), grass, moss)
    gravel_m = g.math("GREATER_THAN", g.noise(1.6, 5.0, 0.6, vec=g.vec(offset=(5, 2, 0))), 0.6)
    gravel = g.ramp(g.noise(140.0, 2.0, 0.5), [(0.35, rgb(0.24, 0.24, 0.24)), (0.65, rgb(0.5, 0.5, 0.48))])
    col = g.mix(gravel_m, col, gravel)
    snow_n = g.noise(0.9, 8.0, 0.65, vec=g.vec(offset=(9, 1, 0)))
    snow = g.math("GREATER_THAN", snow_n, 0.63)
    col = g.mix(snow, col, rgb(0.85, 0.87, 0.91))
    rough = g.math("SUBTRACT", 0.95, g.math("MULTIPLY", snow, 0.35))
    height = g.math("ADD", g.math("MULTIPLY", grass_n, 0.5), g.math("MULTIPLY", snow, 0.6))
    return col, rough, height


def rock(g):
    """Roche gris-bleu fissurée, lichen ocre."""
    base = g.noise(4.0, 12.0, 0.65, distortion=0.5)
    col = g.ramp(base, [(0.3, rgb(0.2, 0.21, 0.23)), (0.6, rgb(0.33, 0.34, 0.36)), (0.85, rgb(0.45, 0.45, 0.46))])
    crack = g.math("MULTIPLY", g.math("LESS_THAN", g.voronoi(2.5, feature="DISTANCE_TO_EDGE", vec=g.warp(3.0, 0.25)), 0.01), g.math("GREATER_THAN", g.noise(2.0, 3.0, 0.5), 0.45))
    col = g.mix(crack, col, rgb(0.1, 0.1, 0.11))
    lichen = g.math("GREATER_THAN", g.noise(8.0, 8.0, 0.6, vec=g.vec(offset=(2, 4, 0))), 0.66)
    col = g.mix(g.math("MULTIPLY", lichen, 0.7), col, rgb(0.5, 0.46, 0.26))
    rough = g.math("ADD", 0.8, g.math("MULTIPLY", base, 0.15))
    height = g.math("SUBTRACT", base, crack)
    return col, rough, height


MATERIALS = {"concrete": concrete, "asphalt": asphalt, "panel": panel, "rust": rust, "tundra": tundra, "rock": rock}
NORMAL_STRENGTH = {"concrete": 2.0, "asphalt": 2.5, "panel": 1.5, "rust": 3.0, "tundra": 2.5, "rock": 4.0}


# --- Cuisson et post-traitement ----------------------------------------------------------------------------------

def _bake(build, channel, bake=BAKE):
    """Cuit un canal (0 albédo, 1 rugosité, 2 hauteur) en émission ; renvoie un tableau float (h, w, 3)."""
    bpy.ops.wm.read_factory_settings(use_empty=True)
    scn = bpy.context.scene
    scn.render.engine = "CYCLES"
    scn.cycles.device = "CPU"
    scn.cycles.samples = 4
    bpy.ops.mesh.primitive_plane_add(size=2)
    ob = bpy.context.active_object
    mat = bpy.data.materials.new("bake")
    mat.use_nodes = True
    ob.data.materials.append(mat)
    nt = mat.node_tree
    for n in list(nt.nodes):
        nt.nodes.remove(n)
    g = G(nt)
    outs = build(g)
    emit = g.node("ShaderNodeEmission")
    out = g.node("ShaderNodeOutputMaterial")
    g.link(outs[channel], emit.inputs["Color"])
    g.link(emit.outputs["Emission"], out.inputs["Surface"])
    img = bpy.data.images.new("bake", bake, bake, float_buffer=True)
    img.colorspace_settings.name = "Non-Color"
    tex = nt.nodes.new("ShaderNodeTexImage")
    tex.image = img
    nt.nodes.active = tex
    bpy.ops.object.bake(type="EMIT", margin=0)
    px = np.array(img.pixels[:], dtype=np.float32).reshape(bake, bake, 4)[::-1, :, :3]
    return px


def _tile(a):
    """Rend l'image tuilable : fondu avec sa copie décalée d'une demi-tuile, masque en losange."""
    h, w = a.shape[:2]
    y, x = np.mgrid[0:h, 0:w]
    mx = np.abs(x / (w - 1) - 0.5) * 2.0
    my = np.abs(y / (h - 1) - 0.5) * 2.0
    m = np.clip(np.maximum(mx, my) * 1.6 - 0.6, 0.0, 1.0)[..., None]   # 1 sur les bords, 0 au centre
    shifted = np.roll(np.roll(a, h // 2, axis=0), w // 2, axis=1)
    return a * (1.0 - m) + shifted * m


def _down(a, size=SIZE):
    h, w = a.shape[:2]
    f = h // size
    return a.reshape(size, f, size, f, -1).mean(axis=(1, 3))


def _normal(height, strength, size=SIZE):
    hm = height[..., 0]
    dx = (np.roll(hm, -1, axis=1) - np.roll(hm, 1, axis=1)) * 0.5 * strength * size / 256.0
    dy = (np.roll(hm, -1, axis=0) - np.roll(hm, 1, axis=0)) * 0.5 * strength * size / 256.0
    n = np.stack([-dx, dy, np.ones_like(hm)], axis=-1)   # OpenGL : vert vers le haut
    n /= np.linalg.norm(n, axis=-1, keepdims=True)
    return n * 0.5 + 0.5


def _save(arr, path, srgb):
    a = np.clip(arr, 0.0, 1.0)
    if srgb:
        a = np.where(a <= 0.0031308, a * 12.92, 1.055 * np.power(a, 1.0 / 2.4) - 0.055)
    h, w = a.shape[:2]
    img = bpy.data.images.new(os.path.basename(path), w, h, alpha=False)
    rgba = np.concatenate([a[::-1], np.ones((h, w, 1), dtype=np.float32)], axis=-1)
    img.pixels.foreach_set(rgba.astype(np.float32).ravel())
    img.filepath_raw = path
    img.file_format = "PNG"
    img.save()


def build(name):
    fn = MATERIALS[name]
    size = SIZES.get(name, SIZE)
    bake = size * 2
    albedo = _down(_tile(_bake(fn, 0, bake)), size)
    rough = _down(_tile(_bake(fn, 1, bake)), size)
    height = _down(_tile(_bake(fn, 2, bake)), size)
    height = (height - height.min()) / max(float(height.max() - height.min()), 1e-6)
    os.makedirs(OUT, exist_ok=True)
    _save(albedo, os.path.join(OUT, f"{name}_albedo.png"), srgb=False)   # émission cuite déjà en valeurs d'affichage
    _save(rough, os.path.join(OUT, f"{name}_rough.png"), srgb=False)
    _save(_normal(height, NORMAL_STRENGTH[name], size), os.path.join(OUT, f"{name}_normal.png"), srgb=False)
    print("TEXTURE", name, "ok")


if __name__ == "__main__":
    names = [a for a in sys.argv[1:] if a in MATERIALS] or list(MATERIALS)
    for nm in names:
        build(nm)
