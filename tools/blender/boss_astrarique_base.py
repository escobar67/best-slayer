"""Base de l'Astrarique (premier modèle du 2026-11-18) : coupole de pétales de pierre, masque, plateforme, poids.

Gardée comme socle par `boss_astrarique.py`, qui y ajoute les ornements et les clips des nouvelles attaques.
"""
import math
import os
import sys

import bpy
from mathutils import Matrix, Vector

sys.path.insert(0, os.path.dirname(__file__))
import build_enemies as be  # noqa: E402
from build_enemies import between, box, cyl, mtx, plate_between, prism, rag, rivets, sphere, torus, tube  # noqa: E402,F401

OUT_DIR = os.path.join(be.ROOT, "assets", "models", "bosses")
PREVIEW_DIR = "/tmp/boss_preview"

# Matières en plus de celles des ennemis : [couleur sRGB, rouille, usure d'arête]
be.KINDS.update({
    "plate": ((0.25, 0.245, 0.26), 0.22, 0.9),
    "plate_dark": ((0.15, 0.145, 0.155), 0.20, 0.8),
    "helmet": ((0.74, 0.68, 0.52), 0.12, 0.5),
    "hazard_y": ((0.66, 0.52, 0.18), 0.30, 0.7),
    "brass": ((0.47, 0.36, 0.18), 0.28, 1.1),
    "stone": ((0.76, 0.72, 0.64), 0.0, 0.35),
    "stone_dark": ((0.40, 0.38, 0.40), 0.0, 0.5),
    "gold": ((0.80, 0.61, 0.24), 0.0, 1.0),
    "asteroid": ((0.15, 0.14, 0.17), 0.0, 0.7),
    "mask": ((0.74, 0.73, 0.72), 0.0, 0.2),
    "rubber": ((0.11, 0.11, 0.12), 0.10, 0.5),
    "soot": ((0.09, 0.08, 0.08), 0.0, 0.2),
    "cloth_violet": ((0.30, 0.16, 0.42), 0.0, 0.1),
    "glass": ((0.62, 0.74, 0.70), 0.0, 0.3),
})


class Boss(be.Builder):
    """Builder des boss : préfixe `bos`, texture 2048, budget 50 000 triangles, et une matrice courante `xf`
    appliquée à chaque pièce (groupes inclinés : épaulières, volets)."""
    prefix = "bos"
    tex = 2048
    max_tris = 50000
    # Éclat exporté du matériau « lueur » ; le niveau en jeu se règle dans bosses.json > model > glow, sans reconstruire.
    glow_strength = 1.0
    # Cartes rugosité/métal et normale cuites (pbr_bake.py, audit visuel 2026-12-03, lot 7)
    pbr = True

    def __init__(self, boss_id, glow_color):
        super().__init__(boss_id, glow_color)
        self.xf = None

    def add_bm(self, bm, kind, bone, bevel=0.0, recalc=True, smooth=False):
        if self.xf is not None:
            import bmesh
            bmesh.ops.transform(bm, matrix=self.xf, verts=bm.verts)
        return super().add_bm(bm, kind, bone, bevel, recalc, smooth)


def grille(B, center, w, h, kind, bone, bars=5, depth=0.05):
    """Grille en façade (-Y) : fond sombre encastré et barreaux verticaux."""
    x, y, z = center
    box(B, (w, depth * 0.5, h), (x, y + depth * 0.2, z), "soot", bone, bevel=0.0)
    box(B, (w + 0.05, depth, 0.04), (x, y, z + h / 2 + 0.02), kind, bone, bevel=0.01)
    box(B, (w + 0.05, depth, 0.04), (x, y, z - h / 2 - 0.02), kind, bone, bevel=0.01)
    for i in range(bars):
        bx = x + (i - (bars - 1) / 2) * (w / bars)
        box(B, (w / bars * 0.45, depth, h), (bx, y - depth * 0.2, z), kind, bone, bevel=0.008)


def bolt(B, loc, r, kind, bone, axis="x", depth=None):
    rot = {"x": (0, 90, 0), "y": (90, 0, 0), "z": (0, 0, 0)}[axis]
    return cyl(B, r, depth or r * 0.8, loc, kind, bone, rot=rot, sides=8, bevel=r * 0.15)


def _dome_point(az, t, k=1.0):
    """Point de la coupole : azimut `az` (0 = avant), hauteur t de 0 (base) à 1 (pointe). Profil en ogive."""
    r = 0.90 * (1.0 - t) ** 0.62 * k
    return Vector((r * math.sin(az), -0.74 * r * math.cos(az), 1.10 + 1.72 * t))


def petal(B, a0, a1, kind, bone, nu=5, nv=7, thick=0.055, t_top=0.97):
    """Pétale de la coupole : coque épaisse entre les azimuts a0 et a1 (degrés), bord supérieur ébréché."""
    import bmesh
    bm = bmesh.new()
    outer, inner = [], []
    for j in range(nv + 1):
        t = t_top * j / nv
        ro, ri = [], []
        for i in range(nu + 1):
            az = math.radians(a0 + (a1 - a0) * i / nu)
            tt = t - (0.05 if (j == nv and i % 2 == 1) else 0.0)          # dents du bord cassé
            p = _dome_point(az, tt)
            c = Vector((0, 0, p.z))
            n = (p - c).normalized() if (p - c).length > 1e-4 else Vector((0, -1, 0))
            ro.append(bm.verts.new(p))
            ri.append(bm.verts.new(p - n * thick))
        outer.append(ro)
        inner.append(ri)
    for j in range(nv):
        for i in range(nu):
            bm.faces.new((outer[j][i], outer[j][i + 1], outer[j + 1][i + 1], outer[j + 1][i]))
            bm.faces.new((inner[j][i], inner[j + 1][i], inner[j + 1][i + 1], inner[j][i + 1]))
    for j in range(nv):   # chants gauche et droit
        bm.faces.new((outer[j][0], outer[j + 1][0], inner[j + 1][0], inner[j][0]))
        bm.faces.new((outer[j][nu], inner[j][nu], inner[j + 1][nu], outer[j + 1][nu]))
    for i in range(nu):   # chants bas et haut
        bm.faces.new((outer[0][i], inner[0][i], inner[0][i + 1], outer[0][i + 1]))
        bm.faces.new((outer[nv][i], outer[nv][i + 1], inner[nv][i + 1], inner[nv][i]))
    B.add_bm(bm, kind, bone, 0.0, smooth=False)
    # nervures dorées : les deux bords et l'axe, puis une étoile à quatre branches
    mid = (a0 + a1) / 2
    for a, r in ((a0 + 1.5, 0.016), (a1 - 1.5, 0.016), (mid, 0.011)):
        tube(B, [_dome_point(math.radians(a), t_top * q / 5, 1.012) for q in range(6)], r, "gold", bone, sides=4)
    for tt in (0.30, 0.62):
        tube(B, [_dome_point(math.radians(a0 + (a1 - a0) * q / 4), tt, 1.012) for q in range(5)], 0.009, "gold", bone,
             sides=4)
    p = _dome_point(math.radians(mid), 0.46, 1.03)
    n = Vector((p.x, p.y, 0.45)).normalized()
    q = n.to_track_quat("Z", "Y").to_matrix().to_4x4()
    star = [(0, 0.11), (0.022, 0.022), (0.075, 0), (0.022, -0.022), (0, -0.11), (-0.022, -0.022), (-0.075, 0),
            (-0.022, 0.022)]
    prism(B, star, 0.016, "gold", bone, Matrix.Translation(p) @ q, bevel=0.0)


def rock(B, r, loc, bone, seed=0, kind="asteroid"):
    """Astre mort : icosphère cabossée, facettée."""
    import bmesh
    bm = bmesh.new()
    bmesh.ops.create_icosphere(bm, subdivisions=2, radius=r)
    for v in bm.verts:
        h = math.sin(v.co.x * 9.1 / r * 0.3 + seed) * math.cos(v.co.y * 7.3 / r * 0.3 + seed * 1.7) \
            + 0.6 * math.sin(v.co.z * 11.0 / r * 0.3 + seed * 2.3)
        v.co *= 1.0 + 0.16 * h
        v.co.z *= 1.25
    bmesh.ops.transform(bm, matrix=Matrix.Translation(Vector(loc)), verts=bm.verts)
    return B.add_bm(bm, kind, bone, 0.0, smooth=False)


def build_astrarique():
    B = Boss("astrarique", (0.66, 0.30, 1.0))
    # plateforme : dalle octogonale, frise d'arcades, dessous effilé, pendentifs
    cyl(B, 1.06, 0.13, (0, 0, 1.03), "stone", "platform", rot=(0, 0, 22.5), sides=8, scale=(1, 0.76, 1), bevel=0.02)
    cyl(B, 1.085, 0.035, (0, 0, 1.05), "gold", "platform", rot=(0, 0, 22.5), sides=8, scale=(1, 0.76, 1), bevel=0.008)
    cyl(B, 0.98, 0.10, (0, 0, 0.92), "stone_dark", "platform", rot=(0, 0, 22.5), sides=8, scale=(1, 0.76, 1),
        bevel=0.015)
    cyl(B, 0.90, 0.22, (0, 0, 0.78), "stone", "platform", rot=(180, 0, 22.5), sides=8, r2=0.42, scale=(1, 0.76, 1),
        bevel=0.015)
    cyl(B, 0.30, 0.10, (0, 0, 0.64), "gold", "platform", sides=8, r2=0.20, rot=(180, 0, 0))
    for k in range(16):
        a = math.radians(k * 22.5 + 11.25)
        p = Vector((0.97 * math.sin(a), -0.74 * 0.97 * math.cos(a), 0.92))
        box(B, (0.10, 0.03, 0.07), p, "soot", "platform", rot=(0, 0, math.degrees(a)), bevel=0.0)
        cyl(B, 0.035, 0.16, (p.x * 0.99, p.y * 0.99, 0.80), "stone", "platform", rot=(180, 0, 0), sides=5, r2=0.0)
    # coupole : deux pétales de face qui s'ouvrent comme des vantaux, deux pétales arrière qui basculent un peu
    petal(B, 90, 180, "stone", "shell_B")
    petal(B, 180, 270, "stone", "shell_B")
    petal(B, 0, 90, "stone", "shell_L")
    petal(B, 270, 360, "stone", "shell_R")
    # cœur : colonne de lumière violette, astrolabe de laiton (deux os qui tournent), arceaux
    cyl(B, 0.035, 1.25, (0, 0, 1.80), "glow", "core", sides=6)
    sphere(B, 0.12, (0, 0, 1.78), "glow", "core", u=8, v=6)
    cyl(B, 0.16, 0.10, (0, 0, 1.16), "brass", "platform", sides=8)
    torus(B, 0.41, 0.026, (0, 0, 1.78), "brass", "ring_a", rot=(90, 0, 0), U=22, V=5)
    torus(B, 0.41, 0.026, (0, 0, 1.78), "brass", "ring_a", rot=(90, 0, 90), U=22, V=5)
    torus(B, 0.33, 0.022, (0, 0, 1.78), "gold", "ring_b", rot=(62, 20, 0), U=20, V=5)
    torus(B, 0.25, 0.02, (0, 0, 1.78), "brass", "ring_b", rot=(20, 60, 0), U=18, V=5)
    for a in (0, 72, 144, 216, 288):
        ar = math.radians(a + 36)
        base = Vector((0.56 * math.sin(ar), -0.74 * 0.56 * math.cos(ar), 1.10))
        tube(B, [base, Vector((base.x * 0.86, base.y * 0.86, 1.62)), Vector((base.x * 0.42, base.y * 0.42, 2.26)),
                 Vector((0, 0, 2.52))], 0.022, "brass", "platform", sides=5)
    # masque dans sa niche en ogive, auréole dorée à rayons
    my, mz = -0.80, 1.34
    arch = [(-0.19, -0.20), (0.19, -0.20), (0.19, 0.06), (0.11, 0.21), (0.0, 0.30), (-0.11, 0.21), (-0.19, 0.06)]
    prism(B, arch, 0.07, "stone_dark", "mask", mtx((0, my + 0.07, mz), (90, 0, 0)), bevel=0.012)
    prism(B, [(x * 1.16, y * 1.13) for x, y in arch], 0.045, "gold", "mask", mtx((0, my + 0.10, mz + 0.005), (90, 0, 0)),
          bevel=0.01)
    cyl(B, 0.20, 0.02, (0, my + 0.03, mz + 0.03), "gold", "mask", rot=(90, 0, 0), sides=16)
    for k in range(11):
        a = math.radians(-100 + k * 20)
        d = Vector((math.sin(a), 0, math.cos(a)))
        between(B, Vector((0, my + 0.03, mz + 0.03)) + d * 0.19, Vector((0, my + 0.03, mz + 0.03)) + d * (0.31 if k % 2 == 0 else 0.25),
                0.018, "gold", "mask", sides=4, r2=0.0)
    sphere(B, 0.125, (0, my - 0.005, mz + 0.01), "mask", "mask", scale=(0.86, 0.55, 1.18), u=12, v=9)
    prism(B, [(-0.022, -0.045), (0.022, -0.045), (0.0, 0.05)], 0.05, "mask", "mask",
          mtx((0, my - 0.075, mz + 0.005), (78, 0, 0)), bevel=0.006)
    for s in (1, -1):
        box(B, (0.05, 0.012, 0.012), (0.045 * s, my - 0.066, mz + 0.045), "stone_dark", "mask", rot=(0, -8 * s, 0),
            bevel=0.0)
        box(B, (0.062, 0.015, 0.014), (0.046 * s, my - 0.064, mz + 0.072), "mask", "mask", rot=(0, 10 * s, 0),
            bevel=0.004)
    box(B, (0.05, 0.012, 0.012), (0, my - 0.062, mz - 0.062), "stone_dark", "mask", bevel=0.0)
    # bannières rouges, astres morts au bout de leurs chaînes
    for s, bone in ((1, "banner_L"), (-1, "banner_R")):
        rag(B, 0.20, 0.62, (0.50 * s, -0.79, 1.04), "cloth_red", bone, rot=(4, 0, 0), teeth=3, seed=5 + s, curl=0.04)
        box(B, (0.24, 0.04, 0.05), (0.50 * s, -0.79, 1.05), "gold", bone, bevel=0.01)
    for bone, x, y, z, r, seed in (("weight_C", 0.0, -0.05, 0.30, 0.25, 1), ("weight_L", 0.56, 0.0, 0.46, 0.17, 2),
                                   ("weight_R", -0.56, 0.0, 0.46, 0.17, 3)):
        rock(B, r, (x, y, z), bone, seed)
        top = z + r * 1.25
        tube(B, [(x, y, 0.70 if x == 0 else 0.86), (x, y, top + 0.04)], 0.016, "gold", bone, sides=4)
        torus(B, 0.045, 0.014, (x, y, top + 0.03), "gold", bone, rot=(90, 0, 0), U=8, V=4)
        cyl(B, r * 0.42, 0.05, (x, y, top - 0.02), "gold", bone, sides=8, r2=r * 0.2)
        for k in range(3):   # fissures dorées
            a = math.radians(k * 120 + seed * 40)
            p0 = Vector((x + r * 0.95 * math.sin(a), y - r * 0.95 * math.cos(a), z + r * 0.5))
            p1 = Vector((x + r * 1.02 * math.sin(a + 0.5), y - r * 1.02 * math.cos(a + 0.5), z - r * 0.2))
            between(B, p0, p1, 0.008, "gold", bone, sides=4)

    rig = be.make_rig([
        ("root", (0, 0, 0), None), ("platform", (0, 0, 1.0), "root"), ("mask", (0, -0.75, 1.30), "platform"),
        ("shell_B", (0, 0.66, 1.10), "platform"), ("shell_L", (0.62, -0.46, 1.10), "platform"),
        ("shell_R", (-0.62, -0.46, 1.10), "platform"), ("core", (0, 0, 1.78), "platform"),
        ("ring_a", (0, 0, 1.78), "platform"), ("ring_b", (0, 0, 1.78), "platform"),
        ("banner_L", (0.50, -0.79, 1.04), "platform"), ("banner_R", (-0.50, -0.79, 1.04), "platform"),
        ("weight_C", (0, -0.05, 0.72), "platform"), ("weight_L", (0.56, 0, 0.88), "platform"),
        ("weight_R", (-0.56, 0, 0.88), "platform"),
    ])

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
    idle = [(q / 4, pose(hover(0.05 * math.sin(q * math.pi / 2)), spin(90 * q), sway(math.sin(q * math.pi / 2))))
            for q in range(5)]
    move = [(q / 4, pose(hover(0.04 * math.sin(q * math.pi / 2), rx=7), spin(90 * q), sway(-1.5)))
            for q in range(5)]
    half = pose(shells(0.48), hover(0.10, rx=-4), spin(140), sway(-1), weight_C__loc=(0, 0, 0.06))
    opened = pose(shells(1.0), hover(0.0, rx=3), spin(240), sway(1.5))
    opened2 = pose(shells(0.94), hover(0.04, rx=2), spin(300), sway(-1))
    lift = pose(shells(0.40), hover(0.22, rx=-5), spin(120), weight_C__loc=(0, 0, 0.22), weight_L__loc=(0, 0, 0.16),
                weight_R__loc=(0, 0, 0.16), **{"weight_L": (0, 0, 14), "weight_R": (0, 0, -14)})
    drop = pose(shells(1.0), hover(-0.20, rx=5), spin(200), weight_C__loc=(0, 0, -0.06),
                **{"weight_C": (0, 0, 0), "weight_L": (0, 0, -22), "weight_R": (0, 0, 22)})
    vuln = [(q / 4, pose(shells(0.96 + 0.04 * math.cos(q * math.pi)), hover(-0.05 + 0.03 * math.sin(q * math.pi / 2), rx=3),
                         spin(90 * q), sway(1.4 * math.sin(q * math.pi / 2)))) for q in range(5)]
    dizzy = [(q / 4, pose(shells(1.0), hover(-0.16, rx=6, rz=7 * math.sin(q * math.pi / 2)), spin(45 * q),
                          sway(2.0 * math.cos(q * math.pi / 2)))) for q in range(5)]
    jolt = pose(shells(0.12), hover(-0.04, rx=-6), sway(2))
    high = pose(hover(1.6), spin(0), sway(0))
    whirl = [(0.0, pose(jolt)), (0.3, pose(shells(0.7), hover(0.25), spin(180), sway(2), root=(0, 120, 0))),
             (0.6, pose(shells(1.0), hover(0.30), spin(360), sway(-2), root=(0, 240, 0))),
             (1.0, pose(shells(0.0), hover(0.0), spin(540), sway(0), root=(0, 360, 0)))]
    dead = pose(shells(1.25), hover(-0.52, rx=10, rz=13), spin(260), mask=(24, 0, 0),
                **{"weight_C": (0, 0, 30), "weight_L": (0, 0, -40), "weight_R": (0, 0, 58), "weight_C@loc": (0, 0, 0.30),
                   "weight_L@loc": (0, 0, 0.10), "weight_R@loc": (0, 0, 0.10), "core@scale": 0.05})
    clips = {
        "idle": (4.0, idle),
        "move": (3.0, move),
        "intro": (2.0, [(0.0, high), (0.55, pose(hover(-0.06), shells(0.2), spin(200), sway(-2))),
                        (0.75, pose(hover(0.06), shells(0.75), spin(280), sway(1))), (1.0, pose(hover(0.0), spin(360)))]),
        "windup_eclipse": (1.0, [(0.0, pose(hover(0.0), spin(0))), (1.0, half)]),
        "attack_eclipse": (0.9, [(0.0, half), (0.16, opened), (0.6, opened2), (1.0, opened)]),
        "windup_retombee": (1.0, [(0.0, pose(hover(0.0), spin(0))), (1.0, lift)]),
        "attack_retombee": (0.9, [(0.0, lift), (0.13, drop), (0.45, drop), (1.0, opened)]),
        "recover": (3.0, vuln),
        "stunned": (1.6, dizzy),
        "phase": (1.5, whirl),
        "hit": (0.3, [(0.0, pose(hover(0.0))), (0.3, jolt), (1.0, pose(hover(0.0)))]),
        "death": (2.2, [(0.0, pose(hover(0.0))), (0.15, jolt), (0.5, pose(shells(1.1), hover(0.12, rz=-8), spin(200))),
                        (1.0, dead)]),
    }
    return B, rig, clips
