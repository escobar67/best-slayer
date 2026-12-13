"""Mesure « le héros reste repérable » sur les captures de tools/qa/capture_direction_heros.gd (audit AAA du
2026-12-09, constat 5). Observations seulement : le script mesure, il ne juge pas.

Pour chaque capture (masques B, H, M) :
- silhouette = pixels où le rendu magenta M diffère du rendu normal B (son ombre portée, présente dans les deux, en
  est exclue ; H, le rendu sans héros, n'est pas utilisé ici) ;
- bord = bande intérieure de la silhouette (BORD px) ; fond = anneau autour d'elle (de ECART à ANNEAU px) ;
- L = luminance (Rec. 709 sur les valeurs sRGB de l'écran, 0..1) ;
- contraste du bord = (L bord − L fond) / (L fond + 0,05) (rapport de Weber adouci) ;
- écart de couleur = distance moyenne RVB (0..1,73) entre le bord et le fond le plus proche ;
- chroma du bord = moyenne de (max − min) des canaux sur le bord (part de couleur d'accent).

    python3 tools/qa/mesure_reperage_heros.py <dossier des masques> [suffixe…]
Écrit un tableau Markdown sur la sortie standard.
"""
import sys
import pathlib
import numpy as np
from PIL import Image
from scipy import ndimage

BORD = 3
ECART = 2
ANNEAU = 14
TOL = 0.3


def load(path):
    return np.asarray(Image.open(path).convert("RGB")).astype(np.float32) / 255.0


def lum(img):
    return img @ np.array([0.2126, 0.7152, 0.0722], dtype=np.float32)


def measure(prefix):
    b, h, m = (load(f"{prefix}-{k}.png") for k in "BHM")
    sil = np.abs(m - b).sum(axis=2) > TOL   # M contre B : l'ombre du héros est dans les deux
    sil = ndimage.binary_opening(sil, iterations=1)
    edge = sil & ~ndimage.binary_erosion(sil, iterations=BORD)
    ring = ndimage.binary_dilation(sil, iterations=ANNEAU) & ~ndimage.binary_dilation(sil, iterations=ECART)
    lb = lum(b)
    le, lr, lh = lb[edge].mean(), lb[ring].mean(), lb[sil].mean()
    # fond le plus proche de chaque pixel du bord : moyenne locale du fond (flou normalisé)
    ringf = ring.astype(np.float32)
    w = ndimage.uniform_filter(ringf, size=2 * ANNEAU + 1)
    local = np.stack([ndimage.uniform_filter(b[..., c] * ringf, size=2 * ANNEAU + 1) for c in range(3)], axis=2)
    local = local / np.maximum(w, 1e-6)[..., None]
    delta = np.linalg.norm(b[edge] - local[edge], axis=1).mean()
    chroma = (b[edge].max(axis=1) - b[edge].min(axis=1)).mean()
    return {"px": int(sil.sum()), "L_heros": lh, "L_bord": le, "L_fond": lr,
            "contraste": (le - lr) / (lr + 0.05), "ecart": delta, "chroma": chroma}


def main():
    folder = pathlib.Path(sys.argv[1])
    suffixes = sys.argv[2:] or None
    rows = []
    for b in sorted(folder.glob("*-B.png")):
        prefix = str(b)[:-6]
        name = pathlib.Path(prefix).name
        if suffixes and not any(name.endswith("-" + s) for s in suffixes):
            continue
        r = measure(prefix)
        rows.append((name, r))
    print("| capture | px | L héros | L bord | L fond | contraste du bord | écart de couleur bord/fond | chroma du bord |")
    print("|---|---|---|---|---|---|---|---|")
    for name, r in rows:
        print(f"| {name} | {r['px']} | {r['L_heros']:.3f} | {r['L_bord']:.3f} | {r['L_fond']:.3f} | "
              f"{r['contraste']:+.2f} | {r['ecart']:.3f} | {r['chroma']:.3f} |")


if __name__ == "__main__":
    main()
