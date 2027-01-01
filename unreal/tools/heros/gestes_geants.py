"""Gestes de la Mère-Crachat et de l'Astrarique, animés à la main.
  Mère-Crachat : une crapaude blindée de plusieurs tonnes. Tout part du ventre : il se tasse, se gonfle, puis claque.
  Astrarique : une horloge de cristal qui flotte. Quatre bras, jamais ensemble : l'un lance, les autres suivent avec leur propre retard.

  BS_HEROS_GLB=<bos_*_tripo.glb> python gestes_geants.py <BS_Packs/Saved/reciblage/<id>> <clips.json> <chiffres.json>
Les temps viennent du jeu (bosses.json) : préparations mortier 0,9 s, jet 3 s, ponte 0,7 s, aspiration 1,4 s ; le coup part à l'image 0 de attack_*.
Le jeu ajoute ses propres angles par-dessus les préparations (Data/boss_gestures.json) : ici elles portent l'élan, le poids et le souffle, et `worn` rejoue ces angles pour l'aperçu.
Repère : composant d'Unreal, cm, face à +Y, gauche +X ; SIDE positif = vers l'avant, mâchoire ouverte.
"""
import json
import os
import sys

import numpy as np

from controler_packs import FPS, between, inv, mul, ramp, smooth_signs, turn, unit
from gestes_petits import ROLL, SIDE, SPIN, chan, frames, spring
from monstres import Forge

FEET = {"foot_F_L": ("leg_F_L", "shin_F_L"), "foot_F_R": ("leg_F_R", "shin_F_R"), "foot_B_L": ("leg_B_L", "shin_B_L"), "foot_B_R": ("leg_B_R", "shin_B_R")}


def between_ways(a, b):
    """Rotation la plus courte de la direction a vers la direction b (images x 3)."""
    a, b = unit(a), unit(b)
    axis = np.cross(a, b)
    size = np.linalg.norm(axis, axis=1, keepdims=True)
    half = np.arctan2(size, (a * b).sum(1)[:, None]) / 2
    return np.concatenate([axis / np.maximum(size, 1e-8) * np.sin(half), np.cos(half)], 1)


def plant(k, tracks, goals, tilt=None):
    """Plie chaque patte (hanche, genou, pied) pour poser la cheville sur son but ; le pied garde l'orientation du repos, plus `tilt` (degrés vers l'avant)."""
    m = k.m
    dst = m.world(tracks, tracks)
    n = len(tracks[m.pelvis])
    for foot, goal in goals.items():
        hip, shin = FEET[foot]
        h, k0, a0 = dst[hip][:, :3], dst[shin][:, :3], dst[foot][:, :3]
        l1, l2 = np.linalg.norm(k0 - h, axis=1), np.linalg.norm(a0 - k0, axis=1)
        line = goal - h
        far = np.clip(np.linalg.norm(line, axis=1), np.abs(l1 - l2) + 1, (l1 + l2) * 0.9985)
        way = unit(line)
        pole = np.repeat(k.pole[foot][None], n, 0)
        pole = unit(pole - (pole * way).sum(1)[:, None] * way)
        c = np.clip((l1 ** 2 + far ** 2 - l2 ** 2) / (2 * l1 * far), -1, 1)
        knee = h + way * (l1 * c)[:, None] + pole * (l1 * np.sqrt(1 - c * c))[:, None]
        ankle = h + way * far[:, None]
        up = mul(between_ways(k0 - h, knee - h), dst[hip][:, 3:])
        low = mul(between_ways(a0 - k0, ankle - knee), dst[shin][:, 3:])
        flat = np.repeat(k.here[foot][:1, 3:], n, 0)
        if tilt is not None and foot in tilt:
            half = np.radians(tilt[foot])[:, None] / 2
            flat = mul(np.concatenate([np.array(SIDE, float)[None] * np.sin(half), np.cos(half)], 1), flat)
        over = dst[m.parent[hip]][:, 3:]
        tracks[hip] = np.concatenate([tracks[hip][:, :3], smooth_signs(mul(inv(over), up))], 1)
        tracks[shin] = np.concatenate([tracks[shin][:, :3], smooth_signs(mul(inv(up), low))], 1)
        tracks[foot] = np.concatenate([tracks[foot][:, :3], smooth_signs(mul(inv(low), flat))], 1)
    return tracks


def worn(k, tracks, gesture, size, scale, fade=None):
    """Ajoute le geste du jeu (boss_gestures.json) comme BSBossGesture.cpp : montée sur toute la préparation, ou `fade` = rendu en 0,16 s au début de l'attaque."""
    n = len(tracks[k.m.pelvis])
    t = np.arange(n) / FPS
    if fade is None:
        q = np.arange(n) / (n - 1)
        w, rise = 1 - (1 - q) ** 2, np.clip(q * 2.5 if gesture.get("lift_m", 0) > 0 else (q - 0.3) / 0.7, 0, 1)
    else:
        q = np.clip(t / fade, 0, 1)
        w, rise = (1 - q) ** 2, 1 - np.clip((q - 0.3) / 0.7, 0, 1)
    out = {b: v.copy() for b, v in tracks.items()}
    stand = {f: k.m.world(tracks, tracks)[f][:, :3] for f in getattr(k, "pole", {}) if f not in gesture.get("free_feet", [])}
    for bone in [b for b in k.m.ref if b in gesture.get("turns", {}) or b in gesture.get("moves_m", {})]:
        deg = np.array(gesture.get("turns", {}).get(bone, [0, 0, 0]), float)
        pull = np.array(gesture.get("moves_m", {}).get(bone, [0, 0, 0]), float) * [-1, 1, 1] * 100 / scale
        up = k.m.world(out, out)[k.m.parent[bone]][:, 3:] if k.m.parent[bone] in out else np.repeat([[0, 0, 0, 1.0]], n, 0)
        out[bone][:, :3] += turn(inv(up), pull[None] * w[:, None])
        if np.linalg.norm(deg) > 0:
            out = k.bend(out, bone, unit(deg * [-1, 1, 1]), np.linalg.norm(deg) * w)
    out["root"][:, :3] += (gesture.get("lift_m", 0) * 100 / scale * (rise * rise * (3 - 2 * rise)))[:, None] * [0, 0, 1.0]
    return plant(k, out, stand) if stand else out


class Beast(Forge):
    def __init__(self, folder):
        super().__init__(folder)
        m = self.m
        self.rest = {b: v[:1] for b, v in m.model_clip("idle")[1].items()}
        self.here = m.world(self.rest, self.rest)
        self.frame = self.here["root"][:1, 3:]
        self.home, self.pole = {}, {}
        for foot, (hip, shin) in FEET.items():
            self.home[foot] = self.here[foot][0, :3]
            a, b = unit(self.home[foot] - self.here[hip][0, :3]), self.here[shin][0, :3] - self.here[hip][0, :3]
            self.pole[foot] = unit(b - a * (a @ b) + [0, 0, 8.0])

    def pose(self, n, drop=0, x=0, y=0, pitch=0, twist=0, roll=0, spine=0, head=0, look=0, jaw=0, throat=0, shell=0, shell_roll=0, stacks=(0, 0, 0), feet=None, tilt=None, shake=None):
        """throat, shell, stacks : cm de gonflement (gorge vers l'avant, carapace et cheminées vers le haut). feet : {pied: déplacement images x 3}."""
        m, tracks = self.m, {b: np.repeat(v, n, 0) for b, v in self.rest.items()}
        t = np.arange(n) / FPS
        drop, x, y, pitch, twist, roll, spine, head, look, jaw, throat, shell, shell_roll = (chan(n, v) for v in (drop, x, y, pitch, twist, roll, spine, head, look, jaw, throat, shell, shell_roll))
        if shake is not None:
            size = chan(n, shake[0])
            roll, spine, shell_roll = roll + size * np.sin(2 * np.pi * shake[1] * t), spine + 0.6 * size * np.sin(2 * np.pi * shake[1] * 1.27 * t + 1), shell_roll + 0.9 * size * np.sin(2 * np.pi * shake[1] * 1.1 * t + 2)
        tracks["pelvis"][:, :3] += turn(np.repeat(inv(self.frame), n, 0), np.stack([x, y, -drop], 1))
        for bone, axis, deg in (("pelvis", SIDE, pitch), ("pelvis", ROLL, roll), ("pelvis", SPIN, twist), ("spine", SIDE, spine), ("head", SIDE, head), ("head", SPIN, look), ("jaw", SIDE, jaw), ("shell", ROLL, shell_roll)):
            tracks = self.bend(tracks, bone, axis, deg)
        lag = spring(pitch + spine, 300, 16)
        for i, side in enumerate((0, 1, -1)):
            tracks = self.bend(self.bend(tracks, "stack_%d" % (i + 1), SIDE, 0.7 * lag), "stack_%d" % (i + 1), ROLL, side * 0.25 * lag)
        for bone, move in (("throat", np.stack([0 * t, throat, -0.5 * throat], 1)), ("shell", np.stack([0 * t, -0.3 * shell, shell], 1)), *(("stack_%d" % (i + 1), np.stack([0 * t, 0 * t, chan(n, v)], 1)) for i, v in enumerate(stacks))):
            tracks[bone][:, :3] += turn(np.repeat(inv(self.here[m.parent[bone]][:1, 3:]), n, 0), move)
        goals = {f: self.home[f] + (0 if feet is None or f not in feet else feet[f]) + np.zeros((n, 3)) for f in FEET}
        return plant(self, tracks, goals, tilt)

    def meet(self, tracks, head=0.0, tail=0.0):
        n, begin = len(tracks["pelvis"]), self.ready["idle"][1]
        for w, on in ((ramp(n, (0, 1), (head, 0)) if head else None, head), (ramp(n, ((n - 1) / FPS - tail, 0), ((n - 1) / FPS, 1)) if tail else None, tail)):
            if on:
                tracks = {b: between(v, np.repeat(begin[b][:1], n, 0), w) for b, v in tracks.items()}
        return tracks


def path(n, *keys):
    """Trajet d'un pied : (instant, (x, y, z))."""
    return np.stack([ramp(n, *((t, p[i]) for t, p in keys)) for i in range(3)], 1)


def mere(k):
    SIDES = (("L", 1), ("R", -1))
    n = frames(3.4)
    t = np.arange(n) / FPS
    a = 2 * np.pi * t / t[-1]
    gulp = np.exp(-((t - 2.35) / 0.13) ** 2)                                                           # elle déglutit une fois par boucle
    breath = np.sin(2 * a)
    k.keep("idle", "à la main : souffle de bête, elle déglutit", k.pose(n, drop=3 - 3 * breath + 5 * gulp, x=3.5 * np.sin(a), roll=1.8 * np.sin(a), pitch=-1.2 * breath, spine=-2 * breath + 3 * gulp, head=3 * np.sin(2 * a - 0.9) - 9 * gulp, look=8 * np.sin(a + 0.6),
           jaw=5 + 5 * np.sin(2 * a - 0.5) - 8 * gulp, throat=5 + 5 * np.sin(2 * a - 0.3) - 9 * gulp, shell=1.5 + 1.5 * np.sin(2 * a - 0.5), shell_roll=-1.4 * np.sin(a - 0.5)), loop=True)

    # Marche : des bonds de crapaude. 2,4 m/s à l'échelle 1,75 = 137 cm/s ici ; les pattes avant touchent d'abord, l'arrière-train claque derrière
    span, speed = 0.86, 137.0
    n = frames(span)
    span = (n - 1) / FPS
    p = np.arange(n) / (n - 1)
    def hopper(off, duty, high):
        q = (p + off) % 1.0
        back = np.clip((q - duty) / (1 - duty), 0, 1)
        ease = back * back * (3 - 2 * back)
        reach = speed * span * duty
        return np.stack([0 * q, np.where(q < duty, reach / 2 - reach * q / duty, -reach / 2 + reach * ease), high * np.sin(np.pi * back) ** 0.9], 1)
    front, rear = (lambda s: hopper(0.02 * s, 0.60, 30)), (lambda s: hopper(-0.13 + 0.02 * s, 0.56, 30))
    w = lambda *keys: np.interp(p, *zip(*keys))
    smooth = lambda v: np.convolve(np.tile(v[:-1], 3), np.hanning(9) / np.hanning(9).sum(), "same")[n - 1:2 * n - 1][np.r_[0:n - 1, 0]]
    k.keep("move", "à la main : bonds lourds, l'avant touche puis l'arrière claque", k.pose(n, drop=smooth(w((0, 2), (0.12, 20), (0.30, 24), (0.55, 4), (0.75, -17), (0.9, -12), (1, 2))), pitch=smooth(w((0, 9), (0.15, 7), (0.35, -2), (0.6, -13), (0.8, -3), (1, 9))), spine=smooth(w((0, 6), (0.16, 9), (0.4, 0), (0.65, -8), (0.85, -2), (1, 6))),
           head=smooth(w((0, -12), (0.16, -18), (0.4, -4), (0.65, 12), (0.85, 2), (1, -12))), jaw=smooth(w((0, 6), (0.18, 20), (0.45, 6), (1, 6))), throat=smooth(w((0, 2), (0.2, 12), (0.5, 3), (1, 2))), shell=smooth(w((0, 3), (0.12, -3), (0.3, 1), (0.75, 5), (1, 3))), roll=2.5 * np.sin(2 * np.pi * p),
           feet={"foot_F_L": front(1), "foot_F_R": front(-1), "foot_B_L": rear(1), "foot_B_R": rear(-1)}), loop=True)

    # Saut du jeu (0,8 s, le jeu déplace le corps) : détente, pattes qui traînent puis se tendent vers le sol
    n = frames(0.8)
    tuck = lambda z, s, y0: path(n, (0, (0, 0, 0)), (0.07, (0, 0, 0)), (0.24, (-6 * s, y0, z)), (0.50, (4 * s, 14 if y0 > -30 else 4, z * 0.7)), (0.66, (6 * s, 6, 0)), (0.80, (0, 0, 0)))
    k.keep("hop", "à la main : détente, groupée, puis écrasée à l'arrivée", k.pose(n, drop=[(0, 26), (0.12, -14), (0.35, -22), (0.60, -8), (0.72, 34), (0.8, 27)], pitch=[(0, 4), (0.14, -24), (0.36, -10), (0.58, 12), (0.72, 5), (0.8, 2)], spine=[(0, 6), (0.14, -12), (0.4, 0), (0.6, 8), (0.72, 12), (0.8, 5)],
           head=[(0, -16), (0.14, 14), (0.5, -12), (0.72, -24), (0.8, -10)], jaw=[(0, 6), (0.3, 16), (0.62, 30), (0.8, 12)], throat=[(0, 12), (0.2, 0), (0.7, 16), (0.8, 8)], shell=[(0, -2), (0.16, -4), (0.5, 8), (0.72, -4), (0.8, 2)],
           feet={"foot_F_L": tuck(34, 1, 8), "foot_F_R": tuck(34, -1, 8), "foot_B_L": tuck(26, 1, -40), "foot_B_R": tuck(26, -1, -40)}, shake=([(0.66, 0), (0.72, 2.5), (0.8, 1)], 17)))

    # Arrivée : elle retombe, se déploie et rugit
    n = frames(2.0)
    bow = lambda s: path(n, (0, (0, 0, 0)), (0.5, (0, 0, 0)), (0.62, (10 * s, 10, 24)), (0.74, (18 * s, 16, 0)), (1.6, (18 * s, 16, 0)), (1.75, (8 * s, 8, 14)), (1.9, (0, 0, 0)))
    k.keep("intro", "à la main : elle se déploie, s'ancre et rugit", k.meet(k.pose(n, drop=[(0, 36), (0.14, 42), (0.5, -8), (0.74, 16), (0.86, 24), (1.5, 20), (1.9, 3)], pitch=[(0, 4), (0.5, -13), (0.78, 4), (1.5, 2), (1.9, 0)], spine=[(0, 10), (0.5, -19), (0.8, 7), (1.5, 4), (1.9, 0)],
           head=[(0, 18), (0.5, -26), (0.8, -14), (1.5, -18), (1.9, 0)], jaw=[(0, 2), (0.5, 12), (0.78, 52), (1.5, 46), (1.8, 6)], throat=[(0, 4), (0.5, 24), (0.85, 8), (1.5, 18), (1.9, 3)], shell=[(0, -3), (0.5, 9), (0.8, 3), (1.5, 9), (1.9, 1)],
           feet={"foot_F_L": bow(1), "foot_F_R": bow(-1)}, shake=([(0.74, 0), (0.86, 3.5), (1.4, 2.5), (1.65, 0)], 15)), tail=0.25))

    n = frames(1.4)
    k.keep("phase", "à la main : elle se ramasse, puis tout le dos explose vers le haut", k.meet(k.pose(n, drop=[(0, 0), (0.36, 40), (0.46, 42), (0.62, -14), (1.0, -10), (1.3, 2)], pitch=[(0, 0), (0.4, 7), (0.62, -17), (1.0, -14), (1.3, 0)], spine=[(0, 0), (0.4, 13), (0.64, -20), (1.0, -16), (1.3, 0)], head=[(0, 0), (0.4, 24), (0.64, -24), (1.0, -18), (1.3, 0)],
           jaw=[(0, 4), (0.4, 0), (0.64, 50), (1.05, 44), (1.3, 6)], throat=[(0, 3), (0.42, 26), (0.66, 6), (1.3, 3)], shell=[(0, 0), (0.42, -4), (0.60, 15), (1.0, 11), (1.3, 1)], stacks=([(0.42, -4), (0.62, 14), (1.2, 0)], [(0.45, -4), (0.68, 14), (1.2, 0)], [(0.48, -4), (0.74, 14), (1.2, 0)]), shake=([(0.1, 0), (0.4, 2), (0.66, 4), (1.1, 2), (1.3, 0)], 16)), head=0.05, tail=0.15))

    n = frames(0.4)
    k.keep("hit", "à la main : le choc passe dans la graisse et la carapace", k.meet(k.pose(n, drop=[(0, 0), (0.06, 9), (0.22, -1), (0.36, 0)], y=[(0, 0), (0.06, -9), (0.3, 0)], roll=[(0, 0), (0.06, 5), (0.2, -3), (0.36, 0)], spine=[(0, 0), (0.07, -9), (0.22, 3), (0.36, 0)], head=[(0, 0), (0.07, -15), (0.2, 7), (0.36, 0)], look=[(0, 0), (0.07, 16), (0.24, -4), (0.36, 0)],
           jaw=[(0, 4), (0.08, 30), (0.3, 5)], throat=[(0, 2), (0.08, 13), (0.22, 0), (0.36, 3)], shell=[(0, 0), (0.06, -3), (0.15, 6), (0.34, 1)], shake=([(0, 2), (0.35, 0)], 19)), head=0.02, tail=0.08))

    n = frames(2.4)
    a = 2 * np.pi * np.arange(n) / (n - 1)
    k.keep("stunned", "à la main : affalée, la langue au sol, elle tangue", k.pose(n, drop=40 + 2.5 * np.sin(2 * a), x=5 * np.sin(a), roll=5.5 * np.sin(a), pitch=4 + 1.5 * np.sin(2 * a), spine=11 + 2 * np.sin(2 * a + 0.5), head=17 + 4 * np.sin(2 * a - 0.5), look=17 * np.sin(a - 0.6), jaw=26 + 6 * np.sin(2 * a - 0.8), throat=6 + 7 * np.sin(2 * a), shell_roll=-4 * np.sin(a - 0.6), shell=-2,
           feet={"foot_F_L": np.tile([26.0, 10, 0], (n, 1)), "foot_F_R": np.tile([-26.0, 18, 0], (n, 1)), "foot_B_L": np.tile([14.0, -4, 0], (n, 1)), "foot_B_R": np.tile([-14.0, 2, 0], (n, 1))}), loop=True)

    # Mort : elle se cabre, les pattes cèdent une à une, et le ventre claque au sol à 1,17 s (éclat du jeu) ; le pantin prend la main à 0,85 s
    n = frames(2.4)
    HIT = 1.17
    slide = lambda at, x, y: path(n, (0, (0, 0, 0)), (at, (0, 0, 0)), (at + 0.16, (0.7 * x, 0.7 * y, 9)), (at + 0.34, (x, y, 0)))
    k.keep("death", "à la main : cabrée, pattes qui cèdent, le ventre claque au sol", k.meet(k.pose(n, drop=[(0, 0), (0.22, -13), (0.5, 10), (0.66, 4), (0.90, 22), (HIT, 67), (HIT + 0.11, 57), (HIT + 0.24, 67), (HIT + 0.6, 69)], y=[(0, 0), (0.22, -10), (0.6, 6), (HIT, 12)], pitch=[(0, 0), (0.24, -18), (0.5, 4), (0.85, 9), (HIT, 2), (1.6, 1)],
           roll=[(0, 0), (0.3, 7), (0.55, -10), (0.85, 13), (HIT, 4), (1.3, 8), (1.6, 6)], twist=[(0, 0), (0.5, -8), (HIT, 9)], spine=[(0, 0), (0.24, -22), (0.52, 8), (0.9, -7), (HIT, 9), (1.3, 1), (1.5, 8)], head=[(0, 0), (0.24, -28), (0.55, 20), (0.92, -24), (HIT + 0.04, 26), (HIT + 0.16, 8), (HIT + 0.34, 24), (2.2, 27)],
           look=[(0, 0), (0.3, 18), (0.6, -20), (HIT, 14), (2.0, 20)], jaw=[(0, 4), (0.24, 50), (0.55, 22), (0.92, 46), (HIT + 0.05, 8), (HIT + 0.25, 24), (2.2, 30)], throat=[(0, 3), (0.24, 22), (0.6, 4), (0.95, 20), (HIT, -2), (1.8, -5)], shell=[(0, 0), (0.3, 6), (HIT, -5), (HIT + 0.12, 9), (HIT + 0.3, -2)], stacks=([(HIT, 0), (HIT + 0.1, 7), (HIT + 0.3, -3)], [(HIT, 0), (HIT + 0.13, 8), (HIT + 0.33, -3)], [(HIT, 0), (HIT + 0.16, 7), (HIT + 0.36, -3)]),
           feet={"foot_F_R": slide(0.34, -34, 22), "foot_F_L": slide(0.60, 38, 16), "foot_B_L": slide(0.72, 26, -24), "foot_B_R": slide(0.86, -24, -22)}, shake=([(0.1, 0), (0.25, 2.5), (1.0, 2), (HIT, 4), (HIT + 0.4, 0)], 14)), head=0.05))

    # Mortier : elle piétine pour s'ancrer et pompe deux fois ; au départ, la carapace encaisse, les trois cheminées claquent l'une après l'autre
    n = frames(0.9)
    step = lambda at, x, y: path(n, (0, (0, 0, 0)), (at, (0, 0, 0)), (at + 0.08, (0.6 * x, 0.6 * y, 17)), (at + 0.17, (x, y, 0)))
    pump = [(0, 1), (0.14, -7), (0.30, 13), (0.44, 4), (0.62, 17), (0.74, 12), (0.9, 20)]
    wide = {"foot_F_L": (24, 8), "foot_F_R": (-24, 8), "foot_B_L": (16, -10), "foot_B_R": (-16, -10)}
    k.keep("windup_mortar", "à la main : elle s'ancre patte par patte et pompe", k.meet(k.pose(n, drop=pump, pitch=[(0, 0), (0.14, 5), (0.3, -5), (0.44, -1), (0.62, -7), (0.9, -7)], roll=[(0.05, 0), (0.16, 4), (0.3, -4), (0.48, 3), (0.64, 0)], spine=[(0, 0), (0.3, -4), (0.44, 1), (0.62, -5), (0.9, -6)], head=[(0, 0), (0.3, 8), (0.62, 12), (0.9, 14)], jaw=[(0, 4), (0.3, 1), (0.9, 0)],
           throat=[(0, 3), (0.3, 15), (0.44, 8), (0.62, 20), (0.9, 25)], shell=[(0, 1), (0.3, -2), (0.44, 3), (0.62, -2), (0.9, -4)], stacks=([(0.5, 0), (0.9, -7)], [(0.55, 0), (0.9, -7)], [(0.6, 0), (0.9, -7)]), feet={f: step(at, *wide[f]) for f, at in (("foot_F_L", 0.06), ("foot_F_R", 0.20), ("foot_B_L", 0.30), ("foot_B_R", 0.40))}, shake=([(0.5, 0), (0.9, 1.6)], 17)), head=0.05))
    n = frames(1.1)
    shot = lambda at, size: [(max(at - 0.02, 0), -7), (at + 0.035, size), (at + 0.16, -4), (at + 0.3, 0)]
    home = lambda f, at: path(n, (0, (*wide[f], 0)), (at, (*wide[f], 0)), (at + 0.1, (wide[f][0] * 0.4, wide[f][1] * 0.4, 14)), (at + 0.2, (0, 0, 0)))
    k.keep("attack_mortar", "à la main : trois départs, le dos encaisse", k.meet(k.pose(n, drop=[(0, 42), (0.05, 56), (0.13, 30), (0.19, 50), (0.28, 26), (0.34, 42), (0.55, 4), (0.75, -3), (1.0, 0)], pitch=[(0, -12), (0.06, 9), (0.14, -6), (0.2, 8), (0.28, -5), (0.35, 6), (0.55, -3), (0.9, 0)], roll=[(0, 0), (0.06, -5), (0.2, 6), (0.35, -4), (0.6, 0)], spine=[(0, -10), (0.06, 8), (0.15, -4), (0.21, 7), (0.29, -3), (0.36, 6), (0.6, 0)],
           head=[(0, 16), (0.07, -12), (0.16, 8), (0.22, -10), (0.3, 6), (0.37, -8), (0.6, 2), (0.9, 0)], jaw=[(0, 2), (0.07, 34), (0.3, 24), (0.6, 8), (0.9, 5)], throat=[(0, 25), (0.08, -4), (0.4, 6), (0.9, 3)], shell=[(0, -4), (0.04, 8), (0.12, -2), (0.19, 7), (0.26, -2), (0.34, 6), (0.5, 0)], stacks=(shot(0.0, 15), shot(0.14, 15), shot(0.28, 15)),
           feet={f: home(f, at) for f, at in (("foot_F_L", 0.50), ("foot_B_R", 0.58), ("foot_F_R", 0.66), ("foot_B_L", 0.74))}, shake=([(0, 4), (0.4, 2), (0.7, 0)], 18)), tail=0.15), impact=0.0)

    # Jet (3 s) : trois longues goulées, chacune plus haute, puis tout se fige et tremble ; le jet la plaque en avant et la fait reculer sur ses griffes
    n = frames(3.0)
    t = np.arange(n) / FPS
    heave = [(0, 0)] + [q for s, h in ((0.1, 0.45), (0.85, 0.72), (1.55, 1.0)) for q in ((s + 0.42, h), (s + 0.62, h * 0.72))] + [(2.4, 1.0), (3.0, 1.1)]
    h = ramp(n, *heave)
    k.keep("windup_jet", "à la main : trois goulées de plus en plus hautes, puis elle se fige", k.meet(k.pose(n, drop=2 - 5 * h + ramp(n, (2.2, 0), (2.9, 7)), y=-9 * h, pitch=-4 * h, roll=2.5 * np.sin(2 * np.pi * t / 1.5) * ramp(n, (0, 1), (2.2, 0)), spine=-5 * h, head=-5 * h + ramp(n, (2.3, 0), (2.9, 9)), jaw=6 + 22 * np.clip(np.gradient(h) * 60, 0, 1) + ramp(n, (2.3, 0), (2.9, 4)), throat=3 + 25 * h, shell=1 + 7 * h,
           feet={"foot_B_L": path(n, (0, (0, 0, 0)), (0.9, (0, 0, 0)), (1.02, (8, -6, 15)), (1.14, (12, -10, 0))), "foot_B_R": path(n, (0, (0, 0, 0)), (1.6, (0, 0, 0)), (1.72, (-8, -6, 15)), (1.84, (-12, -10, 0)))}, shake=([(1.6, 0), (2.4, 1.2), (3.0, 2.6)], 16)), head=0.06))
    n = frames(0.8)
    a = 2 * np.pi * np.arange(n) / (n - 1)
    surge = np.sin(2 * a)
    brace = {"foot_F_L": np.tile([22.0, 20, 0], (n, 1)), "foot_F_R": np.tile([-22.0, 20, 0], (n, 1)), "foot_B_L": np.tile([12.0, -10, 0], (n, 1)), "foot_B_R": np.tile([-12.0, -10, 0], (n, 1))}
    k.keep("attack_jet", "à la main : plaquée en avant, gueule grande ouverte, tout le corps pousse", k.pose(n, drop=27 + 2.5 * surge, y=13 - 4 * surge, pitch=6 + 1.4 * surge, spine=7 + 2 * np.sin(2 * a + 0.5), head=-17 + 2.2 * np.sin(4 * a), look=3.5 * np.sin(a), jaw=46 + 4 * np.sin(4 * a + 1), throat=10 + 7 * np.sin(2 * a + 2), roll=1.6 * np.sin(3 * a), shell=4 + 3 * np.sin(4 * a), shell_roll=1.8 * np.sin(5 * a),
           stacks=(3 * np.sin(4 * a), 3 * np.sin(4 * a + 2), 3 * np.sin(4 * a + 4)), feet=brace), loop=True, impact=0.0)

    # Ponte : le ventre remonte en vague, puis trois contractions ; un œuf par contraction
    n = frames(0.7)
    k.keep("windup_brood", "à la main : croupe levée, la vague remonte le ventre", k.meet(k.pose(n, drop=[(0, 1), (0.12, 11), (0.38, -8), (0.7, -11)], x=[(0, 0), (0.3, -5), (0.7, -9)], pitch=[(0, 0), (0.12, -4), (0.4, 10), (0.7, 13)], roll=[(0, 0), (0.7, 4)], twist=[(0, 0), (0.7, -5)], spine=[(0, 0), (0.12, -4), (0.45, 5), (0.7, 7)], head=[(0, 0), (0.4, -8), (0.7, -14)], look=[(0, 0), (0.4, 14), (0.7, 22)],
           jaw=[(0, 4), (0.7, 16)], throat=[(0, 3), (0.2, 20), (0.45, 8), (0.7, 2)], shell=[(0, 1), (0.3, 1), (0.55, 9), (0.7, 11)], feet={"foot_B_L": path(n, (0, (0, 0, 0)), (0.14, (0, 0, 0)), (0.24, (12, 0, 20)), (0.34, (20, -4, 0)))}, shake=([(0.35, 0), (0.7, 2)], 15)), head=0.05))
    n = frames(1.1)
    push = lambda *v: [(0, v[0])] + [q for i, s in enumerate((0.0, 0.22, 0.44)) for q in ((s + 0.07, v[1]), (s + 0.17, v[2]))] + [(0.78, v[3]), (1.0, 0)]
    k.keep("attack_brood", "à la main : trois contractions, la croupe claque", k.meet(k.pose(n, drop=push(-11, 32, -2, 6), pitch=push(13, -12, 7, 0), roll=[(0, 4), (0.07, -4), (0.29, 5), (0.51, -4), (0.8, 0)], twist=[(0, -5), (0.07, 5), (0.29, -6), (0.51, 5), (0.8, 0)], spine=push(7, -7, 4, 0), head=push(-14, -22, 2, -3), look=[(0, 22), (0.12, 10), (0.4, -10), (0.8, 0)], jaw=push(16, 42, 10, 6), throat=push(2, 18, -2, 4), shell=push(11, -5, 7, 1),
           stacks=(push(3, -3, 5, 0), push(3, -3, 5, 0), push(3, -3, 5, 0)), feet={"foot_B_L": path(n, (0, (20, -4, 0)), (0.72, (20, -4, 0)), (0.82, (8, 0, 15)), (0.92, (0, 0, 0)))}, shake=([(0, 2), (0.07, 3.5), (0.6, 2.5), (0.9, 0)], 17)), tail=0.15), impact=0.0)

    # Aspiration : elle vide ses poumons, puis ouvre la gueule au ras du sol et avale l'air par vagues
    n = frames(1.4)
    k.keep("windup_gulp", "à la main : poumons vidés, puis la gueule s'ouvre au ras du sol", k.meet(k.pose(n, drop=[(0, 1), (0.34, 27), (0.5, 29), (0.9, 6), (1.4, 12)], y=[(0, 0), (0.4, -12), (1.0, 4), (1.4, 8)], pitch=[(0, 0), (0.4, -5), (1.0, 4), (1.4, 5)], spine=[(0, 0), (0.4, 10), (0.95, -4), (1.4, 2)], head=[(0, 0), (0.4, 22), (0.95, -4), (1.4, -6)], jaw=[(0, 4), (0.4, 0), (0.55, 2), (1.0, 10), (1.4, 14)], throat=[(0, 3), (0.4, -7), (1.0, 13), (1.4, 20)], shell=[(0, 1), (0.4, -4), (1.0, 7), (1.4, 10)],
           feet={"foot_F_L": path(n, (0, (0, 0, 0)), (0.52, (0, 0, 0)), (0.64, (12, 12, 20)), (0.76, (20, 20, 0))), "foot_F_R": path(n, (0, (0, 0, 0)), (0.68, (0, 0, 0)), (0.80, (-12, 12, 20)), (0.92, (-20, 20, 0)))}, shake=([(0.9, 0), (1.4, 1.8)], 13)), head=0.05))
    n = frames(1.0)
    a = 2 * np.pi * np.arange(n) / (n - 1)
    hold = {"foot_F_L": np.tile([20.0, 20, 0], (n, 1)), "foot_F_R": np.tile([-20.0, 20, 0], (n, 1))}
    k.keep("attack_gulp", "à la main : gueule béante, le ventre pompe l'air par vagues", k.pose(n, drop=22 - 5 * np.sin(2 * a), y=9 - 6 * np.sin(2 * a), pitch=7 + 2 * np.sin(2 * a), spine=3 - 4 * np.sin(2 * a - 0.4), head=-26 - 4 * np.sin(2 * a - 0.8), look=5 * np.sin(a), jaw=54 + 5 * np.sin(2 * a - 0.8), throat=15 + 12 * np.sin(2 * a - 1.4), shell=7 + 5 * np.sin(2 * a - 2.0), roll=1.8 * np.sin(a) + 0.8 * np.sin(7 * a),
           stacks=tuple(3 * np.sin(2 * a - 2.4 - 0.5 * i) for i in range(3)), feet=hold), loop=True, impact=0.0)
    k.finish("de la Mère-Crachat, animés à la main", "tools/heros/gestes_geants.py", *sys.argv[2:4])


ARMS = {"up_L": 1, "up_R": -1, "low_L": 1, "low_R": -1}


def late(v, seconds):
    """La même courbe, en retard."""
    t = np.arange(len(v)) / FPS
    return np.interp(t - seconds, t, v)


class Star(Forge):
    """Corps flottant, quatre bras d'un os à lame, une fleur de dix pétales, un anneau à quatre lunes, un poids au bout de sa chaîne."""
    def __init__(self, folder):
        super().__init__(folder)
        m = self.m
        self.rest = {b: v[:1] for b, v in m.model_clip("idle")[1].items()}
        self.here = m.world(self.rest, self.rest)
        self.frame = self.here["root"][:1, 3:]

    def pose(self, n, rise=0, x=0, y=0, pitch=0, roll=0, twist=0, arms=None, blades=None, open=0, flower=0, ring=0, tip=(0, 0), chain=(0, 0), heavy=True, loop=False, shake=None):
        """arms : {bras: (levée, vers l'avant)} en degrés ; blades : {bras: torsion de la lame} ; open : pétales ouverts ; ring : tour de l'anneau ; tip : anneau penché (avant, côté) ;
        chain : angle du poids (avant, côté) ; heavy : le poids traîne derrière le corps par son inertie."""
        m, tracks = self.m, {b: np.repeat(v, n, 0) for b, v in self.rest.items()}
        t = np.arange(n) / FPS
        rise, x, y, pitch, roll, twist, open, flower, ring = (chan(n, v) for v in (rise, x, y, pitch, roll, twist, open, flower, ring))
        if shake is not None:
            size = chan(n, shake[0])
            roll, pitch = roll + size * np.sin(2 * np.pi * shake[1] * t), pitch + 0.7 * size * np.sin(2 * np.pi * shake[1] * 1.3 * t + 1)
        tracks["hover"][:, :3] += turn(np.repeat(inv(self.frame), n, 0), np.stack([x, y, rise], 1))
        for axis, deg in ((SIDE, pitch), (ROLL, roll), (SPIN, twist)):
            tracks = self.bend(tracks, "hover", axis, deg)
        for name, side in ARMS.items():
            up, ahead = (arms or {}).get(name, (0, 0))
            tracks = self.bend(self.bend(tracks, "arm_" + name, ROLL, -side * chan(n, up)), "arm_" + name, SPIN, side * chan(n, ahead))
            blade = m.world(tracks, tracks)["plate_" + name][:, :3] - m.world(tracks, tracks)["arm_" + name][:, :3]
            deg = np.radians(chan(n, (blades or {}).get(name, 0)))[:, None] / 2
            own = np.concatenate([unit(blade) * np.sin(deg), np.cos(deg)], 1)
            dst = m.world(tracks, tracks)
            tracks["plate_" + name] = np.concatenate([tracks["plate_" + name][:, :3], smooth_signs(mul(inv(dst["arm_" + name][:, 3:]), mul(own, dst["plate_" + name][:, 3:])))], 1)
        tracks = self.bend(tracks, "core", SPIN, flower)
        for i in range(1, 11):
            b = "petal_%d" % i
            d = self.here[b][0, :3] - self.here["core"][0, :3]
            out = np.array([-d[1], d[0], 0.0]) if np.hypot(d[0], d[1]) > 1.5 else np.array([1.0, 0, 0])
            tracks = self.bend(tracks, b, unit(out), late(open, 0.012 * i) if not loop else open)
        for axis, deg in ((SPIN, ring), (SIDE, tip[0]), (ROLL, tip[1])):
            tracks = self.bend(tracks, "ring", axis, chan(n, deg))
        ahead, side = (chan(n, v) for v in chain)
        if heavy:                                                                                     # il reste vertical, puis rattrape le corps avec son propre élan
            ahead = ahead - pitch + spring(y * 0.9 + pitch * 0.5, 42, 3.2, loop)
            side = side - roll - spring(x * 0.9, 42, 3.2, loop)
        for bone, share, wait in (("chain_1", 1.0, 0.0), ("chain_2", 0.35, 0.05)):
            lag = lambda v: np.roll(v[:-1], int(wait * FPS))[np.r_[0:n - 1, 0]] if loop else late(v, wait)
            tracks = self.bend(self.bend(tracks, bone, SIDE, -share * lag(ahead)), bone, ROLL, share * lag(side))
        return tracks

    def meet(self, tracks, head=0.0, tail=0.0):
        n, begin = len(tracks["hover"]), self.ready["idle"][1]
        for w, on in ((ramp(n, (0, 1), (head, 0)) if head else None, head), (ramp(n, ((n - 1) / FPS - tail, 0), ((n - 1) / FPS, 1)) if tail else None, tail)):
            if on:
                tracks = {b: between(v, np.repeat(begin[b][:1], n, 0), w) for b, v in tracks.items()}
        return tracks


def astrarique(k):
    # Chaque bras a son heure : l'ordre du cadran, haut gauche, bas droit, haut droit, bas gauche
    beat = {"up_L": 0.0, "low_R": 1.0, "up_R": 2.0, "low_L": 3.0}
    wave = lambda a, size, ahead, gap=1.35: {b: (size * np.sin(a - gap * i), ahead * np.sin(a - gap * i - 0.9)) for b, i in beat.items()}
    curl = lambda a, size, gap=1.35: {b: size * np.sin(a - gap * i - 1.5) for b, i in beat.items()}
    add = lambda base, **more: {b: tuple(np.asarray(u) + np.asarray(v) for u, v in zip(base.get(b, (0, 0)), more.get(b, (0, 0)))) for b in ARMS}

    n = frames(4.0)
    a = 2 * np.pi * np.arange(n) / (n - 1)
    tick = lambda turns, steps: 360 * turns * (np.floor(np.arange(n) / (n - 1) * steps) + np.clip((np.arange(n) / (n - 1) * steps % 1) / 0.28, 0, 1) ** 2 * (3 - 2 * np.clip((np.arange(n) / (n - 1) * steps % 1) / 0.28, 0, 1))) / steps
    k.keep("idle", "à la main : quatre bras qui se répondent, l'anneau avance d'un cran comme une horloge", k.pose(n, rise=7 * np.sin(a), x=3 * np.sin(a + 1), roll=2 * np.sin(a + 0.6), pitch=1.5 * np.sin(2 * a), twist=5 * np.sin(a), arms=wave(a, 11, 10), blades=curl(a, 16), open=5 + 5 * np.sin(a - 0.8), ring=tick(0.25, 4), tip=(3 * np.sin(a), 3 * np.cos(a)), chain=(3 * np.sin(a), 4 * np.sin(a - 0.8)), loop=True), loop=True)

    n = frames(1.4)
    a = 2 * np.pi * np.arange(n) / (n - 1)
    k.keep("move", "à la main : elle plane penchée, les bras rament l'un après l'autre", k.pose(n, rise=6 * np.sin(2 * a), pitch=13 + 2 * np.sin(2 * a + 1), roll=4 * np.sin(a), twist=5 * np.sin(a + 1), arms=add(wave(a, 17, 24), **{b: (-4, -16) for b in ARMS}), blades=curl(a, 26), open=-3 + 3 * np.sin(2 * a), ring=360 * 0.25 * np.arange(n) / (n - 1), tip=(-9 + 2 * np.sin(2 * a), 3 * np.sin(a)), chain=(-20 + 5 * np.sin(2 * a - 0.7), 6 * np.sin(a - 0.8)), loop=True), loop=True)

    hit = frames(0.4)
    k.keep("hit", "à la main : la fleur se referme d'un coup, chaque bras encaisse à son tour", k.meet(k.pose(hit, rise=[(0, 0), (0.07, -7), (0.3, 0)], y=[(0, 0), (0.06, -15), (0.3, 0)], pitch=[(0, 0), (0.06, -14), (0.2, 5), (0.36, 0)], roll=[(0, 0), (0.07, 8), (0.22, -4), (0.36, 0)], open=[(0, 5), (0.06, -13), (0.2, 12), (0.36, 5)],
           arms={b: ([(0, 0), (0.05 + 0.02 * i, 26), (0.2 + 0.02 * i, -8), (0.37, 0)], [(0, 0), (0.06 + 0.02 * i, 20), (0.37, 0)]) for b, i in beat.items()}, tip=([(0, 0), (0.07, 17), (0.22, -6), (0.38, 0)], [(0, 0), (0.07, -12), (0.24, 5), (0.38, 0)])), head=0.02, tail=0.08))

    # Arrivée : bouton fermé, bras plaqués ; elle éclôt, un bras après l'autre, puis tout claque en croix
    n = frames(2.2)
    k.keep("intro", "à la main : elle éclôt, un bras après l'autre", k.meet(k.pose(n, rise=[(0, -34), (0.5, -28), (1.3, 22), (1.5, 15), (2.0, 2)], twist=[(0, 130), (1.25, 0)], open=[(0, -17), (0.6, -14), (1.2, -18), (1.38, 42), (1.7, 32), (2.1, 6)], arms={b: ([(0, -52), (0.45 + 0.2 * i, -54), (0.62 + 0.2 * i, 34), (1.28, 12), (1.42, 44), (1.75, 34), (2.1, 0)], [(0, 34), (0.45 + 0.2 * i, 34), (0.66 + 0.2 * i, -22), (1.42, -8), (2.1, 0)]) for b, i in beat.items()},
           blades={b: [(0, 70), (0.45 + 0.2 * i, 70), (0.7 + 0.2 * i, 0)] for b, i in beat.items()}, ring=[(0, -200), (1.4, 0), (2.2, 0)], tip=([(0, 30), (1.3, -12), (1.5, 6), (2.0, 0)], [(0, -24), (1.3, 0)]), shake=([(1.34, 0), (1.42, 2.5), (1.9, 0)], 15)), tail=0.25))

    n = frames(1.5)
    k.keep("phase", "à la main : elle se contracte, puis la fleur explose", k.meet(k.pose(n, rise=[(0, 0), (0.45, -24), (0.56, -26), (0.72, 34), (1.1, 28), (1.45, 2)], twist=[(0, 0), (0.55, -60), (0.74, 30), (1.4, 0)], open=[(0, 5), (0.5, -19), (0.58, -19), (0.72, 58), (1.1, 48), (1.42, 6)], arms={b: ([(0, 0), (0.3 + 0.05 * i, -46), (0.58, -50), (0.72 + 0.03 * i, 62), (1.1 + 0.05 * i, 50), (1.45, 0)], [(0, 0), (0.4, 44), (0.58, 46), (0.74 + 0.03 * i, -26), (1.45, 0)]) for b, i in beat.items()},
           blades={b: [(0, 0), (0.5, 60), (0.58, 60), (0.76, -20), (1.4, 0)] for b in ARMS}, ring=[(0, 0), (0.56, 90), (1.45, 450)], tip=([(0, 0), (0.56, 16), (0.74, -20), (1.4, 0)], 0), shake=([(0.1, 0), (0.55, 2.5), (0.74, 4), (1.2, 0)], 17)), head=0.05, tail=0.15))

    n = frames(2.0)
    a = 2 * np.pi * np.arange(n) / (n - 1)
    limp = {"up_L": (-38, 14), "up_R": (-20, -10), "low_L": (-10, 20), "low_R": (-26, -6)}
    k.keep("stunned", "à la main : fleur béante, bras morts, l'anneau déraille", k.pose(n, rise=-24 + 3 * np.sin(2 * a), x=6 * np.sin(a), roll=11 * np.sin(a), pitch=9 + 3 * np.sin(2 * a), twist=7 * np.sin(a + 1), open=54 + 5 * np.sin(2 * a), arms=add(wave(a, 9, 7), **limp), blades={b: 24 + 10 * np.sin(a - i) for b, i in beat.items()}, ring=0, tip=(20 * np.sin(a), 20 * np.cos(a)), chain=(8 * np.sin(a), 15 * np.sin(a - 0.9)), loop=True), loop=True)
    n = frames(1.7)
    k.keep("recover", "à la main : elle se rassemble, bras après bras", k.meet(k.pose(n, rise=[(0, -12), (0.4, -18), (1.2, 4), (1.6, 0)], pitch=[(0, 6), (0.4, 11), (1.2, -3), (1.6, 0)], open=[(0, 20), (0.5, 34), (1.2, 2), (1.6, 5)], arms={b: ([(0, -18), (0.4, -30), (0.75 + 0.14 * i, -28), (0.95 + 0.14 * i, 12), (1.6, 0)], [(0, 8), (0.6, 14), (1.55, 0)]) for b, i in beat.items()}, blades={b: [(0, 14), (0.7 + 0.14 * i, 24), (1.0 + 0.14 * i, 0)] for b, i in beat.items()}, tip=([(0, 8), (0.5, 15), (1.3, 0)], [(0, 0), (0.5, -12), (1.3, 0)])), tail=0.2))

    # Mort : elle se brise à 1,3 s (éclats du jeu). Elle monte en se débattant, chaque bras casse, tout se fige, puis s'ouvre
    n = frames(2.6)
    k.keep("death", "à la main : bras qui cassent l'un après l'autre, elle monte, se fige, éclate", k.meet(k.pose(n, rise=[(0, 0), (0.12, -14), (1.12, 46), (1.26, 50), (1.36, 42), (1.9, -58), (2.0, -50), (2.14, -60)], roll=[(0, 0), (0.15, -13), (0.4, 15), (0.66, -12), (0.92, 9), (1.15, 0), (1.9, 26), (2.1, 32)], pitch=[(0, 0), (0.15, -14), (0.5, 10), (1.1, -8), (1.28, -10), (1.9, 16), (2.1, 20)], twist=[(0, 0), (1.2, 150), (1.9, 175)], open=[(0, 5), (0.15, -12), (0.5, 20), (1.05, -14), (1.24, -18), (1.33, 66), (2.0, 62)],
           arms={b: ([(0, 0), (0.15 + 0.2 * i, 30), (0.24 + 0.2 * i, -46), (0.34 + 0.2 * i, -34), (1.1, -30), (1.28, -36), (1.36, 48), (1.9, -30), (2.1, -36)], [(0, 0), (0.24 + 0.2 * i, 34), (1.2, 30), (1.36, -30), (1.9, 10)]) for b, i in beat.items()}, blades={b: [(0, 0), (0.24 + 0.2 * i, 70), (1.3, 76), (1.5, 20)] for b, i in beat.items()}, ring=[(0, 0), (1.25, 620), (1.7, 680)],
           tip=([(0, 0), (0.3, 24), (0.6, -22), (1.0, 14), (1.25, 0), (1.9, 46)], [(0, 0), (0.4, -26), (0.8, 20), (1.25, 0), (1.9, -24)]), shake=([(0, 2), (1.0, 3.5), (1.26, 5), (1.34, 1), (1.6, 0)], 18)), head=0.05))

    # Orbites (0,8 s) : les bras arment en cascade comme des aiguilles, puis moulinent tant que les lunes tournent
    n = frames(0.8)
    k.keep("windup_orbits", "à la main : les bras arment en cascade, l'anneau part à rebours", k.meet(k.pose(n, rise=[(0, 0), (0.16, -9), (0.6, 5), (0.8, 7)], twist=[(0, 0), (0.62, -24), (0.8, -28)], pitch=[(0, 0), (0.16, 5), (0.6, -4), (0.8, -5)], open=[(0, 5), (0.16, -7), (0.6, 18), (0.8, 22)], arms={b: ([(0, 0), (0.07 + 0.08 * i, -12), (0.30 + 0.08 * i, 24), (0.8, 27)], [(0, 0), (0.10 + 0.08 * i, 8), (0.34 + 0.08 * i, -18), (0.8, -22)]) for b, i in beat.items()},
           blades={b: [(0.1 + 0.08 * i, 0), (0.36 + 0.08 * i, -34), (0.8, -38)] for b, i in beat.items()}, ring=[(0, 0), (0.1, 0), (0.66, -80), (0.8, -84)], tip=([(0, 0), (0.6, -7), (0.8, -8)], 0), shake=([(0.45, 0), (0.8, 1.4)], 16)), head=0.05))
    n = frames(1.2)
    a = 2 * np.pi * np.arange(n) / (n - 1)
    k.keep("attack_orbits", "à la main : elle valse, les quatre bras fauchent l'un après l'autre", k.pose(n, rise=6 + 4 * np.sin(2 * a), roll=6 * np.sin(a), pitch=5 * np.cos(a), twist=11 * np.sin(a), open=20 + 7 * np.sin(2 * a), arms=add(wave(a, 27, 32, np.pi / 2), **{b: (14, 0) for b in ARMS}), blades=curl(a, 42, np.pi / 2), ring=360 * np.arange(n) / (n - 1), tip=(8 * np.sin(a + 0.5), 8 * np.cos(a + 0.5)), chain=(15 * np.cos(a - 0.5), 15 * np.sin(a - 0.5)), loop=True), loop=True, impact=0.0)

    # Balancier : la préparation du jeu part de l'attente ; ici le clip de secours et la frappe (0,25 s par passage) : tout le corps lance le poids
    n = frames(0.7)
    k.keep("windup_pendulum", "à la main : tout le corps recule pour lancer le poids", k.meet(k.pose(n, rise=[(0, 0), (0.7, 8)], roll=[(0, 0), (0.15, 6), (0.6, -20), (0.7, -22)], x=[(0, 0), (0.15, -5), (0.6, 16), (0.7, 18)], open=[(0, 5), (0.7, 12)], chain=(0, [(0, 0), (0.15, -16), (0.55, 58), (0.7, 62)]), arms={b: ([(0, 0), (0.2 + 0.05 * i, -12), (0.55 + 0.03 * i, 22 * ARMS[b] * -1 + 8), (0.7, 24 * ARMS[b] * -1 + 8)], 0) for b, i in beat.items()}, heavy=False), head=0.05))
    n = frames(1.0)
    a = 2 * np.pi * np.arange(n) / (n - 1)
    swing = np.cos(a)
    k.keep("attack_pendulum", "à la main : le poids fauche, le corps part à l'opposé", k.pose(n, rise=7 - 7 * np.cos(2 * a), x=15 * swing, roll=-17 * np.cos(a + 0.35), pitch=4 * np.sin(2 * a), open=10 + 6 * np.cos(2 * a), chain=(8 * np.sin(2 * a), 68 * swing), arms={b: (8 - ARMS[b] * 26 * np.cos(a - 0.35 * (i % 2) - 0.3), 15 * np.sin(a - 0.5 * i)) for b, i in beat.items()}, blades=curl(a, 24, 0.9), ring=90 * np.arange(n) / (n - 1), tip=(0, 12 * np.cos(a - 0.4)), heavy=False, loop=True), loop=True, impact=0.0)

    # Alignement (1,2 s) : tout se fige cran après cran sur un seul axe, puis la fleur s'ouvre d'un coup quand le rayon part
    n = frames(1.2)
    k.keep("windup_alignment", "à la main : quatre crans, un bras par cran, puis plus rien ne bouge", k.meet(k.pose(n, rise=[(0, 0), (0.15, -12), (0.8, 10), (1.2, 14)], twist=[(0, 0), (0.2, 14), (0.85, 0)], pitch=[(0, 0), (0.2, 6), (0.85, -3), (1.2, -4)], open=[(0, 5), (0.3, -6), (0.85, -15), (1.2, -20)], arms={b: ([(0, 0), (0.12 + 0.17 * i, 12), (0.22 + 0.17 * i, -17), (0.28 + 0.17 * i, -10), (1.2, -12)], [(0.12 + 0.17 * i, 0), (0.24 + 0.17 * i, 10), (1.2, 12)]) for b, i in beat.items()},
           blades={b: [(0.12 + 0.17 * i, 0), (0.24 + 0.17 * i, 26), (1.2, 28)] for b, i in beat.items()}, ring=[(0, 0)] + [q for i in range(4) for q in ((0.14 + 0.17 * i, 22.5 * i), (0.22 + 0.17 * i, 22.5 * (i + 1)))] + [(1.2, 90)], shake=([(0.75, 0), (1.2, 2.2)], 19)), head=0.05))
    n = frames(1.4)
    k.keep("attack_alignment", "à la main : la fleur s'ouvre, le recul la soulève", k.meet(k.pose(n, rise=[(0, 14), (0.05, -16), (0.16, 4), (0.6, 10), (1.0, -8), (1.35, 0)], y=[(0, 0), (0.06, -30), (0.6, -24), (1.1, 0)], pitch=[(0, -4), (0.06, -19), (0.2, -12), (0.6, -14), (0.95, 9), (1.3, 0)], open=[(0, -20), (0.05, 50), (0.14, 38), (0.6, 44), (0.95, 12), (1.3, 5)], arms={b: ([(0, -12), (0.08 + 0.02 * i, 50), (0.18 + 0.02 * i, 46), (0.62, 52), (0.78 + 0.09 * i, -24), (1.35, 0)], [(0, 12), (0.07 + 0.02 * i, -36), (0.62, -30), (0.85 + 0.08 * i, 14), (1.35, 0)]) for b, i in beat.items()},
           blades={b: [(0, 28), (0.08, 0), (1.3, 0)] for b in ARMS}, ring=[(0, 90), (0.6, 400), (1.3, 450)], tip=([(0, 0), (0.07, 22), (0.6, 16), (1.1, 0)], 0), shake=([(0, 4), (0.6, 3), (0.9, 0)], 20)), tail=0.2), impact=0.0)

    # Cadran (1 s) : deux aiguilles avancent par à-coups, puis les quatre lames s'abattent l'une après l'autre comme l'heure qui sonne
    n = frames(1.0)
    jolt = lambda top, *at: [(0, 0)] + [q for i, s in enumerate(at) for q in ((s, top * i / len(at)), (s + 0.07, top * (i + 1.12) / len(at)), (s + 0.12, top * (i + 1) / len(at)))] + [(1.0, top)]
    k.keep("windup_dial", "à la main : les aiguilles avancent par à-coups", k.meet(k.pose(n, rise=[(0, 0), (0.14, -8), (0.8, 8), (1.0, 11)], twist=jolt(-20, 0.16, 0.38, 0.60), open=[(0, 5), (0.8, 20), (1.0, 26)], arms={"up_L": (jolt(25, 0.16, 0.38, 0.60), jolt(-14, 0.16, 0.38, 0.60)), "low_R": (jolt(20, 0.22, 0.44, 0.66), jolt(-10, 0.22, 0.44, 0.66)), "up_R": (jolt(28, 0.28, 0.50, 0.72), 0), "low_L": (jolt(18, 0.34, 0.56, 0.78), 0)},
           blades={b: jolt(36, 0.16 + 0.06 * i, 0.38 + 0.06 * i, 0.60 + 0.06 * i) for b, i in beat.items()}, ring=jolt(-90, 0.16, 0.38, 0.60), shake=([(0.7, 0), (1.0, 1.8)], 17)), head=0.05))
    n = frames(1.3)
    k.keep("attack_dial", "à la main : les quatre lames s'abattent l'une après l'autre", k.meet(k.pose(n, rise=[(0, 11), (0.07, -20), (0.16, -8), (0.3, -20), (0.55, -10), (1.2, 0)], twist=[(0, -20), (0.4, 62), (0.6, 54), (1.25, 0)], pitch=[(0, 0), (0.07, 20), (0.3, 12), (0.6, 5), (1.2, 0)], roll=[(0, 0), (0.07, -9), (0.16, 9), (0.26, -8), (0.36, 6), (0.6, 0)], open=[(0, 26), (0.07, -12), (0.3, 20), (0.7, 10), (1.2, 5)],
           arms={b: ([(0, 27), (0.085 * i + 0.001, 27 + 5 * i), (0.10 + 0.085 * i, -50), (0.19 + 0.085 * i, -36), (0.68 + 0.06 * i, -30), (1.25, 0)], [(0, -12), (0.085 * i + 0.001, -12 - 4 * i), (0.11 + 0.085 * i, 50), (0.7 + 0.06 * i, 34), (1.25, 0)]) for b, i in beat.items()}, blades={b: [(0, 36), (0.08 + 0.085 * i, -32), (0.7, -24), (1.2, 0)] for b, i in beat.items()}, ring=[(0, -90), (0.42, 180), (1.2, 270)], shake=([(0, 3), (0.5, 1.5), (0.8, 0)], 18)), tail=0.2), impact=0.0)
    k.finish("de l'Astrarique, animés à la main", "tools/heros/gestes_geants.py", *sys.argv[2:4])


if __name__ == "__main__":
    who = os.path.basename(os.path.normpath(sys.argv[1]))
    {"mere_crachat": lambda: mere(Beast(sys.argv[1])), "astrarique": lambda: astrarique(Star(sys.argv[1]))}[who]()
