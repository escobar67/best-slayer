"""Cuit les textures des effets AAA des héros (chantier « attaques AAA », 2026-11-23).

Toutes les textures sont calculées (aucune image tierce) et raccordables bord à bord : les bruits sont filtrés dans le
domaine fréquentiel (donc périodiques), les cellules sont calculées sur un tore. Relancer le script redonne exactement
les mêmes fichiers (graine fixe).

    python3 tools/vfx/bake_textures.py          # écrit assets/vfx/textures/*.png

Sorties :
  fx_noise.png   512², RGBA : R = nuages (fbm), G = cellules fissurées (Worley inversé), B = filets étirés en X
                 (pour les traînées qui défilent le long de l'arc), A = grain fin.
  fx_flare.png   256², éclat en étoile (cœur, 4 grands rayons, 4 petits, halo) — luminance en niveaux de gris.
  fx_smoke.png   1024², planche 4×4 d'une bouffée de fumée qui gonfle puis se déchire (alpha prémultiplié dans RGB=1).
  fx_shards.png  256², éclats anguleux (pour les étincelles « métal » et les débris d'énergie).
Dépendances : numpy, pillow.
"""
import os
import numpy as np
from PIL import Image

ROOT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
OUT = os.path.join(ROOT, "assets", "vfx", "textures")
RNG = np.random.default_rng(20261123)


def norm(a):
    a = a - a.min()
    return a / max(a.max(), 1e-9)


def spectral(n, beta, aniso=(1.0, 1.0), lo=1.0):
    """Bruit périodique de spectre 1/f^beta (aniso étire les fréquences en x / y)."""
    white = RNG.standard_normal((n, n))
    fx = np.fft.fftfreq(n)[None, :] * n / aniso[0]
    fy = np.fft.fftfreq(n)[:, None] * n / aniso[1]
    f = np.sqrt(fx * fx + fy * fy)
    f[0, 0] = 1.0
    amp = 1.0 / np.power(np.maximum(f, lo), beta)
    amp[0, 0] = 0.0
    return norm(np.real(np.fft.ifft2(np.fft.fft2(white) * amp)))


def worley(n, cells):
    """Distance au point le plus proche sur un tore (cellules raccordables), F2 - F1 pour des fissures nettes."""
    pts = RNG.random((cells, 2)) * n
    yy, xx = np.mgrid[0:n, 0:n].astype(np.float32)
    d1 = np.full((n, n), 1e9, np.float32)
    d2 = np.full((n, n), 1e9, np.float32)
    for px, py in pts:
        dx = np.abs(xx - px)
        dy = np.abs(yy - py)
        dx = np.minimum(dx, n - dx)
        dy = np.minimum(dy, n - dy)
        d = np.sqrt(dx * dx + dy * dy)
        nd2 = np.where(d < d1, d1, np.minimum(d2, d))
        d1 = np.minimum(d1, d)
        d2 = nd2
    return norm(d2 - d1)


def to8(a):
    return (np.clip(a, 0.0, 1.0) * 255.0 + 0.5).astype(np.uint8)


def noise_tex():
    n = 512
    r = spectral(n, 1.6, lo=2.0)
    cracks = 1.0 - np.power(worley(n, 48), 0.35)          # 1 sur les fissures, 0 au cœur des cellules
    g = norm(cracks * 0.75 + spectral(n, 1.2, lo=4.0) * 0.25)
    b = spectral(n, 1.5, aniso=(0.7, 6.0), lo=1.0)         # filets longs en X
    a = spectral(n, 0.9, lo=8.0)
    img = np.stack([to8(r), to8(g), to8(b), to8(a)], axis=-1)
    Image.fromarray(img, "RGBA").save(os.path.join(OUT, "fx_noise.png"), optimize=True)


def flare_tex():
    n = 256
    yy, xx = np.mgrid[0:n, 0:n].astype(np.float32)
    x = (xx - n / 2 + 0.5) / (n / 2)
    y = (yy - n / 2 + 0.5) / (n / 2)
    r = np.sqrt(x * x + y * y)
    ang = np.arctan2(y, x)
    core = np.exp(-r * r * 60.0)
    halo = np.exp(-r * 4.5) * 0.35
    big = np.power(np.abs(np.cos(ang * 2.0)), 90.0) * np.exp(-r * 2.2)
    small = np.power(np.abs(np.cos(ang * 2.0 + np.pi / 4)), 160.0) * np.exp(-r * 4.5) * 0.6
    v = np.clip(core + halo + big + small, 0.0, 1.0) * np.clip(1.0 - r, 0.0, 1.0) ** 0.5
    Image.fromarray(to8(v), "L").save(os.path.join(OUT, "fx_flare.png"), optimize=True)


def smoke_tex():
    tile, grid = 256, 4
    frames = grid * grid
    base = spectral(tile, 1.7, lo=2.0)
    detail = spectral(tile, 1.1, lo=6.0)
    yy, xx = np.mgrid[0:tile, 0:tile].astype(np.float32)
    x = (xx - tile / 2) / (tile / 2)
    y = (yy - tile / 2) / (tile / 2)
    sheet = np.zeros((tile * grid, tile * grid), np.float32)
    for f in range(frames):
        t = f / (frames - 1)
        rad = 0.35 + 0.6 * (1.0 - (1.0 - t) ** 2.5)           # la bouffée gonfle vite puis ralentit
        # Le bruit défile vers l'extérieur avec l'âge : la matière bouillonne au lieu d'être figée
        sh = int(t * tile * 0.18)
        n = np.roll(base, sh, axis=0) * 0.6 + np.roll(detail, -sh, axis=1) * 0.4
        r = np.sqrt(x * x + y * y) / rad
        shape = np.clip(1.0 - r * r, 0.0, 1.0)
        billow = np.clip((n - 0.25) / 0.6, 0.0, 1.0)
        thresh = 0.05 + 0.6 * t ** 1.8                        # elle se déchire en fin de vie
        dens = np.clip((shape * (0.35 + 0.9 * billow) - thresh) / 0.75, 0.0, 1.0) ** 1.4 * (1.0 - 0.35 * t)
        dens *= np.clip((0.98 - np.sqrt(x * x + y * y)) / 0.15, 0.0, 1.0)   # jamais coupée par la case
        gy, gx = divmod(f, grid)
        sheet[gy * tile:(gy + 1) * tile, gx * tile:(gx + 1) * tile] = dens
    rgba = np.stack([np.full_like(sheet, 1.0), np.full_like(sheet, 1.0), np.full_like(sheet, 1.0), sheet], -1)
    Image.fromarray(to8(rgba), "RGBA").save(os.path.join(OUT, "fx_smoke.png"), optimize=True)


def shards_tex():
    n = 256
    img = Image.new("L", (n, n), 0)
    from PIL import ImageDraw, ImageFilter
    d = ImageDraw.Draw(img)
    # Losange effilé (éclat d'acier) : long en Y pour être étiré dans le sens de la vitesse
    d.polygon([(n / 2, 4), (n / 2 + 26, n / 2), (n / 2, n - 4), (n / 2 - 26, n / 2)], fill=255)
    img = img.filter(ImageFilter.GaussianBlur(3))
    core = Image.new("L", (n, n), 0)
    ImageDraw.Draw(core).polygon([(n / 2, 30), (n / 2 + 9, n / 2), (n / 2, n - 30), (n / 2 - 9, n / 2)], fill=255)
    v = np.maximum(np.asarray(img, np.float32) / 255.0 * 0.55, np.asarray(core, np.float32) / 255.0)
    Image.fromarray(to8(v), "L").save(os.path.join(OUT, "fx_shards.png"), optimize=True)


if __name__ == "__main__":
    os.makedirs(OUT, exist_ok=True)
    noise_tex()
    flare_tex()
    smoke_tex()
    shards_tex()
    for f in sorted(os.listdir(OUT)):
        if f.endswith(".png"):
            print(f, os.path.getsize(os.path.join(OUT, f)) // 1024, "Kio")
