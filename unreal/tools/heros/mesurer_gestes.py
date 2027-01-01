"""Relève dans journal.json (filmer_heros.py, 30 images/s) ce qui se voit comme un défaut de geste.

  python mesurer_gestes.py <dossier de prise> [...]
Sauts : un membre change de direction de plus de 60° entre deux images. Vrille : un os tourne de plus de 90° sur lui-même par
rapport à l'os qui le porte (la peau se tord). Un coup rapide dépasse 60° sans défaut : à regarder dans le film.
Figé : aucun os ne bouge de plus de 0,1 cm/image (3 cm/s) pendant plus de 0,15 s
(« arrêt » : tout est exactement immobile, donc l'arrêt sur image du jeu et non le clip). Glisse : un pied resté au sol se
déplace de plus de 10 cm pendant un même appui, le héros lui-même n'avançant pas.
"""
import json
import os
import sys

import numpy as np

OS = ["Hips", "Spine2", "Head"] + [s + b for s in ("Left", "Right") for b in ("Arm", "ForeArm", "Hand", "UpLeg", "Leg", "Foot", "ToeBase")]
TURN, TWIST, STILL, SPAN, SLIDE, LOW, AIR = 60.0, 90.0, 0.1, 5, 10.0, 4.0, 25.0
NEXT = {"Hips": "Spine2", "Spine2": "Head", **{s + a: s + b for s in ("Left", "Right") for a, b in (("Arm", "ForeArm"), ("ForeArm", "Hand"), ("UpLeg", "Leg"), ("Leg", "Foot"), ("Foot", "ToeBase"))}}
UNDER = {**{s + a: s + b for s in ("Left", "Right") for b, a in (("Arm", "ForeArm"), ("ForeArm", "Hand"), ("UpLeg", "Leg"), ("Leg", "Foot"))}}


def runs(mask):
    """Suites de vrais : (début, fin comprise)."""
    edge = np.flatnonzero(np.diff(np.concatenate([[0], mask.astype(int), [0]])))
    return list(zip(edge[::2], edge[1::2] - 1))


def measure(rows):
    data = np.array([r["os"] for r in rows], float)
    hero, when, clip = np.array([r["héros_xy"] for r in rows]), [r["t"] for r in rows], [(r["geste"] or "?").split("__")[-1] for r in rows]
    found = {"sauts": [], "vrille": [], "figé": [], "glisse": []}
    for bone, child in NEXT.items():
        way = data[:, OS.index(child), :3] - data[:, OS.index(bone), :3]
        way /= np.linalg.norm(way, axis=1, keepdims=True)
        turn = np.degrees(np.arccos(np.clip((way[1:] * way[:-1]).sum(1), -1, 1)))
        found["sauts"] += ["%.2f %s>%s %s %d°" % (when[i + 1], clip[i], clip[i + 1], bone, turn[i]) for i in np.flatnonzero(turn > TURN)]
    for bone, parent in UNDER.items():
        a, b = data[:, OS.index(parent), 3:] * [-1, -1, -1, 1], data[:, OS.index(bone), 3:]
        own = np.concatenate([a[:, 3:] * b[:, :3] + b[:, 3:] * a[:, :3] + np.cross(a[:, :3], b[:, :3]), a[:, 3:] * b[:, 3:] - (a[:, :3] * b[:, :3]).sum(1, keepdims=True)], 1)
        turn = np.degrees(2 * np.arccos(np.clip(np.abs((own[1:] * own[:-1]).sum(1)), 0, 1)))
        found["vrille"] += ["%.2f %s %s %d°" % (when[i + 1], clip[i + 1], bone, turn[i]) for i in np.flatnonzero(turn > TWIST)]
    found["sauts"].sort()
    local = data[:, :, :3] - np.pad(hero, ((0, 0), (0, 1)))[:, None]
    step = np.linalg.norm(np.diff(local, axis=0), axis=2).max(1)
    for a, b in runs(step < STILL):
        if b - a + 1 >= SPAN:
            found["figé"].append("%.2f à %.2f %s%s" % (when[a], when[b + 1], clip[b], " (arrêt)" if (step[a:b + 1] < 0.005).mean() > 0.6 else ""))
    for side in ("Left", "Right"):
        toe = data[:, OS.index(side + "ToeBase"), :3]
        floor = np.percentile(toe[:, 2], 5)
        if floor > AIR:                    # Sévère flotte : ses pieds ne touchent jamais le sol, rien ne glisse
            continue
        for a, b in runs(toe[:, 2] < floor + LOW):
            if b - a < 2:
                continue
            path = toe[a:b + 1, :2] - toe[a, :2]
            far, moved = np.linalg.norm(path, axis=1), np.linalg.norm(hero[b] - hero[a])
            if far.max() > SLIDE and moved < 15:
                i = int(far.argmax())
                found["glisse"].append("%s %.2f à %.2f %s %.0f cm" % ("gauche" if side == "Left" else "droit", when[a], when[a + i], clip[a + i], far[i]))
    return found


def main():
    for folder in sys.argv[1:]:
        with open(os.path.join(folder, "journal.json"), encoding="utf-8") as handle:
            rows = json.load(handle)["images"]
        print("==", os.path.basename(os.path.normpath(folder)))
        for moment in dict.fromkeys(r["moment"] for r in rows):
            for kind, items in measure([r for r in rows if r["moment"] == moment]).items():
                if items:
                    print("  %-18s %-7s %s" % (moment, kind, " ; ".join(items)))


if __name__ == "__main__":
    main()
