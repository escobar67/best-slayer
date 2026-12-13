"""Texture de fissures des portails (audit AAA 2026-12-09, constat 16, 2026-12-10).

Sortie : assets/vfx/textures/fx_cracks.png (512 px, tuilable, graine fixe).
  R = fissures fines (Voronoi F2-F1 déformé, 48 cellules), G = grandes fissures (14 cellules).
Lue par assets/shaders/fx_portal_ground.gdshader (veines incandescentes au sol sous les portails).

Usage : python3 tools/vfx/gen_portal_textures.py
"""
import pathlib

import numpy as np
from PIL import Image

N = 512
OUT = pathlib.Path(__file__).resolve().parents[2] / "assets/vfx/textures/fx_cracks.png"


def fbm(n: int, octaves: int, seed: int) -> np.ndarray:
    """Bruit de valeur fractal tuilable (interpolation lissée sur une grille périodique)."""
    r = np.random.default_rng(seed)
    out = np.zeros((n, n))
    amp, tot = 1.0, 0.0
    for o in range(octaves):
        g = 2 ** (o + 2)
        grid = r.random((g, g))
        x = np.linspace(0, g, n, endpoint=False)
        i = np.floor(x).astype(int)
        f = x - i
        f = f * f * (3 - 2 * f)
        a = grid[np.ix_(i % g, i % g)]
        b = grid[np.ix_((i + 1) % g, i % g)]
        c = grid[np.ix_(i % g, (i + 1) % g)]
        d = grid[np.ix_((i + 1) % g, (i + 1) % g)]
        fy, fx = f[:, None], f[None, :]
        out += (a * (1 - fy) * (1 - fx) + b * fy * (1 - fx) + c * (1 - fy) * fx + d * fy * fx) * amp
        tot += amp
        amp *= 0.5
    return out / tot


def voronoi_edges(cells: int, warp: float, seed: int) -> np.ndarray:
    """Distance au bord de cellule (F2 - F1), tuilable, coordonnées déformées par un bruit."""
    r = np.random.default_rng(seed)
    # points écartés (sur le tore) : deux points trop proches font une tache au lieu d'une fissure
    min_d = 0.7 / np.sqrt(cells)
    found: list = []
    while len(found) < cells:
        c = r.random(2)
        if all(np.hypot(*((c - q + 0.5) % 1 - 0.5)) >= min_d for q in found):
            found.append(c)
    pts = np.array(found)
    yy, xx = np.mgrid[0:N, 0:N] / N
    px = (xx + (fbm(N, 4, seed + 1) - 0.5) * warp) % 1
    py = (yy + (fbm(N, 4, seed + 2) - 0.5) * warp) % 1
    d1 = np.full((N, N), 9.0)
    d2 = np.full((N, N), 9.0)
    for ox in (-1, 0, 1):
        for oy in (-1, 0, 1):
            for p in pts:
                d = np.hypot(px - (p[0] + ox), py - (p[1] + oy))
                m = d < d1
                d2 = np.where(m, d1, np.minimum(d2, d))
                d1 = np.where(m, d, d1)
    return d2 - d1


def main() -> None:
    fine = np.clip(1 - voronoi_edges(48, 0.12, 3) / 0.012, 0, 1) ** 1.5
    wide = np.clip(1 - voronoi_edges(14, 0.18, 9) / 0.02, 0, 1) ** 1.5
    img = np.stack([fine * 255, wide * 255, np.zeros_like(fine)], -1).astype(np.uint8)
    Image.fromarray(img).save(OUT)
    print("écrit", OUT)


if __name__ == "__main__":
    main()
