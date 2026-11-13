"""Repeint la texture d'un héros à partir de ses planches de référence (face, dos, profils), sans toucher au
maillage, aux UV, au squelette ni aux animations.

Usage :  python3 tools/blender/reproject_reference.py <héros> <dossier de sortie> [--apply]
         --apply écrit les textures dans le GLB du héros (section "apply" des réglages).
         (module `bpy` de Blender : `pip install bpy`, ou `blender -b -P … -- <héros> <dossier>`)

Réglages par héros : tools/blender/reproject/heroes/<héros>.json. Sorties : <héros>_albedo.png,
<héros>_emission.png, des planches de contrôle (calage des références, aperçus avant / après).

Méthode : le modèle est lu en pose de repos ; chaque planche est calée sur sa silhouette (similitude puis
déformation douce des contours) ; chaque texel de l'atlas UV existant reçoit la couleur de la vue qui le voit le
mieux (face à la caméra, non caché) ; les texels qu'aucune vue ne voit prennent la couleur de voisins proches en 3D
et de même matière. Le GLB est retouché par tools/blender/glb_edit.py, sans export Blender.
"""
import json
import os
import sys
import time

import cv2
import numpy as np

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from glb_edit import Glb, webp_bytes  # noqa: E402
from reproject import bake, geometry, preview, views  # noqa: E402

ROOT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))


def main(hero, out_dir, apply=False):
    start = time.time()
    with open(os.path.join(ROOT, "tools/blender/reproject/heroes", hero + ".json"), encoding="utf-8") as handle:
        cfg = json.load(handle)
    os.makedirs(out_dir, exist_ok=True)
    meshes = geometry.load_meshes(os.path.join(ROOT, cfg["glb"]), [cfg["subject"]] + cfg.get("occluders", []))
    subject = meshes[cfg["subject"]]
    all_pos = np.concatenate([m.pos for m in meshes.values()])
    images, masks, view_list = {}, {}, []
    for spec in cfg["views"]:
        path = spec["image"]
        if path not in images:
            images[path] = cv2.imread(os.path.join(ROOT, path))
            masks[path] = views.figure_mask(images[path], spec.get("mask_threshold", 26.0))
        x0, x1 = spec.get("x", [0, images[path].shape[1]])
        depth_map = views.DepthMap(views.project(all_pos, spec["name"]))
        subject_mask = views.DepthMap(views.project(subject.pos, spec["name"]), bounds=(depth_map.lo, depth_map.hi)).mask
        view = bake.View(spec["name"], images[path][:, x0:x1].copy(), masks[path][:, x0:x1].copy(), depth_map,
                         subject_mask, power=spec.get("power", 2.0), priority=spec.get("priority", 1.0),
                         z_ranges=spec.get("z_ranges"), keep_radius=spec.get("keep_radius", 14),
                         mask_threshold=spec.get("mask_threshold", 26.0))
        view_list.append(view)
        fitted = views.warp_mask(subject_mask, (view.s, view.tx, view.ty), view.ref_mask.shape)
        overlay = view.image.copy()
        overlay[cv2.Canny(fitted.astype(np.uint8) * 255, 50, 150) > 0] = (0, 255, 0)
        overlay[cv2.Canny(view.ref_mask.astype(np.uint8) * 255, 50, 150) > 0] = (0, 0, 255)
        cv2.imwrite(os.path.join(out_dir, "%s_calage_%s.png" % (hero, spec["name"])), overlay)
        print("VUE %s : recouvrement %.3f (contours déformés %.3f), %.0f px/m" % (
            spec["name"], view.iou, view.iou_nonrigid, view.s * depth_map.scale))
    size = cfg.get("size", 4096)
    texels = bake.Texels(subject, size)
    old = cv2.imread(os.path.join(ROOT, cfg["old_texture"]))
    old = cv2.resize(old, (size, size), interpolation=cv2.INTER_LINEAR)
    guide = cv2.GaussianBlur(old, (0, 0), size / 1400.0)[texels.ys, texels.xs].astype(np.float32)
    color, confidence = bake.blend(texels, view_list)
    floor = cfg.get("confidence_floor", 0.05)
    print("TEXELS %d, dont %.0f %% peints par une vue" % (texels.count, 100 * float((confidence >= floor).mean())))
    filled, nearest = bake.fill_from_neighbours(texels, color, confidence, guide, floor=floor, with_distance=True)
    if cfg.get("fill") == "recolor":
        # tout près d'une zone peinte (couches doublées, petits creux) : couleur des voisins ; loin (flancs, dessus) :
        # ancien dessin ramené aux teintes de la référence
        sharp_old = old[texels.ys, texels.xs].astype(np.float32)
        recolored = bake.recolor_unseen(texels, color, confidence, guide, sharp_old, floor=floor)
        near, far = cfg.get("recolor_from", [0.012, 0.04])
        t = np.clip((nearest - near) / (far - near), 0.0, 1.0)
        # un texel de profil (aucune planche ne le montre de face) garde aussi son ancien dessin
        lo, hi = cfg.get("recolor_facing", [0.3, 0.55])
        side = 1.0 - np.clip((bake.best_facing(texels, view_list) - lo) / (hi - lo), 0.0, 1.0)
        t = np.maximum(t, np.where(confidence < floor, side, 0.0))
        t = (t * t * (3.0 - 2.0 * t))[:, None]
        filled = filled * (1.0 - t) + recolored * t
    atlas, _ = bake.write_atlas(texels, filled)
    cv2.imwrite(os.path.join(out_dir, hero + "_albedo.png"), atlas)
    if "emission" in cfg:
        e = cfg["emission"]
        emission, _ = bake.emission_map(atlas, e["hue"], e["min_saturation"], e["min_value"], fill=e.get("fill", 0.0))
        cv2.imwrite(os.path.join(out_dir, hero + "_emission.png"), emission)
    scale = cfg.get("preview_px_per_m", 520.0)
    cv2.imwrite(os.path.join(out_dir, hero + "_apercu_avant.png"), preview.sheet([(subject, old)], yaws=(0, 180, 90, 270), px_per_m=scale))
    cv2.imwrite(os.path.join(out_dir, hero + "_apercu_apres.png"), preview.sheet([(subject, atlas)], yaws=(0, 180, 90, 270), px_per_m=scale))
    cv2.imwrite(os.path.join(out_dir, hero + "_apercu_trois_quarts.png"), preview.sheet([(subject, atlas)], yaws=(40, 140, 220, 320), px_per_m=scale))
    if apply and "apply" in cfg:
        a = cfg["apply"]
        glb = Glb.load(os.path.join(ROOT, cfg["glb"]))
        material = glb.material(a["material"])
        glb.set_texture(a["material"], "baseColor", webp_bytes(atlas, a.get("quality", 90)), a.get("prefix", "") + "albedo")
        pbr = material.setdefault("pbrMetallicRoughness", {})
        pbr.pop("baseColorFactor", None)
        if "roughness" in a:
            glb.clear_texture(a["material"], "metallicRoughness")
            pbr["roughnessFactor"], pbr["metallicFactor"] = a["roughness"], a.get("metallic", 0.0)
        if a.get("opaque"):
            material.pop("alphaMode", None)
        if "emission" in cfg:
            glb.set_texture(a["material"], "emissive", webp_bytes(emission, a.get("quality", 90)), a.get("prefix", "") + "emission")
            material["emissiveFactor"] = [1.0, 1.0, 1.0]
            glb.set_emissive_strength(a["material"], a.get("emission_strength", 1.0))
        glb.save(os.path.join(ROOT, cfg["glb"]))
        print("ÉCRIT %s (%.1f Mo)" % (cfg["glb"], os.path.getsize(os.path.join(ROOT, cfg["glb"])) / 1e6))
    print("FINI en %.0f s -> %s" % (time.time() - start, out_dir))


if __name__ == "__main__":
    args = [a for a in sys.argv[1:] if not a.startswith("-")]
    main(args[-2], args[-1], "--apply" in sys.argv)
