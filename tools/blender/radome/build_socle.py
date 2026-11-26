"""Module « section de soubassement » du Radôme 12 (2026-11-26), d'après la planche design/art/PNG/arene_radome_12_jour.png :
pan de bâtiment en béton au pied du dôme, répété en anneau dans le jeu. Deux variantes : A (porte de service et lampe),
B (grilles d'aération). Modélisé en volumes biseautés (bandeaux, corniche, pilastres, conduites à brides, descente
d'eau, garde-corps à montants), un objet par matériau, exporté en GLB (1 unité = 1 m, origine au pied, avant = +Z :
la façade regarde la piste, le jeu tourne chaque pan vers l'extérieur de l'anneau).

Matériaux (noms repris par le jeu, qui pose ses propres shaders) : beton, acier, garde_corps, sombre, lampe, signal.
Lancement : python3 tools/blender/radome/build_socle.py
Sortie : assets/models/environment/radome/env_radome_socle_a.glb, env_radome_socle_b.glb
"""
import math
import os

import bpy
import bmesh  # après bpy : le module bpy installe bmesh

ROOT = os.path.abspath(os.path.join(os.path.dirname(__file__), "..", "..", ".."))
OUT = os.path.join(ROOT, "assets", "models", "environment", "radome")
W = 6.0     # largeur du pan (le long de l'anneau)
D = 4.0     # profondeur
H = 7.0     # hauteur jusqu'à la galerie
MATS = ["beton", "acier", "garde_corps", "sombre", "lampe", "signal"]


def reset():
    bpy.ops.wm.read_factory_settings(use_empty=True)
    for name in MATS:
        bpy.data.materials.new(name)


def box(name, mat, size, loc, bevel=0.0, rot=(0, 0, 0)):
    bpy.ops.mesh.primitive_cube_add(size=1, location=loc, rotation=rot)
    ob = bpy.context.active_object
    ob.name = name
    ob.scale = size
    bpy.ops.object.transform_apply(scale=True)
    if bevel > 0:
        m = ob.modifiers.new("bevel", "BEVEL")
        m.width = bevel
        m.segments = 2
        m.limit_method = "ANGLE"
    ob.data.materials.append(bpy.data.materials[mat])
    return ob


def cyl(name, mat, radius, length, loc, axis="X", verts=12):
    rot = {"X": (0, math.pi / 2, 0), "Y": (math.pi / 2, 0, 0), "Z": (0, 0, 0)}[axis]
    bpy.ops.mesh.primitive_cylinder_add(vertices=verts, radius=radius, depth=length, location=loc, rotation=rot)
    ob = bpy.context.active_object
    ob.name = name
    ob.data.materials.append(bpy.data.materials[mat])
    return ob


def body():
    # Corps principal en retrait, socle plus large, pilastres aux deux bouts, bandeau, corniche
    box("corps", "beton", (W, D, H - 0.6), (0, -D / 2, (H - 0.6) / 2), 0.04)
    box("socle", "beton", (W + 0.02, D + 0.3, 0.6), (0, -D / 2 + 0.15, 0.3), 0.05)
    for x in (-W / 2 + 0.35, W / 2 - 0.35):
        box("pilastre", "beton", (0.7, 0.35, H), (x, 0.12, H / 2), 0.05)
    box("bandeau", "beton", (W, 0.25, 0.3), (0, 0.1, 3.4), 0.04)
    box("corniche", "beton", (W + 0.02, 0.7, 0.35), (0, 0.2, H - 0.175), 0.05)
    box("galerie", "beton", (W, 1.4, 0.2), (0, 0.55, H + 0.1), 0.02)


def pipes():
    # Deux conduites horizontales à brides, supports, une descente d'eau
    for y, r in ((5.3, 0.16), (4.9, 0.1)):
        cyl("conduite", "acier", r, W + 0.02, (0, 0.42, y))
        for x in (-W / 2 + 0.9, 0.0, W / 2 - 0.9):
            cyl("bride", "acier", r + 0.05, 0.1, (x, 0.42, y))
    for x in (-W / 2 + 1.6, W / 2 - 1.6):
        box("support", "acier", (0.08, 0.5, 0.08), (x, 0.22, 5.1))
    cyl("descente", "acier", 0.07, H - 0.3, (W / 2 - 0.8, 0.32, (H - 0.3) / 2), axis="Z", verts=8)


def railing():
    y = 1.1
    for z in (H + 0.2 + 1.05, H + 0.2 + 0.55):
        cyl("lisse", "garde_corps", 0.035, W, (0, y, z), verts=8)
    for i in range(4):
        x = -W / 2 + 0.2 + i * (W - 0.4) / 3
        cyl("montant", "garde_corps", 0.03, 1.05, (x, y, H + 0.2 + 0.525), axis="Z", verts=8)


def variant_a():
    """Porte de service à cadre jaune et noir, auvent, lampe."""
    box("porte_trou", "sombre", (1.6, 0.1, 2.5), (-0.8, 0.02, 1.25 + 0.6 * 0))
    box("porte", "acier", (1.4, 0.06, 2.3), (-0.8, 0.06, 1.15))
    for x in (-1.65, 0.05):
        box("cadre", "signal", (0.12, 0.08, 2.5), (x, 0.1, 1.25))
    box("linteau", "signal", (1.82, 0.08, 0.14), (-0.8, 0.1, 2.55))
    box("auvent", "beton", (2.2, 0.8, 0.12), (-0.8, 0.4, 2.85), 0.02)
    box("lampe", "lampe", (0.5, 0.12, 0.08), (-0.8, 0.32, 2.72))
    box("panneau", "acier", (0.7, 0.04, 0.5), (1.4, 0.06, 1.9))


def variant_b():
    """Deux grilles d'aération à lames, boîtier électrique."""
    for x in (-1.3, 1.0):
        box("grille_trou", "sombre", (1.4, 0.08, 1.0), (x, 0.03, 4.0))
        for k in range(6):
            box("lame", "acier", (1.36, 0.05, 0.05), (x, 0.07, 3.6 + k * 0.16), rot=(0.5, 0, 0))
    box("boitier", "acier", (0.6, 0.25, 0.8), (0.0, 0.12, 1.4), 0.02)
    box("boitier_trait", "signal", (0.6, 0.02, 0.08), (0.0, 0.25, 1.85))


def finish(path):
    """Applique les modificateurs, fusionne par matériau, triangule, exporte."""
    bpy.ops.object.select_all(action="SELECT")
    for ob in bpy.context.selected_objects:
        bpy.context.view_layer.objects.active = ob
        for m in list(ob.modifiers):
            bpy.ops.object.modifier_apply(modifier=m.name)
    groups = {}
    for ob in list(bpy.data.objects):
        groups.setdefault(ob.data.materials[0].name, []).append(ob)
    for mat, obs in groups.items():
        bpy.ops.object.select_all(action="DESELECT")
        for ob in obs:
            ob.select_set(True)
        bpy.context.view_layer.objects.active = obs[0]
        bpy.ops.object.join()
        obs[0].name = "socle_" + mat
        bm = bmesh.new()
        bm.from_mesh(obs[0].data)
        bmesh.ops.remove_doubles(bm, verts=bm.verts, dist=0.0005)
        bm.to_mesh(obs[0].data)
        bm.free()
    tris = sum(len(p.vertices) - 2 for ob in bpy.data.objects for p in ob.data.polygons)
    os.makedirs(OUT, exist_ok=True)
    # Blender est en Z vers le haut, Y vers l'arrière : l'exporteur glTF convertit (+Y Blender = −Z glTF).
    # La façade est en +Y Blender ; on la tourne vers +Z glTF (le jeu tourne chaque pan vers l'extérieur).
    for ob in bpy.data.objects:
        ob.rotation_euler[2] += math.pi
    bpy.ops.object.select_all(action="SELECT")
    bpy.ops.object.transform_apply(rotation=True)
    bpy.ops.export_scene.gltf(filepath=path, export_format="GLB", export_apply=True, export_yup=True)
    print("MODULE", os.path.basename(path), "triangles", tris)


if __name__ == "__main__":
    for name, extra in (("a", variant_a), ("b", variant_b)):
        reset()
        body()
        pipes()
        railing()
        extra()
        finish(os.path.join(OUT, f"env_radome_socle_{name}.glb"))
