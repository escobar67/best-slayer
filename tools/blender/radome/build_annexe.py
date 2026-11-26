"""Annexes du Radôme 12 (2026-11-26), d'après la planche design/art/PNG/arene_radome_12_jour.png : deux bâtiments
techniques en béton au bord de la piste.
- « gauche » (14 × 7 × 10 m) : deux niveaux, porte sectionnelle à cadre jaune et noir, porte de service à auvent et
  lampe, fenêtres à cadre, conduites, escalier métallique vers le toit, climatiseurs, mât d'antennes en treillis et
  parabole sur le toit.
- « droite » (12 × 6 × 10 m) : porte, grilles, échelle à crinoline, cuve horizontale sur pieds, fûts et caisses.
Origine au pied, au centre ; façade vers +Z (glTF/Godot) après export.
Lancement : python3 tools/blender/radome/build_annexe.py
Sortie : assets/models/environment/radome/env_radome_annexe_gauche.glb, env_radome_annexe_droite.glb
"""
import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from kit import OUT, beam, box, cyl, finish, reset  # noqa: E402

SIZES = {"gauche": (14.0, 7.0, 10.0), "droite": (12.0, 6.0, 10.0)}


def shell(w, h, d):
    """Corps, socle, bandeau d'étage, corniche, acrotère et garde-corps du toit, descentes d'eau."""
    box("corps", "beton", (w, d, h), (0, 0, h / 2), 0.05)
    box("socle", "beton", (w + 0.2, d + 0.2, 0.5), (0, 0, 0.25), 0.04)
    box("bandeau", "beton", (w + 0.1, d + 0.1, 0.25), (0, 0, h * 0.5), 0.03)
    box("corniche", "beton", (w + 0.4, d + 0.4, 0.3), (0, 0, h + 0.15), 0.04)
    for sx, sy, lx, ly in ((w + 0.4, 0.25, 0, d / 2 + 0.08), (w + 0.4, 0.25, 0, -d / 2 - 0.08),
                           (0.25, d + 0.4, w / 2 + 0.08, 0), (0.25, d + 0.4, -w / 2 - 0.08, 0)):
        box("acrotere", "beton", (sx, sy, 0.6), (lx, ly, h + 0.6), 0.03)
    # garde-corps jaune sur l'acrotère avant
    y = d / 2 + 0.08
    for z in (h + 1.6, h + 1.25):
        cyl("lisse", "garde_corps", 0.035, w + 0.3, (0, y, z), verts=8)
    for i in range(6):
        cyl("montant", "garde_corps", 0.03, 0.75, (-w / 2 + 0.2 + i * (w - 0.4) / 5, y, h + 1.25), axis="Z", verts=8)
    for x in (-w / 2 + 0.3, w / 2 - 0.3):
        cyl("descente", "acier", 0.07, h, (x, d / 2 + 0.12, h / 2), axis="Z", verts=8)


def window(x, z, y, wdt=1.2, hgt=1.0):
    box("fenetre", "sombre", (wdt, 0.08, hgt), (x, y + 0.01, z))
    box("cadre_f", "acier", (wdt + 0.12, 0.06, 0.08), (x, y + 0.05, z + hgt / 2))
    box("cadre_f", "acier", (wdt + 0.12, 0.06, 0.08), (x, y + 0.05, z - hgt / 2))
    box("appui", "beton", (wdt + 0.3, 0.25, 0.1), (x, y + 0.12, z - hgt / 2 - 0.08), 0.02)
    box("meneau", "acier", (0.05, 0.05, hgt), (x, y + 0.05, z))


def door(x, y, wdt=1.1, hgt=2.2, canopy=True):
    box("porte", "acier", (wdt, 0.08, hgt), (x, y + 0.02, hgt / 2 + 0.5))
    box("poignee", "sombre", (0.15, 0.05, 0.04), (x + wdt * 0.35, y + 0.08, 1.55))
    if canopy:
        box("auvent", "beton", (wdt + 0.8, 0.9, 0.12), (x, y + 0.45, hgt + 0.85), 0.02)
        box("lampe", "lampe", (0.45, 0.12, 0.07), (x, y + 0.3, hgt + 0.72))


def roll_door(x, y, wdt, hgt):
    box("porte_trou", "sombre", (wdt + 0.1, 0.06, hgt + 0.1), (x, y + 0.01, hgt / 2 + 0.5))
    for k in range(int(hgt / 0.28)):
        box("lame_porte", "acier", (wdt, 0.06, 0.22), (x, y + 0.05, 0.62 + k * 0.28), 0.01)
    for sx in (-1, 1):
        box("cadre", "signal", (0.16, 0.1, hgt + 0.2), (x + sx * (wdt / 2 + 0.1), y + 0.08, hgt / 2 + 0.5))
    box("linteau", "signal", (wdt + 0.36, 0.1, 0.16), (x, y + 0.08, hgt + 0.68))


def ac_unit(x, y, z):
    box("clim", "acier", (1.4, 1.0, 0.8), (x, y, z + 0.4), 0.03)
    cyl("ventilo", "sombre", 0.35, 0.05, (x, y, z + 0.82), axis="Z", verts=16)


def mast(x, y, z, h=13.0):
    w = 0.7
    corners = [(-w, -w), (w, -w), (w, w), (-w, w)]
    for i in range(4):
        ax, ay = corners[i]
        bx, by = corners[(i + 1) % 4]
        beam("mat", "acier", (x + ax, y + ay, z), (x + ax * 0.35, y + ay * 0.35, z + h), 0.09)
        for k in range(7):
            z0, z1 = z + h * k / 7, z + h * (k + 1) / 7
            s0, s1 = 1 - 0.65 * k / 7, 1 - 0.65 * (k + 1) / 7
            beam("croisillon", "acier", (x + ax * s0, y + ay * s0, z0), (x + bx * s1, y + by * s1, z1), 0.04)
    cyl("antenne", "acier", 0.05, 3.0, (x, y, z + h + 1.5), axis="Z", verts=6)
    for k in range(3):
        box("panneau_ant", "parabole", (0.25, 0.08, 1.2), (x + 0.45 * (k - 1), y + 0.3, z + h - 1.2 - k * 0.4))
    # parabole sur son pied
    bpy_dish(x + 3.0, y - 2.0, z)


def bpy_dish(x, y, z):
    import bpy
    cyl("pied_parabole", "acier", 0.12, 1.6, (x, y, z + 0.8), axis="Z", verts=8)
    bpy.ops.mesh.primitive_uv_sphere_add(segments=20, ring_count=10, radius=1.5, location=(x, y + 0.5, z + 2.2))
    ob = bpy.context.active_object
    ob.name = "parabole"
    ob.scale = (1.0, 0.35, 1.0)
    ob.rotation_euler = (0.6, 0, 0)
    bpy.ops.object.transform_apply(scale=True, rotation=True)
    ob.data.materials.append(bpy.data.materials["parabole"])
    cyl("bras_parabole", "acier", 0.04, 1.4, (x, y + 1.1, z + 2.6), axis="Y", verts=6)


def stairs(x0, y0, h, d):
    """Escalier métallique le long du pignon +X, de l'avant vers l'arrière."""
    steps = int(h / 0.25)
    for k in range(steps):
        t = k / steps
        box("marche", "acier", (1.0, 0.28, 0.05), (x0 + 0.6, y0 - t * d, 0.25 + t * h))
    beam("limon", "acier", (x0 + 0.1, y0, 0.2), (x0 + 0.1, y0 - d, h), 0.08)
    beam("limon", "acier", (x0 + 1.1, y0, 0.2), (x0 + 1.1, y0 - d, h), 0.08)
    beam("rampe", "garde_corps", (x0 + 1.15, y0, 1.2), (x0 + 1.15, y0 - d, h + 1.0), 0.05)
    for k in range(4):
        t = k / 3
        beam("poteau", "garde_corps", (x0 + 1.15, y0 - t * d, 0.25 + t * h), (x0 + 1.15, y0 - t * d, 1.2 + t * (h + 1.0 - 1.2) + 0.0), 0.04)


def ladder(x, y, h):
    for sx in (-0.25, 0.25):
        cyl("montant_ech", "garde_corps", 0.03, h + 1.0, (x + sx, y, (h + 1.0) / 2), axis="Z", verts=6)
    for k in range(int(h / 0.3)):
        cyl("barreau", "garde_corps", 0.02, 0.5, (x, y, 0.3 + k * 0.3), verts=6)
    for k in range(5):
        z = 2.4 + k * (h - 2.0) / 4
        beam("crinoline", "garde_corps", (x - 0.35, y, z), (x - 0.35, y + 0.6, z), 0.03)
        beam("crinoline", "garde_corps", (x + 0.35, y, z), (x + 0.35, y + 0.6, z), 0.03)
        beam("crinoline", "garde_corps", (x - 0.35, y + 0.6, z), (x + 0.35, y + 0.6, z), 0.03)


def gauche():
    w, h, d = SIZES["gauche"]
    shell(w, h, d)
    y = d / 2
    roll_door(-3.0, y, 3.6, 3.2)
    door(1.6, y)
    for x in (-4.5, -1.5, 2.0, 4.8):
        window(x, h * 0.75, y)
    box("grille", "sombre", (1.2, 0.06, 0.8), (4.6, y + 0.02, 2.2))
    for k in range(5):
        box("lame", "acier", (1.15, 0.05, 0.05), (4.6, y + 0.06, 1.9 + k * 0.15), rot=(0.5, 0, 0))
    cyl("conduite", "acier", 0.15, w, (0, y + 0.35, 3.9))
    cyl("conduite", "acier", 0.09, w * 0.6, (-w * 0.2, y + 0.3, 4.25))
    box("coffret", "acier", (0.7, 0.25, 0.9), (3.2, y + 0.12, 1.5), 0.02)
    stairs(w / 2, d / 2 - 0.5, h, d - 2.0)
    for x in (-4.0, -1.5):
        ac_unit(x, -1.5, h)
    cyl("event", "acier", 0.25, 1.2, (2.5, 2.0, h + 0.6), axis="Z", verts=12)
    mast(-4.0, 1.8, h)
    for x in (-w / 2 + 1, w / 2 - 1):   # fenêtres du pignon
        pass
    for yy in (-2.0, 2.0):
        box("fenetre_pignon", "sombre", (0.08, 1.0, 0.9), (-w / 2 - 0.01, yy, h * 0.75))


def droite():
    w, h, d = SIZES["droite"]
    shell(w, h, d)
    y = d / 2
    door(-2.5, y)
    for x in (1.0, 3.2):
        box("grille", "sombre", (1.4, 0.06, 1.0), (x, y + 0.02, h * 0.62))
        for k in range(6):
            box("lame", "acier", (1.35, 0.05, 0.05), (x, y + 0.06, h * 0.62 - 0.4 + k * 0.16), rot=(0.5, 0, 0))
    window(-0.2, h * 0.72, y, 1.0, 0.8)
    cyl("conduite", "acier", 0.13, w, (0, y + 0.32, 3.4))
    ladder(w / 2 - 0.8, y + 0.1, h)
    ac_unit(-2.0, 0.0, h)
    ac_unit(1.5, -2.0, h)
    # cuve horizontale sur pieds, fûts et caisses devant le pignon -X
    cyl("cuve", "fut", 0.9, 3.2, (-w / 2 - 1.6, 1.0, 1.4), axis="Y", verts=20)
    for yy in (-0.2, 2.2):
        box("pied_cuve", "acier", (1.2, 0.15, 0.6), (-w / 2 - 1.6, yy, 0.3))
    for i in range(5):
        cyl("fut", "fut", 0.3, 0.9, (-2.5 + (i % 3) * 0.68, y + 1.5 + (i // 3) * 0.66, 0.45), axis="Z", verts=14)
    cyl("fut", "fut", 0.3, 0.9, (-1.82, y + 1.83, 1.35), axis="Z", verts=14)
    box("caisse", "acier", (1.2, 1.0, 0.9), (2.8, y + 1.4, 0.45), 0.03)
    box("caisse", "acier", (0.9, 0.8, 0.7), (2.7, y + 1.4, 1.25), 0.03)


if __name__ == "__main__":
    for name, fn in (("gauche", gauche), ("droite", droite)):
        reset()
        fn()
        finish(os.path.join(OUT, f"env_radome_annexe_{name}.glb"), prefix="annexe_")
