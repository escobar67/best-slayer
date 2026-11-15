"""Épaulière du Fantassin : elle suit le bras gauche au lieu de rester à l'horizontale.

Retour de Juan David du 2026-11-15 (« il y a un pb avec les bras ») : au repos, le bras gauche descend mais
l'épaulière de pierre, pesée sur le buste (Spine2 0,6 / LeftShoulder 0,4 par `build_fantassin.py`), restait dans la
position de la pose T : une grande plaque blanche dépassait sur le côté, on voyait son dessous étiré et la peau
déchirée du haut du bras. Or la plaque couvre le haut du bras jusqu'à mi-longueur (x de 0,075 à 0,395 m dans le repère
du maillage, articulation du bras à x = 0,136).

Nouveaux poids, sans toucher maillage, texture, UV ni animations : la partie au-dessus du cou garde ses poids
(buste et clavicule), la partie au-dessus du bras suit le bras, avec un fondu entre les deux.
    t = lissage(X_IN, X_OUT, x) ; LeftArm = ARM * t ; LeftShoulder = 0,4 (1 - t) + (1 - ARM) t ; Spine2 = 0,6 (1 - t)
Les sommets de l'épaulière sont reconnus à leurs poids d'origine (0,6 / 0,4) : le script se relance sans effet.

Usage :  python3 tools/blender/reweight_fantassin_epauliere.py
"""
import os
import sys

import numpy as np

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
from glb_edit import Glb  # noqa: E402

ROOT = os.path.dirname(os.path.dirname(HERE))
PATH = os.path.join(ROOT, "assets/models/characters/chr_fantassin_anim.glb")
DT = {5126: np.float32, 5125: np.uint32, 5123: np.uint16, 5121: np.uint8}
COUNT = {"SCALAR": 1, "VEC2": 2, "VEC3": 3, "VEC4": 4}
X_IN, X_OUT = 0.10, 0.24   # début et fin du fondu (m, repère du maillage ; articulation du bras à 0,136)
ARM = 0.85                 # part du bras pour la partie extérieure


def accessor(glb, index):
    a = glb.json["accessors"][index]
    n = COUNT[a["type"]]
    data = np.frombuffer(glb.views[a["bufferView"]], DT[a["componentType"]], count=a["count"] * n,
                         offset=a.get("byteOffset", 0))
    return data.reshape(a["count"], n)


def main():
    glb = Glb.load(PATH)
    joints = [glb.json["nodes"][j]["name"] for j in glb.json["skins"][0]["joints"]]
    slot = {name: i for i, name in enumerate(joints)}
    spine, clavicle, arm = slot["mixamorig:Spine2"], slot["mixamorig:LeftShoulder"], slot["mixamorig:LeftArm"]
    prim = glb.json["meshes"][0]["primitives"][0]
    positions = accessor(glb, prim["attributes"]["POSITION"]).astype(np.float64)
    joints_in = accessor(glb, prim["attributes"]["JOINTS_0"]).astype(np.int64)
    weights_in = accessor(glb, prim["attributes"]["WEIGHTS_0"]).astype(np.float64)
    if weights_in.max() > 1.5:
        weights_in = weights_in / (255.0 if weights_in.max() <= 255 else 65535.0)

    def weight(bone):
        return (weights_in * (joints_in == bone)).sum(1)

    pad = (np.abs(weight(spine) - 0.6) < 0.02) & (np.abs(weight(clavicle) - 0.4) < 0.02)
    u = np.clip((positions[:, 0] - X_IN) / (X_OUT - X_IN), 0.0, 1.0)
    t = u * u * (3.0 - 2.0 * u)
    new_joints = joints_in.astype(np.uint16).copy()
    new_weights = weights_in.astype(np.float32).copy()
    for i in np.nonzero(pad)[0]:
        values = [(ARM * t[i], arm), (0.4 * (1.0 - t[i]) + (1.0 - ARM) * t[i], clavicle), (0.6 * (1.0 - t[i]), spine)]
        values = sorted([v for v in values if v[0] > 1e-4], reverse=True)
        total = sum(v for v, _ in values)
        new_joints[i] = 0
        new_weights[i] = 0.0
        for k, (value, bone) in enumerate(values):
            new_joints[i, k] = bone
            new_weights[i, k] = value / total
    prim["attributes"]["JOINTS_0"] = glb._add_accessor(new_joints, 34962)
    prim["attributes"]["WEIGHTS_0"] = glb._add_accessor(new_weights, 34962)
    glb.save(PATH)
    print("FANTASSIN : épaulière, %d sommets ; %d suivent surtout le bras" % (pad.sum(), int((t[pad] > 0.5).sum())))


if __name__ == "__main__":
    main()
