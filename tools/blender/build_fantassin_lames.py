"""Reconstruit la croix de lames du dos du Fantassin d'après la vue de dos de la planche de référence, puis l'écrit
dans `chr_fantassin_lames.glb` (lame boomerang) et à la place du nœud « Lames » de `chr_fantassin_anim.glb`.

Usage :  python3 tools/blender/build_fantassin_lames.py <dossier de contrôle>
Réglages et contours relevés : tools/blender/reproject/heroes/fantassin_lames.json.
"""
import json
import os
import sys

import cv2
import numpy as np

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from glb_edit import Glb, webp_bytes  # noqa: E402
from reproject import bake, geometry, lames, preview, views  # noqa: E402

ROOT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
CHARACTERS = os.path.join(ROOT, "assets/models/characters")
BODY_GLB = os.path.join(CHARACTERS, "chr_fantassin_anim.glb")
BLADES_GLB = os.path.join(CHARACTERS, "chr_fantassin_lames.glb")


def main(out_dir):
    os.makedirs(out_dir, exist_ok=True)
    with open(os.path.join(ROOT, "tools/blender/reproject/heroes/fantassin_lames.json"), encoding="utf-8") as handle:
        spec = json.load(handle)
    body = geometry.load_meshes(BODY_GLB, ["Fantassin"])["Fantassin"]
    image = cv2.imread(os.path.join(ROOT, spec["image"]))
    figure = views.figure_mask(image)
    x0, x1 = spec["view"]["x"]
    name = spec["view"]["name"]
    depth_map = views.DepthMap(views.project(body.pos, name))
    view = bake.View(name, image[:, x0:x1].copy(), figure[:, x0:x1].copy(), depth_map, depth_map.mask, nonrigid=False)
    right = views.VIEW_AXES[name][0]

    def px_to_world(points):
        """Pixels de la planche entière -> (x, z) monde, par la similitude de calage de la vue de dos."""
        xd = ((points[:, 0] - x0) - view.tx) / view.s
        yd = (points[:, 1] - view.ty) / view.s
        u = depth_map.lo[0] + xd / depth_map.scale
        return np.stack([u * right[0], depth_map.hi[1] - yd / depth_map.scale], axis=1)

    # le plan de la croix : juste derrière le dos, mesuré sous les manches
    cx, cy = spec["center"]
    grid = np.array([[x, y] for x in np.arange(cx - 78, cx + 82, 4) for y in np.arange(cy - 80, cy + 70, 4)], float)
    world = px_to_world(grid)
    pix = depth_map.to_px(np.stack([world[:, 0] * right[0], world[:, 1]], axis=1))
    back = -depth_map.depth[np.clip(pix[:, 1].astype(int), 0, depth_map.h - 1), np.clip(pix[:, 0].astype(int), 0, depth_map.w - 1)]
    plane_y = float(np.percentile(back[np.isfinite(back)], 90)) + spec["clearance"]
    positions, normals, uv_px, names, _ = lames.build(spec, px_to_world, plane_y)
    uv = lames.to_uv(uv_px.reshape(-1, 2), spec)
    albedo = lames.texture(image, figure, spec)
    e = spec["emission"]
    emission, _ = bake.emission_map(albedo, e["hue"], e["min_saturation"], e["min_value"], fill=e.get("fill", 0.0))
    print("CROIX %d triangles, plan y = %.3f m, boîte %s -> %s" % (
        len(positions), plane_y, positions.reshape(-1, 3).min(0).round(3), positions.reshape(-1, 3).max(0).round(3)))
    # repère glTF : (x, y, z) Blender -> (x, z, -y)
    gl_pos = positions.reshape(-1, 3)[:, [0, 2, 1]] * np.array([1, 1, -1])
    gl_nrm = normals.reshape(-1, 3)[:, [0, 2, 1]] * np.array([1, 1, -1])
    indices = np.arange(len(gl_pos), dtype=np.uint32)
    m = spec["material"]
    for path in (BLADES_GLB, BODY_GLB):
        glb = Glb.load(path)
        material = {"name": m["name"], "pbrMetallicRoughness": {"metallicFactor": m["metallic"], "roughnessFactor": m["roughness"]},
                    "emissiveFactor": [1.0, 1.0, 1.0]}
        existing = [i for i, other in enumerate(glb.json["materials"]) if other.get("name") == m["name"]]
        if existing:       # relance : on réécrit le matériau déjà en place
            index = existing[0]
            glb.json["materials"][index] = material
        else:
            index = glb.add_material(material)
        glb.set_texture(m["name"], "baseColor", webp_bytes(albedo, 90), "lames_albedo")
        glb.set_texture(m["name"], "emissive", webp_bytes(emission, 90), "lames_emission")
        glb.set_emissive_strength(m["name"], m["emission_strength"])
        glb.set_node_mesh("Lames", gl_pos, gl_nrm, uv, indices, index, "Lames")
        glb.save(path)
        print("ÉCRIT", os.path.relpath(path, ROOT), "%.1f Mo" % (os.path.getsize(path) / 1e6))
    mesh = geometry.MeshData("Lames", positions.astype(np.float32), normals.astype(np.float32),
                             np.stack([uv[:, 0], 1 - uv[:, 1]], axis=1).reshape(-1, 3, 2).astype(np.float32), "")
    cv2.imwrite(os.path.join(out_dir, "lames_texture.png"), albedo)
    cv2.imwrite(os.path.join(out_dir, "lames_apercu.png"), np.hstack([
        preview.render([(mesh, albedo)], 180, px_per_m=900), preview.render([(mesh, albedo)], 0, px_per_m=900)]))


if __name__ == "__main__":
    main([a for a in sys.argv[1:] if not a.startswith("-")][-1])
