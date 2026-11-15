"""Aperçu de la coiffure d'un héros, sans reconstruire toute la tête ni lancer le jeu (2026-11-15).

Prend la tête enregistrée par build_hero_head.py (`<dossier>/<héros>_tete.npz` et `_tete_albedo.png`), refait les
cheveux avec les réglages `hair` de tools/blender/reproject/hero_heads/<héros>.json (hair_locks.py) et écrit
`<dossier>/<héros>_coiffure.png` : en haut les références (`hair.compare` : splash art et planches), en bas la tête
éclairée sous les mêmes angles (face, profil, dos, trois-quarts).

Lancement (racine du dépôt) : python3 tools/blender/preview_hair.py <héros> <dossier>
"""
import json
import os
import sys
import time

import cv2
import numpy as np

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import hair_locks  # noqa: E402
from gl_preview import Renderer  # noqa: E402

ROOT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
TILE = 520


def references(hc):
    tiles = []
    for ref in hc.get("compare", []):
        img = cv2.imread(os.path.join(ROOT, ref["image"]))
        x0, y0, x1, y1 = ref["box"]
        crop = img[y0:y1, x0:x1]
        if ref.get("mirror"):
            crop = crop[:, ::-1]
        side = max(crop.shape[:2])
        pad = cv2.copyMakeBorder(crop, (side - crop.shape[0]) // 2, side - crop.shape[0] - (side - crop.shape[0]) // 2,
                                 (side - crop.shape[1]) // 2, side - crop.shape[1] - (side - crop.shape[1]) // 2,
                                 cv2.BORDER_REPLICATE)
        tiles.append((ref.get("yaw", 0.0), cv2.resize(pad, (TILE, TILE), interpolation=cv2.INTER_AREA)))
    return tiles


def main(hero, folder):
    cfg = json.load(open(os.path.join(ROOT, "tools/blender/reproject/hero_heads", hero + ".json"), encoding="utf-8"))
    hc = cfg.get("hair")              # tête sans cheveux (crâne rasé) : réglages d'aperçu au premier niveau
    view = hc or cfg
    d = np.load(os.path.join(folder, hero + "_tete.npz"))
    atlas = cv2.imread(os.path.join(folder, hero + "_tete_albedo.png"))
    t0 = time.time()
    if not hc:
        renderer = Renderer(TILE)
        renderer.load([(d["all_pos"], d["all_nrm"], d["all_uv"], d["all_tris"], atlas, {"spec": 0.08})])
        focus = d["eye_pos"].mean(0) + np.array(view.get("preview_offset", [0.0, 0.02, -0.06]))
        return finish(hero, folder, view, renderer, focus)
    rng = np.random.default_rng(hc.get("seed", 1))
    parts, locks, skull = hair_locks.layers(hc, d["pos"], d["nrm"], d["tris"], rng, d["uv"] if "uv" in d else None)
    parts = [(name, m, atlas if tex is None else tex) for name, m, tex in parts]
    for name, _, tex in parts:
        if name != "Tete":
            cv2.imwrite(os.path.join(folder, "%s_%s_texture.png" % (hero, name.lower())), tex)
    print("%s : %d mèches, %d triangles, %.1f s ; crâne : centre %s, rayons %s, bosse %.1f mm" % (
        hero, len(locks), sum(len(m[3]) for _, m, _ in parts), time.time() - t0, np.round(skull.center, 3),
        np.round(skull.radii, 3), skull.bump * 1000))
    renderer = Renderer(TILE)
    renderer.load([(d["all_pos"], d["all_nrm"], d["all_uv"], d["all_tris"], atlas, {"spec": 0.08})]
                  + [(*m, tex, {"spec": hc.get("preview_spec", 0.18), "spec_power": 18.0}) for _, m, tex in parts])
    focus = skull.center + np.array([0.0, hc.get("preview_lift", 0.01), 0.0])
    finish(hero, folder, hc, renderer, focus)


def finish(hero, folder, hc, renderer, focus):
    refs = references(hc)
    yaws = [y for y, _ in refs] or [0.0, 90.0, 180.0, -35.0]
    top = [t for _, t in refs]
    bottom = [renderer.render(yaw, extent=hc.get("preview_extent", 0.32), center=focus) for yaw in yaws]
    rows = [np.hstack(top)] if top else []
    rows.append(np.hstack(bottom))
    out = os.path.join(folder, hero + "_coiffure.png")
    cv2.imwrite(out, np.vstack(rows))
    print("ÉCRIT", out)


if __name__ == "__main__":
    main(sys.argv[1], sys.argv[2])
