"""Atlas des zones au sol et planches d'élément tirés du Particle Pack de Kenney (CC0), retour AAA du 2026-12-10.

Sources : assets/vfx/textures_cc0/kenney_particle_pack/*.png (512², niveaux de gris sur fond noir ; voir SOURCE.md).
Relancer le script redonne exactement les mêmes fichiers (graine fixe).

    python3 tools/vfx/build_zone_textures.py            # écrit les fichiers ci-dessous
    python3 tools/vfx/build_zone_textures.py --apercu   # écrit aussi un aperçu dans le dossier courant

Sorties :
  assets/vfx/zones/zone_atlas.png   1024², grille 2×2 de 512 : R = 4 flammes (flame_01-04), G = 4 toiles d'arcs
                                    électriques (spark_01-04), B = 4 fumées (smoke_02/04/05/07). A = 255.
  assets/vfx/zones/zone_ground.png  512² : R = brûlure étoilée (scorch_02), G = débris / cendres (dirt_03),
                                    B = nuage doux (fire_02). A = 255.
  assets/vfx/flipbooks/arc_web.png      8×8 images de 128 px : toile d'arcs qui crépite puis s'éteint (coups de foudre).
  assets/vfx/flipbooks/flame_tongue.png 8×8 images de 128 px : langue de flamme peinte qui monte, se tord et se
                                    déchire (coups de feu).
Format des planches : celui de tools/vfx/gen_flipbooks.py (R = chaleur, G = ordre d'érosion, B = R, A = densité).

Dépendances : numpy, scipy, pillow.
"""
import os
import sys
import numpy as np
from PIL import Image
from scipy.ndimage import map_coordinates, gaussian_filter, rotate, zoom

ROOT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
SRC = os.path.join(ROOT, "assets", "vfx", "textures_cc0", "kenney_particle_pack")
ZONES = os.path.join(ROOT, "assets", "vfx", "zones")
FLIP = os.path.join(ROOT, "assets", "vfx", "flipbooks")
RNG = np.random.default_rng(20261210)


def load(name):
    """Image source en flottants [0, 1] (luminance)."""
    im = Image.open(os.path.join(SRC, name + ".png")).convert("L")
    return np.asarray(im, dtype=np.float32) / 255.0


def to8(a):
    return np.clip(np.round(a * 255.0), 0, 255).astype(np.uint8)


def edge_fade(a, px):
    """Bords mis à zéro sur `px` pixels (pas de fuite entre cases avec les mipmaps)."""
    n = a.shape[0]
    r = np.minimum(np.arange(n), np.arange(n)[::-1]).astype(np.float32)
    w = np.clip(r / max(px, 1), 0.0, 1.0)
    return a * w[:, None] * w[None, :]


def atlas2(cells):
    """Quatre images 512² → une image 1024² (cases lues de gauche à droite puis de haut en bas)."""
    out = np.zeros((1024, 1024), np.float32)
    for i, c in enumerate(cells):
        y, x = divmod(i, 2)
        out[y * 512:(y + 1) * 512, x * 512:(x + 1) * 512] = edge_fade(c, 6)
    return out


def build_zone_textures():
    os.makedirs(ZONES, exist_ok=True)
    r = atlas2([load("flame_0%d" % i) for i in (1, 2, 3, 4)])
    g = atlas2([load("spark_0%d" % i) for i in (1, 2, 3, 4)])
    b = atlas2([load(n) for n in ("smoke_02", "smoke_04", "smoke_05", "smoke_07")])
    rgba = np.dstack([to8(r), to8(g), to8(b), np.full_like(to8(r), 255)])
    Image.fromarray(rgba, "RGBA").save(os.path.join(ZONES, "zone_atlas.png"), optimize=True)
    gr = np.dstack([to8(edge_fade(load("scorch_02"), 4)), to8(load("dirt_03")), to8(load("fire_02")),
                    np.full((512, 512), 255, np.uint8)])
    Image.fromarray(gr, "RGBA").save(os.path.join(ZONES, "zone_ground.png"), optimize=True)
    return rgba, gr


def place(src, size, angle, scale, dx=0.0, dy=0.0):
    """`src` (carré) tourné de `angle`°, mis à l'échelle et décalé (en part de la case), dans une case de `size`."""
    s = zoom(src, size / src.shape[0], order=1)
    s = rotate(s, angle, reshape=False, order=1, mode="constant")
    n = size
    yy, xx = np.mgrid[0:n, 0:n].astype(np.float32)
    cx = (xx - n * 0.5 - dx * n) / scale + n * 0.5
    cy = (yy - n * 0.5 - dy * n) / scale + n * 0.5
    return map_coordinates(s, [cy, cx], order=1, mode="constant", cval=0.0)


def flow_noise(n, seed, sigma):
    rng = np.random.default_rng(seed)
    return gaussian_filter(rng.standard_normal((n, n)).astype(np.float32), sigma, mode="wrap")


def build_arc_web(cell=128):
    """Toile d'arcs : quatre images d'arcs tournées, qui crépitent (on/off), grossissent un peu puis s'éteignent."""
    webs = [load("spark_0%d" % i) for i in (1, 2, 3, 4)]
    sheet = np.zeros((8 * cell, 8 * cell, 4), np.float32)
    for f in range(64):
        t = f / 63.0
        k = RNG.integers(0, 4)
        ang = RNG.uniform(0.0, 360.0)
        sc = 0.75 + 0.35 * t
        a = place(webs[k], cell, ang, sc)
        # Deuxième toile plus faible : l'arc se ramifie
        a = np.maximum(a, 0.55 * place(webs[(k + 1 + RNG.integers(0, 3)) % 4], cell, ang + 90.0, sc * 0.8))
        flicker = 1.0 if RNG.uniform() < 0.8 - 0.45 * t else 0.35
        life = 1.0 if t < 0.55 else max(0.0, 1.0 - (t - 0.55) / 0.45)
        heat = np.clip(a * 1.35, 0.0, 1.0) * flicker * life
        dens = np.clip(a * 2.2, 0.0, 1.0) * life
        ero = np.clip(gaussian_filter(a, 1.5) * 1.6, 0.0, 1.0)
        y, x = divmod(f, 8)
        sl = (slice(y * cell, (y + 1) * cell), slice(x * cell, (x + 1) * cell))
        sheet[sl] = np.dstack([edge_fade(heat, 3), edge_fade(ero, 3), edge_fade(heat, 3), edge_fade(dens, 3)])
    return sheet


def build_flame_tongue(cell=128):
    """Langue de flamme : les deux flammes peintes de Kenney (et leurs miroirs) fondues l'une dans l'autre, tordues par
    un bruit qui monte ; la flamme jaillit du bas, lèche, puis se déchire par le haut (G bas en haut)."""
    src = [load("flame_05"), load("flame_06")]
    src += [s[:, ::-1] for s in src]
    n = cell
    nx = flow_noise(256, 7, 9.0)
    ny = flow_noise(256, 8, 9.0)
    nx = (nx - nx.mean()) / (nx.std() + 1e-6)
    ny = (ny - ny.mean()) / (ny.std() + 1e-6)
    flames = [place(f, n, 0.0, 1.35, 0.0, -0.05) for f in src]
    sheet = np.zeros((8 * n, 8 * n, 4), np.float32)
    yy, xx = np.mgrid[0:n, 0:n].astype(np.float32)
    height = 1.0 - yy / n   # 0 en bas, 1 en haut
    for f in range(64):
        t = f / 63.0
        k = (f // 16) % 4
        w = (f % 16) / 16.0
        w = w * w * (3.0 - 2.0 * w)
        base = (1.0 - w) * flames[k] + w * flames[(k + 1) % 4]
        off = t * 220.0
        dx = map_coordinates(nx, [(yy * 1.6 + off) % 256, (xx * 1.6) % 256], order=1, mode="grid-wrap")
        dy = map_coordinates(ny, [(yy * 1.6 + off) % 256, (xx * 1.6 + 64) % 256], order=1, mode="grid-wrap")
        amp = 1.5 + 7.0 * height
        a = map_coordinates(base, [yy + dy * amp * 0.6, xx + dx * amp], order=1, mode="constant", cval=0.0)
        # Jaillit du bas pendant le premier cinquième de la vie
        reveal = np.clip((min(t / 0.2, 1.0) * 1.1 - height) / 0.15, 0.0, 1.0)
        a = a * reveal
        tear = map_coordinates(ny, [(yy * 3.0 + off * 1.7) % 256, (xx * 3.0 + 31) % 256], order=1, mode="grid-wrap")
        tear = (tear - tear.min()) / (np.ptp(tear) + 1e-6)
        ero = np.clip(0.6 * (1.0 - height) + 0.4 * tear, 0.0, 1.0)
        heat = np.clip(gaussian_filter(a, 2.0) * 1.4, 0.0, 1.0) * (0.55 + 0.45 * (1.0 - height))
        dens = np.clip(a * 1.6, 0.0, 1.0)
        y, x = divmod(f, 8)
        sl = (slice(y * n, (y + 1) * n), slice(x * n, (x + 1) * n))
        sheet[sl] = np.dstack([edge_fade(heat, 3), edge_fade(ero, 3), edge_fade(heat, 3), edge_fade(dens, 3)])
    return sheet


def save_sheet(sheet, name):
    Image.fromarray(to8(sheet), "RGBA").save(os.path.join(FLIP, name + ".png"), optimize=True)


def main():
    atlas, ground = build_zone_textures()
    arc = build_arc_web()
    flame = build_flame_tongue()
    save_sheet(arc, "arc_web")
    save_sheet(flame, "flame_tongue")
    if "--apercu" in sys.argv:
        prev = Image.new("RGB", (2048 + 512, 1024))
        prev.paste(Image.fromarray(atlas[:, :, :3], "RGB"), (0, 0))
        prev.paste(Image.fromarray(ground[:, :, :3], "RGB"), (1024, 0))
        prev.paste(Image.fromarray(to8(arc[:, :, 0]), "L").convert("RGB"), (1536, 0))
        prev.save("apercu_zones.png")
    print("ok")


if __name__ == "__main__":
    main()
