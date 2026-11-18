"""L'Astrarique (refonte 2026-11-18) : coupole de pierre fissurée d'or sur une plateforme flottante.

Part du premier modèle (`boss_astrarique_base.py` : pétales, masque, plateforme, bannières, poids d'astéroïdes) et y
ajoute ce qui la rend lisible de loin dans la Cour des astres morts : nervures et étoiles d'or sur les pétales, gloire
de rayons derrière le masque, stalactites sous la plateforme, flèches aux angles, petites lunes en orbite.
Fermée elle est blindée ; ouverte, le cœur violet est à nu (clip `recover`).
"""
import math

import boss_astrarique_base as base
from boss_forge import loft, rock, spike, sphere, teeth_row


def _arc(az0, az1, t, k=1.035, n=6):
    return [tuple(base._dome_point(math.radians(az0 + (az1 - az0) * i / n), t, k)) for i in range(n + 1)]


def build():
    B, rig, _old = base.build_astrarique()
    # nervures et étoiles d'or sur les pétales
    for bone, a0, a1 in (("shell_L", 0, 90), ("shell_R", 270, 360), ("shell_B", 90, 180), ("shell_B", 180, 270)):
        for az in (a0 + 14, (a0 + a1) / 2, a1 - 14):
            pts = [tuple(base._dome_point(math.radians(az), t, 1.035)) for t in (0.04, 0.25, 0.5, 0.72, 0.9)]
            loft(B, pts, [(0.03, 0.012), (0.028, 0.012), (0.024, 0.011), (0.018, 0.01), (0.01, 0.008)], "gold", bone,
                 sides=4, res=2)
        for t in (0.20, 0.52):
            loft(B, _arc(a0 + 6, a1 - 6, t), [(0.022, 0.011)] * 7, "gold", bone, sides=4, res=2, up=(0, 0, 1))
        for az, t in ((a0 + 30, 0.36), (a1 - 30, 0.36), ((a0 + a1) / 2, 0.64)):
            p = base._dome_point(math.radians(az), t, 1.05)
            sphere(B, 0.035, tuple(p), "gold", bone, u=6, v=4)
    # gloire de rayons derrière le masque
    mx, my, mz = 0.0, -0.735, 1.34
    for i in range(11):
        a = math.radians(-24 + i * 22.8)
        length = 0.56 if i % 2 == 0 else 0.40
        spike(B, (mx + math.cos(a) * 0.22, my, mz + math.sin(a) * 0.22),
              (mx + math.cos(a) * length, my + 0.02, mz + math.sin(a) * length), 0.034, "gold", "mask", sides=4)
    # stalactites sous la plateforme, flèches aux angles
    rim = [(math.sin(math.radians(a)) * 0.90, -math.cos(math.radians(a)) * 0.68, 0.97) for a in range(0, 360, 20)]
    teeth_row(B, rim, (0, 0, -1), 0.22, "stone_dark", "platform", jitter=0.5, seed=11)
    for sx in (-1, 1):
        for sy in (-1, 1):
            x, y = 0.98 * sx, 0.50 * sy
            loft(B, [(x, y, 0.98), (x, y, 1.20), (x, y, 1.34)], [0.085, 0.07, 0.085], "stone", "platform", sides=6)
            spike(B, (x, y, 1.34), (x * 1.03, y * 1.03, 1.86), 0.07, "stone", "platform", sides=6)
            sphere(B, 0.045, (x * 1.03, y * 1.03, 1.88), "gold", "platform", u=6, v=4)
    # petites lunes en orbite (os ring_b : elles tournent autour de la coupole)
    for i, (r, a, z, size) in enumerate(((1.50, 20, 1.95, 0.15), (1.62, 140, 1.55, 0.12), (1.42, 255, 2.30, 0.17),
                                         (1.70, 320, 1.30, 0.10), (1.55, 85, 2.55, 0.11))):
        x, y = math.cos(math.radians(a)) * r, math.sin(math.radians(a)) * r
        rock(B, size, (x, y, z), "ring_b", seed=20 + i, detail=1, rough=0.3)
        sphere(B, size * 0.34, (x * 0.96, y * 0.96, z + size * 0.5), "glow", "ring_b", u=6, v=4)
    return B, rig, clips()


def clips():
    def pose(*parts, **extra):
        out = {}
        for p in parts:
            out.update(p)
        out.update({k.replace("__", "@"): v for k, v in extra.items()})
        return out

    def shells(o):
        """Coupole ouverte de 0 à 1 : les deux pétales de face s'écartent en diagonale, l'arrière bascule un peu."""
        return {"shell_B": (-14 * o, 0, 0), "shell_L": (30 * o, 0, -40 * o), "shell_R": (30 * o, 0, 40 * o),
                "core@scale": 1.0 + 0.5 * o}

    def spin(a):
        return {"ring_a": (0, a, 0), "ring_b": (0, -a * 2, 0)}

    def sway(k):
        return {"weight_C": (4 * k, 0, 3 * k), "weight_L": (-5 * k, 0, 6 * k), "weight_R": (5 * k, 0, -6 * k),
                "banner_L": (6 * k, 0, 0), "banner_R": (-6 * k, 0, 0)}

    def hover(z, rx=0.0, rz=0.0):
        return {"root@loc": (0, 0, z), "platform": (rx, 0, rz)}

    def loop(fn, n=4):
        return [(q / n, fn(q / n, q)) for q in range(n + 1)]

    s = lambda t: math.sin(t * 2 * math.pi)   # noqa: E731
    rest = pose(hover(0.0), spin(0))
    opened = pose(shells(1.0), hover(0.0, rx=3), spin(240), sway(1.5))
    jolt = pose(shells(0.12), hover(-0.04, rx=-6), sway(2))
    high = pose(hover(1.6), spin(0), sway(0))
    dead = pose(shells(1.25), hover(-0.52, rx=10, rz=13), spin(260), mask=(24, 0, 0),
                **{"weight_C": (0, 0, 30), "weight_L": (0, 0, -40), "weight_R": (0, 0, 58), "weight_C@loc": (0, 0, 0.30),
                   "weight_L@loc": (0, 0, 0.10), "weight_R@loc": (0, 0, 0.10), "core@scale": 0.05})
    # Orbites : les anneaux s'emballent, la coupole s'entrouvre
    spin_up = pose(shells(0.30), hover(0.14, rx=-3), spin(300), sway(-1), **{"core@scale": 1.6})
    # Pendule : elle penche, le poids central part sur le côté
    cocked = pose(shells(0.10), hover(0.16, rz=-12), spin(90), weight_C=(0, 0, 62), weight_C__loc=(0, 0, 0.10),
                  weight_L=(0, 0, 10), weight_R=(0, 0, 10))
    # Alignement : elle monte, les trois poids se rangent sur une ligne, le masque lève les yeux
    aligned = pose(shells(0.18), hover(0.34, rx=-8), spin(180), mask=(-14, 0, 0), weight_L=(0, 0, 48),
                   weight_R=(0, 0, -48), weight_C__loc=(0, 0, 0.14), weight_L__loc=(0, 0, 0.12),
                   weight_R__loc=(0, 0, 0.12), **{"core@scale": 1.9})
    beam = pose(shells(0.5), hover(-0.10, rx=12), spin(260), mask=(8, 0, 0), weight_L=(0, 0, 20), weight_R=(0, 0, -20),
                **{"core@scale": 2.4})
    # Cadran : elle tourne comme une aiguille, un quart de tour par détonation
    dial0 = pose(shells(0.2), hover(0.10), spin(90), sway(2), root=(0, 45, 0))
    return {
        "idle": (4.0, loop(lambda t, q: pose(hover(0.05 * s(t)), spin(90 * q), sway(s(t))))),
        "move": (3.0, loop(lambda t, q: pose(hover(0.04 * s(t), rx=7), spin(90 * q), sway(-1.5)))),
        "intro": (2.0, [(0.0, high), (0.55, pose(hover(-0.06), shells(0.2), spin(200), sway(-2))),
                        (0.75, pose(hover(0.06), shells(0.75), spin(280), sway(1))), (1.0, pose(hover(0.0), spin(360)))]),
        "recover": (3.0, loop(lambda t, q: pose(shells(0.96 + 0.04 * math.cos(q * math.pi)),
                                                hover(-0.05 + 0.03 * s(t), rx=3), spin(90 * q), sway(1.4 * s(t))))),
        "stunned": (1.6, loop(lambda t, q: pose(shells(1.0), hover(-0.16, rx=6, rz=7 * s(t)), spin(45 * q),
                                                sway(2.0 * math.cos(t * 2 * math.pi))))),
        "phase": (1.5, [(0.0, jolt), (0.3, pose(shells(0.7), hover(0.25), spin(180), sway(2), root=(0, 120, 0))),
                        (0.6, pose(shells(1.0), hover(0.30), spin(360), sway(-2), root=(0, 240, 0))),
                        (1.0, pose(shells(0.0), hover(0.0), spin(540), sway(0), root=(0, 360, 0)))]),
        "hit": (0.3, [(0.0, rest), (0.3, jolt), (1.0, rest)]),
        "death": (2.2, [(0.0, rest), (0.15, jolt), (0.5, pose(shells(1.1), hover(0.12, rz=-8), spin(200))), (1.0, dead)]),
        "windup_orbits": (1.0, [(0.0, rest), (0.6, pose(shells(0.2), hover(0.08), spin(120), sway(-1))), (1.0, spin_up)]),
        "attack_orbits": (1.6, loop(lambda t, q: pose(shells(0.30 + 0.06 * s(t)), hover(0.14 + 0.04 * s(t), rx=-3),
                                                      spin(300 + 180 * q), sway(2 * s(t)), **{"core@scale": 1.6}))),
        "windup_pendulum": (1.0, [(0.0, rest), (0.6, cocked), (1.0, pose(cocked, weight_C=(0, 0, 70)))]),
        "attack_pendulum": (1.2, [(0.0, cocked),
                                  (0.25, pose(shells(0.10), hover(0.10, rz=10), spin(180), weight_C=(0, 0, -62),
                                              weight_L=(0, 0, -12), weight_R=(0, 0, -12))),
                                  (0.5, pose(shells(0.10), hover(0.16, rz=12), spin(270), weight_C=(0, 0, -66),
                                             weight_C__loc=(0, 0, 0.10), weight_L=(0, 0, -10), weight_R=(0, 0, -10))),
                                  (0.75, pose(shells(0.10), hover(0.10, rz=-10), spin(360), weight_C=(0, 0, 60),
                                              weight_L=(0, 0, 12), weight_R=(0, 0, 12))), (1.0, cocked)]),
        "windup_alignment": (1.0, [(0.0, rest), (0.6, aligned), (1.0, pose(aligned, **{"core@scale": 2.2}))]),
        "attack_alignment": (1.0, [(0.0, aligned), (0.12, beam), (0.5, pose(beam, hover(-0.08, rx=11))),
                                   (0.8, pose(shells(0.9), hover(-0.02, rx=5), spin(300), sway(1))), (1.0, opened)]),
        "windup_dial": (1.0, [(0.0, rest), (0.5, pose(shells(0.15), hover(0.08), spin(60), root=(0, 20, 0))),
                              (1.0, dial0)]),
        "attack_dial": (1.7, [(0.0, dial0), (0.10, pose(shells(0.35), hover(-0.12, rx=4), spin(180), sway(-3),
                                                       root=(0, 90, 0), **{"core@scale": 2.0})),
                              (0.45, pose(shells(0.25), hover(0.10), spin(240), sway(2), root=(0, 110, 0))),
                              (0.60, pose(shells(0.5), hover(-0.12, rx=4), spin(330), sway(-3), root=(0, 180, 0),
                                          **{"core@scale": 2.0})),
                              (0.85, pose(shells(0.9), hover(0.0, rx=3), spin(400), sway(1), root=(0, 180, 0))),
                              (1.0, pose(opened, root=(0, 180, 0)))]),
    }
