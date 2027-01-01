"""Décor du hub (murs, dalles, colonnes, draps, îles) en maillages importables, à partir du plan C++ BSMenuHubLayout.

Pourquoi : un maillage procédural n'a ni champ de distance ni carte de surface, Lumen ne le voit pas et ses ombres de
contact manquent. Le même plan, en StaticMesh, reçoit la lumière indirecte. Le plan C++ reste la source.

  BS_MENU_DUMP=<dossier> bash unreal/tools/cloud-tests/run.sh menus     (le test Parvis échoue tant que l'étape 2 manque)
  python unreal/tools/hub_decor.py <dossier>/hub_scene.txt              (Python avec bpy : pip install bpy)

Sortie : unreal/tools/props/hub_decor.glb, Public/UI/Menus/BSMenuHubParts.h (empreinte) et l'entrée de models.json.
Les emplacements de matière s'appellent HubMat_<numéro de EBSMenuHubMat> : le jeu pose ses propres matières.
"""
import json
import math
import os
import sys

import bpy
from mathutils import Vector

HERE = os.path.dirname(os.path.abspath(__file__))
OUT = os.path.join(HERE, "props", "hub_decor.glb")
HEADER = os.path.join(HERE, "..", "BestSlayer", "Source", "BestSlayer", "Public", "UI", "Menus", "BSMenuHubParts.h")
MODELS = os.path.join(HERE, "models.json")
CLOTH, WOOD = 4, 7


def planar_uv(p, n):
    """BSArenaMeshBuilder.cpp > PlanarUV, dans le repère de Godot (Unreal : X = -z, Y = x, Z = y) ; V d'Unreal descend."""
    ux, uy, uz = -p[2], p[0], p[1]
    nx, ny, nz = -n[2], n[0], n[1]
    if abs(nz) >= abs(nx) and abs(nz) >= abs(ny):
        return uy, -ux
    if abs(nx) >= abs(ny):
        return uy * math.copysign(1, nx), -uz
    return -ux * math.copysign(1, ny), -uz


def face_uv(poly, mat, seed=0.0):
    """Coordonnées de la pièce, décalées de son tirage (FBSMenuHubFace::ShiftUV)."""
    return [(u + seed, v + (seed * 7.31) % 12.0) for u, v in flat_uv(poly, mat)]


def flat_uv(poly, mat):
    """Mêmes coordonnées que BSMenuHubActor.cpp (Gather, OrientUV)."""
    a, b, c = (Vector(p) for p in poly[:3])
    n = (b - a).cross(c - a)
    if n.length < 1e-9 and len(poly) > 3:
        n = (c - a).cross(Vector(poly[3]) - a)
    flat = [planar_uv(p, n) for p in poly]
    if mat == CLOTH:
        return [(u, v / 1.5) for u, v in flat]
    if mat == WOOD:   # fil dans la longueur
        sides = [(flat[i + 1][0] - flat[i][0], flat[i + 1][1] - flat[i][1]) for i in (0, 1)]
        long = max(sides, key=lambda e: e[0] ** 2 + e[1] ** 2)
        if abs(long[1]) > abs(long[0]):
            return [(v, -u) for u, v in flat]
    return flat


def zone(poly):
    """Pièces compactes : un champ de distance par zone reste précis, et le moteur écarte celles hors champ."""
    x, y, z = (sum(p[i] for p in poly) / len(poly) for i in range(3))
    if max(abs(x), abs(z)) > 30 or y < -3:
        return "hub_lointain"
    if y < 0.05:
        return "hub_sol"
    if z < -13:
        return "hub_porte"
    side = "ouest" if x < -5.5 else "est" if x > 5.5 else "allee"
    return "hub_allee" if side == "allee" else "hub_{}_{}".format(side, "nord" if z < 0 else "sud")


def main():
    bpy.ops.wm.read_factory_settings(use_empty=True)
    zones, stamp = {}, None
    for line in open(sys.argv[1], encoding="utf-8"):
        parts = line.split()
        if parts[0] == "f":
            v = [float(x) for x in parts[1:]]
            q = [v[i:i + 3] for i in (1, 4, 7, 10)]
            poly = q[:3] if q[2] == q[3] else q
            zones.setdefault(zone(poly), []).append((int(v[0]), poly, v[13]))
        elif parts[0] == "stamp":
            stamp = parts[1:]
    mats = {}
    for name, faces in sorted(zones.items()):
        verts, index, uvs, slots = [], [], [], []
        used = sorted({m for m, _, _ in faces})
        for mat, poly, seed in faces:
            index.append(list(range(len(verts), len(verts) + len(poly))))
            verts.extend((p[0], -p[2], p[1]) for p in poly)
            uvs.extend((u, 1.0 - v) for u, v in face_uv(poly, mat, seed))   # l'export glTF retourne V
            slots.append(used.index(mat))
        mesh = bpy.data.meshes.new(name)
        mesh.from_pydata(verts, [], index)
        layer = mesh.uv_layers.new(name="UVMap")
        for i, uv in enumerate(uvs):
            layer.data[i].uv = uv
        for m in used:
            if m not in mats:
                mats[m] = bpy.data.materials.new("HubMat_{:02d}".format(m))
                mats[m].use_nodes = True
            mesh.materials.append(mats[m])
        mesh.polygons.foreach_set("material_index", slots)
        bpy.context.collection.objects.link(bpy.data.objects.new(name, mesh))
        print("{} : {} faces, {} matières".format(name, len(faces), len(used)))
    bpy.ops.export_scene.gltf(filepath=OUT, export_format="GLB", export_yup=True, export_animations=False)
    names = sorted(zones)
    with open(HEADER, "w", encoding="utf-8", newline="\n") as f:
        f.write('''// Écrit par unreal/tools/hub_decor.py : ne pas modifier à la main.
#pragma once

#include "CoreMinimal.h"

/** Décor du hub en maillages importés (props/hub_decor) : pièces, et empreinte du plan dont elles sortent. */
namespace BSMenuHubParts
{{
	inline constexpr int32 Faces = {};
	inline constexpr uint32 Stamp = {}u;
	inline constexpr int32 Mats = {};
	inline constexpr double SumX = {}, SumY = {}, SumZ = {};
	inline constexpr const TCHAR* Names[] = {{{}}};
}}
'''.format(*stamp, ", ".join('TEXT("{}")'.format(n) for n in names)))
    text = open(MODELS, encoding="utf-8").read()
    data = json.loads(text)
    entry = next((m for m in data["models"] if m["id"] == "hub_decor"), None)
    if entry and entry["parts"] != names:
        old = json.dumps(entry["parts"], indent="\t").replace("\n", "\n\t\t\t")
        new = json.dumps(names, indent="\t").replace("\n", "\n\t\t\t")
        assert text.count(old) == 1
        open(MODELS, "w", encoding="utf-8", newline="\n").write(text.replace(old, new))
    print("OK", OUT, stamp)


main()
