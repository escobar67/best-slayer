"""Vue rapide d'un corps au repos, de face et de dos, quadrillée en cm du jeu : les nombres de pieces.json (V5).

  python vue.py <id> <sortie.png> [dossier des GLB]     en haut : couleur d'origine ; en bas : après la matière de près. Écrit aussi la boîte de chaque os.
Sans lumière ni reflet : pour voir l'effet dans le jeu, `apercu.py`. Besoins : numpy, scipy, pillow, g++.
"""
import os
import sys

import numpy as np
from PIL import Image, ImageDraw

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path[:0] = [HERE, os.path.dirname(HERE)]
import calcul  # noqa: E402
import matiere_regles  # noqa: E402
import pieces  # noqa: E402

W, H = 660, 620


def splat(p, n, color, back, k, low):
    """Points du corps projetés de face ou de dos, le plus proche devant."""
    side = -1 if back else 1
    x, y, depth = (p[:, 0] * side / k + W / 2).astype(int), (H - 1 - (p[:, 2] - low) / k).astype(int), p[:, 1] * side
    seen = (n[:, 1] * side < 0.1) & (x >= 0) & (x < W - 1) & (y >= 0) & (y < H - 1)
    light = np.clip(0.75 + 0.6 * (n @ np.array([-0.35 * side, -0.6 * side, 0.72])), 0.4, 2.0)
    c = np.clip(np.where(color > 0.0031308, 1.055 * np.maximum(color, 1e-9) ** (1 / 2.4) - 0.055, 12.92 * color) * light[:, None], 0, 1) * 255
    order, out = np.flatnonzero(seen)[np.argsort(-depth[seen])], np.full((H, W, 3), 40, np.uint8)
    for dx, dy in ((1, 1), (1, 0), (0, 1), (0, 0)):
        out[y[order] + dy, x[order] + dx] = c[order]
    image = Image.fromarray(out)
    d = ImageDraw.Draw(image)
    for g in range(-300, 301, 50):
        d.line([(g + W // 2, 0), (g + W // 2, H)], fill=(0, 90, 90) if g else (150, 60, 60))
        d.text((g + W // 2 + 1, 1), str(int(g * side * k)), fill=(255, 255, 0))
        d.line([(0, H - 1 - g), (W, H - 1 - g)], fill=(0, 90, 90))
        d.text((1, H - 13 - g), str(int(g * k + low)), fill=(255, 255, 0))
    return np.asarray(image)


def main():
    model_id, target, folder = (sys.argv[1:] + ["", ""])[:3]
    s = pieces.surface(model_id, 2048, folder)
    r = calcul.corps(model_id, s["chemin"], matiere_regles.charger(), 2048)
    low, k = s["p"][:, 2].min(), max(1.0, np.ptp(s["p"][:, 2]) / (H - 15), np.abs(s["p"][:, 0]).max() * 2 / W)
    rows = [np.concatenate([splat(s["p"], s["n"], r[key], back, k, low) for back in (False, True)], 1) for key in ("base", "couleur")]
    Image.fromarray(np.concatenate(rows)).save(target)
    for i, name in enumerate(s["noms"]):
        own = s["p"][s["os"] == i]
        if len(own) > 300:
            print("{:26s} x {:5.0f} {:5.0f}   y {:5.0f} {:5.0f}   z {:5.0f} {:5.0f}".format(name, *np.stack([own.min(0), own.max(0)], 1).ravel()))


if __name__ == "__main__":
    main()
