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
       python3 tools/art/gen_card_art.py --items  (seulement les emblèmes des objets à effet spécial)
       python3 tools/art/gen_card_art.py --duel   (seulement les emblèmes des objets de duel)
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


# --------------------------------------------------------------------------------------------------------------------
# Objets à effet spécial (audit AAA 2026-12-09, constat 21, suite) : un emblème propre à chacun, pour qu'un objet qui
# change le jeu ne porte plus l'icône de « Puissance brute » ou de sa famille. Couleur d'accent = code couleur de la
# bible d'art : orange pour le feu et les explosions, bleu électrique pour la foudre, rouge pour le corps à corps.
# --------------------------------------------------------------------------------------------------------------------

EMBER = (1.00, 0.50, 0.14)      # feu, explosions
VOLT = (0.36, 0.66, 1.00)       # foudre
BLOOD = (1.00, 0.24, 0.24)      # corps à corps, sang
LIFE = (0.55, 1.00, 0.85)       # vie (comme la famille Vitalité)


def bolt(x, y, pts, w):
    """Éclair en zigzag : chaîne de capsules."""
    d = None
    for (ax, ay), (bx, by) in zip(pts[:-1], pts[1:]):
        c = capsule(x, y, ax, ay, bx, by, w)
        d = c if d is None else union(d, c)
    return d


def star_burst(x, y, cx, cy, r_in, r_out, n, a0=0.0):
    pts = []
    for i in range(n * 2):
        a = a0 + i * math.pi / n
        r = r_out if i % 2 == 0 else r_in
        pts.append((cx + r * math.cos(a), cy + r * math.sin(a)))
    return polygon(x, y, pts)


def emblem_dague_phase(x, y):
    """Dague nette et son écho fantôme décalé : le dash laisse un double qui frappe."""
    def dagger(dx, dy):
        blade = polygon(x, y, [(dx - 0.09, dy - 0.12), (dx + 0.09, dy - 0.12), (dx + 0.0, dy + 0.78)])
        guard = box(x, y, dx, dy - 0.16, 0.30, 0.045, r=0.02)
        grip = box(x, y, dx, dy - 0.38, 0.045, 0.19, r=0.02)
        pommel = circle(x, y, dx, dy - 0.62, 0.075)
        return union(blade, guard, grip, pommel)
    px, py = rot(x, y, math.radians(-30))
    x0, y0 = x, y
    x, y = px, py
    body = dagger(0.14, -0.04)
    ghost = dagger(-0.30, -0.16)
    x, y = x0, y0
    echo = inter(np.abs(ghost + 0.01) - 0.010, -ghost + 0.04)
    trail = union(*[capsule(x, y, -0.72 + 0.10 * i, -0.30 - 0.16 * i, -0.36 + 0.10 * i, -0.08 - 0.16 * i, 0.008) for i in range(3)])
    return body, union(echo, trail)


def emblem_gant_surcharge(x, y):
    """Gantelet fermé, un éclair qui saute de la jointure vers deux points."""
    cuff = box(x, y, -0.05, -0.62, 0.34, 0.17, r=0.05)
    palm = box(x, y, -0.05, -0.18, 0.36, 0.30, r=0.10)
    knuckles = union(*[box(x, y, -0.32 + 0.18 * i, 0.20, 0.08, 0.13, r=0.05) for i in range(4)])
    thumb = capsule(x, y, -0.42, -0.30, -0.56, 0.02, 0.09)
    body = union(cuff, palm, knuckles, thumb, ring(x, y, -0.05, -0.62, 0.0, 0.0) * 0 + 9)
    plates = union(box(x, y, -0.05, -0.62, 0.34, 0.012), box(x, y, -0.05, -0.18, 0.30, 0.010))
    arc = bolt(x, y, [(0.22, 0.34), (0.38, 0.52), (0.30, 0.62), (0.56, 0.86)], 0.022)
    arc2 = bolt(x, y, [(0.36, 0.52), (0.62, 0.46), (0.58, 0.60), (0.86, 0.52)], 0.016)
    nodes = union(circle(x, y, 0.56, 0.86, 0.05), circle(x, y, 0.86, 0.52, 0.045))
    return body, union(inter(plates, body), arc, arc2, nodes)


def emblem_vampirisme_rouille(x, y):
    """Deux crocs rouillés et une goutte : chaque élimination rend de la vie."""
    jaw = inter(ring(x, y, 0.0, -0.02, 0.56, 0.11), -(y + 0.02))
    fangs = union(polygon(x, y, [(-0.62, 0.02), (-0.36, 0.02), (-0.46, -0.64)]),
                  polygon(x, y, [(0.62, 0.02), (0.36, 0.02), (0.46, -0.64)]))
    body = union(jaw, fangs)
    drop = smooth_union(circle(x, y, 0.0, -0.38, 0.13), polygon(x, y, [(-0.08, -0.30), (0.08, -0.30), (0.0, -0.06)]), 0.03)
    tips = union(circle(x, y, -0.46, -0.58, 0.03), circle(x, y, 0.46, -0.58, 0.03))
    return body, union(drop, tips)


def emblem_finisher_explosif(x, y):
    """Lame qui s'abat sur une gerbe d'explosion : le 3e coup du combo explose."""
    px, py = rot(x, y, math.radians(-35))
    blade = polygon(px, py, [(-0.10, -0.05), (0.10, -0.05), (0.08, 0.78), (0.0, 0.94), (-0.08, 0.78)])
    guard = box(px, py, 0.0, -0.10, 0.30, 0.05, r=0.02)
    grip = box(px, py, 0.0, -0.32, 0.045, 0.17, r=0.02)
    body = union(blade, guard, grip, circle(px, py, 0.0, -0.53, 0.07))
    burst = star_burst(x, y, -0.34, -0.44, 0.18, 0.46, 8, 0.2)
    core = circle(x, y, -0.34, -0.44, 0.13)
    marks = union(*[circle(x, y, 0.36 + 0.14 * i, -0.62, 0.045) for i in range(3)])
    return body, union(burst, core, marks)


def emblem_cape_dernier_souffle(x, y):
    """Cape déchirée qui retombe, un dernier souffle qui s'en échappe."""
    cape = polygon(x, y, [(-0.30, 0.62), (0.30, 0.62), (0.56, -0.62), (0.34, -0.48), (0.18, -0.74), (0.0, -0.52),
                          (-0.18, -0.74), (-0.34, -0.48), (-0.56, -0.62)])
    clasp = circle(x, y, 0.0, 0.64, 0.12)
    collar = box(x, y, 0.0, 0.62, 0.36, 0.06, r=0.03)
    folds = union(capsule(x, y, -0.12, 0.50, -0.26, -0.46, 0.014), capsule(x, y, 0.12, 0.50, 0.26, -0.46, 0.014))
    body = union(sub(cape, folds), clasp, collar)
    wisp = inter(ring(x, y, 0.0, 0.96, 0.20, 0.020), 0.96 - y + 0.08)
    wisp2 = inter(ring(x, y, 0.08, 1.10, 0.12, 0.014), -(x - 0.08))
    gem = circle(x, y, 0.0, 0.64, 0.055)
    return body, union(gem, wisp, wisp2)


def emblem_puissance_legendaire(x, y):
    """Lame du Carnage : épée plantée au milieu d'une explosion en éclats."""
    blade = polygon(x, y, [(-0.11, -0.10), (0.11, -0.10), (0.10, 0.70), (0.0, 0.92), (-0.10, 0.70)])
    guard = polygon(x, y, [(-0.46, -0.10), (0.46, -0.10), (0.32, -0.22), (-0.32, -0.22)])
    grip = box(x, y, 0.0, -0.40, 0.045, 0.16, r=0.02)
    body = union(blade, guard, grip, circle(x, y, 0.0, -0.60, 0.075))
    shards = None
    for i in range(7):
        a = math.radians(200 + i * 20)
        r0, r1 = 0.50, 0.86
        s = polygon(x, y, [(r0 * math.cos(a - 0.08), r0 * math.sin(a - 0.08) - 0.10), (r1 * math.cos(a), r1 * math.sin(a) - 0.10),
                           (r0 * math.cos(a + 0.08), r0 * math.sin(a + 0.08) - 0.10)])
        shards = s if shards is None else union(shards, s)
    ringe = inter(ring(x, y, 0.0, -0.10, 0.40, 0.022), -y - 0.05)
    return body, union(shards, ringe, capsule(x, y, 0.0, 0.0, 0.0, 0.66, 0.012))


def emblem_vitalite_legendaire(x, y):
    """Cœur de titan : cœur blindé d'où part une onde en deux anneaux."""
    outer = heart(x, y, 0.0, -0.10, 1.10)
    plate = heart(x, y, 0.0, -0.08, 0.80)
    body = union(sub(outer, plate), inter(plate + 0.025, outer), box(x, y, 0.0, -0.10, 0.05, 0.36) * 0 + 9)
    rivets = union(*[circle(x, y, 0.34 * math.cos(a), -0.10 + 0.34 * math.sin(a), 0.028) for a in (0.6, 2.54, 4.0, 5.4)])
    body = union(body, rivets)
    core = circle(x, y, 0.0, -0.12, 0.10)
    waves = union(ring(x, y, 0.0, -0.10, 0.80, 0.016), ring(x, y, 0.0, -0.10, 0.94, 0.010))
    return body, union(core, waves)


def emblem_cadence_legendaire(x, y):
    """Lame-tempête : une lame en croissant lancée devant, et l'onde tranchante qui la suit."""
    blade = crescent(x, y, -0.24, -0.06, 0.62, 0.20, math.radians(-10))
    body = inter(blade, box(x, y, 0, 0, 0.92, 0.92))
    hilt = capsule(x, y, -0.70, -0.66, -0.50, -0.42, 0.07)
    body = union(body, hilt)
    wave = union(inter(ring(x, y, 0.12, -0.04, 0.66, 0.022), x - 0.30),
                 inter(ring(x, y, 0.36, -0.04, 0.58, 0.016), x - 0.58),
                 inter(ring(x, y, 0.58, -0.04, 0.48, 0.010), x - 0.80))
    return body, union(wave, inter(np.abs(blade + 0.01) - 0.006, body + 0.02))


def emblem_canalisation_legendaire(x, y):
    """Catalyseur : cristal dans une monture, trois charges prêtes à exploser."""
    crystal = polygon(x, y, [(0.0, 0.80), (0.28, 0.30), (0.22, -0.40), (0.0, -0.62), (-0.22, -0.40), (-0.28, 0.30)])
    mount = union(inter(ring(x, y, 0.0, -0.20, 0.44, 0.06), -y - 0.05), box(x, y, 0.0, -0.66, 0.24, 0.06, r=0.03))
    body = union(crystal, mount)
    facets = union(capsule(x, y, 0.0, 0.70, 0.0, -0.50, 0.010), capsule(x, y, -0.22, 0.28, 0.20, -0.36, 0.008))
    charges = union(*[circle(x, y, 0.62 * math.cos(a), 0.10 + 0.62 * math.sin(a), 0.085) for a in (0.35, 1.57, 2.79)])
    sparks = union(*[star_burst(x, y, 0.62 * math.cos(a), 0.10 + 0.62 * math.sin(a), 0.05, 0.16, 4, 0.4) for a in (0.35, 1.57, 2.79)])
    return body, union(inter(facets, crystal), charges, sparks)


def emblem_armure_legendaire(x, y):
    """Carapace d'épines : écu bombé hérissé de pointes."""
    shell = circle(x, y, 0.0, -0.02, 0.56)
    spikes = None
    for i in range(10):
        a = i * math.pi / 5 + math.pi / 10
        c, s_ = math.cos(a), math.sin(a)
        sp = polygon(x, y, [(0.50 * c - 0.11 * s_, -0.02 + 0.50 * s_ + 0.11 * c), (0.92 * c, -0.02 + 0.92 * s_),
                            (0.50 * c + 0.11 * s_, -0.02 + 0.50 * s_ - 0.11 * c)])
        spikes = sp if spikes is None else union(spikes, sp)
    body = union(shell, spikes)
    plates = union(ring(x, y, 0.0, -0.02, 0.36, 0.012), capsule(x, y, -0.36, -0.02, 0.36, -0.02, 0.010),
                   capsule(x, y, 0.0, -0.38, 0.0, 0.34, 0.010))
    core = circle(x, y, 0.0, -0.02, 0.10)
    return body, union(inter(plates, shell), core)


def emblem_recharge_legendaire(x, y):
    """Pas de foudre : botte ailée qui laisse un éclair derrière elle."""
    leg = box(x, y, 0.12, 0.20, 0.17, 0.40, r=0.06)
    foot = smooth_union(box(x, y, 0.30, -0.30, 0.40, 0.14, r=0.08), leg, 0.10)
    sole = box(x, y, 0.30, -0.46, 0.42, 0.04, r=0.02)
    wing = union(*[capsule(x, y, -0.04, 0.32 - 0.12 * i, -0.40 - 0.08 * i, 0.58 - 0.04 * i, 0.05 - 0.008 * i) for i in range(3)])
    body = union(foot, sole, wing)
    strike = bolt(x, y, [(-0.20, -0.20), (-0.44, -0.30), (-0.34, -0.46), (-0.74, -0.62), (-0.60, -0.42), (-0.90, -0.40)], 0.022)
    straps = union(box(x, y, 0.12, 0.40, 0.17, 0.012), box(x, y, 0.12, 0.10, 0.17, 0.012))
    return body, union(strike, inter(straps, leg))


def emblem_puissance_epique(x, y):
    """Éclats du bourreau : hache de bourreau, deux éclats qui partent de la lame."""
    haft = capsule(x, y, -0.52, -0.80, 0.22, 0.62, 0.055)
    head = polygon(x, y, [(0.02, 0.20), (0.52, 0.58), (0.66, 0.14), (0.44, -0.18), (0.16, 0.02)])
    body = union(haft, head, circle(x, y, -0.52, -0.80, 0.08))
    edge = inter(np.abs(polygon(x, y, [(0.52, 0.58), (0.66, 0.14), (0.44, -0.18), (0.80, 0.20)]) ) - 0.012, head + 0.02)
    shards = union(polygon(x, y, [(0.72, 0.40), (0.94, 0.62), (0.80, 0.34)]), polygon(x, y, [(0.62, -0.20), (0.86, -0.36), (0.66, -0.30)]))
    return body, union(edge, shards)


def emblem_cadence_epique(x, y):
    """Danse des lames : trois lames en tourbillon autour d'un axe."""
    blades = None
    for i in range(3):
        a = i * 2 * math.pi / 3 + 0.3
        px, py = rot(x, y, a)
        b = crescent(px, py, 0.0, 0.42, 0.40, 0.14, 0.0)
        blades = b if blades is None else union(blades, b)
    body = union(blades, circle(x, y, 0, 0, 0.16))
    swirl = inter(ring(x, y, 0, 0, 0.84, 0.014), -(y + x * 0.3))
    swirl2 = inter(ring(x, y, 0, 0, 0.92, 0.009), y - x * 0.3)
    return body, union(swirl, swirl2, circle(x, y, 0, 0, 0.07))


def emblem_vitalite_epique(x, y):
    """Sang de la meute : croc et cœur, l'onde qui soigne en arc."""
    outer = heart(x, y, 0.0, -0.06, 0.92)
    inner = heart(x, y, 0.0, -0.04, 0.66)
    fangs = union(polygon(x, y, [(-0.62, 0.62), (-0.42, 0.58), (-0.58, 0.10)]), polygon(x, y, [(0.62, 0.62), (0.42, 0.58), (0.58, 0.10)]))
    body = union(sub(outer, inner), inter(inner + 0.02, outer), fangs)
    core = circle(x, y, 0.0, -0.10, 0.09)
    wave = inter(ring(x, y, 0.0, -0.06, 0.78, 0.014), -y - 0.10)
    return body, union(core, wave)


def emblem_armure_epique(x, y):
    """Plaques réactives : écu à plaques qui renvoie une onde."""
    plates = None
    for i in range(3):
        p = box(x, y, 0.0, 0.40 - 0.36 * i, 0.48 - 0.08 * i, 0.15, r=0.04)
        plates = p if plates is None else union(plates, p)
    rivets = union(*[circle(x, y, sx * (0.38 - 0.08 * i), 0.40 - 0.36 * i, 0.03) for i in range(3) for sx in (-1, 1)])
    body = union(plates, rivets, polygon(x, y, [(-0.30, -0.52), (0.30, -0.52), (0.0, -0.86)]))
    waves = union(inter(ring(x, y, 0.0, 0.0, 0.74, 0.016), y - 0.10), inter(ring(x, y, 0.0, 0.0, 0.88, 0.010), y - 0.20))
    return body, waves


def emblem_canalisation_epique(x, y):
    """Résonance : diapason d'où part une onde."""
    fork = union(box(x, y, -0.20, 0.20, 0.07, 0.48, r=0.04), box(x, y, 0.20, 0.20, 0.07, 0.48, r=0.04),
                 inter(ring(x, y, 0.0, -0.28, 0.20, 0.07), y + 0.28), box(x, y, 0.0, -0.66, 0.06, 0.20, r=0.03))
    body = fork
    waves = union(*[inter(ring(x, y, 0.0, 0.40, 0.40 + 0.16 * i, 0.014 - 0.002 * i), np.abs(x) - 0.30 - 0.12 * i) for i in range(3)])
    return body, union(waves, circle(x, y, 0.0, 0.40, 0.06))


def emblem_recharge_epique(x, y):
    """Arrivée fracassante : un pied qui frappe le sol, sol fendu et onde."""
    shaft = polygon(x, y, [(-0.20, 0.70), (0.16, 0.70), (0.20, -0.04), (-0.20, -0.04)])
    foot = smooth_union(box(x, y, 0.10, -0.16, 0.36, 0.13, r=0.10), circle(x, y, 0.40, -0.14, 0.15), 0.06)
    cuff = box(x, y, -0.02, 0.66, 0.24, 0.07, r=0.03)
    boot = union(smooth_union(shaft, foot, 0.08), cuff)
    ground = box(x, y, 0.0, -0.40, 0.86, 0.06, r=0.02)
    body = union(boot, ground)
    cracks = union(bolt(x, y, [(-0.06, -0.46), (-0.20, -0.62), (-0.10, -0.74), (-0.26, -0.90)], 0.016),
                   bolt(x, y, [(0.20, -0.46), (0.34, -0.66), (0.26, -0.82)], 0.014))
    shock = union(inter(ring(x, y, 0.0, -0.40, 0.62, 0.014), y + 0.40), inter(ring(x, y, 0.0, -0.40, 0.80, 0.010), y + 0.40))
    straps = union(box(x, y, -0.02, 0.36, 0.19, 0.012), box(x, y, -0.02, 0.12, 0.20, 0.012))
    return body, union(cracks, shock, inter(straps, boot))


def emblem_puissance_super_rare(x, y):
    """Élan du bourreau : épée lancée en avant, traînée de dash derrière, gerbe au point d'impact."""
    px, py = rot(x, y, math.radians(-45))
    blade = polygon(px, py, [(-0.09, -0.02), (0.09, -0.02), (0.07, 0.66), (0.0, 0.80), (-0.07, 0.66)])
    guard = box(px, py, 0.0, -0.06, 0.26, 0.045, r=0.02)
    grip = box(px, py, 0.0, -0.26, 0.04, 0.15, r=0.02)
    body = union(blade, guard, grip, circle(px, py, 0.0, -0.44, 0.065))
    trail = union(*[capsule(x, y, -0.86 + 0.06 * i, -0.40 + 0.18 * i, -0.46 + 0.06 * i, -0.06 + 0.18 * i, 0.012 - 0.002 * i)
                    for i in range(3)])
    burst = star_burst(x, y, 0.56, 0.56, 0.10, 0.30, 7, 0.3)
    return body, union(trail, burst, circle(x, y, 0.56, 0.56, 0.07))


def emblem_cadence_super_rare(x, y):
    """Lames en éventail : trois lames qui partent d'un même poing en éventail."""
    blades = None
    for a in (-0.52, 0.0, 0.52):
        px, py = rot(x, y, a)
        b = polygon(px, py, [(-0.07, -0.10), (0.07, -0.10), (0.05, 0.62), (0.0, 0.78), (-0.05, 0.62)])
        blades = b if blades is None else union(blades, b)
    hub = union(circle(x, y, 0.0, -0.24, 0.16), box(x, y, 0.0, -0.52, 0.05, 0.18, r=0.02))
    body = union(blades, hub)
    arcs = union(inter(ring(x, y, 0.0, -0.20, 0.92, 0.014), y - 0.30), inter(ring(x, y, 0.0, -0.20, 1.04, 0.009), y - 0.45))
    return body, union(arcs, circle(x, y, 0.0, -0.24, 0.06))


def emblem_vitalite_super_rare(x, y):
    """Sève de combat : cœur traversé d'une lame, trois gouttes de sève qui remontent."""
    outer = heart(x, y, 0.0, -0.10, 0.96)
    inner = heart(x, y, 0.0, -0.08, 0.70)
    px, py = rot(x, y, math.radians(35))
    blade = polygon(px, py, [(-0.05, -0.70), (0.05, -0.70), (0.04, 0.50), (0.0, 0.62), (-0.04, 0.50)])
    body = union(sub(outer, inner), inter(inner + 0.02, outer), blade)
    drops = union(*[smooth_union(circle(x, y, -0.46 + 0.46 * i, 0.58 + 0.06 * (i % 2), 0.06),
                                 polygon(x, y, [(-0.50 + 0.46 * i, 0.62 + 0.06 * (i % 2)), (-0.42 + 0.46 * i, 0.62 + 0.06 * (i % 2)),
                                                (-0.46 + 0.46 * i, 0.76 + 0.06 * (i % 2))]), 0.02) for i in range(3)])
    return body, union(drops, circle(x, y, 0.0, -0.14, 0.08))


def emblem_armure_super_rare(x, y):
    """Égide : écu rond derrière une bulle de bouclier."""
    shield = union(circle(x, y, 0.0, -0.02, 0.50), polygon(x, y, [(-0.30, -0.36), (0.30, -0.36), (0.0, -0.74)]))
    boss = circle(x, y, 0.0, -0.02, 0.14)
    body = union(sub(shield, ring(x, y, 0.0, -0.02, 0.34, 0.012)), boss)
    dome = union(inter(ring(x, y, 0.0, -0.02, 0.78, 0.018), y + 0.30), inter(ring(x, y, 0.0, -0.02, 0.90, 0.010), y + 0.10))
    glints = union(circle(x, y, -0.52, 0.52, 0.04), circle(x, y, 0.58, 0.40, 0.03))
    return body, union(dome, glints, circle(x, y, 0.0, -0.02, 0.06))


def emblem_canalisation_super_rare(x, y):
    """Contre-courant : cristal frappé, deux flèches courbes qui reviennent vers lui."""
    crystal = polygon(x, y, [(0.0, 0.62), (0.22, 0.20), (0.16, -0.36), (0.0, -0.56), (-0.16, -0.36), (-0.22, 0.20)])
    body = union(crystal, box(x, y, 0.0, -0.62, 0.20, 0.05, r=0.02))
    left = inter(ring(x, y, 0.0, 0.0, 0.70, 0.020), np.maximum(x + 0.05, -y - 0.40))
    right = inter(ring(x, y, 0.0, 0.0, 0.70, 0.020), np.maximum(-x + 0.05, y - 0.40))
    heads = union(polygon(x, y, [(-0.06, 0.70), (-0.24, 0.82), (-0.24, 0.58)]), polygon(x, y, [(0.06, -0.70), (0.24, -0.82), (0.24, -0.58)]))
    facets = capsule(x, y, 0.0, 0.52, 0.0, -0.46, 0.008)
    return body, union(left, right, heads, inter(facets, crystal))


def emblem_recharge_super_rare(x, y):
    """Repli : sablier couché, une flèche de dash qui repart en arrière."""
    frame = union(box(x, y, 0.0, 0.56, 0.40, 0.05, r=0.02), box(x, y, 0.0, -0.56, 0.40, 0.05, r=0.02))
    glass = union(polygon(x, y, [(-0.30, 0.50), (0.30, 0.50), (0.04, 0.02), (-0.04, 0.02)]),
                  polygon(x, y, [(-0.30, -0.50), (0.30, -0.50), (0.04, -0.02), (-0.04, -0.02)]))
    body = union(frame, sub(glass, polygon(x, y, [(-0.20, 0.44), (0.20, 0.44), (0.0, 0.10)])))
    sand = polygon(x, y, [(-0.22, -0.46), (0.22, -0.46), (0.0, -0.18)])
    arrow = union(capsule(x, y, 0.86, 0.0, 0.40, 0.0, 0.03), polygon(x, y, [(0.30, 0.0), (0.50, 0.14), (0.50, -0.14)]))
    trail = union(capsule(x, y, 0.92, 0.18, 0.66, 0.18, 0.010), capsule(x, y, 0.92, -0.18, 0.66, -0.18, 0.010))
    return body, union(sand, arrow, trail)


# Objets de duel du Débordement (lot « joueurs », 2026-12) : un objet reconnaissable chacun, pour que l'offre à trois
# cartes se lise à l'image. `python3 tools/art/gen_card_art.py --duel`

def emblem_bouclier_rancune(x, y):
    """Écu fendu d'un coup ; la fente rougeoie : le bouclier naît du coup reçu."""
    shield = polygon(x, y, [(-0.58, 0.66), (0.58, 0.66), (0.62, 0.10), (0.36, -0.46), (0.0, -0.86), (-0.36, -0.46), (-0.62, 0.10)]) - 0.02
    crack = bolt(x, y, [(0.34, 0.80), (0.10, 0.36), (0.24, 0.16), (-0.10, -0.22), (0.02, -0.40), (-0.16, -0.72)], 0.030)
    rim = inter(np.abs(shield + 0.11) - 0.010, shield)
    return sub(sub(shield, rim), crack), inter(crack + 0.012, shield)


def emblem_pas_fossoyeur(x, y):
    """Pelle de fossoyeur plantée en travers, deux empreintes derrière elle."""
    px, py = rot(x, y, math.radians(-28), 0.16, 0.04)
    spade = polygon(px, py, [(-0.26, -0.18), (0.26, -0.18), (0.24, -0.56), (0.0, -0.86), (-0.24, -0.56)]) - 0.02
    body = union(spade, box(px, py, 0.0, 0.26, 0.05, 0.46, r=0.02), box(px, py, 0.0, 0.76, 0.20, 0.055, r=0.03))
    prints = union(*[union(box(x, y, -0.62 + 0.24 * i, 0.10 + 0.40 * i, 0.075, 0.13, -0.35, 0.07),
                           circle(x, y, -0.70 + 0.24 * i, -0.13 + 0.40 * i, 0.055)) for i in range(2)])
    return body, prints


def emblem_relais_foule(x, y):
    """Torche de relais passée d'une main à l'autre : deux anneaux et une goutte de vie."""
    px, py = rot(x, y, math.radians(-40))
    baton = box(px, py, 0.0, -0.10, 0.10, 0.62, r=0.05)
    bands = union(box(px, py, 0.0, 0.22, 0.17, 0.06, r=0.03), box(px, py, 0.0, -0.42, 0.17, 0.06, r=0.03))
    drop = smooth_union(circle(px, py, 0.0, 0.66, 0.15), polygon(px, py, [(-0.10, 0.74), (0.10, 0.74), (0.0, 1.0)]), 0.04)
    arcs = union(inter(ring(x, y, 0, 0, 0.80, 0.014), np.maximum(x + 0.15, -y - 0.35)), inter(ring(x, y, 0, 0, 0.80, 0.014), np.maximum(-x + 0.15, y - 0.35)))
    return union(baton, bands), union(drop, arcs)


def emblem_sabots_foudre(x, y):
    """Fer à cheval clouté, éclair entre les branches."""
    arc = inter(ring(x, y, 0.0, 0.12, 0.54, 0.15), -(y - 0.12) - 0.0)
    shoe = union(inter(ring(x, y, 0.0, 0.10, 0.54, 0.15), 0.10 - y), polygon(x, y, [(-0.69, 0.10), (-0.39, 0.10), (-0.26, -0.66), (-0.52, -0.66)]),
                 polygon(x, y, [(0.69, 0.10), (0.39, 0.10), (0.26, -0.66), (0.52, -0.66)]))
    nails = union(*[circle(x, y, 0.54 * math.cos(a), 0.10 + 0.54 * math.sin(a), 0.045) for a in (0.35, 1.05, 2.09, 2.79)])
    strike = polygon(x, y, [(0.12, 0.40), (-0.20, -0.18), (-0.02, -0.18), (-0.12, -0.84), (0.22, -0.06), (0.03, -0.06)])
    return sub(shoe, nails) * 1.0 + 0.0 * arc, union(strike, inter(nails + 0.02, shoe))


def emblem_dernier_elan(x, y):
    """Cœur presque vide qui file : une seule braise, trois traits de vitesse."""
    outer = heart(x, y, 0.20, 0.0, 1.02)
    inner = heart(x, y, 0.20, 0.02, 0.76)
    ember = inter(inner + 0.05, y + 0.14)
    trails = union(*[capsule(x, y, -0.90 + 0.10 * abs(i), 0.02 + 0.28 * i, -0.38 + 0.02 * i, 0.02 + 0.28 * i, 0.022) for i in (-1, 0, 1)])
    return sub(outer, inner), union(ember, trails)


def emblem_coup_de_grace(x, y):
    """Miséricorde, dague fine pointe en bas, au-dessus d'une dernière étincelle."""
    blade = polygon(x, y, [(-0.07, 0.30), (0.07, 0.30), (0.05, -0.30), (0.0, -0.62), (-0.05, -0.30)])
    guard = capsule(x, y, -0.32, 0.36, 0.32, 0.36, 0.055)
    body = union(blade, guard, box(x, y, 0.0, 0.58, 0.05, 0.18, r=0.02), circle(x, y, 0.0, 0.82, 0.095))
    spark = star_burst(x, y, 0.0, -0.74, 0.05, 0.22, 4, math.pi / 2)
    ground = union(capsule(x, y, -0.60, -0.74, -0.30, -0.74, 0.012), capsule(x, y, 0.30, -0.74, 0.60, -0.74, 0.012))
    return body, union(spark, ground, capsule(x, y, 0.0, 0.22, 0.0, -0.40, 0.008))


def emblem_competence_voisine(x, y):
    """Le choc saute d'une grosse bille à la voisine : deux masses et un seul éclair, lisibles à 32 px."""
    near, far = circle(x, y, -0.46, -0.36, 0.42), circle(x, y, 0.56, 0.48, 0.28)
    hop = bolt(x, y, [(-0.40, 0.02), (-0.20, 0.56), (0.08, 0.24), (0.34, 0.62)], 0.075)
    hits = union(circle(x, y, -0.46, -0.36, 0.13), circle(x, y, 0.56, 0.48, 0.09))
    return union(sub(near, ring(x, y, -0.46, -0.36, 0.27, 0.022)), far), union(hop, hits)


def emblem_sceau_ultime(x, y):
    """Sceau de cire à l'étoile des ultimes, ruban en dessous."""
    a = np.arctan2(y - 0.12, x)
    wax = np.hypot(x, y - 0.12) - (0.56 + 0.035 * np.cos(9 * a))
    ribbons = union(polygon(x, y, [(-0.30, -0.26), (-0.04, -0.36), (-0.20, -0.92), (-0.32, -0.76), (-0.50, -0.82)]),
                    polygon(x, y, [(0.30, -0.26), (0.04, -0.36), (0.20, -0.92), (0.32, -0.76), (0.50, -0.82)]))
    groove = ring(x, y, 0.0, 0.12, 0.42, 0.014)
    star = kit_glyph_ultimate(x / 0.58, (y - 0.12) / 0.58) * 0.58
    return union(sub(wax, groove), ribbons), star


def emblem_garde_brisee(x, y):
    """Un anneau de fer rompu en deux, l'éclat au milieu : deux masses qui s'écartent, lisibles à 32 px."""
    lx, ly = rot(x, y, math.radians(14), -0.17, -0.02)
    rx, ry = rot(x, y, math.radians(14), 0.17, 0.02)
    left = sub(ring(lx, ly, 0.0, 0.0, 0.58, 0.155), polygon(lx, ly, [(-0.10, 1.0), (0.08, 0.60), (-0.08, 0.40), (0.0, 0.0), (-0.10, -0.40), (0.06, -0.60), (-0.10, -1.0), (1.2, -1.0), (1.2, 1.0)]))
    right = sub(ring(rx, ry, 0.0, 0.0, 0.58, 0.155), polygon(rx, ry, [(0.10, 1.0), (0.22, 0.60), (0.04, 0.40), (0.0, 0.0), (0.04, -0.40), (0.18, -0.60), (0.06, -1.0), (-1.2, -1.0), (-1.2, 1.0)]))
    return union(left, right), star_burst(x, y, 0.0, 0.0, 0.13, 0.46, 4, math.pi / 4 + 0.24)


def emblem_bouclier_dernier_coup(x, y):
    """Heaume d'un allié tombé, posé sur un écu ; la visière brille encore."""
    shield = polygon(x, y, [(-0.56, 0.10), (0.56, 0.10), (0.50, -0.42), (0.0, -0.90), (-0.50, -0.42)]) - 0.02
    helm = union(inter(circle(x, y, 0.0, 0.36, 0.40), -(y - 0.30)), box(x, y, 0.0, 0.20, 0.40, 0.20, r=0.06))
    slit = union(box(x, y, 0.0, 0.32, 0.27, 0.035), box(x, y, 0.0, 0.14, 0.030, 0.17))
    crest = polygon(x, y, [(-0.04, 0.70), (0.04, 0.70), (0.07, 0.94), (-0.07, 0.94)])
    gap = np.abs(union(helm, crest)) - 0.018
    return union(sub(shield, np.maximum(gap, -shield - 0.6)), helm, crest), union(inter(slit, helm), inter(np.abs(shield + 0.09) - 0.009, 0.0 + y + 0.10))


def emblem_ecorce_vive(x, y):
    """Écu d'écorce : trois plaques de bois veinées, une pousse qui repart."""
    trunk = polygon(x, y, [(-0.46, 0.50), (-0.18, 0.62), (0.14, 0.54), (0.46, 0.62), (0.52, -0.20), (0.30, -0.70), (-0.02, -0.84), (-0.36, -0.66), (-0.54, -0.12)]) - 0.02
    seams = union(bolt(x, y, [(-0.20, 0.66), (-0.12, 0.20), (-0.24, -0.20), (-0.12, -0.80)], 0.022), bolt(x, y, [(0.18, 0.62), (0.26, 0.10), (0.14, -0.30), (0.20, -0.78)], 0.022))
    stem = bolt(x, y, [(0.0, 0.46), (0.02, 0.72), (0.0, 0.80)], 0.020)
    leaf = inter(circle(x, y, 0.06, 0.94, 0.22), circle(x, y, 0.28, 0.76, 0.22))
    leaf2 = inter(circle(x, y, -0.06, 0.86, 0.18), circle(x, y, -0.24, 0.70, 0.18))
    return sub(trunk, seams), union(inter(seams + 0.012, trunk), stem, leaf, leaf2)


def emblem_pacte_sang(x, y):
    """Coupe à pied, pleine de sang ; une goutte y tombe, une autre s'en échappe."""
    bowl = inter(circle(x, y, 0.0, 0.22, 0.52), y - 0.22)
    body = union(sub(bowl, inter(circle(x, y, 0.0, 0.26, 0.42), y - 0.60)), box(x, y, 0.0, 0.22, 0.56, 0.045, r=0.03), polygon(x, y, [(-0.08, -0.22), (0.08, -0.22), (0.05, -0.64), (-0.05, -0.64)]),
                 circle(x, y, 0.0, -0.44, 0.10), polygon(x, y, [(-0.34, -0.76), (0.34, -0.76), (0.10, -0.60), (-0.10, -0.60)]))
    drop = smooth_union(circle(x, y, 0.0, 0.56, 0.11), polygon(x, y, [(-0.07, 0.62), (0.07, 0.62), (0.0, 0.86)]), 0.03)
    run = union(capsule(x, y, 0.30, 0.20, 0.30, -0.12, 0.024), circle(x, y, 0.30, -0.16, 0.045))
    return body, union(drop, run, box(x, y, 0.0, 0.275, 0.42, 0.014))


def emblem_poche_profonde(x, y):
    """Bourse de cuir nouée, trois pièces qui en débordent."""
    bag = smooth_union(circle(x, y, 0.0, -0.32, 0.50), polygon(x, y, [(-0.18, 0.30), (0.18, 0.30), (0.26, -0.10), (-0.26, -0.10)]), 0.16)
    neck = polygon(x, y, [(-0.30, 0.56), (-0.10, 0.48), (0.10, 0.48), (0.30, 0.56), (0.16, 0.26), (-0.16, 0.26)])
    tie = box(x, y, 0.0, 0.24, 0.23, 0.045, r=0.03)
    coins = union(circle(x, y, 0.0, 0.76, 0.14), circle(x, y, 0.56, 0.20, 0.13), circle(x, y, -0.58, 0.16, 0.11))
    mark = polygon(x, y, [(0.0, -0.10), (0.16, -0.32), (0.0, -0.54), (-0.16, -0.32)])
    return union(bag, neck, tie), union(coins, np.abs(mark) - 0.014)


def emblem_pari_combat(x, y):
    """Dé jeté sur l'arête, faces 1, 2 et 3 allumées."""
    top = polygon(x, y, [(0.0, 0.78), (0.62, 0.44), (0.0, 0.10), (-0.62, 0.44)])
    left = polygon(x, y, [(-0.65, 0.38), (-0.03, 0.04), (-0.03, -0.72), (-0.65, -0.36)])
    right = polygon(x, y, [(0.65, 0.38), (0.03, 0.04), (0.03, -0.72), (0.65, -0.36)])
    def pip(cx, cy, w, h):
        return (np.hypot((x - cx) / w, (y - cy) / h) - 1.0) * min(w, h)
    pips = union(pip(0.0, 0.44, 0.13, 0.075), pip(-0.48, 0.10, 0.065, 0.09), pip(-0.20, -0.42, 0.065, 0.09),
                 pip(0.18, 0.02, 0.06, 0.085), pip(0.34, -0.17, 0.06, 0.085), pip(0.50, -0.36, 0.06, 0.085))
    return union(top, left, right), pips


def emblem_sablier_fele(x, y):
    """Sablier penché, verre fêlé, le sable fuit par la fêlure."""
    px, py = rot(x, y, math.radians(-14))
    plates = union(box(px, py, 0, 0.70, 0.44, 0.065, r=0.02), box(px, py, 0, -0.70, 0.44, 0.065, r=0.02))
    glass = union(polygon(px, py, [(-0.34, 0.64), (0.34, 0.64), (0.05, 0.0), (-0.05, 0.0)]), polygon(px, py, [(-0.05, 0.0), (0.05, 0.0), (0.34, -0.64), (-0.34, -0.64)]))
    shell = np.abs(glass) - 0.028
    posts = union(box(px, py, -0.40, 0, 0.03, 0.66), box(px, py, 0.40, 0, 0.03, 0.66))
    crack = bolt(px, py, [(0.14, -0.20), (0.02, -0.34), (0.14, -0.44), (0.02, -0.60)], 0.012)
    leak = union(*[circle(x, y, 0.44 + 0.10 * i, -0.36 - 0.13 * i, 0.045 - 0.007 * i) for i in range(4)])
    return union(plates, shell, posts), union(inter(glass + 0.05, py + 0.30), crack, leak)


LEAF = (0.52, 0.95, 0.42)       # écorce et pousse
DUEL_EMBLEMS = {
    # id (pvp_items.json > items) : (fonction, accent, teinte du métal)
    "bouclier_rancune": (emblem_bouclier_rancune, BLOOD, (0.78, 0.80, 0.86)),
    "pas_fossoyeur": (emblem_pas_fossoyeur, CYAN, (0.74, 0.70, 0.64)),
    "relais_foule": (emblem_relais_foule, LIFE, (0.88, 0.80, 0.62)),
    "sabots_foudre": (emblem_sabots_foudre, VOLT, (0.80, 0.82, 0.88)),
    "dernier_elan": (emblem_dernier_elan, BLOOD, (0.86, 0.82, 0.78)),
    "coup_de_grace": (emblem_coup_de_grace, BLOOD, (0.84, 0.86, 0.90)),
    "competence_voisine": (emblem_competence_voisine, CYAN, (0.82, 0.84, 0.90)),
    "sceau_ultime": (emblem_sceau_ultime, LIFE, (0.80, 0.34, 0.30)),
    "garde_brisee": (emblem_garde_brisee, PEARL, (0.76, 0.78, 0.82)),
    "bouclier_dernier_coup": (emblem_bouclier_dernier_coup, CYAN, (0.80, 0.78, 0.74)),
    "ecorce_vive": (emblem_ecorce_vive, LEAF, (0.62, 0.48, 0.34)),
    "pacte_sang": (emblem_pacte_sang, BLOOD, (0.90, 0.78, 0.52)),
    "poche_profonde": (emblem_poche_profonde, GOLD, (0.60, 0.44, 0.32)),
    "pari_combat": (emblem_pari_combat, GOLD, (0.88, 0.86, 0.80)),
    "sablier_fele": (emblem_sablier_fele, CYAN, (0.88, 0.80, 0.62)),
}


def main_duel() -> None:
    """Emblèmes des objets de duel, propres à Unreal (pvp_items.json > items.<id>.embleme) : hors d'assets/."""
    out = os.path.join(os.path.dirname(os.path.abspath(__file__)), "../../unreal/BestSlayer/Data/cards")
    x, y = grid(EMBLEM_PX)
    for i, (item_id, (fn, accent, metal)) in enumerate(DUEL_EMBLEMS.items()):
        body, energy = fn(x, y)
        render_emblem(body, energy, accent, metal, seed=200 + i).save(os.path.join(out, f"emblem_{item_id}_pvp.png"), optimize=True)
        print("emblème duel", item_id)



ITEM_EMBLEMS = {
    # id de l'objet (card_art.json > items) : (fonction, accent, teinte du métal)
    "dague_phase": (emblem_dague_phase, (0.55, 0.88, 1.00), (0.82, 0.86, 0.92)),
    "gant_surcharge": (emblem_gant_surcharge, VOLT, (0.74, 0.76, 0.80)),
    "vampirisme_rouille": (emblem_vampirisme_rouille, BLOOD, (0.80, 0.62, 0.50)),
    "finisher_explosif": (emblem_finisher_explosif, EMBER, (0.84, 0.86, 0.90)),
    "cape_dernier_souffle": (emblem_cape_dernier_souffle, LIFE, (0.62, 0.58, 0.66)),
    "puissance_legendaire": (emblem_puissance_legendaire, EMBER, (0.90, 0.86, 0.80)),
    "vitalite_legendaire": (emblem_vitalite_legendaire, LIFE, (0.86, 0.82, 0.74)),
    "cadence_legendaire": (emblem_cadence_legendaire, CYAN, (0.86, 0.88, 0.92)),
    "canalisation_legendaire": (emblem_canalisation_legendaire, EMBER, (0.90, 0.80, 0.60)),
    "armure_legendaire": (emblem_armure_legendaire, BLOOD, (0.76, 0.76, 0.80)),
    "recharge_legendaire": (emblem_recharge_legendaire, VOLT, (0.88, 0.82, 0.66)),
    # Épiques à effet (audit AAA constat 8, lot 2) : mêmes couleurs que leur effet en jeu
    "puissance_epique": (emblem_puissance_epique, BLOOD, (0.80, 0.80, 0.84)),
    "cadence_epique": (emblem_cadence_epique, BLOOD, (0.86, 0.88, 0.92)),
    "vitalite_epique": (emblem_vitalite_epique, (0.95, 0.92, 0.84), (0.86, 0.78, 0.72)),
    "armure_epique": (emblem_armure_epique, (0.80, 0.86, 0.94), (0.72, 0.74, 0.78)),
    "canalisation_epique": (emblem_canalisation_epique, TURQUOISE, (0.90, 0.80, 0.60)),
    "recharge_epique": (emblem_recharge_epique, (0.62, 0.84, 1.00), (0.84, 0.80, 0.70)),
    # Super rares à effet (lot 3) : mêmes couleurs que leur effet en jeu ; ajoutés en fin de liste (graines inchangées)
    "puissance_super_rare": (emblem_puissance_super_rare, BLOOD, (0.80, 0.80, 0.84)),
    "cadence_super_rare": (emblem_cadence_super_rare, BLOOD, (0.86, 0.88, 0.92)),
    "vitalite_super_rare": (emblem_vitalite_super_rare, (0.95, 0.92, 0.84), (0.86, 0.78, 0.72)),
    "armure_super_rare": (emblem_armure_super_rare, (0.80, 0.86, 0.94), (0.72, 0.74, 0.78)),
    "canalisation_super_rare": (emblem_canalisation_super_rare, TURQUOISE, (0.90, 0.80, 0.60)),
    "recharge_super_rare": (emblem_recharge_super_rare, (0.62, 0.84, 1.00), (0.84, 0.80, 0.70)),
}


# Objets à effet d'un héros : emblème du héros + médaillon propre à l'objet (à la place du glyphe de la pièce du kit).

def badge_twin_boomerang(x, y):
    """Deux lames en éventail."""
    return union(*[polygon(*rot(x, y, a), [(0.0, 0.62), (0.12, 0.0), (0.0, -0.20), (-0.12, 0.0)]) for a in (-0.42, 0.42)])


def badge_storm_blades(x, y):
    """Couronne de douze lames."""
    return union(star_burst(x, y, 0, 0, 0.36, 0.62, 12), ring(x, y, 0, 0, 0.20, 0.05) * 0 + 9) if False else \
        sub(star_burst(x, y, 0, 0, 0.36, 0.62, 12), circle(x, y, 0, 0, 0.20))


def badge_storm_rust(x, y):
    """Étoile de l'ultime prise dans un crochet : l'Emprise arrachée puis reposée."""
    star = union(polygon(x, y, [(0.0, 0.50), (0.10, 0.0), (0.0, -0.50), (-0.10, 0.0)]),
                 polygon(x, y, [(0.50, 0.0), (0.0, 0.10), (-0.50, 0.0), (0.0, -0.10)]))
    hook = inter(ring(x, y, 0, 0, 0.58, 0.07), np.maximum(x - 0.30, -y - 0.30))
    return union(star, hook, polygon(x, y, [(0.30, 0.52), (0.50, 0.30), (0.20, 0.30)]))


def badge_storm_undertow(x, y):
    """Spirale qui aspire vers le centre."""
    r = np.hypot(x, y)
    a = np.arctan2(y, x)
    spiral = np.abs(((r * 3.2 - a / math.pi) % 1.0) - 0.5) / 3.2 - 0.045
    return union(inter(spiral, r - 0.62), circle(x, y, 0, 0, 0.12))


def badge_echo_marks(x, y):
    """Trois temps : un point d'impact et trois arcs d'écho qui s'en éloignent."""
    arcs = union(*[inter(ring(x, y, -0.42, 0, 0.26 + 0.20 * i, 0.045), -(x + 0.30)) for i in range(3)])
    return union(arcs, circle(x, y, -0.42, 0, 0.13))


def badge_citadel_gravity(x, y):
    """Rempart et deux flèches qui convergent vers lui."""
    tower = box(x, y, 0, -0.10, 0.18, 0.34, r=0.02)
    crenel = union(box(x, y, -0.12, 0.28, 0.06, 0.06), box(x, y, 0.12, 0.28, 0.06, 0.06))
    arrows = union(polygon(x, y, [(-0.62, 0.0), (-0.34, 0.16), (-0.34, -0.16)]) * -1 * -1,
                   capsule(x, y, -0.66, 0.0, -0.42, 0.0, 0.04),
                   polygon(x, y, [(0.62, 0.0), (0.34, 0.16), (0.34, -0.16)]), capsule(x, y, 0.42, 0.0, 0.66, 0.0, 0.04))
    left = polygon(x, y, [(-0.26, 0.0), (-0.48, 0.16), (-0.48, -0.16)])
    right = polygon(x, y, [(0.26, 0.0), (0.48, 0.16), (0.48, -0.16)])
    return union(tower, crenel, left, right, capsule(x, y, -0.68, 0.0, -0.44, 0.0, 0.04), capsule(x, y, 0.44, 0.0, 0.68, 0.0, 0.04))


def badge_crown_pyres(x, y):
    """Couronne à trois pointes, chacune une flamme."""
    band = box(x, y, 0, -0.28, 0.48, 0.10, r=0.03)
    pts = polygon(x, y, [(-0.48, -0.18), (-0.40, 0.36), (-0.20, 0.02), (0.0, 0.52), (0.20, 0.02), (0.40, 0.36), (0.48, -0.18)])
    return union(band, pts)


def badge_zero_point(x, y):
    """Le zéro qui se referme et éclate."""
    return union(ring(x, y, 0, 0, 0.30, 0.08), star_burst(x, y, 0, 0, 0.42, 0.64, 8, math.pi / 8) * 0 + sub(star_burst(x, y, 0, 0, 0.44, 0.64, 8, math.pi / 8), circle(x, y, 0, 0, 0.47)))


ITEM_BADGES = {
    # id de l'objet : (héros, glyphe du médaillon)
    "boomerang_jumeau": ("fantassin", badge_twin_boomerang),
    "tempete_elargie": ("fantassin", badge_storm_blades),
    "storm_rust_legendaire": ("fantassin", badge_storm_rust),
    "storm_undertow": ("fantassin", badge_storm_undertow),
    "echo_marks_legendaire": ("demain_9", badge_echo_marks),
    "zero_point": ("demain_9", badge_zero_point),
    "citadel_gravity": ("breche", badge_citadel_gravity),
    "crown_pyres": ("severe", badge_crown_pyres),
}


def render_glyph_badge(glyph_fn, accent, seed):
    x, y = grid(EMBLEM_PX)
    body = circle(x, y, 0, 0, 0.86)
    glyph = glyph_fn(x / 1.25, y / 1.25) * 1.25
    energy = union(glyph, ring(x, y, 0, 0, 0.74, 0.035))
    return render_emblem(body, energy, accent, (0.22, 0.25, 0.30), seed=seed, bevel=0.08, glow=0.10)


def main_items() -> None:
    """emblem_item_<id>.png pour les objets à effet spécial (les autres emblèmes ne bougent pas)."""
    x, y = grid(EMBLEM_PX)
    for i, (item_id, (fn, accent, metal)) in enumerate(ITEM_EMBLEMS.items()):
        body, energy = fn(x, y)
        img = render_emblem(body, energy, accent, metal, seed=120 + i)
        img.save(os.path.join(OUT, f"emblem_item_{item_id}.png"), optimize=True)
        print("emblème objet", item_id)
    for i, (item_id, (hero, glyph)) in enumerate(ITEM_BADGES.items()):
        fn, accent, metal = EMBLEMS[hero]
        body, energy = fn(x, y)
        hero_img = render_emblem(body, energy, accent, metal, seed=11 + list(EMBLEMS).index(hero))
        badge = render_glyph_badge(glyph, accent, seed=150 + i)
        compose_kit_emblem(hero_img, badge).save(os.path.join(OUT, f"emblem_item_{item_id}.png"), optimize=True)
        print("emblème objet", item_id)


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
    elif "--items" in sys.argv:
        main_items()
    elif "--duel" in sys.argv:
        main_duel()
    else:
        main()
        main_kits()
        main_items()
        main_duel()
