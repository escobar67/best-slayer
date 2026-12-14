#!/usr/bin/env python3
"""Textures procédurales de l'arène « Cour des Astres Morts » (chantier arène, 2026-11-14).

Reproductible (graines fixes), sans dépendance autre que numpy + Pillow. Toutes les textures sont
périodiques (bruit filtré par FFT, motifs enroulés) : elles se répètent sans couture.

  python3 tools/textures/gen_arena_textures.py            # écrit dans assets/textures/arena/

Sorties (albedo sRGB, normale OpenGL Y+, rugosité en niveaux de gris) :
  dalles_*    2048 px pour 8 m  : dalles de pierre irrégulières, joints, usure, fissures, humidité
  pierre_*    1024 px pour 4 m  : grand appareil de pierre claire, éclats, coulures de salissure
  macro.png    512 px            : bruits à grande échelle (R taches, G humidité, B grain) pour casser la répétition
"""
from __future__ import annotations

import os
import sys

import numpy as np
from PIL import Image

OUT = os.path.join(os.path.dirname(__file__), "..", "..", "assets", "textures", "arena")


# --- bruits périodiques --------------------------------------------------------------------------

def fbm(n: int, rng: np.random.Generator, scale: float, falloff: float = 1.0) -> np.ndarray:
    """Bruit périodique n×n : bruit blanc filtré en fréquence (spectre ~ 1/f^falloff au-delà de `scale` cycles)."""
    white = rng.standard_normal((n, n))
    fy = np.fft.fftfreq(n)[:, None] * n
    fx = np.fft.fftfreq(n)[None, :] * n
    f = np.sqrt(fx * fx + fy * fy)
    f[0, 0] = 1.0
    amp = 1.0 / (1.0 + (f / scale) ** (1.0 + falloff))
    amp[0, 0] = 0.0
    out = np.real(np.fft.ifft2(np.fft.fft2(white) * amp))
    out -= out.mean()
    out /= (np.abs(out).max() + 1e-9)
    return out


def smoothstep(e0, e1, x):
    t = np.clip((x - e0) / (e1 - e0), 0.0, 1.0)
    return t * t * (3.0 - 2.0 * t)


def normal_from_height(h: np.ndarray, strength: float) -> np.ndarray:
    """Normale tangente (OpenGL, Y vers le haut de l'image inversée comme Godot l'attend) depuis une hauteur périodique."""
    dx = (np.roll(h, -1, axis=1) - np.roll(h, 1, axis=1)) * 0.5
    dy = (np.roll(h, -1, axis=0) - np.roll(h, 1, axis=0)) * 0.5
    nx = -dx * strength
    ny = dy * strength          # lignes de l'image vers le bas = -V : signe OpenGL
    nz = np.ones_like(h)
    inv = 1.0 / np.sqrt(nx * nx + ny * ny + nz * nz)
    return np.stack([nx * inv, ny * inv, nz * inv], axis=-1)


def save_rgb(path: str, rgb: np.ndarray) -> None:
    Image.fromarray(np.clip(rgb * 255.0 + 0.5, 0, 255).astype(np.uint8), "RGB").save(path, optimize=True)


def save_gray(path: str, g: np.ndarray) -> None:
    Image.fromarray(np.clip(g * 255.0 + 0.5, 0, 255).astype(np.uint8), "L").save(path, optimize=True)


def save_normal(path: str, nrm: np.ndarray) -> None:
    save_rgb(path, nrm * 0.5 + 0.5)


def linear_to_srgb(c: np.ndarray) -> np.ndarray:
    c = np.clip(c, 0.0, 1.0)
    return np.where(c <= 0.0031308, c * 12.92, 1.055 * np.power(c, 1.0 / 2.4) - 0.055)


# --- appareil de pierre générique ----------------------------------------------------------------

def courses(rng: np.random.Generator, size_m: float, h_range, w_range):
    """Rangées de pierres enroulées : liste (y0, y1, [(x0, x1), ...]) en mètres, sommes exactes = size_m."""
    rows = []
    y = 0.0
    while y < size_m - 1e-6:
        h = rng.uniform(*h_range)
        if size_m - (y + h) < h_range[0]:
            h = size_m - y
        stones = []
        x0 = rng.uniform(0.0, size_m)
        x = 0.0
        while x < size_m - 1e-6:
            w = rng.uniform(*w_range)
            if size_m - (x + w) < w_range[0] * 0.6:
                w = size_m - x
            stones.append((x0 + x, x0 + x + w))
            x += w
        rows.append((y, y + h, stones))
        y += h
    return rows


def flagstones(rng: np.random.Generator, size_m: float, cell_m: float, min_c: int, max_c: int):
    """Dalles irrégulières (« opus romain ») : on remplit un tore de cases de `cell_m` avec des rectangles de
    min_c à max_c cases, posés aux cases libres tirées dans un ordre aléatoire. Aucun joint ne traverse toute
    la texture. Renvoie des « rangées » compatibles avec `stone_field` (une par dalle : (y0, y1, [(x0, x1)]))."""
    n = int(round(size_m / cell_m))
    used = np.zeros((n, n), bool)
    out = []
    order = rng.permutation(n * n)
    for idx in order:
        cy, cx = divmod(int(idx), n)
        if True:
            if used[cy, cx]:
                continue
            w = int(rng.integers(min_c, max_c + 1))
            h = int(rng.integers(min_c, max_c + 1))
            if rng.random() < 0.3:
                h = max(min_c, w - 1)
            # rétrécit tant que l'emplacement n'est pas libre (enroulé)
            ww = 1
            while ww < w and not used[cy, (cx + ww) % n]:
                ww += 1
            hh = 1
            while hh < h and not any(used[(cy + hh) % n, (cx + k) % n] for k in range(ww)):
                hh += 1
            for j in range(hh):
                for k in range(ww):
                    used[(cy + j) % n, (cx + k) % n] = True
            out.append((cy * cell_m, (cy + hh) * cell_m, [(cx * cell_m, (cx + ww) * cell_m)]))
    return out


def stone_field(n: int, size_m: float, rows, warp_u: np.ndarray, warp_v: np.ndarray, rng: np.random.Generator):
    """Pour chaque pixel : identifiant de pierre, distance au joint (m), hauteur relative par pierre, teinte par pierre."""
    px = size_m / n
    ys, xs = np.mgrid[0:n, 0:n].astype(np.float64)
    u = (xs + 0.5) * px + warp_u
    v = (ys + 0.5) * px + warp_v
    u = np.mod(u, size_m)
    v = np.mod(v, size_m)
    sid = np.zeros((n, n), np.int32)
    dist = np.full((n, n), 10.0)
    count = 0
    tilt = []
    for (y0, y1, stones) in rows:
        vv = np.mod(v - y0, size_m)
        in_row = vv < (y1 - y0)
        dv = np.minimum(vv, (y1 - y0) - vv)
        for (x0, x1) in stones:
            uu = np.mod(u - x0, size_m)       # enroulement
            w = x1 - x0
            inside = in_row & (uu < w)
            du = np.minimum(uu, w - uu)
            d = np.minimum(du, dv)
            sid[inside] = count
            dist[inside] = d[inside]
            tilt.append((rng.uniform(-1, 1), rng.uniform(-1, 1), rng.uniform(0, 1), rng.uniform(0, 1)))
            count += 1
    return sid, dist, np.array(tilt), u, v


def cracks(n: int, rng: np.random.Generator, count: int, length: int, width_px: float, wander: float) -> np.ndarray:
    """Fissures : marches aléatoires lissées, enroulées. Renvoie 0..1 (1 = dans la fissure)."""
    img = np.zeros((n, n))
    for _ in range(count):
        x, y = rng.uniform(0, n), rng.uniform(0, n)
        a = rng.uniform(0, 2 * np.pi)
        for _s in range(length):
            a += rng.normal(0, wander)
            x = (x + np.cos(a) * 1.5) % n
            y = (y + np.sin(a) * 1.5) % n
            img[int(y), int(x)] = 1.0
            if rng.random() < 0.01:   # ramification
                a += rng.choice([-1.0, 1.0]) * 0.9
    # élargissement par flou périodique
    k = max(1, int(width_px))
    f = np.fft.fft2(img)
    fy = np.fft.fftfreq(n)[:, None]
    fx = np.fft.fftfreq(n)[None, :]
    g = np.exp(-(fx * fx + fy * fy) * (np.pi * k) ** 2 * 2.0)
    out = np.real(np.fft.ifft2(f * g))
    return np.clip(out / (out.max() + 1e-9) * 3.0, 0, 1)


# --- dalles du sol --------------------------------------------------------------------------------

def gen_dalles(n: int = 2048, size_m: float = 8.0, seed: int = 11) -> None:
    rng = np.random.default_rng(seed)
    px = size_m / n
    rows = flagstones(rng, size_m, 0.5, 2, 4)
    warp_u = fbm(n, rng, 6.0, 1.2) * 0.035 + fbm(n, rng, 30.0, 1.0) * 0.01
    warp_v = fbm(n, rng, 6.0, 1.2) * 0.035 + fbm(n, rng, 30.0, 1.0) * 0.01
    sid, dist, per, _u, _v = stone_field(n, size_m, rows, warp_u, warp_v, rng)
    chip = fbm(n, rng, 40.0, 0.8)
    joint_w = 0.008 + 0.008 * (fbm(n, rng, 12.0, 1.0) * 0.5 + 0.5) + np.clip(chip - 0.2, 0, 1) * 0.04
    bevel = 0.05
    edge = smoothstep(joint_w, joint_w + bevel, dist)          # 0 dans le joint, 1 sur la face
    grain = fbm(n, rng, 120.0, 0.6)
    mid = fbm(n, rng, 18.0, 1.0)
    stone_h = per[sid, 0] * 0.35 + per[sid, 1] * 0.2         # pierres légèrement désaffleurées
    crack = cracks(n, rng, 7, 140, 1.0, 0.1) * 0.6
    height = edge * (0.6 + 0.08 * stone_h + 0.05 * mid + 0.02 * grain) - crack * 0.25 * edge
    # usure : arêtes arrondies plus claires, creux de la face
    wear = smoothstep(joint_w + bevel, joint_w + bevel + 0.08, dist)
    # albedo (linéaire) : pierre sombre gris-bleu, faible saturation
    base = 0.03 + 0.03 * per[sid, 2] ** 1.5 + 0.012 * mid + 0.006 * grain
    hue = per[sid, 3]
    tone = np.stack([base * (0.95 + 0.06 * hue), base * 0.98, base * (1.07 - 0.06 * hue)], axis=-1)
    spot = smoothstep(0.25, 0.75, fbm(n, rng, 10.0, 1.0) * 0.5 + 0.5)   # taches claires de calcaire
    tone *= (1.0 + 0.25 * spot)[..., None]
    tone *= (1.0 + 0.18 * (1.0 - wear) * edge)[..., None]                # arêtes polies
    grout = np.array([0.016, 0.016, 0.018])
    dust = np.array([0.045, 0.043, 0.040])
    dust_amt = smoothstep(0.1, 0.8, fbm(n, rng, 24.0, 1.0) * 0.5 + 0.5)
    joint_col = grout[None, None, :] * (1.0 - dust_amt[..., None]) + dust[None, None, :] * dust_amt[..., None] * 0.6
    moss = np.array([0.030, 0.034, 0.024])                                  # mousse sèche, très désaturée
    moss_amt = smoothstep(0.55, 0.9, fbm(n, rng, 14.0, 1.0) * 0.5 + 0.5) * (1.0 - edge)
    joint_col = joint_col * (1.0 - moss_amt[..., None]) + moss[None, None, :] * moss_amt[..., None]
    col = tone * edge[..., None] + joint_col * (1.0 - edge[..., None])
    col *= (1.0 - 0.6 * crack)[..., None]
    # rugosité : pierre mate, joints plus mats, flaques légèrement plus lisses (l'humidité vient surtout du shader)
    wet = smoothstep(0.35, 0.8, fbm(n, rng, 5.0, 1.0) * 0.5 + 0.5)
    rough = 0.82 + 0.08 * grain - 0.25 * wet * edge + 0.1 * (1.0 - edge)
    rough = np.clip(rough, 0.35, 1.0)
    # Matière des dalles (fil « graphismes de tout le jeu », 2026-12-14 ; audit du 2026-12-12 : « le sol reste un
    # grand damier vide ») : chaque dalle a son propre grain (deux bruits mêlés selon la pierre), des piqûres, une
    # crasse qui s'accumule le long des joints et un écart de ton plus franc d'une pierre à l'autre. Tirages ajoutés
    # APRÈS les précédents : la disposition des dalles ne bouge pas. Luminance moyenne ramenée à l'ancienne
    # (centre sombre et lisible pour les télégraphes, bible § 6).
    mean_before = float((col * edge[..., None]).mean())
    grain_a = fbm(n, rng, 70.0, 0.7)
    grain_b = fbm(n, rng, 45.0, 0.9)
    w = per[sid, 2]
    stone_grain = grain_a * w + grain_b * (1.0 - w)                     # grain propre à chaque pierre
    pits = smoothstep(0.5, 0.8, fbm(n, rng, 260.0, 0.25)) * edge          # piqûres de la pierre
    grime = (1.0 - smoothstep(joint_w, joint_w + 0.14, dist)) * edge      # crasse au bord des joints
    stain = smoothstep(0.2, 0.7, fbm(n, rng, 8.0, 1.0) * 0.5 + 0.5)        # grandes traînées sombres
    tone_k = 0.78 + 0.5 * per[sid, 2] * per[sid, 3]                       # pierres claires et sombres
    col = col * np.where(edge[..., None] > 0.0, tone_k[..., None], 1.0)
    col *= (1.0 + 0.22 * stone_grain * edge)[..., None]
    col *= (1.0 - 0.45 * pits)[..., None]
    col *= (1.0 - 0.38 * grime)[..., None]
    col *= (1.0 - 0.22 * stain * edge)[..., None]
    col *= mean_before / max(float((col * edge[..., None]).mean()), 1e-6)
    height = height + edge * (0.012 * stone_grain - 0.02 * pits) - grime * 0.01
    rough = np.clip(rough + 0.06 * pits - 0.04 * stone_grain * edge, 0.35, 1.0)
    nrm = normal_from_height(height, strength=0.35 / px * 0.02)
    save_rgb(os.path.join(OUT, "dalles_albedo.png"), linear_to_srgb(col))
    save_normal(os.path.join(OUT, "dalles_normal.png"), nrm)
    save_gray(os.path.join(OUT, "dalles_rough.png"), rough)


# --- pierre claire (murs, colonnes, estrades) -----------------------------------------------------

def gen_pierre(n: int = 1024, size_m: float = 4.0, seed: int = 23) -> None:
    rng = np.random.default_rng(seed)
    px = size_m / n
    rows = courses(rng, size_m, (0.4, 0.62), (0.6, 1.4))
    warp_u = fbm(n, rng, 8.0, 1.2) * 0.012
    warp_v = fbm(n, rng, 8.0, 1.2) * 0.012
    sid, dist, per, _u, _v = stone_field(n, size_m, rows, warp_u, warp_v, rng)
    chip = np.clip(fbm(n, rng, 30.0, 0.8), 0, 1)
    joint_w = 0.006 + chip * 0.03
    edge = smoothstep(joint_w, joint_w + 0.025, dist)
    grain = fbm(n, rng, 90.0, 0.6)
    mid = fbm(n, rng, 14.0, 1.0)
    pits = smoothstep(0.55, 0.75, fbm(n, rng, 70.0, 0.7) * 0.5 + 0.5)   # alvéoles de la pierre
    crack = cracks(n, rng, 5, 100, 1.0, 0.1) * 0.5
    height = edge * (0.6 + 0.06 * per[sid, 0] + 0.05 * mid + 0.025 * grain - 0.05 * pits) - crack * 0.2 * edge
    base = 0.27 + 0.12 * per[sid, 2] + 0.05 * mid + 0.02 * grain - 0.06 * pits
    hue = per[sid, 3]
    col = np.stack([base * (1.0 + 0.05 * hue), base * 0.99, base * (0.96 - 0.04 * hue)], axis=-1)    # calcaire gris chaud, peu saturé
    # coulures de salissure verticales (bruit étiré vers le bas)
    streak_src = fbm(n, rng, 40.0, 0.9)
    streak = np.zeros_like(streak_src)
    acc = np.zeros(n)
    for y in range(n):                      # traîne vers le bas, enroulée
        acc = acc * 0.985 + np.clip(streak_src[y] - 0.35, 0, 1) * 0.06
        streak[y] = acc
    streak = np.roll(streak, 0, axis=0)
    streak = np.clip(streak / (streak.max() + 1e-9), 0, 1)
    col *= (1.0 - 0.45 * streak)[..., None]
    joint = np.array([0.15, 0.143, 0.135])
    col = col * edge[..., None] + joint[None, None, :] * (1.0 - edge[..., None])
    col *= (1.0 - 0.55 * crack)[..., None]
    rough = np.clip(0.88 + 0.06 * grain + 0.06 * (1.0 - edge) - 0.05 * streak, 0.5, 1.0)
    nrm = normal_from_height(height, strength=0.3 / px * 0.02)
    save_rgb(os.path.join(OUT, "pierre_albedo.png"), linear_to_srgb(col))
    save_normal(os.path.join(OUT, "pierre_normal.png"), nrm)
    save_gray(os.path.join(OUT, "pierre_rough.png"), rough)


def gen_macro(n: int = 512, seed: int = 5) -> None:
    rng = np.random.default_rng(seed)
    r = fbm(n, rng, 4.0, 1.0) * 0.5 + 0.5
    g = fbm(n, rng, 3.0, 1.2) * 0.5 + 0.5
    b = fbm(n, rng, 16.0, 0.9) * 0.5 + 0.5
    save_rgb(os.path.join(OUT, "macro.png"), np.stack([r, g, b], axis=-1))


def main() -> int:
    os.makedirs(OUT, exist_ok=True)
    gen_macro()
    gen_pierre()
    gen_dalles()
    print("textures écrites dans", os.path.abspath(OUT))
    return 0


if __name__ == "__main__":
    sys.exit(main())
