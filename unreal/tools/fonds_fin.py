"""Fonds de la victoire et de la défaite : les deux peintures du jeu, sans le personnage peint. L'écran y met le héros du
joueur (victoire) ou ce qui l'a battu (défaite).

  python3 unreal/tools/fonds_fin.py      (demande opencv-python et numpy)

Lit assets/ui/astral/bg_victoire.jpg et bg_defaite.jpg, écrit unreal/BestSlayer/Data/lieux/victoire.jpg et defaite.jpg.
"""
from pathlib import Path

import cv2
import numpy as np

REPO = Path(__file__).resolve().parents[2]
FROM, OUT = REPO / "assets/ui/astral", REPO / "unreal/BestSlayer/Data/lieux"


def clone(image, source, box, soft):
    """Pose source sur image dans box (x0, y0, x1, y1), bord fondu sur soft px, lumière raccordée."""
    x0, y0, x1, y1 = box
    mask = np.zeros((y1 - y0, x1 - x0), np.float32)
    mask[soft:-soft, soft:-soft] = 1
    mask = cv2.GaussianBlur(mask, (0, 0), soft / 2.2)[..., None]
    here = image[y0:y1, x0:x1].astype(np.float32)
    image[y0:y1, x0:x1] = np.clip(here * (1 - mask) + source.astype(np.float32) * mask, 0, 255).astype(np.uint8)


def defaite():
    image = cv2.imread(str(FROM / "bg_defaite.jpg"))
    # Le sol de droite, retourné, couvre l'homme à genoux et son épée : les dalles fuient déjà vers le même point
    x0, x1, y0, y1 = 20, 860, 596, 985
    mirror = image[y0:y1, 1920 - x1:1920 - x0][:, ::-1]
    clone(image, mirror, (x0, y0, x1, y1), 26)
    return image


def victoire():
    image = cv2.imread(str(FROM / "bg_victoire.jpg"))
    # Chaque bande se retourne de ses deux bords : la gauche garde la brume, la droite le soleil levant
    for x0, x1, y0, y1 in ((1368, 1490, 486, 690), (1352, 1500, 664, 850)):
        wide = x1 - x0
        left = image[y0:y1, x0 - wide:x0][:, ::-1].astype(np.float32)
        right = image[y0:y1, x1:x1 + wide][:, ::-1].astype(np.float32)
        t = np.clip((np.linspace(0, 1, wide, dtype=np.float32) - 0.42) / 0.5, 0, 1)
        t = (t * t * (3 - 2 * t))[None, :, None]
        clone(image, left * (1 - t) + right * t, (x0, y0, x1, y1), 9)
    return image


if __name__ == "__main__":
    for name, make in (("defaite", defaite), ("victoire", victoire)):
        cv2.imwrite(str(OUT / f"{name}.jpg"), make(), [cv2.IMWRITE_JPEG_QUALITY, 90])
        print(name)
