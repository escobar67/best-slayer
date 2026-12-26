"""Trophées d'Élite : les armes des chasseurs qu'il a tués, restées plantées dans son dos (Blender, sans service payant).

Un Élite se reconnaît à sa silhouette, pas à une couleur ni à un liseré : gardes en croix, hallebarde et lame brisée en éventail
au-dessus de ses épaules. La gorge de chaque lame luit de la couleur de son affixe, posée par le jeu (BSEliteTrophy).

Usage :  python3 unreal/tools/blender/elite_trophy.py [banniere] [--preview]
Sorties : unreal/tools/props/prp_trophees_elite.glb, et prp_banniere_glaneur.glb pour le Glaneur : sa hotte déborde déjà de lames,
des armes de plus s'y perdaient. Lui arbore ce qu'il glane : les capes des chasseurs, cousues bout à bout et pendues à une perche
que leur poids fait plier. Les points de couture luisent de la couleur de l'affixe. Mètres ; origine = le point planté ; les armes montent (+Z de Blender) et s'ouvrent
dans le plan des épaules (X) ; dos vers +Y de Blender. Place sur chaque corps : unreal/BestSlayer/Data/trophees_elite.json.
"""
import math
import os
import random
import sys

import bpy
import bmesh  # noqa: E402  après bpy, qui le fournit

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
import hub_props as hp  # noqa: E402
from hub_props import OUT, be, box, ep, glb_rest_pose, glb_unskin, lathe, loft, prism, rod, spike, torus, under  # noqa: E402

NAME, BANNER = "prp_trophees_elite", "prp_banniere_glaneur"


# Capes de chasseurs : lin sale, laine tannée et laine rouille (le drap du Refuge, autre teinture). Pas de bleu : lin, bleu, rouille faisait un drapeau
hp.SCANS.update({"h_lin": (*hp.SCANS["h_drap"][:2], 0.46, (0.50, 0.46, 0.38), *hp.SCANS["h_drap"][4:]), "h_rouille": (*hp.SCANS["h_drap"][:2], 0.24, (0.33, 0.17, 0.11), *hp.SCANS["h_drap"][4:]), "h_tan": (*hp.SCANS["h_drap"][:2], 0.2, (0.19, 0.15, 0.10), *hp.SCANS["h_drap"][4:])})
be.KINDS.update({"h_lin": ((0.48, 0.44, 0.36), 0.0, 0.0), "h_rouille": ((0.32, 0.16, 0.10), 0.0, 0.0), "h_tan": ((0.18, 0.14, 0.10), 0.0, 0.0)})
for _k in ("h_lin", "h_tan", "h_rouille"):
    hp.pbr_bake.SURF[_k] = hp.pbr_bake.SURF["h_drap"]


class Trophy(ep.Prop):
    prefix = "prp"
    max_tris = 9000   # trois Élites à l'écran au plus dans une vague ordinaire
    tex = 1024


def groove(B, z0, z1, wide, thick):
    """Gorge gravée sur les deux faces : le filet que l'affixe allume."""
    for s in (-1, 1):
        loft(B, [(0, s * thick, z0), (0, s * thick, z0 + 0.04), (0, s * thick * 0.92, z1 - 0.05), (0, s * thick * 0.8, z1)],
             [(wide * 0.3, 0.004), (wide, 0.006), (wide * 0.8, 0.006), (0.001, 0.003)], "glow", "root", sides=6, power=4)


def hilted(B, long, wide, guard, grip=0.20, metal="h_acier", thick=0.016):
    """Épée enfoncée jusqu'à mi-lame : seules restent dehors la lame, la garde et la poignée, comme une croix."""
    loft(B, [(0, 0, -0.18), (0, 0, long * 0.45), (0, 0, long)], [(wide * 0.40, thick * 0.8), (wide * 0.47, thick * 0.9), (wide * 0.5, thick)], metal, "root",
         sides=12, power=1.15, res=2)
    groove(B, 0.05, long - 0.02, wide * 0.085, thick * 0.94)
    rod(B, [(-guard, 0, long - 0.035), (-guard * 0.55, 0, long + 0.008), (0, 0, long + 0.014), (guard * 0.55, 0, long + 0.008), (guard, 0, long - 0.035)],
        [0.030, 0.021, 0.030, 0.021, 0.030], "h_forge", sides=10, res=2)
    lathe(B, (0, 0, long + 0.03), [(0.021, 0), (0.026, grip * 0.4), (0.020, grip)], "h_cuir", sides=12, res=2)
    for i in range(5):
        torus(B, 0.026, 0.0035, (0, 0, long + 0.05 + (grip - 0.04) * i / 4), "f_fer", "root", rot=(9, 0, 0), U=12, V=5)
    lathe(B, (0, 0, long + 0.03 + grip), [(0.016, 0), (0.038, 0.014), (0.042, 0.036), (0.030, 0.058), (0.005, 0.068)], "h_bronze", sides=14, res=2)


def halberd(B, long):
    """Hallebarde plantée par le talon, hampe ébréchée : la pièce la plus haute, celle qu'on voit au-dessus de la mêlée."""
    lathe(B, (0, 0, -0.15), [(0.020, 0), (0.022, 0.2), (0.019, long * 0.7), (0.022, long + 0.15)], "h_frene", sides=12, res=2)
    for z in (0.18, long * 0.55):
        lathe(B, (0, 0, z), [(0.024, 0), (0.029, 0.008), (0.029, 0.04), (0.024, 0.048)], "f_fer", sides=12, res=1)
    at = be.mtx((0, 0, long - 0.02), (90, 0, 0))
    prism(B, [(0.0, -0.14), (0.10, -0.115), (0.205, -0.185), (0.245, -0.02), (0.215, 0.145), (0.11, 0.070), (0.0, 0.080)], 0.022, "h_acier", "root", at, bevel=0.003, edge_thin=[2, 3, 4])
    prism(B, [(-0.21, -0.085), (-0.085, 0.04), (0.0, 0.06), (0.0, -0.10), (-0.09, -0.055)], 0.020, "h_acier", "root", at, bevel=0.003)
    spike(B, (0, 0, long + 0.02), (0, 0, long + 0.40), 0.022, "h_acier", "root", sides=8, power=4)
    for s in (-1, 1):   # l'arête du fer garde un filet de lueur
        rod(B, [(0.185, s * 0.010, long - 0.175), (0.215, s * 0.010, long - 0.02), (0.19, s * 0.010, long + 0.105)], [0.004, 0.010, 0.004], "glow", sides=6, res=3)


def broken(B, long, wide):
    """Lame large cassée net : pointe absente, bord déchiré, dressée tranchant en l'air."""
    edge = [(-wide * 0.42, -0.16), (wide * 0.42, -0.16), (wide * 0.52, long * 0.55), (wide * 0.47, long * 0.86), (wide * 0.16, long * 0.80), (wide * 0.05, long),
            (-wide * 0.20, long * 0.84), (-wide * 0.33, long * 0.93), (-wide * 0.50, long * 0.72)]
    prism(B, edge, 0.030, "h_acier", "root", be.mtx((0, 0, 0), (90, 0, 0)), bevel=0.006)
    groove(B, 0.04, long * 0.74, wide * 0.07, 0.016)


def cloth(B, at, width, long, seed, sway):
    """Lambeau de cape noué à une garde, tiré par le vent."""
    x, y, z = at
    path = [(x, y, z), (x + sway * 0.25, y + 0.03, z - long * 0.3), (x + sway * 0.7, y + 0.10, z - long * 0.65), (x + sway, y + 0.13, z - long)]
    loft(B, path, [(width * 0.35, 0.014), (width * 0.55, 0.008), (width * 0.45, 0.006), (width * 0.10, 0.003)], "h_drap", "root", sides=8, res=3)


def build():
    B = Trophy("trophees_elite", (1.0, 1.0, 1.0))
    B.tex = Trophy.tex
    # (penché dans le plan des épaules, penché vers l'arrière, décalage) : éventail irrégulier, jamais une couronne
    under(B, be.mtx((-0.03, 0.02, 0), (-16, -9, 6)), lambda: halberd(B, 1.02))
    under(B, be.mtx((0.10, 0.00, 0), (-12, 21, -10)), lambda: hilted(B, 0.66, 0.135, 0.185))
    under(B, be.mtx((-0.14, 0.00, 0), (-10, -40, 12)), lambda: hilted(B, 0.56, 0.115, 0.155, grip=0.17))
    under(B, be.mtx((0.18, 0.01, -0.02), (-14, 52, 4)), lambda: broken(B, 0.62, 0.19))
    cloth(B, (0.40, 0.20, 0.62), 0.13, 0.50, 1, 0.14)
    cloth(B, (-0.52, 0.14, 0.42), 0.10, 0.36, 2, -0.10)
    return B


def cape(B, top, wide, long, kind, seed, lean):
    """Cape pendue par son bord haut : plis de plus en plus profonds vers le bas, ourlet mangé. top : milieu du bord haut."""
    rnd = random.Random(seed)
    folds = [(rnd.uniform(5, 8), rnd.uniform(0, 6.28), 1.0), (rnd.uniform(11, 15), rnd.uniform(0, 6.28), 0.45)]
    cols, rows = 26, 18
    tear = [0.72 + 0.28 * abs(math.sin(i * 1.7 + seed)) * rnd.uniform(0.7, 1.0) for i in range(cols + 1)]
    # deux faces distinctes à 7 mm : une toile épaissie sur elle-même gardait des normales à l'envers
    for side in (-1, 1):
        bm, grid = bmesh.new(), []
        for j in range(rows + 1):
            v = j / rows
            line = []
            for i in range(cols + 1):
                u = i / cols - 0.5
                drop = long * v * (tear[i] if v > 0.6 else 1 - (1 - tear[i]) * v / 0.6)
                deep = (0.012 + 0.055 * v) * sum(k * math.sin(w * u * 2 + p) for w, p, k in folds)
                x = top[0] + u * wide * (1 - 0.10 * v) + lean * v * v
                line.append(bm.verts.new((x, top[1] + side * 0.0035 + deep + 0.10 * v * v, top[2] - drop - 0.03 * (1 - 4 * u * u) * (1 - v))))
            grid.append(line)
        for j in range(rows):
            for i in range(cols):
                quad = (grid[j][i], grid[j + 1][i], grid[j + 1][i + 1], grid[j][i + 1])
                bm.faces.new(quad if side < 0 else quad[::-1])
        B.add_bm(bm, kind, "root", 0.0, recalc=False, smooth=True)


def stitches(B, a, b, count, y):
    """Gros points en croix de fil barbelé d'une cape à l'autre : c'est eux que l'affixe allume."""
    for i in range(count):
        t = (i + 0.5) / count
        x, z = a[0] + (b[0] - a[0]) * t, a[1] + (b[1] - a[1]) * t
        for s in (-1, 1):
            for side in (-1, 1):   # lisibles de face comme de dos
                rod(B, [(x - s * 0.030, y + side * 0.018, z - 0.055), (x, y + side * 0.034, z), (x + s * 0.030, y + side * 0.018, z + 0.055)], [0.007, 0.011, 0.007], "glow", sides=6, res=2)


def build_banner():
    B = Trophy("banniere_glaneur", (1.0, 1.0, 1.0))
    B.tex = Trophy.tex
    # la perche : une branche longue, ployée vers la droite par le poids, cerclée de fer là où elle a fendu
    pole = [(-0.10, 0.02, -0.25), (-0.12, 0.02, 0.35), (-0.10, 0.03, 0.95), (0.02, 0.04, 1.42), (0.26, 0.05, 1.66), (0.56, 0.06, 1.64), (0.76, 0.06, 1.50)]
    rod(B, pole, [0.034, 0.032, 0.029, 0.025, 0.021, 0.016, 0.009], "h_frene", sides=12, res=6)
    for x, z in ((-0.12, 0.42), (-0.10, 0.98)):
        lathe(B, (x, 0.03, z), [(0.034, 0), (0.040, 0.010), (0.040, 0.05), (0.034, 0.06)], "f_fer", sides=14, res=1)
    # vergue nouée sous la courbe : les trois capes y pendent, chacune plus courte que la précédente
    rod(B, [(-0.20, 0.07, 1.30), (0.25, 0.07, 1.35), (0.74, 0.07, 1.30)], [0.013, 0.015, 0.012], "h_frene", sides=10, res=3)
    for x, up in ((-0.07, 1.33), (0.34, 1.62), (0.72, 1.50)):
        rod(B, [(x, 0.06, up), (x + 0.012, 0.075, (up + 1.33) / 2), (x, 0.07, 1.30)], 0.008, "h_corde", sides=6, res=2)
    cape(B, (-0.015, 0.075, 1.31), 0.36, 0.98, "h_lin", 4, -0.03)
    cape(B, (0.310, 0.075, 1.34), 0.34, 0.80, "h_tan", 9, 0.02)
    cape(B, (0.600, 0.075, 1.31), 0.30, 0.58, "h_rouille", 15, 0.06)
    stitches(B, (0.150, 1.24), (0.150, 0.68), 4, 0.085)
    stitches(B, (0.465, 1.24), (0.470, 0.84), 3, 0.085)
    # agrafes de cape arrachées avec le tissu
    for x, z in ((-0.13, 1.255), (0.24, 1.29), (0.66, 1.26)):
        torus(B, 0.034, 0.008, (x, 0.045, z), "h_bronze", "root", rot=(90, 0, 0), U=18, V=6)
        rod(B, [(x - 0.045, 0.038, z + 0.012), (x + 0.045, 0.038, z - 0.012)], 0.005, "h_bronze", sides=6, res=1)
    return B


def make_static(path):
    """Sans squelette ; la lueur est blanche et pleine : le jeu la teinte (EmissiveFactor) et la dose (Glow)."""
    glb = glb_rest_pose.Glb(*glb_rest_pose.read_glb(path))
    glb_unskin.unskin(glb)
    for m in glb.gltf["materials"]:
        if m["name"].endswith("_lueur"):
            white = {"index": hp.put_image(glb, hp.png(b"\0" + b"\xff" * 12, 4), os.path.basename(path)[:-4] + "_blanc")}
            m["pbrMetallicRoughness"].update(baseColorFactor=[0.05, 0.05, 0.06, 1], roughnessFactor=0.6, metallicFactor=0.0, baseColorTexture=white)
            m["emissiveFactor"], m["extensions"], m["emissiveTexture"] = [1.0, 1.0, 1.0], {}, white
    glb.write(path)


def main():
    bpy.ops.wm.read_factory_settings(use_empty=True)
    ep._IMAGES.clear()
    bpy.context.scene.render.fps = be.FPS
    name = BANNER if "banniere" in sys.argv else NAME
    B = build_banner() if name == BANNER else build()
    rig = be.make_rig([("root", (0, 0, 0), None)])
    if "--preview" in sys.argv:
        ep.forge.preview(B, rig, {}, ["face@"])
        return
    path = os.path.join(OUT, name + ".glb")
    be.finish(B, rig, {}, path)
    make_static(path)


if __name__ == "__main__":
    main()
