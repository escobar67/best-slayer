"""Planches animées (flipbooks) des effets visuels de Best Slayer (audit AAA 2026-12-09, constat 16).

Toutes les planches sont CALCULÉES ici (aucune image tierce, aucun droit) : bruits spectraux périodiques, champs de
distance et tracés d'éclairs, graine fixe. Relancer le script redonne exactement les mêmes fichiers.

    python3 tools/vfx/gen_flipbooks.py            # écrit assets/vfx/flipbooks/*.png
    python3 tools/vfx/gen_flipbooks.py --apercu   # écrit aussi une planche contact dans le dossier courant

Format de chaque planche : grille 8×8 = 64 images lues de gauche à droite puis de haut en bas, 512² (images de 64 px)
ou 1024² (images de 128 px) pour les grandes fumées. Les planches sont des DONNÉES en niveaux de gris, teintées par le
shader (assets/shaders/fx_flipbook.gdshaderinc) : la même planche sert en orange (feu), vert acide (tirs), rouge (corps
à corps), bleu électrique (foudre) ou violet (Faille).
  R = chaleur / lumière (0 = ombre ou bord froid, 1 = cœur chauffé à blanc)
  G = ordre d'érosion (les zones basses disparaissent en premier quand le shader dissout l'alpha)
  B = R (lisibilité de la planche dans un visualiseur)
  A = densité (opacité)
Les bords de chaque image sont vides (pas de fuite entre images avec les mipmaps).

Dépendances : numpy, scipy, pillow.
"""
import os
import sys
import numpy as np
from PIL import Image
from scipy.ndimage import map_coordinates, gaussian_filter

ROOT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
OUT = os.path.join(ROOT, "assets", "vfx", "flipbooks")
GRID = 8
FRAMES = GRID * GRID
RNG = np.random.default_rng(20261209)
NOISE_N = 256


def spectral(n, beta, seed):
    """Bruit périodique (tore) de spectre 1/f^beta, normalisé dans [0, 1]."""
    rng = np.random.default_rng(seed)
    white = rng.standard_normal((n, n))
    fx = np.fft.fftfreq(n)[None, :] * n
    fy = np.fft.fftfreq(n)[:, None] * n
    f = np.sqrt(fx * fx + fy * fy)
    f[0, 0] = 1.0
    amp = 1.0 / np.power(f, beta)
    amp[0, 0] = 0.0
    a = np.real(np.fft.ifft2(np.fft.fft2(white) * amp))
    a -= a.min()
    return a / max(a.max(), 1e-9)


NOISE = [spectral(NOISE_N, 1.6, 11 + i) for i in range(4)]
FINE = spectral(NOISE_N, 1.1, 99)


def sample(field, x, y):
    """Lecture bilinéaire périodique de `field` aux coordonnées (en texels, peuvent sortir du tore)."""
    return map_coordinates(field, [y, x], order=1, mode="grid-wrap")


def ss(e0, e1, x):
    t = np.clip((x - e0) / (e1 - e0), 0.0, 1.0)
    return t * t * (3.0 - 2.0 * t)


def grid(fs):
    """Coordonnées d'une image : x à droite, y vers le HAUT, dans [-1, 1]."""
    v = (np.arange(fs) + 0.5) / fs * 2.0 - 1.0
    x, y = np.meshgrid(v, -v)
    return x, y


def edge_mask(x, y):
    """Vide les 2 derniers texels du bord (pas de fuite d'une image à l'autre)."""
    return ss(1.0, 0.92, np.maximum(np.abs(x), np.abs(y)))


def fbm(x, y, scale, ox=0.0, oy=0.0, idx=0):
    s = NOISE_N * scale / 4.0
    a = sample(NOISE[idx % 4], x * s + ox, y * s + oy)
    b = sample(NOISE[(idx + 1) % 4], x * s * 2.1 + ox * 1.7 + 31.0, y * s * 2.1 + oy * 1.7 + 17.0)
    return a * 0.65 + b * 0.35


def ease_out(t, p=2.0):
    return 1.0 - (1.0 - t) ** p


# ---------------------------------------------------------------------------------------------------------------------
# Générateurs : f(t, x, y) -> (chaleur R, érosion G, densité A), t ∈ [0, 1[ sur les 64 images.
# ---------------------------------------------------------------------------------------------------------------------

def puff(t, x, y, grow=(0.3, 0.85), rise=0.25, heat_life=0.0, seed=0, squash=1.0):
    """Bouffée qui gonfle, monte, se creuse et se déchire. `heat_life` > 0 : cœur de feu qui refroidit."""
    r = grow[0] + (grow[1] - grow[0]) * ease_out(t, 2.2)
    cy = -0.25 + rise * ease_out(t, 1.6)
    wx = fbm(x, y, 1.4, 0.0, -t * 40.0, seed) - 0.5
    wy = fbm(x, y, 1.4, 50.0, -t * 40.0, seed + 1) - 0.5
    px = x + wx * 0.55
    py = (y - cy) / squash + wy * 0.55
    d = np.sqrt(px * px + py * py) / r
    body = ss(1.0, 0.55, d)
    detail = fbm(px, py, 2.6, t * 12.0, -t * 25.0, seed + 2)
    erosion = detail * 0.8 + 0.2 * sample(FINE, (x + 1) * 90, (y + 1) * 90 - t * 60)
    dens = np.clip(body * (0.45 + 1.1 * detail) - (t ** 1.2) * 1.3 * (1.0 - erosion), 0.0, 1.0)
    dens = ss(0.05, 0.75, dens)
    # Lumière « peinte » : haut éclairé, bas dans l'ombre, creux plus sombres
    light = np.clip(0.3 + 0.45 * (py * 0.5 + 0.5) + 0.8 * (detail - 0.5), 0.0, 1.0)
    if heat_life > 0.0:
        core = ss(0.85, 0.0, d) * (1.0 - ss(0.0, heat_life, t))
        light = np.clip(light * 0.5 + core * (0.6 + 0.6 * detail), 0.0, 1.0)
    return light, erosion, dens * edge_mask(x, y)


def smoke_puff(t, x, y):
    return puff(t, x, y, (0.5, 0.9), 0.2, 0.0, 0)


def smoke_trail(t, x, y):
    return puff(t, x, y, (0.4, 0.75), 0.3, 0.0, 2)


def fire_burst(t, x, y):
    """Boule de feu : cœur blanc qui refroidit en flammes puis en fumée."""
    r, g, a = puff(t, x, y, (0.42, 0.9), 0.15, 0.55, 1)
    return r, g, a


def dust_burst(t, x, y):
    """Nuage de poussière bas et large, posé sur le bas de l'image."""
    r, g, a = puff(t, x, y + 0.35, (0.5, 0.92), 0.08, 0.0, 3, squash=0.45)
    return r * 0.85, g, a


def dust_kick(t, x, y):
    """Gerbe de poussière soulevée : cône qui part du bas et monte en s'évasant."""
    h = 0.2 + 1.3 * ease_out(t, 1.8)
    base = -0.85
    rel = np.clip((y - base) / h, 0.0, 1.2)
    width = 0.12 + 0.55 * rel * ease_out(t, 1.5)
    wx = fbm(x, y, 1.6, 0.0, -t * 50.0, 5) - 0.5
    d = np.abs(x + wx * 0.4) / np.maximum(width, 1e-3)
    shape = ss(1.0, 0.4, d) * ss(1.15, 0.7, rel) * ss(-0.05, 0.1, rel)
    detail = fbm(x, y, 2.4, 0.0, -t * 70.0, 6)
    dens = np.clip(shape * (0.5 + detail) - t ** 1.3 * (1.1 - detail), 0.0, 1.0)
    light = np.clip(0.4 + 0.4 * rel + 0.3 * (detail - 0.5), 0.0, 1.0)
    return light, detail, ss(0.05, 0.7, dens) * edge_mask(x, y)


def flame_lick(t, x, y):
    """Langue de flamme EN BOUCLE (le bruit défile d'une période entière sur les 64 images)."""
    period = NOISE_N
    s = 1.3
    n1 = sample(NOISE[0], x * NOISE_N * s / 4.0, y * NOISE_N * s / 4.0 - t * period)
    n2 = sample(NOISE[1], x * NOISE_N * s / 2.0 + 40, y * NOISE_N * s / 2.0 - t * period * 2.0)
    n = n1 * 0.6 + n2 * 0.4
    rel = (y + 0.9) / 1.8
    width = 0.55 * np.clip(1.0 - rel, 0.0, 1.0) ** 0.8 + 0.02
    d = np.abs(x + (n - 0.5) * 0.5 * rel) / width
    shape = ss(1.0, 0.3, d) * ss(-0.02, 0.08, rel)
    dens = np.clip(shape * (0.4 + n * 1.2) - rel * 0.55, 0.0, 1.0)
    heat = np.clip(ss(1.0, 0.0, d) * (1.0 - rel) * 1.4 * (0.6 + 0.6 * n), 0.0, 1.0)
    return heat, n, ss(0.05, 0.5, dens) * edge_mask(x, y)


def energy_orb(t, x, y):
    """Orbe d'énergie EN BOUCLE : boule qui bouillonne, liseré clair, cœur blanc."""
    r = np.sqrt(x * x + y * y)
    ang = np.arctan2(y, x)
    # Bruit lu sur un cercle du tore : boucle parfaite en t
    cx = np.cos(t * 2 * np.pi) * 30.0
    cy = np.sin(t * 2 * np.pi) * 30.0
    n = fbm(x * 1.2, y * 1.2, 2.0, cx, cy, 0)
    swirl = fbm(np.cos(ang + t * 2 * np.pi) * r, np.sin(ang + t * 2 * np.pi) * r, 1.6, 0.0, 0.0, 2)
    edge = 0.5 + 0.12 * (n - 0.5)
    body = ss(edge, edge - 0.3, r)
    rim = np.exp(-((r - edge * 0.8) ** 2) / 0.006) * 0.5
    tendrils = ss(0.6, 1.0, swirl) * ss(0.95, 0.5, r) * 0.9
    dens = np.clip(body * (0.6 + 0.6 * n) + rim + tendrils * (1 - body), 0.0, 1.0)
    heat = np.clip(ss(0.4, 0.0, r) + rim * 0.6 + 0.3 * body * n, 0.0, 1.0)
    return heat, n, dens * edge_mask(x, y)


def energy_wisp(t, x, y):
    """Volute d'énergie (traînées) : petit tourbillon qui s'étire et s'efface."""
    r = np.sqrt(x * x + y * y)
    ang = np.arctan2(y, x) + r * 3.0 - t * 4.0
    arm = 0.5 + 0.5 * np.cos(ang * 2.0)
    size = 0.35 + 0.45 * ease_out(t)
    n = fbm(x, y, 2.0, t * 30.0, 0.0, 3)
    body = ss(size, size * 0.2, r) * (0.35 + 0.65 * arm)
    dens = np.clip(body * (0.6 + 0.8 * n) - t ** 1.5 * (1.0 - n), 0.0, 1.0)
    heat = np.clip(ss(size * 0.6, 0.0, r) * (1 - t) + 0.3 * arm * body, 0.0, 1.0)
    return heat, n, ss(0.05, 0.6, dens) * edge_mask(x, y)


def rift_swirl(t, x, y):
    """Vortex de la Faille EN BOUCLE : bras en spirale qui tournent d'un tour de bras sur 64 images."""
    r = np.sqrt(x * x + y * y)
    ang = np.arctan2(y, x)
    arms = 3.0
    phase = ang * arms + np.log(r + 0.05) * 5.0 - t * 2 * np.pi
    spiral = 0.5 + 0.5 * np.cos(phase)
    n = fbm(np.cos(ang - t * 2 * np.pi / arms) * r, np.sin(ang - t * 2 * np.pi / arms) * r, 2.0, 0, 0, 1)
    body = ss(0.92, 0.3, r) * ss(0.02, 0.15, r)
    dens = np.clip(body * spiral ** 1.5 * (0.6 + 0.8 * n), 0.0, 1.0)
    heat = np.clip(ss(0.5, 0.1, r) * spiral + 0.2 * n, 0.0, 1.0)
    return heat, n, dens * edge_mask(x, y)


def _strokes(fs, segs, width_px, glow_px):
    """Rastérise des segments (en coordonnées [-1, 1]) : cœur net + halo gaussien. Renvoie (cœur, halo)."""
    img = np.zeros((fs * 2, fs * 2), np.float32)  # suréchantillonné ×2
    for (x0, y0, x1, y1, w) in segs:
        n = int(max(abs(x1 - x0), abs(y1 - y0)) * fs * 2) + 2
        xs = np.linspace(x0, x1, n)
        ys = np.linspace(y0, y1, n)
        px = ((xs + 1) * 0.5 * fs * 2).astype(int)
        py = ((1 - (ys + 1) * 0.5) * fs * 2).astype(int)
        ok = (px >= 0) & (px < fs * 2) & (py >= 0) & (py < fs * 2)
        np.maximum.at(img, (py[ok], px[ok]), w)
    core = gaussian_filter(img, width_px * 2)
    core = np.clip(core / max(core.max(), 1e-6) * 1.6, 0, 1)
    halo = gaussian_filter(img, glow_px * 2)
    halo = np.clip(halo / max(halo.max(), 1e-6), 0, 1)
    # Retour à la taille de l'image (moyenne 2×2)
    core = core.reshape(fs, 2, fs, 2).mean(axis=(1, 3))
    halo = halo.reshape(fs, 2, fs, 2).mean(axis=(1, 3))
    return core, halo


def _bolt(rng, x0, y0, x1, y1, depth, rough, w, out):
    if depth == 0:
        out.append((x0, y0, x1, y1, w))
        return
    mx = (x0 + x1) / 2 + rng.normal() * rough * abs(y1 - y0 + 0.001) * 0.5
    my = (y0 + y1) / 2 + rng.normal() * rough * abs(x1 - x0 + 0.001) * 0.5
    _bolt(rng, x0, y0, mx, my, depth - 1, rough * 0.6, w, out)
    _bolt(rng, mx, my, x1, y1, depth - 1, rough * 0.6, w, out)
    if depth >= 3 and rng.random() < 0.35:
        ang = rng.normal() * 0.9
        L = rng.uniform(0.2, 0.45)
        bx = mx + np.sin(ang) * L
        by = my - np.cos(ang) * L * np.sign(y0 - y1 + 1e-6)
        _bolt(rng, mx, my, bx, by, depth - 2, rough * 0.5, w * 0.5, out)


def lightning_frames(fs, ring=False):
    """Éclairs : un tracé neuf toutes les 4 images (scintillement), qui s'éteint sur la durée."""
    frames = []
    rng = np.random.default_rng(777 if not ring else 778)
    x, y = grid(fs)
    cur = None
    for i in range(FRAMES):
        t = i / FRAMES
        if i % 4 == 0:
            segs = []
            if ring:
                k = 7
                for j in range(k):
                    a0 = (j + rng.uniform(0, 0.4)) / k * 2 * np.pi
                    a1 = a0 + rng.uniform(0.5, 0.9) * 2 * np.pi / k
                    rad = 0.55 + 0.25 * t
                    _bolt(rng, np.cos(a0) * rad, np.sin(a0) * rad, np.cos(a1) * rad, np.sin(a1) * rad, 4, 0.5, 1.0,
                          segs)
            else:
                _bolt(rng, rng.uniform(-0.2, 0.2), 0.9, rng.uniform(-0.25, 0.25), -0.9, 6, 0.7, 1.0, segs)
            cur = _strokes(fs, segs, 0.6, fs / 18.0)
        core, halo = cur
        flick = (0.6 + 0.4 * ((i % 4) == 0)) * (1.0 - ss(0.55, 1.0, t))
        heat = np.clip(core, 0, 1)
        dens = np.clip(core + halo * 0.7, 0, 1) * flick
        fine = sample(FINE, (x + 1) * 60 + i * 3, (y + 1) * 60)
        frames.append((heat, fine, dens * edge_mask(x, y)))
    return frames


def spark_burst_frames(fs):
    """Gerbe d'étincelles radiales : traits qui jaillissent du centre, s'allongent puis s'éteignent."""
    rng = np.random.default_rng(31)
    k = 14
    angs = rng.uniform(0, 2 * np.pi, k)
    speed = rng.uniform(0.6, 1.0, k)
    frames = []
    x, y = grid(fs)
    for i in range(FRAMES):
        t = i / FRAMES
        segs = []
        for a, s in zip(angs, speed):
            head = 0.1 + 0.8 * s * ease_out(t, 2.5)
            tail = head - (0.35 * s) * (1.0 - t) - 0.03
            w = (1.0 - t) ** 0.8
            segs.append((np.cos(a) * max(tail, 0.02), np.sin(a) * max(tail, 0.02), np.cos(a) * head, np.sin(a) * head, w))
        core, halo = _strokes(fs, segs, 0.5, fs / 30.0)
        fine = sample(FINE, (x + 1) * 50, (y + 1) * 50 + i)
        flash = np.exp(-(x * x + y * y) / 0.02) * ss(0.25, 0.0, t)
        dens = np.clip(core + halo * 0.5 + flash, 0, 1)
        frames.append((np.clip(core + flash, 0, 1), fine, dens * edge_mask(x, y)))
    return frames


def impact_star(t, x, y):
    """Éclat en étoile d'un coup : surgit (3 images), rayons qui s'affinent, halo qui s'éteint."""
    r = np.sqrt(x * x + y * y)
    ang = np.arctan2(y, x) + 0.2 * t
    pop = ss(0.0, 0.05, t) * (1.0 - ss(0.25, 1.0, t))
    size = 0.35 + 0.55 * ease_out(t, 3.0)
    rays4 = np.abs(np.cos(ang * 2.0)) ** 40
    rays8 = np.abs(np.cos(ang * 4.0 + 0.4)) ** 60 * 0.5
    ray = (rays4 + rays8) * ss(size, 0.0, r) * (1.0 - t) ** 0.5
    core = np.exp(-r * r / (0.03 * (1.0 - 0.7 * t)))
    halo = ss(size * 0.9, 0.0, r) * 0.35
    dens = np.clip((ray + core + halo) * pop, 0, 1)
    heat = np.clip((core + ray * 0.7) * pop, 0, 1)
    fine = sample(FINE, (x + 1) * 40, (y + 1) * 40)
    return heat, fine, dens * edge_mask(x, y)


def impact_slash(t, x, y):
    """Entaille en croissant : la lame balaie l'arc (premier tiers), puis le trait s'amincit et se dissout."""
    r = np.sqrt(x * x + (y + 0.35) ** 2)
    ang = np.arctan2(y + 0.35, x)  # 0 = droite, pi/2 = haut
    sweep = ease_out(np.clip(t / 0.3, 0, 1), 2.0)
    a_head = np.pi * (0.95 - 0.9 * sweep)
    u = np.clip((ang - a_head) / (np.pi * 0.9 * max(sweep, 0.05)), 0, 1)  # 0 tête → 1 queue
    inarc = (ang >= a_head - 0.05) & (ang <= np.pi * 0.95)
    R = 0.75
    width = 0.16 * (1.0 - u) ** 0.5 * (1.0 - 0.6 * t)
    d = np.abs(r - R) / np.maximum(width, 1e-3)
    blade = ss(1.0, 0.0, d) * inarc
    n = fbm(x, y, 3.0, t * 40, 0, 2)
    dens = np.clip(blade * (1.0 - ss(0.4, 1.0, t) * (1.2 - n)), 0, 1)
    heat = np.clip(blade * (1.0 - u) * (1.0 - t * 0.8) + ss(0.3, 0.0, d) * 0.5 * inarc, 0, 1)
    return heat, n, dens * edge_mask(x, y)


def shockwave(t, x, y):
    """Onde de choc : anneau qui s'élargit en s'amincissant, bord bruité (vu de dessus, posé au sol)."""
    r = np.sqrt(x * x + y * y)
    R = 0.15 + 0.78 * ease_out(t, 2.5)
    n = fbm(x, y, 2.5, 0, t * 20, 0)
    w = 0.16 * (1.0 - t) + 0.02
    ring = np.exp(-((r - R + (n - 0.5) * 0.08) ** 2) / (w * w * 0.5))
    inner = ss(R, 0.0, r) * 0.25 * (1.0 - t)
    dens = np.clip((ring + inner) * (1.0 - ss(0.5, 1.0, t)), 0, 1)
    heat = np.clip(ring * (1.0 - t), 0, 1)
    return heat, n, dens * edge_mask(x, y)


def death_burst(t, x, y):
    """Éclatement d'un corps : éclats anguleux (cellules de Voronoï) qui fusent, tournent, fondent."""
    rng = np.random.default_rng(4242)
    k = 22
    cells = rng.uniform(-0.35, 0.35, (k, 2))
    vel = cells / (np.linalg.norm(cells, axis=1, keepdims=True) + 1e-3) * rng.uniform(0.5, 1.0, (k, 1))
    dens = np.zeros_like(x)
    heat = np.zeros_like(x)
    move = ease_out(t, 2.5) * 0.65
    for (cx, cy), (vx, vy) in zip(cells, vel):
        px = cx + vx * move
        py = cy + vy * move - 0.25 * t * t
        size = 0.13 * (1.0 - t ** 1.5)
        dx = np.abs(x - px)
        dy = np.abs(y - py)
        # Losange (éclat anguleux)
        d = (dx + dy) / max(size, 1e-3)
        shard = ss(1.0, 0.7, d)
        dens = np.maximum(dens, shard)
        heat = np.maximum(heat, shard * ss(1.0, 0.0, d) * (1.0 - t))
    flash = np.exp(-(x * x + y * y) / 0.06) * ss(0.3, 0.0, t)
    n = fbm(x, y, 3.0, t * 10, 0, 1)
    dens = np.clip(dens * (1.0 - ss(0.5, 1.0, t) * (1.2 - n)) + flash, 0, 1)
    return np.clip(heat + flash, 0, 1), n, dens * edge_mask(x, y)


def ember_cluster(t, x, y):
    """Grappe de braises qui montent en scintillant (ambiance des feux et explosions)."""
    rng = np.random.default_rng(55)
    k = 18
    base = rng.uniform(-0.6, 0.6, (k, 2))
    sp = rng.uniform(0.6, 1.2, k)
    ph = rng.uniform(0, 2 * np.pi, k)
    dens = np.zeros_like(x)
    for (bx, by), s, p in zip(base, sp, ph):
        px = bx + 0.08 * np.sin(t * 9.0 + p)
        py = by * 0.5 - 0.4 + s * t * 1.1
        tw = 0.6 + 0.4 * np.sin(t * 40.0 + p)
        d2 = (x - px) ** 2 + (y - py) ** 2
        dens = np.maximum(dens, np.exp(-d2 / 0.0009) * tw)
    fade = 1.0 - ss(0.6, 1.0, t)
    fine = sample(FINE, (x + 1) * 50, (y + 1) * 50)
    return np.clip(dens * fade, 0, 1), fine, np.clip(dens * fade, 0, 1) * edge_mask(x, y)


# id → (générateur, taille de la planche, "boucle" si la planche boucle). Les générateurs « *_frames » rendent les 64
# images d'un coup.
SHEETS = {
    "smoke_puff": (smoke_puff, 1024),
    "smoke_trail": (smoke_trail, 512),
    "fire_burst": (fire_burst, 1024),
    "flame_lick": (flame_lick, 512),
    "dust_burst": (dust_burst, 1024),
    "dust_kick": (dust_kick, 512),
    "lightning_bolt": ("bolt", 512),
    "lightning_ring": ("ring", 512),
    "spark_burst": ("sparks", 512),
    "impact_star": (impact_star, 512),
    "impact_slash": (impact_slash, 512),
    "shockwave": (shockwave, 512),
    "energy_orb": (energy_orb, 512),
    "energy_wisp": (energy_wisp, 512),
    "rift_swirl": (rift_swirl, 512),
    "death_burst": (death_burst, 512),
    "ember_cluster": (ember_cluster, 512),
}


def render(name):
    gen, size = SHEETS[name]
    fs = size // GRID
    if gen == "bolt":
        frames = lightning_frames(fs, False)
    elif gen == "ring":
        frames = lightning_frames(fs, True)
    elif gen == "sparks":
        frames = spark_burst_frames(fs)
    else:
        x, y = grid(fs)
        frames = [gen(i / FRAMES, x, y) for i in range(FRAMES)]
    sheet = np.zeros((size, size, 4), np.float32)
    for i, (r, g, a) in enumerate(frames):
        cx, cy = i % GRID, i // GRID
        sl = (slice(cy * fs, (cy + 1) * fs), slice(cx * fs, (cx + 1) * fs))
        sheet[sl[0], sl[1], 0] = r
        sheet[sl[0], sl[1], 1] = g
        sheet[sl[0], sl[1], 2] = r
        sheet[sl[0], sl[1], 3] = a
    return (np.clip(sheet, 0, 1) * 255 + 0.5).astype(np.uint8)


def main():
    os.makedirs(OUT, exist_ok=True)
    previews = []
    for name in SHEETS:
        img = render(name)
        Image.fromarray(img, "RGBA").save(os.path.join(OUT, name + ".png"), optimize=True)
        print(name, img.shape[0], "px")
        if "--apercu" in sys.argv:
            rgb = img[..., 0:1].astype(np.float32) * img[..., 3:4] / 255.0
            previews.append(Image.fromarray(np.repeat(rgb, 3, axis=2).astype(np.uint8)).resize((256, 256)))
    if previews:
        cols = 6
        rows = (len(previews) + cols - 1) // cols
        contact = Image.new("RGB", (cols * 256, rows * 256), (20, 20, 24))
        for i, p in enumerate(previews):
            contact.paste(p, ((i % cols) * 256, (i // cols) * 256))
        contact.save("flipbooks_apercu.png")


if __name__ == "__main__":
    main()
