"""Intérieur du dôme visible par la brèche du Radôme 12 (2026-11-26), d'après la planche
design/art/PNG/arene_radome_12_jour.png : grande antenne radar sur son socle, trois étages de passerelles en arc avec
garde-corps, poteaux, contreventements et escaliers. Origine au sol, au centre du dôme ; la brèche est vers +Z
(glTF/Godot) après export, le jeu tourne le module vers l'azimut de la brèche.
Réglé pour le dôme du décor détaillé (rayon 32 m, centre à 14 m de haut, arena_radome.json > decor_detail > dome).
Lancement : python3 tools/blender/radome/build_breche.py
Sortie : assets/models/environment/radome/env_radome_breche.glb
"""
import math
import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import bpy  # noqa: E402

from kit import OUT, beam, box, cyl, finish, reset  # noqa: E402

R, CY = 32.0, 14.0
LEVELS = (8.0, 15.0, 22.0)
SPAN = math.radians(55.0)


def dome_r(z):
    return math.sqrt(max(R * R - (z - CY) ** 2, 1.0))


def decks():
    for z in LEVELS:
        outer = dome_r(z) - 2.5
        inner = outer - 3.2
        n = 14
        for i in range(n):
            a0 = -SPAN + 2 * SPAN * i / n + math.pi / 2
            a1 = -SPAN + 2 * SPAN * (i + 1) / n + math.pi / 2
            am = (a0 + a1) / 2
            rm = (outer + inner) / 2
            length = 2 * outer * math.sin((a1 - a0) / 2) + 0.05
            box("plancher", "acier", (length, outer - inner, 0.18), (math.cos(am) * rm, math.sin(am) * rm, z),
                rot=(0, 0, am - math.pi / 2))
            for rr, zz, w in ((outer, z + 1.1, 0.06), (outer, z + 0.55, 0.045), (inner, z + 1.1, 0.06)):
                beam("lisse", "garde_corps", (math.cos(a0) * rr, math.sin(a0) * rr, zz),
                     (math.cos(a1) * rr, math.sin(a1) * rr, zz), w)
            if i % 2 == 0:
                for rr in (outer, inner):
                    beam("montant", "garde_corps", (math.cos(a0) * rr, math.sin(a0) * rr, z),
                         (math.cos(a0) * rr, math.sin(a0) * rr, z + 1.1), 0.05)
            if i % 3 == 0:
                beam("poteau", "acier", (math.cos(a0) * inner, math.sin(a0) * inner, 0),
                     (math.cos(a0) * inner, math.sin(a0) * inner, z), 0.3)
                beam("console", "acier", (math.cos(a0) * inner, math.sin(a0) * inner, z - 1.5),
                     (math.cos(a0) * outer, math.sin(a0) * outer, z - 0.1), 0.16)
    # contreventements en croix entre deux poteaux de chaque niveau
    for k, z in enumerate(LEVELS):
        z0 = 0.0 if k == 0 else LEVELS[k - 1]
        rr = dome_r(z) - 5.7
        for a in (math.pi / 2 - SPAN * 0.6, math.pi / 2 + SPAN * 0.15):
            b = a + 2 * SPAN / 14 * 3
            beam("croix", "acier", (math.cos(a) * rr, math.sin(a) * rr, z0), (math.cos(b) * rr, math.sin(b) * rr, z), 0.1)
            beam("croix", "acier", (math.cos(b) * rr, math.sin(b) * rr, z0), (math.cos(a) * rr, math.sin(a) * rr, z), 0.1)


def stairs():
    """Volée droite entre deux niveaux, côté gauche de la brèche."""
    for k in range(len(LEVELS) - 1):
        z0, z1 = LEVELS[k], LEVELS[k + 1]
        a = math.pi / 2 + SPAN * 0.55 * (1 if k % 2 == 0 else -1)
        rr = dome_r(z1) - 6.5
        x, y = math.cos(a) * rr, math.sin(a) * rr
        steps = 24
        for s in range(steps):
            t = s / steps
            box("marche", "acier", (1.1, 0.3, 0.06), (x - 3 + t * 6, y, z0 + t * (z1 - z0)))
        beam("limon", "acier", (x - 3, y - 0.55, z0), (x + 3, y - 0.55, z1), 0.1)
        beam("limon", "acier", (x - 3, y + 0.55, z0), (x + 3, y + 0.55, z1), 0.1)
        beam("rampe", "garde_corps", (x - 3, y + 0.6, z0 + 1.0), (x + 3, y + 0.6, z1 + 1.0), 0.05)


def radar():
    """Antenne radar : socle cylindrique, tourelle, réflecteur en calotte, cornet sur trois bras."""
    cyl("socle_radar", "beton", 3.5, 6.0, (0, 0, 3.0), axis="Z", verts=24)
    cyl("tourelle", "acier", 2.0, 2.2, (0, 0, 7.1), axis="Z", verts=20)
    bpy.ops.mesh.primitive_uv_sphere_add(segments=32, ring_count=16, radius=9.0, location=(0, 2.0, 15.5))
    ob = bpy.context.active_object
    ob.name = "reflecteur"
    ob.scale = (1.0, 0.28, 1.0)
    ob.rotation_euler = (-0.45, 0, 0)
    bpy.ops.object.transform_apply(scale=True, rotation=True)
    ob.data.materials.append(bpy.data.materials["parabole"])
    focus = (0, 9.0, 19.0)
    for a in (0.0, 2.1, 4.2):
        rim = (math.cos(a) * 6.0, 2.0 + math.sin(a) * 1.5, 15.5 + math.sin(a) * 6.0)
        beam("bras", "acier", rim, focus, 0.15)
    cyl("cornet", "acier", 0.6, 1.4, focus, axis="Y", verts=12)
    beam("support", "acier", (0, 0, 8.2), (0, 1.0, 13.0), 0.8)


if __name__ == "__main__":
    reset()
    decks()
    stairs()
    radar()
    # Façade (brèche) en +Y Blender : finish() la tourne vers +Z glTF
    finish(os.path.join(OUT, "env_radome_breche.glb"), prefix="breche_")
