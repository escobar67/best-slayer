"""Cuit les deux planches d'usure communes à toutes les arènes, à partir de photos CC0 (voir assets/textures/pbr/LICENCES.md).

  python3 cuire_usure.py <dossier des photos>       (pip install numpy pillow scipy)

Le dossier contient les cartes 2K de Poly Haven (cracked_concrete_Displacement.png, rock_boulder_cracked_Displacement.png,
concrete_floor_damaged_01_Diffuse.jpg) et les archives ambientCG décompressées (Leaking003, Metal053C). Sorties, dans unreal/BestSlayer/SourceAssets/Usure/ :

  relief.png  RG = pente (format DirectX : vert vers le bas de l'image, rien à retourner dans Unreal), B = 0,5 pierre saine ; plus sombre = fissure ; plus clair = éclat
  taches.png  R = coulures (le haut de l'image est le départ de l'eau), G = rouille qui perce la peinture, B = taches et auréoles du sol

Les deux se répètent sans couture. Lues par usure.py (matières d'Unreal) et par les aperçus.
"""
import os
import sys

import numpy as np
from PIL import Image
from scipy import ndimage as nd

HERE = os.path.dirname(os.path.abspath(__file__))
OUT = os.path.normpath(os.path.join(HERE, "..", "..", "..", "BestSlayer", "SourceAssets", "Usure"))
N = 2048


def grey(path, n=N):
    im = Image.open(path)
    a = np.asarray(im, np.float32)
    a = a[..., 0] if a.ndim == 3 else a
    a = a / (65535.0 if a.max() > 255 else 255.0)
    return np.asarray(Image.fromarray(a).resize((n, n), Image.LANCZOS)) if a.shape != (n, n) else a


def soft(a, s):
    return nd.gaussian_filter(a, s, mode="wrap")


def ramp(a, lo, hi):
    t = np.clip((a - lo) / (hi - lo), 0, 1)
    return t * t * (3 - 2 * t)


def slope(h, gain):
    """Pente d'une hauteur, en (x, y) de la photo ; y vers le haut (OpenGL)."""
    gx = (np.roll(h, -1, 1) - np.roll(h, 1, 1)) * 0.5 * gain
    gy = (np.roll(h, 1, 0) - np.roll(h, -1, 0)) * 0.5 * gain
    return -gx, -gy


def creux(h, wide):
    """Profondeur sous la moyenne locale, 1 = les creux les plus marqués."""
    d = soft(h, wide) - soft(h, 0.7)
    return np.clip(d / np.quantile(d, 0.985), 0, 1)


def bruit(cells, seed):
    """Bruit doux qui se répète, centré, écart type 1."""
    g = np.random.default_rng(seed).standard_normal((cells, cells))
    a = soft(np.kron(g, np.ones((N // cells, N // cells))), N / cells * 0.55)
    return (a - a.mean()) / a.std()


def main(src):
    os.makedirs(OUT, exist_ok=True)
    h_big, h_rock = (grey(os.path.join(src, k + "_Displacement.png")) for k in ("cracked_concrete", "rock_boulder_cracked"))
    # grandes fissures aux bords émiettés (béton éclaté), puis un réseau plus fin (roche fendue) dans les plaques restées saines
    big = ramp(creux(h_big, 40), 0.06, 0.60)
    big = np.maximum(big, 0.85 * soft(nd.grey_closing(big, size=(23, 23), mode="wrap"), 1.5))   # les miettes ne coupent pas la fissure
    fine = np.roll(ramp(creux(h_rock, 10), 0.42, 0.95), (311, 173), (0, 1))
    fine *= ramp(bruit(8, 3), -0.3, 0.9) * (1 - ramp(soft(big, 14), 0.03, 0.2))
    crack = np.maximum(big, 0.7 * fine)
    # éclats : la pierre part par plaques au bord des grandes fissures et par petits trous ailleurs, contour rongé par la roche
    rock = h_rock - soft(h_rock, 60)
    rock /= rock.std()
    near = soft(big, 34)
    field = 1.5 * (near / near.std() - 1.2) * 0.5 + 0.85 * bruit(16, 5) + 0.45 * bruit(64, 7) + 0.40 * rock
    lost = ramp(field, *np.quantile(field, (0.865, 0.885)))
    lost = nd.grey_opening(lost, size=(7, 7), mode="wrap")
    # hauteur : fissure en V, éclat en cuvette à fond de roche cassée, peau de la pierre à peine marquée
    deep = soft(lost, 9) * lost
    height = -1.0 * soft(crack, 1.2) - 1.1 * soft(lost, 1.6) - 1.2 * deep + 0.42 * soft(rock, 1.5) * soft(lost, 3) + 0.03 * rock
    nx, ny = slope(height, 5.0)
    k = 1.0 / np.sqrt(nx * nx + ny * ny + 1)
    lost = lost * (0.62 + 0.38 * np.clip(0.5 + 0.3 * rock, 0, 1))
    relief = np.stack((nx * k * 0.5 + 0.5, 0.5 - ny * k * 0.5, np.where(lost > crack, 0.5 + 0.5 * lost, 0.5 - 0.5 * crack)), -1)
    Image.fromarray((np.clip(relief, 0, 1) * 255 + 0.5).astype(np.uint8)).save(os.path.join(OUT, "relief.png"), optimize=True)

    n = 1024
    run = grey(os.path.join(src, "Leaking003_2K-JPG_Opacity.jpg"), n)
    run = nd.median_filter(run, 3, mode="wrap")   # points isolés du scan
    run = run * ramp(np.linspace(0, 1, n), 0.0, 0.05)[:, None]     # le départ se fond : la planche se répète aussi en hauteur
    c = np.asarray(Image.open(os.path.join(src, "Metal053C_2K-JPG_Color.jpg")).convert("RGB").resize((n, n), Image.LANCZOS), np.float32) / 255
    rust = ramp(c[..., 0] - c[..., 2], 0.10, 0.38)
    f = np.asarray(Image.open(os.path.join(src, "concrete_floor_damaged_01_Diffuse.jpg")).convert("L").resize((n, n), Image.LANCZOS), np.float32) / 255
    f = soft(f, 1.0)
    stain = 1 - np.clip((f - np.quantile(f, 0.02)) / (np.quantile(f, 0.98) - np.quantile(f, 0.02)), 0, 1)
    Image.fromarray((np.stack((run, rust, stain), -1) * 255 + 0.5).astype(np.uint8)).save(os.path.join(OUT, "taches.png"), optimize=True)
    print("fissures {:.1%}  éclats {:.1%}  coulures {:.1%}  rouille {:.1%}  taches {:.2f}".format(crack.mean(), lost.mean(), run.mean(), rust.mean(), stain.mean()))


if __name__ == "__main__":
    main(sys.argv[1])
