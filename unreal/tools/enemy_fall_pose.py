#!/usr/bin/env python3
"""Pose des petits ennemis à l'instant de leur mort, pour les tests de leur chute (BSEnemyFallTest).

Lit `Data/reglages/feedback.json > enemy_ragdoll` et chaque enm_<id>_tripo_rig.glb : place des points du pantin au clip
« move » (0,2 s), en cm, dans le repère d'Unreal (x, z, y de glTF). Un bout ou un flanc sans os suit son os depuis la pose de repos.

  python3 unreal/tools/enemy_fall_pose.py            (réécrit Private/Tests/BSEnemyFallPose.h)
  python3 unreal/tools/enemy_fall_pose.py --verifier (échoue si le fichier n'est plus à jour)
"""
import json
import os
import sys

import numpy as np

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from glb_piece_boxes import ROOT, accessor, load, local, to_unreal  # noqa: E402

OUT = os.path.join(ROOT, "unreal", "BestSlayer", "Source", "BestSlayer", "Private", "Tests", "BSEnemyFallPose.h")
DATA = os.path.join(ROOT, "unreal", "BestSlayer", "Data", "reglages", "feedback.json")


def pose(doc, blob, clip, at_s):
    """Nœuds de la scène, leur place locale prise dans `clip` à `at_s`."""
    nodes = [dict(n) for n in doc["nodes"]]
    anim = next(a for a in doc["animations"] if a["name"] == clip)
    for channel in anim["channels"]:
        key = channel["target"]["path"]
        if key == "weights":
            continue
        sampler = anim["samplers"][channel["sampler"]]
        times, values = accessor(doc, blob, sampler["input"])[:, 0], accessor(doc, blob, sampler["output"])
        i = int(np.clip(np.searchsorted(times, at_s, side="right") - 1, 0, len(times) - 1))
        j = min(i + 1, len(times) - 1)
        k = 0.0 if i == j or sampler.get("interpolation") == "STEP" else float(np.clip((at_s - times[i]) / (times[j] - times[i]), 0, 1))
        a, b = values[i], values[j]
        if key == "rotation" and a @ b < 0:
            b = -b
        mix = a + (b - a) * k
        nodes[channel["target"]["node"]][key] = list(mix / np.linalg.norm(mix) if key == "rotation" else mix)
    return nodes


def worlds(nodes):
    parent = {c: i for i, n in enumerate(nodes) for c in n.get("children", [])}
    known = {}

    def world(i):
        if i not in known:
            known[i] = world(parent[i]) @ local(nodes[i]) if i in parent else local(nodes[i])
        return known[i]

    return [world(i) for i in range(len(nodes))]


def joints(kind):
    out = []
    for bone in kind["bones"]:
        for name in (bone["bone"], bone.get("tip", bone["bone"] + "+")):
            if name not in out:
                out.append(name)
    return out + [m["name"] for m in kind.get("marks", []) if m["name"] not in out]


def rows(kind, name, clip="move", at_s=0.2):
    doc, blob = load(os.path.join(ROOT, "assets", "models", "enemies", "enm_%s_tripo_rig.glb" % name))
    names = [n.get("name", "").replace(":", "_") for n in doc["nodes"]]
    rest, now = worlds(doc["nodes"]), worlds(pose(doc, blob, clip, at_s))
    out = []
    for joint in joints(kind):
        i = names.index(kind.get("prefix", "") + joint.split("+")[0])
        if "+" in joint:
            x, y, z = kind["tips"][joint]
            at = now[i] @ np.linalg.inv(rest[i]) @ np.array([x, z, y, 1.0])
        else:
            at = now[i][:, 3]
        out.append((joint, to_unreal(at[:3])))
    return out


def main():
    types = json.load(open(DATA, encoding="utf-8"))["enemy_ragdoll"]["types"]
    text = ("#pragma once\n\n#include \"CoreMinimal.h\"\n\n"
            "// Écrit par unreal/tools/enemy_fall_pose.py : ne pas modifier. Points du pantin de chaque petit ennemi en pleine course (cm, pieds à 0).\n\n"
            "struct FBSEnemyPoseRow { const TCHAR* Enemy; const TCHAR* Joint; double At[3]; };\ninline const FBSEnemyPoseRow BSEnemyFallPose[] = {\n")
    for name, kind in types.items():
        for joint, at in rows(kind, name):
            text += '\t{TEXT("%s"), TEXT("%s"), {%.1f, %.1f, %.1f}},\n' % ((name, joint) + tuple(at))
    text += "};\n"
    if "--verifier" in sys.argv:
        if not os.path.exists(OUT) or open(OUT, encoding="utf-8").read() != text:
            sys.exit("BSEnemyFallPose.h n'est plus à jour : python3 unreal/tools/enemy_fall_pose.py")
        return
    with open(OUT, "w", encoding="utf-8", newline="\n") as f:
        f.write(text)


if __name__ == "__main__":
    main()
