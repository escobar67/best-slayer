"""Construit les boss en modèles 3D riggés et animés (refonte 2026-11-18).

Usage :  python3 tools/blender/build_bosses.py [contremaitre|mere_crachat|grand_recycleur|astrarique ...]
         --preview [vue@clip:t ...] : pas de cuisson ni d'export, rend des aperçus dans /tmp/boss_preview/
         (module `bpy` de Blender 5.3 : python3 -m pip install --break-system-packages bpy)
Sortie : assets/models/bosses/bos_<id>_rig.glb (+ texture peinte 2048 extraite par Godot à l'import)

Chaque boss a son module (`boss_<id>.py` : `build()` rend le Builder, le squelette et les clips) ; les formes viennent
de `boss_forge.py`, la cuisson de la texture peinte et l'export de `build_enemies.finish`.
Clips lus par src/gameplay/bosses/boss_model.gd : idle, move, intro, hit, stunned, phase, death, puis par attaque de
`bosses.json` : `windup_<attaque>` (étiré sur la durée de préparation) et `attack_<attaque>`.
"""
import importlib
import os
import sys

import bpy

sys.path.insert(0, os.path.dirname(__file__))
import boss_forge as forge  # noqa: E402
import build_enemies as be  # noqa: E402

IDS = ["contremaitre", "mere_crachat", "grand_recycleur", "astrarique"]


def main():
    args = sys.argv[1:]
    ids = [a for a in args if a in IDS] or IDS
    shots = [a for a in args if "@" in a] or ["face@", "dos@"]
    os.makedirs(forge.OUT_DIR, exist_ok=True)
    for boss_id in ids:
        bpy.ops.wm.read_factory_settings(use_empty=True)
        bpy.context.scene.render.fps = be.FPS
        B, rig, clips = importlib.import_module("boss_" + boss_id).build()
        if "--preview" in args:
            forge.preview(B, rig, clips, shots)
        else:
            be.finish(B, rig, clips, os.path.join(forge.OUT_DIR, "bos_%s_rig.glb" % boss_id))


if __name__ == "__main__":
    main()
