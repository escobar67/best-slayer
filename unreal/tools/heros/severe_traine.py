"""Traîne de Sévère : le pan de dos que son modèle Tripo n'a pas, modelé par-dessus le corps.

D'après le dessin (design/art/concepts/chr_severe_poses_v1.png, vues de dos) : une chute de velours sombre entre les deux pans
bordés d'or, plis en guirlande sous le drapé des épaules puis droits jusqu'au sol. Pas de galon : le dessin n'en met qu'aux deux pans. Le modèle s'arrêtait au
drapé : la caméra du jeu, qui la voit toujours de dos, montrait les hanches et les jambes entre deux rideaux.

Le haut se cache sous le drapé, les côtés sous les deux pans : aucun bord coupé visible, rien n'est soudé au corps. Ses os sont la
nappe « traine » d'etoffes.json (points = coupe au repos), la dernière de la fiche. Relancer après un changement de points d'une
nappe de Sévère, puis cloth-preview/bake_clips.py.

Usage : python3 severe_traine.py <modèle sans os d'étoffe.glb> [<sortie.glb>]     (numpy, scipy, Pillow ; défaut : props/chr_severe_tripo_jeu.glb)
Le modèle d'entrée : export_roster_glb.gd -- severe (Godot 4.7.2), puis glb_rest_pose.py.
"""
import io
import json
import os
import sys

import numpy as np
from PIL import Image
from scipy.ndimage import gaussian_filter

HERE = os.path.dirname(os.path.abspath(__file__))
TOOLS = os.path.dirname(HERE)
sys.path[:0] = [TOOLS, HERE]
import glb_cloth  # noqa: E402
from fantassin_cape import cut, field, normals, weights  # noqa: E402
from glb_rest_pose import USHORT, Glb  # noqa: E402
from glb_webp_to_png import read_glb  # noqa: E402

OUT = os.path.join(TOOLS, "props", "chr_severe_tripo_jeu.glb")
MATERIAL = "SEVERE_TRAINE"
WIDE, HIGH = 28, 48                 # mailles
CARD = (1024, 2048)
THICK_M = 0.006
SWAG = 0.52                         # hauteur où la dernière guirlande devient plis droits (0 attache, 1 ourlet)
RED, DEEP = np.array([104, 9, 17.0]), np.array([62, 3, 8.0])     # couleurs relevées sur sa robe


def ridge(turn):
    """Pli de velours : crête ronde, creux plus serré."""
    return 1.7 * np.sqrt(np.clip(0.5 + 0.5 * np.cos(turn), 0, 1)) - 1.08


def fold(s, t):
    """Hauteur du pli (-1 à 1) : guirlandes qui pendent dès le drapé des épaules, puis plis droits inégaux qui s'ouvrent vers le sol."""
    x = 2 * s - 1
    low = t - 0.20 * (1 - np.abs(x - 0.12) ** 1.7) - 0.03 * np.sin(4 * s + 9 * t)               # creux de la guirlande, un peu à gauche
    hang = ridge(2 * np.pi * (6.0 * low + 1.2 * low ** 2 + 0.12 * np.sin(6.3 * s + 5 * t)))
    lean = 0.34 * np.sin(4.3 * s + 1.1) + 0.16 * np.sin(9.1 * s + 2.0) + 0.10 * np.sin(4.6 * t + 6 * s)
    fall = ridge(2 * np.pi * (3.6 * (s - 0.5) * (1 - 0.15 * t) + lean)) * (0.8 + 0.2 * np.sin(7 * s + 3 * t))
    fall = fall + 0.22 * ridge(2 * np.pi * (9.7 * s + 0.6 * t + 0.4 * np.sin(5 * s)) + 0.8)
    mix = np.clip((SWAG - low) / 0.38, 0, 1)
    mix = mix * mix * (3 - 2 * mix)
    return hang * mix * (0.55 + 0.45 * np.clip(1.3 - np.abs(x), 0, 1)) + fall * (1 - 0.82 * mix)


def grid():
    s, t = np.meshgrid(np.linspace(0, 1, WIDE + 1), np.linspace(0, 1, HIGH + 1))
    p = np.stack([s.ravel(), t.ravel()], 1)
    hem = 0.012 * np.sin(9.0 * p[:, 0] + 0.5) + 0.008 * np.sin(23 * p[:, 0])                  # ourlet un peu inégal
    p[:, 1] = p[:, 1] * (1 - 0.02 + hem)
    k = np.arange((WIDE + 1) * (HIGH + 1)).reshape(HIGH + 1, WIDE + 1)
    a, b, c, d = k[:-1, :-1].ravel(), k[:-1, 1:].ravel(), k[1:, :-1].ravel(), k[1:, 1:].ravel()
    tri = np.concatenate([np.stack([a, c, b], 1), np.stack([b, c, d], 1)])
    rim = np.concatenate([k[:, 0], k[-1, 1:], k[::-1, -1][1:], k[0, ::-1][1:]])
    return p, tri, np.stack([rim[:-1], rim[1:]], 1)


def shell(sheet):
    p, tri, rim = grid()
    at = cut(sheet)
    base = at(p)
    e = 2e-3
    ds, dt = at(np.clip(p + [e, 0], 0, 1)) - at(np.clip(p - [e, 0], 0, 1)), at(p + [0, e]) - at(np.maximum(p - [0, e], 0))
    way = np.cross(dt, ds)
    way /= np.linalg.norm(way, axis=1)[:, None]
    way[way[:, 1] < 0] *= -1
    side = np.clip(np.minimum(p[:, 0], 1 - p[:, 0]) / 0.14, 0, 1)                             # à plat sous les pans et sous le drapé
    deep = (0.024 + 0.010 * p[:, 1]) * (0.25 + 0.75 * side) * np.clip(p[:, 1] / 0.12, 0.2, 1)
    spot = base + way * (deep * fold(p[:, 0], p[:, 1]))[:, None]
    edge = np.zeros(len(p), bool)
    edge[rim.ravel()] = True
    half = np.where(edge, 0.001, THICK_M / 2)[:, None]
    points = np.concatenate([spot + way * half, spot - way * half])
    n = len(p)
    if (normals(spot, tri) * way).sum() < 0:
        tri = tri[:, ::-1]
    faces = np.concatenate([tri, tri[:, ::-1] + n])
    turned = normals(points, faces)
    seam = np.concatenate([np.stack([rim[:, 0], rim[:, 1], rim[:, 0] + n], 1), np.stack([rim[:, 1], rim[:, 1] + n, rim[:, 0] + n], 1)])
    mid = points[seam].mean(1) - points[:n].mean(0)
    face = np.cross(points[seam[:, 1]] - points[seam[:, 0]], points[seam[:, 2]] - points[seam[:, 0]])
    if (face * mid).sum() < 0:
        seam = seam[:, ::-1]
    return np.concatenate([p, p]), points, turned, np.concatenate([faces, seam])


def paint():
    wide, high = CARD
    shape = (high, wide)
    v, u = np.mgrid[0:high, 0:wide]
    s, t = u / wide, v / high
    big, mid, fine = field(shape, 70, 1), field(shape, 16, 2), field(shape, 1.0, 3)
    nap = gaussian_filter(np.random.default_rng(4).standard_normal(shape), (7, 1.1))          # poil du velours
    nap /= nap.std()
    height = np.clip(fold(s, t), -1.3, 1)
    lift = np.clip(height * 0.5 + 0.5, 0, 1)
    # Trame en long, comme sur ses pans ; veines claires du dessin, devinées sur les crêtes
    warp = gaussian_filter(np.random.default_rng(9).standard_normal(shape), (60, 2.0))
    warp /= warp.std()
    vein = np.exp(-(np.abs(gaussian_filter(np.random.default_rng(8).standard_normal(shape), 24) / 0.0118) / 0.045) ** 2)
    colour = DEEP * (1 - lift[..., None]) + RED * lift[..., None]
    colour = colour * (1 + 0.03 * big + 0.03 * mid + 0.04 * warp + 0.05 * nap + 0.03 * fine)[..., None]
    colour += (np.array([22, 5, 7.0]) * (vein * lift ** 2)[..., None])
    colour *= (1 - 0.45 * np.clip((t - 0.80) / 0.2, 0, 1) * np.clip(0.5 + 0.5 * mid, 0, 1) * 0.3)[..., None]     # poussière et cendre du sol
    relief = 0.25 * warp + 0.25 * nap + 0.1 * fine + 0.8 * vein
    rough = 0.87 + 0.03 * mid - 0.10 * vein * lift
    gx, gy = (np.gradient(gaussian_filter(relief, 0.7), axis=k) * 0.32 for k in (1, 0))
    n = np.stack([-gx, gy, np.ones(shape)], -1)
    n /= np.linalg.norm(n, axis=-1)[..., None]
    orm = np.stack([0.62 + 0.38 * lift, rough, np.full(shape, 0.08)], -1) * 255
    return [np.clip(a, 0, 255).astype(np.uint8) for a in (colour, n * 127.5 + 127.5, orm)]


def main(source, target=OUT):
    spec = json.load(open(glb_cloth.SPEC, encoding="utf-8"))
    entry = spec["heroes"]["severe"]
    robes, sheet = entry["sheets"][:-1], entry["sheets"][-1]
    if sheet["name"] != "traine":
        raise ValueError("la nappe « traine » doit être la dernière de la fiche de Sévère")
    glb = Glb(*read_glb(source))
    if set(glb_cloth.expected_bones(spec, "severe")) & {n.get("name") for n in glb.gltf["nodes"]}:
        raise ValueError("os d'étoffe déjà posés : partir du modèle exporté")
    done = glb_cloth.Cloth(glb, robes, glb_cloth.base_image(glb), entry.get("sleeve"), glb_cloth.bounds(spec, "severe")).apply()
    glb.bin = bytearray(glb.bin)
    skin = glb.gltf["skins"][0]
    cloth = glb_cloth.Cloth(glb, [sheet], None)
    body = next(i for i, n in enumerate(cloth.nodes) if "mesh" in n)
    index = cloth.add_bones(cloth.world(body))
    index.update({cloth.nodes[n].get("name"): k for k, n in enumerate(skin["joints"])})
    p, points, n, faces = shell(sheet)
    joints, held = weights(p, sheet, index)
    raw = lambda a: np.stack([a[:, 0], a[:, 2], -a[:, 1]], 1).tolist()  # noqa: E731
    inverse = glb_cloth.mat_inverse_affine(cloth.world(body))
    place = [glb_cloth.transform(inverse, v, 1.0) for v in raw(points)]
    turned = np.array([glb_cloth.transform(inverse, v, 0.0) for v in raw(n)])
    turned /= np.linalg.norm(turned, axis=1)[:, None]
    attributes = {"POSITION": glb.add(place, "VEC3"), "NORMAL": glb.add(turned.tolist(), "VEC3"), "TEXCOORD_0": glb.add(np.clip(p, 0, 1).tolist(), "VEC2"),
                  "JOINTS_0": glb.add(joints.tolist(), "VEC4", component=USHORT), "WEIGHTS_0": glb.add(held.tolist(), "VEC4")}
    glb.gltf["accessors"][attributes["POSITION"]].update(min=np.min(place, 0).tolist(), max=np.max(place, 0).tolist())
    indices = cloth.write_indices([int(i) for i in faces.ravel()])
    images = []
    for name, art, quality in zip(("couleur", "relief", "orm"), paint(), (92, 93, 90)):
        while len(glb.bin) % 4:
            glb.bin.append(0)
        data = io.BytesIO()
        Image.fromarray(art).save(data, "JPEG", quality=quality, subsampling=0)
        glb.gltf["bufferViews"].append({"buffer": 0, "byteOffset": len(glb.bin), "byteLength": len(data.getvalue())})
        glb.bin += data.getvalue()
        glb.gltf["images"].append({"name": "severe_traine_" + name, "mimeType": "image/jpeg", "bufferView": len(glb.gltf["bufferViews"]) - 1})
        glb.gltf["textures"].append({"source": len(glb.gltf["images"]) - 1, "sampler": 0})
        images.append({"index": len(glb.gltf["textures"]) - 1})
    glb.gltf["materials"].append({"name": MATERIAL, "doubleSided": True, "normalTexture": images[1],
                                  "pbrMetallicRoughness": {"baseColorTexture": images[0], "metallicRoughnessTexture": images[2]}})
    glb.gltf["meshes"].append({"name": "Traine", "primitives": [{"attributes": attributes, "indices": indices, "material": len(glb.gltf["materials"]) - 1}]})
    node = {k: v for k, v in glb.gltf["nodes"][body].items() if k in ("translation", "rotation", "scale", "matrix")}
    node.update(name="Traine", mesh=len(glb.gltf["meshes"]) - 1, skin=0)
    glb.gltf["nodes"].append(node)
    new = len(glb.gltf["nodes"]) - 1
    if body in cloth.parent:
        glb.gltf["nodes"][cloth.parent[body]]["children"].append(new)
    else:
        glb.gltf["scenes"][0]["nodes"].append(new)
    glb.write(target)
    wrong = glb_cloth.problems(spec, "severe", target)
    if wrong:
        raise ValueError(" ; ".join(wrong))
    return "{} ; traîne : {} os, {} points, {} triangles".format(done, sum(len(glb_cloth.bone_names(c)) for c in sheet["chains"]), len(points), len(faces))


if __name__ == "__main__":
    print(main(*sys.argv[1:]))
