"""Relève dans journal.json (filmer_heros.py, 30 images/s) ce qui se voit comme un défaut de geste.

  python mesurer_gestes.py <dossier de prise> [...]
Sauts : un os tourne de plus de 60° entre deux images. Figé : aucun os ne bouge de plus de 0,6 cm/image pendant plus de 0,15 s
(« arrêt » : tout est exactement immobile, donc l'arrêt sur image du jeu et non le clip). Glisse : un pied resté au sol se
déplace de plus de 10 cm pendant un même appui, le héros lui-même n'avançant pas.
"""
import json
import os
import sys

import numpy as np

OS = ["Hips", "Spine2", "Head"] + [s + b for s in ("Left", "Right") for b in ("Arm", "ForeArm", "Hand", "UpLeg", "Leg", "Foot", "ToeBase")]
TURN, STILL, SPAN, SLIDE, LOW = 60.0, 0.6, 5, 10.0, 4.0


def runs(mask):
    """Suites de vrais : (début, fin comprise)."""
    edge = np.flatnonzero(np.diff(np.concatenate([[0], mask.astype(int), [0]])))
    return list(zip(edge[::2], edge[1::2] - 1))


def measure(rows):
    data = np.array([r["os"] for r in rows], float)
    hero, when, clip = np.array([r["héros_xy"] for r in rows]), [r["t"] for r in rows], [(r["geste"] or "?").split("__")[-1] for r in rows]
    found = {"sauts": [], "figé": [], "glisse": []}
    turn = np.degrees(2 * np.arccos(np.clip(np.abs((data[1:, :, 3:] * data[:-1, :, 3:]).sum(2)), 0, 1)))
    for i in np.flatnonzero(turn.max(1) > TURN):
        worst = int(turn[i].argmax())
        found["sauts"].append("%.2f %s>%s %s %d°" % (when[i + 1], clip[i], clip[i + 1], OS[worst], turn[i, worst]))
    local = data[:, :, :3] - np.pad(hero, ((0, 0), (0, 1)))[:, None]
    step = np.linalg.norm(np.diff(local, axis=0), axis=2).max(1)
    for a, b in runs(step < STILL):
        if b - a + 1 >= SPAN:
            found["figé"].append("%.2f à %.2f %s%s" % (when[a], when[b + 1], clip[b], " (arrêt)" if (step[a:b + 1] < 0.02).mean() > 0.6 else ""))
    for side in ("Left", "Right"):
        toe = data[:, OS.index(side + "ToeBase"), :3]
        floor = np.percentile(toe[:, 2], 5)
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
