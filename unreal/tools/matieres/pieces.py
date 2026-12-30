"""Pièces posées à la main sur les boss (V5) : ce qui se lit depuis la caméra de jeu, de 30 à 200 cm.

pieces.json dit quoi et où, en cm du jeu, dans la pose de repos : x vers la gauche du boss, y vers son dos, z vers le haut (les nombres de
`vue.py`). Ce script le cuit dans une image par boss, lue une fois par pixel dans la matière :
  R, G  pente du relief (dh/du, dh/dv), dans le repère de la carte de normales : 0,5 = plat
  B     clair ou foncé de la pièce : 0,5 = rien
  A     0,5 = rien ; vers 0 = coulure ; vers 1 = métal mis à nu

Types : soudure (cordon dans un plan, rivets en option), plaque (tôle rapportée, soudée tout autour), griffes (rayures parallèles profondes),
coulure (filets qui tombent d'une ligne), zone (tache de matière aux bords rongés), cercles (gravure concentrique), cloques, crateres, pans (chaque
os et chaque pan a sa nuance), joints (grandes faces redécoupées en tôles vissées, irrégulières), rides (plis de peau ou fissures de roche),
toles (lames qui se recouvrent, bord épais et martelé, ombre portée dessous), martele (coups de marteau larges et doux).
Usage : python pieces.py [id…]      (numpy, scipy, pillow ; au cloud)
"""
import json
import os
import sys

import numpy as np
from PIL import Image
from scipy.ndimage import distance_transform_edt

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path[:0] = [HERE, os.path.dirname(HERE)]
import cuire_masques  # noqa: E402
import glb_np  # noqa: E402
import matiere_regles  # noqa: E402

SIZE = 4096      # 1,5 à 3 px par cm : la carte de couleur du boss (2048 pour 5 à 9,4 m) s'arrête à la moitié
LOT = 1500000    # points traités d'un coup (mémoire)
SIDES = {"face": (0, 2, 1, -1), "dos": (0, 2, 1, 1), "gauche": (1, 2, 0, 1), "droite": (1, 2, 0, -1), "dessus": (0, 1, 2, 1)}


def step(a, b, x):
    t = np.clip((x - a) / (b - a), 0, 1)
    return t * t * (3 - 2 * t)


def noise(p, seed=0):
    """Bruit de valeur 3D [0, 1], un motif par unité."""
    i = np.floor(p).astype(np.int64)
    f = p - i
    u = f * f * (3 - 2 * f)
    out = 0
    for c in range(8):
        o = np.array([c & 1, c >> 1 & 1, c >> 2 & 1])
        k = (i + o) @ np.array([73856093, 19349663, 83492791]) + seed * 2654435761
        k = (k ^ (k >> 13)) * 1274126177 & 0x7FFFFFFF
        out = out + (k ^ (k >> 16)) % 65536 / 65535.0 * np.prod(np.where(o, u, 1 - u), axis=1)
    return out


def bead(d, t, width):
    """Cordon de soudure : dos rond, écailles de solidification, bleu de chauffe foncé de part et d'autre. (hauteur, clair)"""
    q = np.abs(d) / width
    ripple = 0.5 + 0.5 * np.cos(2 * np.pi * (t / (0.75 * width) + 0.45 * q ** 2))
    dome = np.sqrt(np.clip(1 - q ** 2, 0, 1))
    return width * dome * (0.42 + 0.16 * ripple), 0.30 * dome * ripple - 0.42 * np.exp(-((q - 1.55) / 0.55) ** 2)


def rivets(du, dv, radius):
    """Tête ronde au centre de chaque maille (du, dv = écarts au centre)."""
    q = np.hypot(du, dv) / radius
    return radius * 0.6 * np.sqrt(np.clip(1 - q ** 2, 0, 1)), 0.22 * (q < 0.8) - 0.5 * np.exp(-((q - 1.2) / 0.25) ** 2)


def rounded_box(u, v, w, h, r):
    qx, qy = np.abs(u) - w + r, np.abs(v) - h + r
    return np.hypot(np.maximum(qx, 0), np.maximum(qy, 0)) + np.minimum(np.maximum(qx, qy), 0) - r


class Field:
    """Hauteur (cm), clair (-1 à 1) et état (-1 coulure, +1 nu) cumulés en des points du corps."""

    def __init__(self, p, n, bone):
        self.p, self.n, self.bone = p, n, bone
        self.h, self.t, self.e = (np.zeros(len(p)) for _ in range(3))

    def add(self, at, h=0.0, t=0.0, e=0.0, w=1.0):
        self.h[at] += h * w
        self.t[at] += t * w
        e = np.broadcast_to(e * w, len(at))
        self.e[at] = np.where(np.abs(e) > np.abs(self.e[at]), e, self.e[at])


def soudure(f, at, p, n, s):
    axis = np.array(s["normale"], float)
    axis /= np.linalg.norm(axis)
    d = (p - np.array(s["point"], float)) @ axis + s.get("onde", 1.5) * (noise(p / 45, 3) - 0.5)
    run = np.cross(axis, n)
    run /= np.maximum(np.linalg.norm(run, axis=1, keepdims=True), 1e-6)
    # Abscisse le long du cordon : l'axe du plan le plus en face, choisi par pan de surface
    flat = np.eye(3) - np.outer(axis, axis)
    base = flat[np.argsort(np.linalg.norm(flat, axis=1))[1:]]
    base /= np.linalg.norm(base, axis=1, keepdims=True)
    t = np.where(np.abs(run @ base[0]) > np.abs(run @ base[1]), p @ base[0], p @ base[1])
    lean = step(0.25, 0.6, np.linalg.norm(np.cross(axis, n), axis=1))      # une face parallèle au plan ne porte pas le cordon
    w = s.get("largeur", 4)
    h, c = bead(d, t, w)
    f.add(at, h, c, 0.0, lean)
    if s.get("rivets"):
        pitch, r = s["rivets"], s.get("rivet_cm", 0.75 * w)
        for side in (-1, 1):
            rh, rc = rivets((t / pitch - np.floor(t / pitch) - 0.5) * pitch, d - side * 3.1 * w, r)
            f.add(at, rh, rc, 0.0, lean)


def plaque(f, at, p, n, s, u, v, face):
    a = np.radians(s.get("angle", 0))
    u, v = u * np.cos(a) + v * np.sin(a), v * np.cos(a) - u * np.sin(a)
    w, h = s["taille"][0] / 2, s["taille"][1] / 2
    d = rounded_box(u, v, w, h, s.get("coin", 6)) + 2.0 * (noise(p / 14, 5) - 0.5)
    inside = step(0.6, -0.6, d)
    bh, bc = bead(d, np.where(np.abs(u) / w > np.abs(v) / h, v, u), s.get("cordon", 3.5))
    f.add(at, bh + 1.2 * inside, bc + inside * (s.get("ton", 0.0) + 0.10 * (noise(p / 22, 6) - 0.5)), inside * s.get("etat", 0.0), face)
    if s.get("boulons", True):
        rh, rc = rivets(np.abs(u) - w + 11, np.abs(v) - h + 11, s.get("boulon_cm", 3.4))
        f.add(at, rh, rc, 0.0, face)


def griffes(f, at, p, n, s, u, v, face):
    a = np.radians(s.get("angle", 0))
    u, v = u * np.cos(a) + v * np.sin(a), v * np.cos(a) - u * np.sin(a)
    half = s["longueur"] / 2
    for i in range(s.get("nombre", 3)):
        off = (i - (s.get("nombre", 3) - 1) / 2) * s.get("ecart", 14)
        shift = 9 * np.sin(1.7 * i + 1)
        q = (u - shift) / half
        width = s.get("largeur", 3.2) * np.sqrt(np.clip(1 - q ** 2, 0, 1)) * (0.75 + 0.5 * noise(p / 9, 8 + i))
        d = np.abs(v - off - 0.10 * half * q ** 2) / np.maximum(width, 0.05)
        cut = np.clip(1 - d ** 2, 0, 1) * (width > 0.1)
        lip = np.exp(-((d - 1.25) / 0.3) ** 2) * (width > 0.4)
        f.add(at, -0.55 * width * cut + 0.18 * width * lip, 0.45 * lip - 0.25 * cut, step(0.0, 0.35, cut) * s.get("etat", 1.0), face)


def coulure(f, at, p, n, s):
    """Filets : départ sur une ligne de niveau, largeur et longueur propres à chacun, bourrelet au bout."""
    x0, x1, z0 = s["de"][0], s["de"][1], s["z"]
    turn = p[:, 0] + (p[:, 1] * 0.8 if s.get("tour") else 0)
    pitch = s.get("ecart", 26)
    k = np.floor(turn / pitch)
    a, b, c = (noise(np.stack([k, k * 0 + q, k * 0], 1), 20) for q in (3, 7, 11))
    centre = (k + 0.3 + 0.4 * a) * pitch + 2.6 * (noise(np.stack([k, p[:, 2] / 24, k * 0], 1), 21) - 0.5)
    length = s["longueur"] * (0.35 + 0.65 * b)
    fall = (z0 - p[:, 2]) / length
    width = s.get("largeur", 7) * (0.55 + 0.45 * c) * (1.35 - 0.75 * np.clip(fall, 0, 1)) + 1.6 * np.exp(-((fall - 0.96) / 0.05) ** 2)
    d = np.abs(turn - centre) / width
    live = step(-0.06, 0.03, fall) * step(1.02, 0.97, fall) * step(1.05, 0.7, d) * (c > s.get("rare", 0.25)) * (turn > x0) * (turn < x1)
    live = live * step(0.93, 0.6, np.abs(n[:, 2]))
    halo = step(-0.06, 0.03, fall) * step(1.1, 0.8, fall) * np.exp(-(d / 1.9) ** 2) * (c > s.get("rare", 0.25)) * (turn > x0) * (turn < x1)
    f.add(at, 0.7 * live * np.sqrt(np.clip(1 - np.minimum(d, 1) ** 2, 0, 1)), s.get("ton", -0.22) * halo, -live * s.get("force", 1.0))


def zone(f, at, p, n, s):
    q = np.linalg.norm((p - np.array(s["centre"], float)) / np.array(s["rayons"], float), axis=1)
    rag = 0.55 * (noise(p / s.get("grain", 24), 30) - 0.5) + 0.30 * (noise(p / (0.3 * s.get("grain", 24)), 31) - 0.5)
    soft = s.get("fondu", 0.16)
    w = step(1 + soft, 1 - soft, q + rag) * step(s.get("coeur", 0) - 0.06, s.get("coeur", 0) + 0.06, q if s.get("coeur") else 1.0)      # coeur : anneau, le milieu reste tel quel
    f.add(at, 0.0, s.get("ton", 0.0) * w, s.get("etat", 0.0) * w)
    if s.get("lisere"):
        f.add(at, 0.0, s["lisere"] * np.exp(-((q + rag - 1) / 0.07) ** 2))


def cercles(f, at, p, n, s, u, v, face):
    r, turn = np.hypot(u, v), np.arctan2(v, u)
    arc = np.ones(len(u))
    if "arc" in s:
        a, b = np.radians(s["arc"])
        arc = step(0, 0.03, turn - a) * step(0, 0.03, b - turn)
    w = s.get("largeur", 1.6)
    for radius in s["rayons"]:
        cut = np.exp(-((r - radius) / w) ** 2) * arc
        f.add(at, -0.9 * w * cut, s.get("ton", -0.45) * cut, s.get("etat", 0.0) * cut, face)
    if s.get("graduations"):
        count, long = s["graduations"], s.get("trait", 9)
        gap = np.abs((turn * count / (2 * np.pi)) % 1 - 0.5) * 2 * np.pi * r / count
        gap = np.pi * r / count - gap
        big = np.floor(turn * count / (2 * np.pi)) % 5 == 0
        cut = np.exp(-(gap / (0.6 * w)) ** 2) * step(0, 1, r - s["rayons"][0]) * step(0, 1, s["rayons"][0] + np.where(big, 1.7 * long, long) - r) * arc
        f.add(at, -0.7 * w * cut, s.get("ton", -0.45) * cut, s.get("etat", 0.0) * cut, face)


def cloques(f, at, p, n, s, cache):
    q, r = semis(p, s, cache, 40)
    dome, pore = np.sqrt(np.clip(1 - np.clip(q, 0, 1) ** 2.2, 0, 1)), np.exp(-(q / 0.26) ** 2)
    f.add(at, r * (0.50 * dome - 0.42 * pore), 0.30 * dome - 0.85 * pore - 0.35 * np.exp(-((q - 1.1) / 0.16) ** 2), -0.75 * pore)


def crateres(f, at, p, n, s, cache):
    q, r = semis(p, s, cache, 50)
    bowl, rim = np.clip(1 - q ** 2, 0, 1), np.exp(-((q - 1.06) / 0.14) ** 2)
    k = s.get("force", 1.0)
    f.add(at, k * r * (0.20 * rim - 0.42 * bowl), k * (0.28 * rim - 0.55 * step(1.0, 0.5, q)))


def martele(f, at, p, n, s, cache):
    """Coups de marteau : creux larges à fond doux, lèvre à peine relevée. Le relief moyen, entre la tôle et le grain."""
    q, r = semis(p, s, cache, 90)
    bowl, rim = np.clip(1 - q ** 2, 0, 1) ** 2, np.exp(-((q - 1.0) / 0.22) ** 2)
    k = s.get("force", 1.0)
    f.add(at, k * r * (0.05 * rim - 0.26 * bowl), s.get("nuance", 0.15) * (0.9 * rim - bowl))


def toles(f, at, p, n, s):
    """Lames qui se recouvrent, l'une sur l'autre vers le bas : le bord a une épaisseur, il est battu au marteau, usé clair, et fait son ombre."""
    tall, thick = s["cm"], s.get("epais", 4.0)
    side = f.bone[at] * 5.0 + (n[:, 1] > 0) * 2 + (n[:, 0] > 0)
    tilt = s.get("biais", 0.12) * (noise(np.stack([f.bone[at] * 1.0, side * 0, side * 0], 1), 91) - 0.5) * 2
    v = p[:, 2] + tilt * p[:, 0] + s.get("jeu", 0.10) * tall * (noise(p / (0.55 * tall), 92) - 0.5) + 0.9 * thick * (noise(p / (1.9 * thick), 93) - 0.5)
    row = np.floor(v / tall)
    up = v - row * tall                                                     # hauteur au-dessus du bord de sa lame
    gap = tall - up                                                         # distance sous le bord de la lame du dessus
    there = step(0.25, 0.45, noise(np.stack([f.bone[at] * 1.0, row, row * 0], 1), 94)) if s.get("rare") else 1.0
    wall = step(0.75, 0.35, np.abs(n[:, 2])) * there                        # une face couchée n'a pas de lame
    edge = step(0.0, 0.45 * thick, up)
    lip = np.exp(-((up - 0.9 * thick) / (0.7 * thick)) ** 2)
    worn = step(0.30, 0.62, noise(p / (2.6 * thick), 95))
    f.add(at, thick * ((1 - up / tall) * edge + 0.30 * lip), s.get("clair", 0.34) * lip * worn - s.get("ombre", 0.62) * np.exp(-gap / (0.9 * thick)), s.get("nu", 0.0) * lip * worn, wall)


def semis(p, s, cache, seed):
    """Les centres sont tirés une fois : les trois mesures de hauteur (pente) voient le même semis."""
    key = id(s)
    if key not in cache:
        from scipy.spatial import cKDTree
        rng = np.random.default_rng(s.get("graine", seed))
        centres = []
        for c in p[rng.permutation(len(p))[:6000]]:
            if all(np.linalg.norm(c - o) > s["ecart"] for o in centres):
                centres.append(c)
            if len(centres) == s["nombre"]:
                break
        cache[key] = (cKDTree(np.array(centres)), rng.uniform(*s["rayon"], len(centres)))
    tree, size = cache[key]
    d, i = tree.query(p)
    return d / size[i], size[i]


def pans(f, at, p, n, s):
    """Pièces de fournées différentes : une nuance par os, une autre par pan de tôle."""
    cell = s.get("cm", 70)
    side = np.abs(n).argmax(1) * 2 + (n[np.arange(len(n)), np.abs(n).argmax(1)] > 0)
    k = np.stack([f.bone[at] * 7.0 + side, np.floor(p[:, 2] / cell + 0.37 * f.bone[at]), np.floor((p[:, 0] + p[:, 1]) / (1.6 * cell))], 1)
    f.add(at, 0.0, s["force"] * (noise(k, 60) - 0.5) * 2 + s.get("lent", 0.0) * (noise(p / 90, 61) - 0.5) * 2)


def joints(f, at, p, n, s):
    """Tôles rapportées : rangées inégales, joints décalés d'une rangée à l'autre, un sur trois absent, vis aux coins de certaines."""
    axis = np.abs(n).argmax(1)
    line = np.arange(len(n))
    u, v = p[line, np.array([1, 0, 0])[axis]], p[line, np.array([2, 2, 1])[axis]]
    who = f.bone[at] * 3.0 + axis + 40 * (n[line, axis] > 0)
    tall, wide = s["cm"], s["cm"] * s.get("allonge", 1.5)
    v = v + 9 * (noise(np.stack([who, who * 0, who * 0], 1), 70) - 0.5) * tall / 9 + 0.8 * (noise(p / 30, 71) - 0.5)
    row = np.floor(v / tall)
    u = u + wide * noise(np.stack([who, row, who * 0], 1), 72)
    col = np.floor(u / wide)
    dv, du = np.abs(v / tall - np.round(v / tall)) * tall, np.abs(u / wide - np.round(u / wide)) * wide
    live_v = noise(np.stack([who, np.round(v / tall), who * 0], 1), 73) > 0.33
    live_u = noise(np.stack([who, row, np.round(u / wide)], 1), 74) > 0.33
    flat = step(0.80, 0.92, np.abs(n[line, axis])) * s.get("force", 1.0)     # un tube ou une arête n'a pas de tôle
    w = s.get("largeur", 0.9)
    cut = np.maximum(np.exp(-(dv / w) ** 2) * live_v, np.exp(-(du / w) ** 2) * live_u)
    lip = np.maximum(np.exp(-((dv - 2.2 * w) / w) ** 2) * live_v, np.exp(-((du - 2.2 * w) / w) ** 2) * live_u)
    tone = s.get("ton", 0.16) * (noise(np.stack([who, row, col], 1), 75) - 0.5) * 2
    f.add(at, -1.1 * w * cut, tone + 0.16 * lip - 0.55 * cut, 0.0, flat)
    screwed = noise(np.stack([col, who, row], 1), 76) > 0.5
    rh, rc = rivets(du - 4.2 * w - 2.4, dv - 4.2 * w - 2.4, s.get("vis_cm", 2.1))
    f.add(at, rh * screwed, rc * screwed, 0.0, flat * live_v * live_u)


def rides(f, at, p, n, s):
    """Lignes creuses qui se rejoignent : plis serrés d'une peau (`tasse` les couche), ou fissures d'une roche."""
    q = p / (s["cm"] * np.array([1.0, 1.0, 1.0 / s.get("tasse", 1.0)]))
    q = q + 0.55 * np.stack([noise(q * 0.8, 80 + i) for i in range(3)], 1)
    ridge = 1 - np.abs(2 * noise(q, 84) - 1)
    fine = 1 - np.abs(2 * noise(q * 2.7, 85) - 1)
    edge = s.get("finesse", 0.90)
    cut, small = step(edge, 1.0, ridge), step(edge + 0.02, 1.0, fine)
    swell = step(edge - 0.32, edge - 0.04, ridge) * (1 - cut)
    where = step(0.30, 0.55, noise(p / (6 * s["cm"]), 86)) if s.get("par_plaques") else 1.0
    k = s.get("force", 1.0) * where
    f.add(at, k * s["cm"] * (0.045 * swell - 0.075 * cut - 0.020 * small), k * (0.14 * swell - 0.50 * cut - 0.18 * small), s.get("etat", 0.0) * cut * where)


def mirrored(s, x):
    """Copie d'une pièce de l'autre côté du plan x = constante."""
    out = json.loads(json.dumps(s))
    for key in ("point", "centre"):
        if key in out:
            out[key][0] = 2 * x - out[key][0]
    if "normale" in out:
        out["normale"][0] *= -1
    if "de" in out:
        out["de"] = [2 * x - out["de"][1], 2 * x - out["de"][0]]
    if "boite" in out:
        out["boite"][:2] = [2 * x - out["boite"][1], 2 * x - out["boite"][0]]
    if "angle" in out:
        out["angle"] *= -1
    if out.get("cote") in ("gauche", "droite"):
        out["cote"] = {"gauche": "droite", "droite": "gauche"}[out["cote"]]
    swap = {"Left": "Right", "Right": "Left", "_L": "_R", "_R": "_L"}
    out["os"] = [next((b.replace(k, v) for k, v in swap.items() if k in b), b) for b in out.get("os", [])]
    out.pop("miroir")
    return out


def paint(f, rules, names, slots, cache, strict=True):
    """Pose toutes les pièces. slots = lettre d'emplacement de chaque point ('' = aucun)."""
    for s in [c for r in rules for c in ([r, mirrored(r, r["miroir"])] if "miroir" in r else [r])]:
        s = cache.setdefault("regle " + json.dumps(s, sort_keys=True), s)
        keep = np.ones(len(f.p), bool)
        if s.get("os"):
            keep &= np.isin(f.bone, [i for i, b in enumerate(names) if any(b.endswith(o) for o in s["os"])])
        if s.get("emplacements"):
            keep &= np.isin(slots, list(s["emplacements"]))
        if s.get("boite"):
            for axis in range(3):
                keep &= (f.p[:, axis] >= s["boite"][2 * axis]) & (f.p[:, axis] <= s["boite"][2 * axis + 1])
        at = np.flatnonzero(keep)
        if not len(at):
            if not strict:
                continue
            raise SystemExit("pièce posée dans le vide : {}".format(json.dumps(s, ensure_ascii=False)))
        p, n = f.p[at], f.n[at]
        if s["type"] in ("plaque", "griffes", "cercles"):
            iu, iv, axis, sign = SIDES[s["cote"]]
            c = s["centre"]
            face = step(0.2, 0.45, n[:, axis] * sign) * (np.abs(p[:, axis] - c[axis]) < s.get("profondeur", 80))
            globals()[s["type"]](f, at, p, n, s, p[:, iu] - c[iu], p[:, iv] - c[iv], face)
        elif s["type"] in ("cloques", "crateres", "martele"):
            globals()[s["type"]](f, at, p, n, s, cache)
        elif s["type"] in ("soudure", "coulure", "zone", "pans", "joints", "rides", "toles"):
            globals()[s["type"]](f, at, p, n, s)
        else:
            raise SystemExit("type de pièce inconnu : " + s["type"])
    return f


def surface(model_id, size=SIZE, folder=""):
    """Points du corps au repos, un par pixel d'atlas couvert : position et normale (cm du jeu), tangentes d'UV, os, emplacement."""
    path = cuire_masques.model_file(model_id, folder)
    gltf, binary = glb_np.load(path)
    mesh = glb_np.body(gltf, binary)
    owner, bary = cuire_masques.rasterize(mesh["uv"], mesh["faces"], size)
    inside = owner >= 0
    c, w = mesh["faces"][owner[inside]], bary[inside]
    turn = lambda a: np.stack([a[:, 0], -a[:, 2], a[:, 1]], 1)
    p = turn((mesh["p"][c] * w[..., None]).sum(1)) * 100 * matiere_regles.echelle(model_id)
    n = turn((mesh["n"][c] * w[..., None]).sum(1))
    n /= np.maximum(np.linalg.norm(n, axis=1, keepdims=True), 1e-9)
    # Directions de U et de V sur la surface, comme le repère de la carte de normales
    tri, uv = mesh["p"][mesh["faces"]], mesh["uv"][mesh["faces"]]
    e1, e2, d1, d2 = tri[:, 1] - tri[:, 0], tri[:, 2] - tri[:, 0], uv[:, 1] - uv[:, 0], uv[:, 2] - uv[:, 0]
    det = d1[:, 0] * d2[:, 1] - d2[:, 0] * d1[:, 1]
    det = np.where(np.abs(det) < 1e-14, 1e-14, det)[:, None]
    tu, tv = (turn((e1 * d2[:, 1:] - e2 * d1[:, 1:]) / det)[owner[inside]], turn((e2 * d1[:, :1] - e1 * d2[:, :1]) / det)[owner[inside]])
    tu -= n * (tu * n).sum(1, keepdims=True)
    tu /= np.maximum(np.linalg.norm(tu, axis=1, keepdims=True), 1e-12)
    side = np.sign((np.cross(n, tu) * tv).sum(1, keepdims=True))
    tv = np.cross(n, tu) * np.where(side == 0, 1, side)
    names = [gltf["nodes"][j].get("name", "") for j in gltf["skins"][0]["joints"]]
    lead = mesh["os"][np.arange(len(mesh["p"])), mesh["poids"].argmax(1)]
    bone = lead[c[np.arange(len(c)), w.argmax(1)]]
    zone_px = np.asarray(Image.open(matiere_regles.masque(model_id)).convert("RGBA").resize((size, size), Image.NEAREST))[inside][:, :3]
    slots = np.where(zone_px.max(1) > 127, np.array(list("ABC"))[zone_px.argmax(1)], "")
    return {"p": p, "n": n, "tu": tu, "tv": tv, "os": bone, "noms": names, "slots": slots, "dedans": inside, "chemin": path}


def bake(model_id, rules):
    s = surface(model_id)
    cache = {}
    field = lambda p, lot, strict=True: paint(Field(p, s["n"][lot], s["os"][lot]), rules, s["noms"], s["slots"][lot], cache, strict)
    count = len(s["p"])
    field(s["p"][::4], slice(None, None, 4))      # tout le corps, un point sur quatre : tire les semis et refuse une pièce posée dans le vide
    done = np.zeros((count, 4), np.float32)
    for start in range(0, count, LOT):
        lot = slice(start, start + LOT)
        p = s["p"][lot]
        here = field(p, lot, False)
        # Pente mesurée sur 0,8 cm dans chaque direction de la carte
        su, sv = ((field(p + 0.8 * s[k][lot], lot, False).h - here.h) / 0.8 for k in ("tu", "tv"))
        k = np.maximum(np.hypot(su, sv) / 0.9, 1.0)
        done[lot] = np.stack([su / k, sv / k, np.clip(here.t, -0.8, 0.8), np.clip(here.e, -1, 1)], 1)
    out = np.zeros((SIZE, SIZE, 4), np.float32)
    out[s["dedans"]] = done
    out = out[tuple(distance_transform_edt(~s["dedans"], return_distances=False, return_indices=True))]
    # 64 niveaux par canal, 128 = rien exactement : le fichier reste léger
    px = np.clip(128 + np.round(out * 31.75) * 4, 0, 255).astype(np.uint8)
    target = matiere_regles.pieces(model_id)
    os.makedirs(os.path.dirname(target), exist_ok=True)
    Image.fromarray(px, "RGBA").save(target, optimize=True)
    inside = px[s["dedans"]].astype(int) - 128
    print("{:16s} {:.0f} Ko ; relief {:.0%}, nuance {:.0%}, coulures {:.0%}, métal nu {:.0%} du corps".format(
        model_id, os.path.getsize(target) / 1024, (np.abs(inside[:, :2]).max(1) > 12).mean(), (np.abs(inside[:, 2]) > 12).mean(),
        (inside[:, 3] < -40).mean(), (inside[:, 3] > 40).mean()), flush=True)


if __name__ == "__main__":
    with open(os.path.join(HERE, "pieces.json"), encoding="utf-8") as f:
        RULES = json.load(f)
    for name in sys.argv[1:] or [k for k in RULES if not k.startswith("_")]:
        bake(name, RULES[name])
