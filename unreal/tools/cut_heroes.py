"""Détoure les héros de leurs peintures (assets/ui/roster) : le salon en ligne les pose sur leur étendard, sans le fond de
studio. La peinture reste celle du choix du héros ; seul le fond, uni et sombre, est enlevé.

  python3 unreal/tools/cut_heroes.py        (demande rembg et onnxruntime ; modèle isnet-general-use, licence Apache 2)

Écrit unreal/BestSlayer/Data/heros/<id>.png : le héros en buste large, fond transparent.
"""
from pathlib import Path

import cv2
import numpy as np
from PIL import Image
from rembg import new_session, remove

REPO = Path(__file__).resolve().parents[2]
SRC, OUT = REPO / "assets/ui/roster", REPO / "unreal/BestSlayer/Data/heros"
# identifiant : (peinture, son cadre x y l h, part de la hauteur gardée, morceaux des voisins à retirer, en pixels de la peinture)
CUTS = {
    "fantassin": ("fantassin_splash.png", (0, 0, 1024, 1536), 0.60, ()),
    "breche": ("roster_eres_faille.png", (0, 65, 506, 903), 0.62, ()),
    "severe": ("roster_eres_faille.png", (506, 10, 594, 965), 0.60, ((1012, 262, 110, 713), (985, 480, 137, 310))),
    "demain_9": ("roster_eres_faille.png", (1034, 103, 502, 872), 0.62, ((1012, 90, 70, 100),)),
}

MODEL = new_session("isnet-general-use")


def cut(name):
    file, (x, y, w, h), keep, others = CUTS[name]
    board = cv2.imread(str(SRC / file))
    im = board[y:y + h, x:x + w].copy()
    for ox, oy, ow, oh in others:  # le voisin s'efface avant le détourage : le modèle ne doit voir qu'une personne
        a, b, c, d = max(ox - x, 0), max(oy - y, 0), max(ox - x + ow, 0), max(oy - y + oh, 0)
        im[b:d, a:c] = np.median(im[:8].reshape(-1, 3), axis=0)
    soft = np.asarray(remove(Image.fromarray(cv2.cvtColor(im, cv2.COLOR_BGR2RGB)), session=MODEL, only_mask=True, post_process_mask=False)).astype(np.float32) / 255
    soft = np.clip((soft - 0.12) / 0.76, 0, 1)
    tall = int(h * keep)
    fade = np.clip((tall - np.arange(tall)) / (tall * 0.16), 0, 1) ** 0.8  # les jambes se perdent dans le tissu
    alpha = (soft[:tall] * fade[:, None] * 255).astype(np.uint8)
    out = Image.fromarray(np.dstack([cv2.cvtColor(im[:tall], cv2.COLOR_BGR2RGB), alpha]))
    out = out.crop(out.getchannel("A").getbbox())
    scale = 620 / out.height
    if scale < 1:
        out = out.resize((round(out.width * scale), 620), Image.LANCZOS)
    OUT.mkdir(parents=True, exist_ok=True)
    out.save(OUT / f"{name}.png", optimize=True)
    print(name, out.size)


if __name__ == "__main__":
    for one in CUTS:
        cut(one)
