"""Trophées d'Élite : les armes des chasseurs qu'il a tués, restées plantées dans son dos (Blender, sans service payant).

Un Élite se reconnaît à sa silhouette, pas à une couleur ni à un liseré : gardes en croix, hallebarde et lame brisée en éventail
au-dessus de ses épaules. La gorge de chaque lame luit de la couleur de son affixe, posée par le jeu (BSEliteTrophy).

Usage :  python3 unreal/tools/blender/elite_trophy.py [--preview]
Sortie : unreal/tools/props/prp_trophees_elite.glb. Mètres ; origine = le point planté ; les armes montent (+Z de Blender) et s'ouvrent
dans le plan des épaules (X) ; dos vers +Y de Blender. Place sur chaque corps : unreal/BestSlayer/Data/trophees_elite.json.
"""
import math
import os
import sys

import bpy

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
import hub_props as hp  # noqa: E402
from hub_props import OUT, be, box, ep, glb_rest_pose, glb_unskin, lathe, loft, prism, rod, spike, torus, under  # noqa: E402

NAME = "prp_trophees_elite"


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


def make_static(path):
    """Sans squelette ; la lueur est blanche et pleine : le jeu la teinte (EmissiveFactor) et la dose (Glow)."""
    glb = glb_rest_pose.Glb(*glb_rest_pose.read_glb(path))
    glb_unskin.unskin(glb)
    for m in glb.gltf["materials"]:
        if m["name"].endswith("_lueur"):
            white = {"index": hp.put_image(glb, hp.png(b"\0" + b"\xff" * 12, 4), NAME + "_blanc")}
            m["pbrMetallicRoughness"].update(baseColorFactor=[0.05, 0.05, 0.06, 1], roughnessFactor=0.6, metallicFactor=0.0, baseColorTexture=white)
            m["emissiveFactor"], m["extensions"], m["emissiveTexture"] = [1.0, 1.0, 1.0], {}, white
    glb.write(path)


def main():
    bpy.ops.wm.read_factory_settings(use_empty=True)
    ep._IMAGES.clear()
    bpy.context.scene.render.fps = be.FPS
    B = build()
    rig = be.make_rig([("root", (0, 0, 0), None)])
    if "--preview" in sys.argv:
        ep.forge.preview(B, rig, {}, ["face@"])
        return
    path = os.path.join(OUT, NAME + ".glb")
    be.finish(B, rig, {}, path)
    make_static(path)


if __name__ == "__main__":
    main()
