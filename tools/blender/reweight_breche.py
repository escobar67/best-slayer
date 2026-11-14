"""Recalcule les poids de peau de Brèche dans le GLB livré, sans le réexporter (texture repeinte, maillage, UV et
squelette inchangés). Les poids viennent de `rig_breche.weights` : même règle que la construction du modèle, corrigée
le 2026-11-14 (le bas des manches suit le bras ; voir `rig_breche.arm_floor`).

Usage :  python3 tools/blender/reweight_breche.py
"""
import os
import sys

import numpy as np

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
from glb_edit import Glb  # noqa: E402
import rig_breche  # noqa: E402  (importe bpy, seulement pour ses constantes et sa règle de poids)

ROOT = os.path.dirname(os.path.dirname(HERE))
DT = {5126: np.float32, 5125: np.uint32, 5123: np.uint16, 5121: np.uint8}
COUNT = {"SCALAR": 1, "VEC2": 2, "VEC3": 3, "VEC4": 4}


def accessor(glb, index):
    a = glb.json["accessors"][index]
    n = COUNT[a["type"]]
    data = np.frombuffer(glb.views[a["bufferView"]], DT[a["componentType"]], count=a["count"] * n,
                         offset=a.get("byteOffset", 0))
    return data.reshape(a["count"], n)


def main():
    path = os.path.join(ROOT, "assets/models/characters/chr_breche_rig.glb")
    glb = Glb.load(path)
    joints = [glb.json["nodes"][j]["name"] for j in glb.json["skins"][0]["joints"]]
    slot = {name: i for i, name in enumerate(joints)}
    changed = 0
    for mesh in glb.json["meshes"]:
        for prim in mesh["primitives"]:
            if "JOINTS_0" not in prim["attributes"]:
                continue
            positions = accessor(glb, prim["attributes"]["POSITION"]).astype(np.float64)
            old_joints = accessor(glb, prim["attributes"]["JOINTS_0"]).astype(np.int64)
            old_weights = accessor(glb, prim["attributes"]["WEIGHTS_0"]).astype(np.float64)
            # repère glTF du modèle -> coordonnées brutes de rig_breche (inverse de rig_breche.point)
            raw = np.stack([positions[:, 0] / rig_breche.SCALE,
                            positions[:, 1] / rig_breche.SCALE + rig_breche.FLOOR,
                            positions[:, 2] / rig_breche.SCALE], 1)
            new_joints = np.zeros((len(raw), 4), np.uint16)
            new_weights = np.zeros((len(raw), 4), np.float32)
            for i, (x, y, z) in enumerate(raw):
                pairs = sorted(((v, k) for k, v in rig_breche.weights(x, y, z).items() if v > 0.0), reverse=True)[:4]
                total = sum(v for v, _ in pairs)
                for k, (value, name) in enumerate(pairs):
                    new_joints[i, k] = slot[name]
                    new_weights[i, k] = value / total
            moved = np.any(np.abs(np.sort(new_weights, 1) - np.sort(old_weights, 1)) > 0.01, axis=1) | np.any(
                np.sort(new_joints, 1) != np.sort(old_joints, 1), axis=1)
            changed += int(moved.sum())
            prim["attributes"]["JOINTS_0"] = glb._add_accessor(new_joints, 34962)
            prim["attributes"]["WEIGHTS_0"] = glb._add_accessor(new_weights, 34962)
    glb.save(path)
    print("BRÈCHE : poids recalculés, %d sommets changent d'os" % changed)


if __name__ == "__main__":
    main()
