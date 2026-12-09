#!/usr/bin/env python3
"""Illustrations des cartes de l'écran d'amélioration (audit visuel du 2026-12-03, axe 8).

Produit, sans IA ni outil payant (numpy + Pillow seulement) :
  - assets/ui/cards/art_bg.png          fond commun « Cour des Astres Morts » (ciel nocturne, arches, astrolabe, brume)
  - assets/ui/cards/emblem_<clé>.png    un emblème par famille d'objet, par héros, plus l'Unique et le repli

Chaque emblème est un objet en métal peint (champ de distance signé → biseau, éclairage haut-gauche, reflet, liseré
sombre) avec une ligne d'énergie émissive et un halo de sa couleur d'accent. La couleur de rareté est ajoutée en jeu
(halo derrière l'emblème, `levelup_card.gd`), pour qu'un même emblème serve aux six raretés.

Usage : python3 tools/art/gen_card_art.py   (depuis la racine du dépôt ; ~20 s)
       python3 tools/art/gen_card_art.py --kits   (seulement les emblèmes héros + pièce du kit)
"""
from __future__ import annotations

import math
import os

import numpy as np
from PIL import Image

OUT = os.path.join(os.path.dirname(__file__), "..", "..", "assets", "ui", "cards")
EMBLEM_PX = 384           # emblème carré, affiché ~110 px à 1080p (×3,5 de marge pour les écrans 4K)
BG_W, BG_H = 858, 390     # fond 2,2:1, comme la zone d'illustration de la carte (286 × 130 px de base)

# Couleurs de la bible d'art (section 4) et des données des héros (heroes/<id>.json > color)
CYAN = (0.40, 0.92, 1.00)       # accent d'interface (UiTheme.ACCENT)
TURQUOISE = (0.25, 0.95, 0.85)  # Fantassin #40F2D9
FLAME = (1.00, 0.54, 0.16)      # Sévère #FF8A2A
RIFT = (0.64, 0.36, 1.00)       # Brèche #A45CFF
ICE = (0.50, 0.85, 1.00)        # Demain-9 #7FD8FF
GOLD = (1.00, 0.79, 0.24)
PEARL = (0.92, 0.95, 1.00)


# --------------------------------------------------------------------------------------------------------------------
# Champs de distance signés (négatif à l'intérieur), coordonnées dans [-1, 1], y vers le haut
# --------------------------------------------------------------------------------------------------------------------

def grid(n: int) -> tuple[np.ndarray, np.ndarray]:
    v = (np.arange(n) + 0.5) / n * 2.0 - 1.0
    x, y = np.meshgrid(v, -v)
    return x, y


def rot(x, y, a, cx=0.0, cy=0.0):
    c, s = math.cos(a), math.sin(a)
    dx, dy = x - cx, y - cy
    return c * dx + s * dy, -s * dx + c * dy


def circle(x, y, cx, cy, r):
    return np.hypot(x - cx, y - cy) - r


def box(x, y, cx, cy, hw, hh, a=0.0, r=0.0):
    px, py = rot(x, y, a, cx, cy)
    qx, qy = np.abs(px) - hw + r, np.abs(py) - hh + r
    return np.hypot(np.maximum(qx, 0), np.maximum(qy, 0)) + np.minimum(np.maximum(qx, qy), 0) - r


def capsule(x, y, ax, ay, bx, by, r):
    pax, pay = x - ax, y - ay
    bax, bay = bx - ax, by - ay
    h = np.clip((pax * bax + pay * bay) / (bax * bax + bay * bay), 0, 1)
    return np.hypot(pax - bax * h, pay - bay * h) - r


def polygon(x, y, pts):
    pts = [(float(a), float(b)) for a, b in pts]
    d = (x - pts[0][0]) ** 2 + (y - pts[0][1]) ** 2
    s = np.ones_like(x)
    n = len(pts)
    j = n - 1
    for i in range(n):
        vix, viy = pts[i]
        vjx, vjy = pts[j]
        ex, ey = vjx - vix, vjy - viy
        wx, wy = x - vix, y - viy
        h = np.clip((wx * ex + wy * ey) / (ex * ex + ey * ey), 0, 1)
        bx, by = wx - ex * h, wy - ey * h
        d = np.minimum(d, bx * bx + by * by)
        c1 = y >= viy
        c2 = y < vjy
        c3 = ex * wy > ey * wx
        flip = (c1 & c2 & c3) | (~c1 & ~c2 & ~c3)
        s = np.where(flip, -s, s)
        j = i
    return s * np.sqrt(d)


def ring(x, y, cx, cy, r, w):
    return np.abs(np.hypot(x - cx, y - cy) - r) - w


def union(*ds):
    out = ds[0]
    for d in ds[1:]:
        out = np.minimum(out, d)
    return out


def sub(a, b):
    return np.maximum(a, -b)


def inter(a, b):
    return np.maximum(a, b)


def smooth_union(a, b, k):
    h = np.clip(0.5 + 0.5 * (b - a) / k, 0, 1)
    return b * (1 - h) + a * h - k * h * (1 - h)


# --------------------------------------------------------------------------------------------------------------------
# Rendu d'un emblème : métal peint + énergie + halo
# --------------------------------------------------------------------------------------------------------------------

def smoothstep(e0, e1, v):
    t = np.clip((v - e0) / (e1 - e0), 0, 1)
    return t * t * (3 - 2 * t)


def value_noise(w, h, cells, seed):
    rng = np.random.default_rng(seed)
    g = rng.random((cells + 2, int(cells * h / w) + 3))
    xs = np.linspace(0, cells, w, endpoint=False)
    ys = np.linspace(0, g.shape[1] - 3, h, endpoint=False)
    xi, yi = np.meshgrid(xs, ys)
    x0, y0 = xi.astype(int), yi.astype(int)
    fx, fy = xi - x0, yi - y0
    fx, fy = fx * fx * (3 - 2 * fx), fy * fy * (3 - 2 * fy)
    a, b = g[x0, y0], g[x0 + 1, y0]
    c, d = g[x0, y0 + 1], g[x0 + 1, y0 + 1]
    return (a * (1 - fx) + b * fx) * (1 - fy) + (c * (1 - fx) + d * fx) * fy


def fbm(w, h, cells, seed, octaves=5):
    out = np.zeros((h, w))
    amp, tot = 1.0, 0.0
    for o in range(octaves):
        out += amp * value_noise(w, h, cells * 2 ** o, seed + o * 17)
        tot += amp
        amp *= 0.5
    return out / tot


def render_emblem(body, energy, accent, metal=(0.80, 0.84, 0.90), seed=1, bevel=0.055, glow=0.22):
    """body / energy : champs de distance (energy peut être None). Retourne une image RGBA (Pillow)."""
    n = EMBLEM_PX
    px = 2.0 / n
    acc = np.array(accent)
    # Biseau : hauteur qui monte depuis le bord, normale par gradient
    hgt = smoothstep(0.0, 1.0, np.clip(-body / bevel, 0, 1))
    hgt = np.sin(hgt * math.pi * 0.5)
    gy, gx = np.gradient(hgt * 0.9 / bevel * px)
    nx, ny, nz = -gx * 12.0, gy * 12.0, np.ones_like(gx)
    ln = np.sqrt(nx * nx + ny * ny + nz * nz)
    nx, ny, nz = nx / ln, ny / ln, nz / ln
    L = np.array([-0.55, 0.62, 0.56]); L /= np.linalg.norm(L)
    H = L + np.array([0, 0, 1.0]); H /= np.linalg.norm(H)
    diff = np.clip(nx * L[0] + ny * L[1] + nz * L[2], 0, 1)
    spec = np.clip(nx * H[0] + ny * H[1] + nz * H[2], 0, 1) ** 40
    # Métal peint : dégradé vertical, grain doux, usure claire sur les arêtes
    x, y = grid(n)
    grain = fbm(n, n, 6, seed, 4)
    base = np.array(metal)[None, None, :] * (0.55 + 0.45 * (y[..., None] * 0.5 + 0.5))
    base = base * (0.82 + 0.3 * grain[..., None])
    col = base * (0.28 + 0.85 * diff[..., None]) + spec[..., None] * 0.9
    edge = smoothstep(0.0, 0.5, np.clip(-body / bevel, 0, 1)) * (1 - smoothstep(0.5, 1.0, np.clip(-body / bevel, 0, 1)))
    col += edge[..., None] * 0.12 * (diff[..., None] > 0.6)
    # Reflet d'énergie sur le métal (lumière d'accent venue d'en bas à droite)
    rim = np.clip(-nx * L[0] - ny * L[1], 0, 1) ** 2 * (1 - hgt)
    col += rim[..., None] * acc * 0.55
    # Liseré sombre (contour peint, fin)
    outline = smoothstep(-0.018, -0.004, body)
    col *= (1 - 0.65 * outline)[..., None]
    cover = np.clip(0.5 - body / px, 0, 1)
    rgb = col
    alpha = cover
    # Énergie émissive : cœur blanc, frange d'accent, halo
    if energy is not None:
        core = np.clip(0.5 - (energy + 0.004) / px, 0, 1)
        fringe = np.exp(-np.maximum(energy, 0) / 0.035)
        e_rgb = acc * fringe[..., None] * 1.1 + core[..., None] * (0.55 + 0.45 * acc)
        rgb = rgb * (1 - np.clip(fringe, 0, 1)[..., None] * 0.6) + e_rgb
        alpha = np.maximum(alpha, np.clip(fringe * 0.9, 0, 1))
    # Ombre portée sous l'objet (décalée bas-droite) puis halo d'accent autour
    sx, sy = 0.035, -0.045
    shadow_d = np.roll(np.roll(body, int(sy / px * -1), axis=0), int(sx / px), axis=1)
    shadow = np.exp(-np.maximum(shadow_d, 0) / 0.05) * 0.75
    halo = np.exp(-np.maximum(body, 0) / glow) * 0.55
    out_a = alpha + (1 - alpha) * np.clip(shadow + halo, 0, 1)
    halo_rgb = (acc[None, None, :] * halo[..., None]) / np.maximum(shadow + halo, 1e-4)[..., None]
    bg_rgb = halo_rgb * (halo / np.maximum(shadow + halo, 1e-4))[..., None]
    rgb = rgb * alpha[..., None] + bg_rgb * (1 - alpha)[..., None] * np.clip(shadow + halo, 0, 1)[..., None]
    rgb = rgb / np.maximum(out_a, 1e-4)[..., None]
    img = np.dstack([np.clip(rgb, 0, 1), np.clip(out_a, 0, 1)])
    return Image.fromarray((img * 255 + 0.5).astype(np.uint8), "RGBA")


# --------------------------------------------------------------------------------------------------------------------
# Emblèmes
# --------------------------------------------------------------------------------------------------------------------

def emblem_puissance(x, y):
    """Épée lourde pointe en haut ; gouttière d'énergie, garde à pointes."""
    blade = polygon(x, y, [(-0.13, -0.30), (0.13, -0.30), (0.11, 0.62), (0.0, 0.90), (-0.11, 0.62)])
    guard = union(polygon(x, y, [(-0.52, -0.33), (-0.10, -0.25), (0.10, -0.25), (0.52, -0.33), (0.40, -0.44),
                                 (0.08, -0.40), (-0.08, -0.40), (-0.40, -0.44)]),
                  circle(x, y, 0.0, -0.345, 0.085))
    grip = box(x, y, 0.0, -0.60, 0.05, 0.17, r=0.02)
    pommel = polygon(x, y, [(0.0, -0.70), (0.10, -0.80), (0.0, -0.92), (-0.10, -0.80)])
    body = union(blade, guard, grip, pommel)
    fuller = capsule(x, y, 0.0, -0.18, 0.0, 0.62, 0.012)
    gem = circle(x, y, 0.0, -0.345, 0.035)
    return body, union(fuller, gem)


def crescent(x, y, cx, cy, r, off, a):
    px, py = rot(x, y, a, cx, cy)
    return sub(circle(px, py, 0, 0, r), circle(px, py, off, 0.0, r * 0.92))


def emblem_cadence(x, y):
    """Trois lames-croissants en rafale (vitesse d'attaque)."""
    ds = [crescent(x, y, -0.20 + 0.20 * i, 0.05 - 0.05 * i, 0.55, 0.16, math.radians(-30)) for i in range(3)]
    body = union(*ds)
    body = inter(body, box(x, y, 0, 0, 0.92, 0.92))
    trails = union(*[capsule(x, y, -0.85 + 0.0 * i, 0.55 - 0.32 * i, -0.45, 0.62 - 0.34 * i, 0.010) for i in range(3)])
    edge = union(*[ring(x, y, -0.20 + 0.20 * i + 0.0, 0.05 - 0.05 * i, 0.535, 0.004) for i in range(3)])
    edge = inter(edge, body + 0.01)
    return body, union(trails, edge)


def heart(x, y, cx, cy, s):
    px, py = (x - cx) / s, (y - cy) / s
    px = np.abs(px)
    py = py + 0.55
    d1 = np.hypot(px - 0.25, py - 0.75) - 0.354
    d2 = np.sqrt(np.minimum((px - 0.0) ** 2 + (py - 1.0) ** 2, (px - 0.5 * np.maximum(px + py, 0)) ** 2 + (py - 0.5 * np.maximum(px + py, 0)) ** 2))
    d2 = d2 * np.sign(px - py)
    d = np.where(py + px > 1.0, d1, d2)
    return d * s


def emblem_vitalite(x, y):
    """Cœur de cristal serti dans une monture, facettes lumineuses."""
    outer = heart(x, y, 0.0, -0.05, 1.45)
    inner = heart(x, y, 0.0, -0.02, 1.08)
    body = union(sub(outer, inner + 0.0), inter(inner + 0.02, outer))
    facets = union(capsule(x, y, -0.32, 0.30, 0.0, -0.10, 0.008), capsule(x, y, 0.32, 0.30, 0.0, -0.10, 0.008),
                   capsule(x, y, 0.0, -0.10, 0.0, -0.62, 0.008), capsule(x, y, 0.0, 0.18, 0.0, -0.10, 0.008))
    core = circle(x, y, 0.0, -0.10, 0.06)
    energy = union(inter(facets, inner), core, np.abs(inner + 0.012) - 0.006)
    return body, energy


def emblem_armure(x, y):
    """Écu en amande, rebord épais, umbo central, nervures en croix."""
    shield = polygon(x, y, [(-0.62, 0.70), (0.62, 0.70), (0.66, 0.15), (0.40, -0.45), (0.0, -0.90), (-0.40, -0.45),
                            (-0.66, 0.15)])
    shield = smooth_union(shield, shield, 0.01) - 0.02
    inner = shield + 0.10
    rim = sub(shield, inner)
    plate = inner + 0.02
    ridge = union(box(x, y, 0.0, -0.08, 0.045, 0.62), box(x, y, 0.0, 0.28, 0.52, 0.04))
    boss = circle(x, y, 0.0, 0.10, 0.17)
    body = union(rim, inter(plate, union(plate + 0.0, ridge)), boss)
    energy = union(ring(x, y, 0.0, 0.10, 0.10, 0.012), inter(np.abs(inner + 0.012) - 0.006, shield))
    return body, energy


def emblem_canalisation(x, y):
    """Astrolabe : anneaux croisés, graduations, orbe d'énergie au centre."""
    outer = ring(x, y, 0, 0, 0.78, 0.055)
    ticks = None
    for i in range(24):
        a = i * math.pi / 12
        long = 0.10 if i % 3 == 0 else 0.05
        t = capsule(x, y, 0.84 * math.cos(a), 0.84 * math.sin(a), (0.84 + long) * math.cos(a), (0.84 + long) * math.sin(a), 0.014)
        ticks = t if ticks is None else union(ticks, t)
    e1x, e1y = rot(x, y, math.radians(35))
    e2x, e2y = rot(x, y, math.radians(-35))
    ell1 = np.abs(np.hypot(e1x, e1y * 2.6) / 1.0 - 0.62) * 0.5 - 0.018
    ell2 = np.abs(np.hypot(e2x, e2y * 2.6) / 1.0 - 0.62) * 0.5 - 0.018
    pointer = polygon(x, y, [(0.0, 0.70), (0.05, 0.0), (0.0, -0.70), (-0.05, 0.0)])
    body = union(outer, ticks, ell1, ell2, pointer, ring(x, y, 0, 0, 0.26, 0.03))
    orb = circle(x, y, 0, 0, 0.15)
    energy = union(orb, ring(x, y, 0, 0, 0.78, 0.006))
    return body, energy


def emblem_recharge(x, y):
    """Sablier sous un arc de retour : le temps rendu."""
    plates = union(box(x, y, 0, 0.66, 0.42, 0.06, r=0.02), box(x, y, 0, -0.66, 0.42, 0.06, r=0.02))
    pillars = union(box(x, y, -0.34, 0, 0.035, 0.62), box(x, y, 0.34, 0, 0.035, 0.62))
    glass_out = union(polygon(x, y, [(-0.26, 0.60), (0.26, 0.60), (0.04, 0.02), (-0.04, 0.02)]),
                      polygon(x, y, [(-0.04, -0.02), (0.04, -0.02), (0.26, -0.60), (-0.26, -0.60)]))
    glass = np.abs(glass_out) - 0.018
    arc = inter(ring(x, y, 0, 0, 0.86, 0.04), np.maximum(-x - 0.2, y - 0.75))
    arrow = polygon(x, y, [(0.60, 0.68), (0.86, 0.38), (0.62, 0.30)])
    body = union(plates, pillars, glass, arc, arrow)
    sand = union(inter(glass_out + 0.03, y + 0.30), inter(glass_out + 0.03, np.maximum(y - 0.25, 0.05 - y)),
                 capsule(x, y, 0, 0.04, 0, -0.30, 0.012))
    return body, sand


def emblem_mobilite(x, y):
    """Aile à quatre rémiges (vitesse, esquive)."""
    feathers = []
    for i in range(4):
        a = math.radians(20 + i * 22)
        cx, cy = -0.50 + i * 0.06, -0.45 + i * 0.03
        px, py = rot(x, y, a, cx, cy)
        L = 1.30 - i * 0.17
        f = sub(box(px, py, L * 0.5, 0, L * 0.5, 0.15 - i * 0.012, r=0.12), circle(px, py, L + 0.04, 0.17, 0.15))
        feathers.append(f)
    arm = capsule(x, y, -0.72, -0.62, -0.30, -0.30, 0.11)
    body = union(*feathers, arm)
    spines = None
    for i in range(4):
        a = math.radians(20 + i * 22)
        cx, cy = -0.50 + i * 0.06, -0.45 + i * 0.03
        L = 1.30 - i * 0.17
        s = capsule(x, y, cx, cy, cx + math.cos(a) * L * 0.92, cy + math.sin(a) * L * 0.92, 0.008)
        spines = s if spines is None else union(spines, s)
    return body, spines


def emblem_aimant(x, y):
    """Aimant en fer à cheval, pôles chargés."""
    arc = inter(ring(x, y, 0, 0.10, 0.50, 0.17), 0.10 - y)
    legs = union(box(x, y, -0.50, -0.25, 0.17, 0.35), box(x, y, 0.50, -0.25, 0.17, 0.35))
    body = union(arc, legs)
    poles = union(box(x, y, -0.50, -0.56, 0.155, 0.05), box(x, y, 0.50, -0.56, 0.155, 0.05))
    sparks = union(capsule(x, y, -0.50, -0.72, -0.62, -0.92, 0.01), capsule(x, y, 0.50, -0.72, 0.62, -0.92, 0.01),
                   capsule(x, y, -0.30, -0.80, 0.30, -0.80, 0.008))
    return body, union(poles, sparks)


def emblem_fantassin(x, y):
    """Lame boomerang en croix du Fantassin Consumé, entailles turquoise."""
    def blade(a):
        px, py = rot(x, y, a)
        c = sub(circle(px, py, 0.0, -1.10, 1.22), circle(px, py, 0.0, -1.40, 1.25))
        return inter(c, box(px, py, 0, 0, 0.90, 0.6))
    body = union(blade(math.radians(45)), blade(math.radians(-45)), circle(x, y, 0, 0.0, 0.17))
    cuts = union(*[capsule(x, y, *p, 0.010) for p in [(-0.58, 0.50, -0.30, 0.25), (0.58, 0.50, 0.30, 0.25),
                                                     (-0.58, -0.62, -0.30, -0.36), (0.58, -0.62, 0.30, -0.36)]])
    return body, union(cuts, circle(x, y, 0, 0, 0.07))


def emblem_severe(x, y):
    """Croissant de lune flamboyant de Sévère, flamme au cœur."""
    moon = sub(circle(x, y, 0.0, 0.0, 0.80), circle(x, y, 0.30, 0.18, 0.70))
    flame = union(circle(x, y, 0.10, -0.12, 0.17),
                  polygon(x, y, [(-0.05, -0.08), (0.27, -0.08), (0.22, 0.20), (0.15, 0.48), (0.08, 0.22)]))
    flame = smooth_union(flame, flame, 0.01)
    edge = inter(np.abs(circle(x, y, 0.0, 0.0, 0.76)) - 0.008, moon + 0.0)
    return moon, union(flame, edge)


def emblem_breche(x, y):
    """Les deux remparts de Brèche, gemmes violettes."""
    def tower(cx, a):
        px, py = rot(x, y, a, cx, -0.05)
        return polygon(px, py, [(-0.28, 0.70), (0.28, 0.70), (0.30, -0.35), (0.0, -0.80), (-0.30, -0.35)])
    left = tower(-0.25, math.radians(8))
    right = tower(0.25, math.radians(-8))
    body = union(left, right)
    rims = union(inter(np.abs(left + 0.07) - 0.012, left), inter(np.abs(right + 0.07) - 0.012, right))
    gems = union(polygon(x, y, [(-0.25, 0.32), (-0.15, 0.18), (-0.25, 0.02), (-0.35, 0.18)]),
                 polygon(x, y, [(0.25, 0.32), (0.35, 0.18), (0.25, 0.02), (0.15, 0.18)]))
    return body, union(gems, rims)


def emblem_demain_9(x, y):
    """Cadran de Demain-9 : aiguilles, graduations, trois échos du temps volé."""
    dial = ring(x, y, 0, 0, 0.62, 0.07)
    ticks = None
    for i in range(12):
        a = i * math.pi / 6
        t = capsule(x, y, 0.44 * math.cos(a), 0.44 * math.sin(a), 0.52 * math.cos(a), 0.52 * math.sin(a), 0.022)
        ticks = t if ticks is None else union(ticks, t)
    hands = union(capsule(x, y, 0, 0, 0.0, 0.40, 0.035), capsule(x, y, 0, 0, 0.30, -0.14, 0.035), circle(x, y, 0, 0, 0.07))
    body = union(dial, ticks, hands)
    echoes = None
    for i in range(3):
        r = 0.74 + i * 0.09
        e = inter(ring(x, y, 0, 0, r, 0.014 - i * 0.003), np.maximum(-y - 0.1, x - 0.2 - i * 0.15))
        echoes = e if echoes is None else union(echoes, e)
    return body, union(echoes, circle(x, y, 0, 0, 0.03))


def emblem_unique(x, y):
    """Étoile à huit branches en prisme : l'objet généré pour cette partie."""
    pts = []
    for i in range(16):
        a = math.pi / 2 + i * math.pi / 8
        r = 0.88 if i % 4 == 0 else (0.55 if i % 2 == 0 else 0.22)
        pts.append((r * math.cos(a), r * math.sin(a)))
    star = polygon(x, y, pts)
    facets = None
    for i in range(8):
        a = math.pi / 2 + i * math.pi / 4
        r = 0.88 if i % 2 == 0 else 0.55
        f = capsule(x, y, 0, 0, r * 0.9 * math.cos(a), r * 0.9 * math.sin(a), 0.008)
        facets = f if facets is None else union(facets, f)
    return star, union(facets, circle(x, y, 0, 0, 0.08))


def emblem_defaut(x, y):
    """Gemme taillée (repli)."""
    gem = polygon(x, y, [(-0.55, 0.30), (-0.25, 0.60), (0.25, 0.60), (0.55, 0.30), (0.0, -0.75)])
    facets = union(capsule(x, y, -0.55, 0.30, 0.55, 0.30, 0.008), capsule(x, y, -0.25, 0.30, 0.0, -0.70, 0.008),
                   capsule(x, y, 0.25, 0.30, 0.0, -0.70, 0.008), capsule(x, y, -0.25, 0.60, -0.10, 0.30, 0.008),
                   capsule(x, y, 0.25, 0.60, 0.10, 0.30, 0.008))
    return gem, inter(facets, gem)


EMBLEMS = {
    # clé : (fonction, accent, teinte du métal)
    "puissance": (emblem_puissance, CYAN, (0.82, 0.86, 0.92)),
    "cadence": (emblem_cadence, CYAN, (0.84, 0.86, 0.90)),
    "vitalite": (emblem_vitalite, (0.55, 1.0, 0.85), (0.86, 0.82, 0.74)),
    "armure": (emblem_armure, CYAN, (0.78, 0.80, 0.84)),
    "canalisation": (emblem_canalisation, (0.55, 0.80, 1.0), (0.90, 0.80, 0.60)),
    "recharge": (emblem_recharge, CYAN, (0.88, 0.80, 0.62)),
    "mobilite": (emblem_mobilite, CYAN, (0.88, 0.90, 0.94)),
    "aimant": (emblem_aimant, GOLD, (0.78, 0.74, 0.72)),
    "fantassin": (emblem_fantassin, TURQUOISE, (0.80, 0.86, 0.90)),
    "severe": (emblem_severe, FLAME, (0.90, 0.84, 0.78)),
    "breche": (emblem_breche, RIFT, (0.78, 0.78, 0.84)),
    "demain_9": (emblem_demain_9, ICE, (0.86, 0.88, 0.92)),
    "unique": (emblem_unique, PEARL, (0.94, 0.94, 0.98)),
    "defaut": (emblem_defaut, CYAN, (0.84, 0.86, 0.90)),
}


# --------------------------------------------------------------------------------------------------------------------
# Fond commun : nuit d'orage sur la Cour des Astres Morts
# --------------------------------------------------------------------------------------------------------------------

def render_background():
    w, h = BG_W, BG_H
    u = (np.arange(w) + 0.5) / w
    v = (np.arange(h) + 0.5) / h
    U, V = np.meshgrid(u, v)
    top = np.array([0.035, 0.055, 0.10])
    bottom = np.array([0.075, 0.11, 0.17])
    col = top * (1 - V[..., None]) + bottom * V[..., None]
    # Nuées : brume bleutée qui monte du bas
    clouds = fbm(w, h, 5, 7, 6)
    col += (np.array([0.10, 0.16, 0.24]) * (clouds ** 2.2 * (0.35 + 0.9 * V))[..., None])
    # Étoiles fines (quelques-unes plus brillantes avec halo)
    rng = np.random.default_rng(42)
    stars = np.zeros((h, w))
    for _ in range(170):
        sx, sy = rng.integers(0, w), rng.integers(0, int(h * 0.72))
        b = rng.random() ** 3
        stars[sy, sx] += 0.35 + 1.4 * b
    blur = stars.copy()
    for _ in range(2):
        blur = (blur + np.roll(blur, 1, 0) + np.roll(blur, -1, 0) + np.roll(blur, 1, 1) + np.roll(blur, -1, 1)) / 5
    col += (stars * 0.6 + blur * 2.0)[..., None] * np.array([0.75, 0.88, 1.0]) * (1 - V[..., None] * 0.9)
    # Astrolabe fantôme derrière l'emblème
    cx, cy = w * 0.5, h * 0.50
    X, Y = np.meshgrid(np.arange(w) + 0.5, np.arange(h) + 0.5)
    R = np.hypot(X - cx, Y - cy) / h
    A = np.arctan2(Y - cy, X - cx)
    lines = np.zeros((h, w))
    for r, wdt in [(0.42, 0.004), (0.47, 0.0025), (0.62, 0.003)]:
        lines += np.exp(-((R - r) / wdt) ** 2)
    tick = (np.abs(((A / (2 * math.pi) * 48) % 1) - 0.5) < 0.06) & (R > 0.47) & (R < 0.52)
    lines += tick * 0.6
    col += lines[..., None] * np.array([0.25, 0.55, 0.70]) * 0.35
    # Arches gothiques en contre-jour sur les côtés (la périphérie, comme les arènes)
    def arch(xc, width, height, thick):
        dx = np.abs(X - xc)
        inside_h = Y > h - height
        pillar = (np.abs(dx - width) < thick) & (Y > h - height * 0.70)
        rr = np.hypot((dx + width * 0.35) / (width * 1.35), (Y - (h - height * 0.70)) / (height * 0.30))
        top_arc = (np.abs(rr - 1.0) < thick / (width * 1.35)) & (Y < h - height * 0.70) & (dx < width + thick)
        return (pillar | top_arc) & inside_h
    sil = np.zeros((h, w), bool)
    for xc, wd, ht in [(w * 0.07, 70, h * 0.95), (w * 0.93, 70, h * 0.95), (w * 0.20, 44, h * 0.62), (w * 0.80, 44, h * 0.62)]:
        sil |= arch(xc, wd, ht, 9)
    side = np.clip(np.abs(U - 0.5) * 2.2 - 0.25, 0, 1)
    col = np.where(sil[..., None], col * 0.35 + np.array([0.02, 0.03, 0.05]), col)
    col = col * (1 - 0.25 * side[..., None])
    # Lueur basse de brume et vignette
    col += np.array([0.08, 0.16, 0.20]) * (np.exp(-((V - 1.0) / 0.25) ** 2) * (0.5 + 0.5 * clouds))[..., None] * 0.6
    vig = 1 - 0.55 * (((U - 0.5) * 1.6) ** 2 + ((V - 0.45) * 1.4) ** 2)
    col *= np.clip(vig, 0.25, 1)[..., None]
    # Grain de peinture
    col *= (0.94 + 0.12 * fbm(w, h, 40, 3, 2))[..., None]
    return Image.fromarray((np.clip(col, 0, 1) * 255 + 0.5).astype(np.uint8), "RGB")


# --------------------------------------------------------------------------------------------------------------------
# Pièces du kit (audit AAA 2026-12-09, constat 21) : l'emblème du héros + un médaillon de la pièce du kit en bas à
# droite, pour que deux objets du même héros sur deux pièces différentes n'aient plus la même icône.
# --------------------------------------------------------------------------------------------------------------------

def kit_glyph_attack(x, y):
    """Deux entailles en diagonale : l'attaque de base."""
    return union(capsule(x, y, -0.42, -0.30, 0.30, 0.42, 0.09), capsule(x, y, -0.30, -0.46, 0.42, 0.26, 0.05))


def kit_glyph_skill(x, y):
    """Losange : la compétence."""
    return polygon(x, y, [(0.0, 0.52), (0.40, 0.0), (0.0, -0.52), (-0.40, 0.0)])


def kit_glyph_ultimate(x, y):
    """Étoile à quatre branches : l'ultime."""
    arms = union(polygon(x, y, [(0.0, 0.62), (0.13, 0.0), (0.0, -0.62), (-0.13, 0.0)]),
                 polygon(x, y, [(0.62, 0.0), (0.0, 0.13), (-0.62, 0.0), (0.0, -0.13)]))
    return union(arms, circle(x, y, 0, 0, 0.16))


def kit_glyph_passive(x, y):
    """Anneau et point : le passif, toujours actif."""
    return union(ring(x, y, 0, 0, 0.40, 0.07), circle(x, y, 0, 0, 0.13))


KIT_GLYPHS = {
    "attack": kit_glyph_attack,
    "skill": kit_glyph_skill,
    "ultimate": kit_glyph_ultimate,
    "passive": kit_glyph_passive,
}
## Taille du médaillon par rapport à l'emblème (posé en bas à droite, par-dessus l'emblème du héros).
KIT_BADGE_SCALE = 0.52


def render_kit_badge(kit, accent, seed):
    x, y = grid(EMBLEM_PX)
    body = circle(x, y, 0, 0, 0.86)
    # Glyphe agrandi (lisible à ~50 px sur la carte) et liseré d'énergie autour du médaillon.
    glyph = KIT_GLYPHS[kit](x / 1.25, y / 1.25) * 1.25
    energy = union(glyph, ring(x, y, 0, 0, 0.74, 0.035))
    return render_emblem(body, energy, accent, (0.22, 0.25, 0.30), seed=seed, bevel=0.08, glow=0.10)


def compose_kit_emblem(hero_img, badge_img):
    n = EMBLEM_PX
    out = Image.new("RGBA", (n, n), (0, 0, 0, 0))
    out.alpha_composite(hero_img, (0, 0))
    bs = int(n * KIT_BADGE_SCALE)
    out.alpha_composite(badge_img.resize((bs, bs), Image.LANCZOS), (n - bs, n - bs))
    return out


def main_kits() -> None:
    """emblem_<héros>_<pièce>.png pour les 4 héros et les 4 pièces du kit (les autres emblèmes ne bougent pas)."""
    x, y = grid(EMBLEM_PX)
    heroes = ["fantassin", "severe", "breche", "demain_9"]
    for hi, hero in enumerate(heroes):
        fn, accent, metal = EMBLEMS[hero]
        body, energy = fn(x, y)
        hero_img = render_emblem(body, energy, accent, metal, seed=11 + list(EMBLEMS).index(hero))
        for ki, kit in enumerate(KIT_GLYPHS):
            badge = render_kit_badge(kit, accent, seed=70 + hi * 4 + ki)
            compose_kit_emblem(hero_img, badge).save(os.path.join(OUT, f"emblem_{hero}_{kit}.png"), optimize=True)
            print("emblème", hero, kit)


def main() -> None:
    os.makedirs(OUT, exist_ok=True)
    render_background().save(os.path.join(OUT, "art_bg.png"), optimize=True)
    x, y = grid(EMBLEM_PX)
    for i, (key, (fn, accent, metal)) in enumerate(EMBLEMS.items()):
        body, energy = fn(x, y)
        render_emblem(body, energy, accent, metal, seed=11 + i).save(os.path.join(OUT, f"emblem_{key}.png"), optimize=True)
        print("emblème", key)


if __name__ == "__main__":
    import sys
    if "--kits" in sys.argv:
        main_kits()
    else:
        main()
        main_kits()
