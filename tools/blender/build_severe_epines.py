"""Ajoute à Sévère les épines noires de son épaule droite (planche `chr_severe_poses_v1.png`), absentes du modèle
généré. Les épines sont un maillage simple, à facettes, accroché à l'os du buste : elles suivent les animations
sans toucher au maillage du corps, à ses UV ni à son squelette.

Usage :  python3 tools/blender/build_severe_epines.py
Réglages (tracés relevés sur la planche, en mètres) : tools/blender/reproject/heroes/severe_epines.json.
Relancer le script remplace les épines existantes.
"""
import json
import os
import sys

import numpy as np

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from glb_edit import Glb, set_local_matrix  # noqa: E402

ROOT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))


def spike(points, radii, sides, twist):
    """Tube à facettes le long d'un tracé (N, 3) ; rayon par point, 0 à la pointe. Renvoie des triangles (M, 3, 3)."""
    points = np.asarray(points, np.float64)
    rings = []
    reference = np.array([0.0, 1.0, 0.0])
    for i, (center, radius) in enumerate(zip(points, radii)):
        ahead = points[min(i + 1, len(points) - 1)] - points[max(i - 1, 0)]
        ahead /= np.linalg.norm(ahead)
        side = np.cross(ahead, reference)
        side /= np.linalg.norm(side)
        up = np.cross(side, ahead)
        angles = np.arange(sides) * 2.0 * np.pi / sides + twist * i
        rings.append(center + radius * (np.cos(angles)[:, None] * side + np.sin(angles)[:, None] * up))
    triangles = []
    for a, b in zip(rings[:-1], rings[1:]):
        for k in range(sides):
            n = (k + 1) % sides
            triangles.append([a[k], a[n], b[n]])
            triangles.append([a[k], b[n], b[k]])
    base_center = points[0]
    for k in range(sides):
        triangles.append([base_center, rings[0][(k + 1) % sides], rings[0][k]])
    triangles = np.array(triangles)
    # triangles dégénérés de la pointe (rayon nul)
    area = np.linalg.norm(np.cross(triangles[:, 1] - triangles[:, 0], triangles[:, 2] - triangles[:, 0]), axis=1)
    triangles = triangles[area > 1e-10]
    # faces tournées vers l'extérieur du tube
    centers = triangles.mean(1)
    nearest = points[np.argmin(np.linalg.norm(centers[:, None, :] - points[None], axis=2), axis=1)]
    normals = np.cross(triangles[:, 1] - triangles[:, 0], triangles[:, 2] - triangles[:, 0])
    flip = (normals * (centers - nearest)).sum(1) < 0
    triangles[flip] = triangles[flip][:, ::-1]
    return triangles


def main():
    with open(os.path.join(ROOT, "tools/blender/reproject/heroes/severe_epines.json"), encoding="utf-8") as handle:
        spec = json.load(handle)
    triangles = np.concatenate([
        spike(s["points"], s["radii"], spec["sides"], spec["twist"]) for s in spec["spikes"]])
    # repère Blender (Z haut, le personnage regarde -Y) -> glTF (Y haut)
    world = np.stack([triangles[..., 0], triangles[..., 2], -triangles[..., 1]], axis=-1)
    normals = np.cross(world[:, 1] - world[:, 0], world[:, 2] - world[:, 0])
    normals /= np.linalg.norm(normals, axis=1, keepdims=True)
    positions = world.reshape(-1, 3)
    normals = np.repeat(normals, 3, axis=0)       # facettes : une normale par triangle
    indices = np.arange(len(positions))
    uvs = np.zeros((len(positions), 2))

    path = os.path.join(ROOT, spec["glb"])
    glb = Glb.load(path)
    nodes = glb.json["nodes"]
    name, m = spec["node"], spec["material"]
    bone = glb.node_index(spec["bone"])
    if not any(n.get("name") == name for n in nodes):
        nodes.append({"name": name})
        nodes[bone].setdefault("children", []).append(len(nodes) - 1)
    # le maillage est écrit en coordonnées monde : le nœud annule la pose de repos de l'os qui le porte
    set_local_matrix(glb.node(name), np.linalg.inv(glb.world_matrix(bone)))
    materials = glb.json.setdefault("materials", [])
    material = {"name": m["name"], "pbrMetallicRoughness": {
        "baseColorFactor": m["color"] + [1.0], "roughnessFactor": m["roughness"], "metallicFactor": m["metallic"]}}
    existing = next((i for i, mat in enumerate(materials) if mat.get("name") == m["name"]), None)
    if existing is None:
        existing = glb.add_material(material)
    else:
        materials[existing] = material
    glb.set_node_mesh(name, positions, normals, uvs, indices, existing, mesh_name=name)
    glb.save(path)
    lo, hi = triangles.reshape(-1, 3).min(0), triangles.reshape(-1, 3).max(0)
    print("ÉPINES : %d triangles, boîte %s -> %s, os %s" % (len(triangles), lo.round(3), hi.round(3), spec["bone"]))


if __name__ == "__main__":
    main()
