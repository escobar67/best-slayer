"""Arpenteur, Bourdon et Glaneur : trois ennemis fabriqués par script (Blender, sans service payant), os et clips compris.

Partis pris, un volume par ennemi, lisible en noir à 15 m :
- Arpenteur : un compas à pointes sèches de trois mètres. Pas de torse ni de bras : deux aiguilles, une charnière, un arc
  gradué, une loupe pour tête et un fil à plomb. Il marche en pivotant d'une pointe sur l'autre.
- Bourdon : une cloche de fonderie sur deux jambes courtes. Son joug lui fait des épaules, une roue de clocher pend d'un
  côté, de l'autre un seul bras tient le battant. Cinq fêlures (os Crack1 à Crack5) s'allument une à une ; pour sa note
  il bascule et montre sa gueule.
- Glaneur : une silhouette pliée sous une hotte de fer plus grosse que lui. Cinq débris (os Scrap1 à Scrap5) dépassent du
  bord à mesure qu'il ramasse.
Matières : scans CC0 de la Fonderie (assets/textures/pbr) et atelier peint des ennemis, comme event_props.py.

Usage :  python3 unreal/tools/blender/enemy_bestiary.py [arpenteur|bourdon|glaneur ...] [--preview vue@clip:t ...]
Sortie : unreal/tools/props/enm_<id>.glb (mètres, pieds au sol, avant vers +Z glTF = Blender -Y).
"""
import math
import os
import random
import sys

import bpy
from mathutils import Vector

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path[:0] = [HERE, os.path.dirname(HERE)]
import event_props as ep  # noqa: E402  (branche les matières scannées)
from event_props import be, forge  # noqa: E402
from boss_forge import band, bolt, chain, gear, loft, rbox, rivet_ring, sph_plate, shell, spike  # noqa: E402
from build_enemies import between, box, cyl, mirror, prism, rivets, sphere, torus  # noqa: E402

OUT = ep.OUT
be.KINDS.update({
    "needle": ((0.56, 0.56, 0.58), 0.08, 1.2),
    "steel": ((0.40, 0.395, 0.40), 0.14, 1.3),
    "blackened": ((0.235, 0.225, 0.225), 0.16, 1.3),
    "weld": ((0.30, 0.25, 0.22), 0.10, 0.9),
    "strap": ((0.30, 0.185, 0.115), 0.0, 0.8),
    "wrap": ((0.46, 0.41, 0.34), 0.0, 0.4),
    "mask": ((0.52, 0.50, 0.46), 0.12, 1.2),
    "bell": ((0.215, 0.165, 0.135), 0.16, 1.2),
    "bell_edge": ((0.31, 0.235, 0.17), 0.06, 1.2),
    "bell_in": ((0.10, 0.07, 0.06), 0.0, 0.2),
    "beam": ((0.27, 0.19, 0.135), 0.0, 0.9),
    "rag_dark": ((0.235, 0.215, 0.20), 0.0, 0.3),
    "brass": ((0.37, 0.315, 0.225), 0.14, 1.3),
    "coat": ((0.43, 0.385, 0.32), 0.0, 0.5),
    "char": ((0.075, 0.055, 0.05), 0.0, 0.4),
    "hot_low": ((0.30, 0.045, 0.03), 0.0, 0.3),
    "hot": ((0.68, 0.13, 0.055), 0.0, 0.2),
    "rag_red": ((0.36, 0.085, 0.06), 0.0, 0.3),
})
ep.pbr_bake.SURF.update({
    "needle": (0.40, 0.9, "metal"), "steel": (0.50, 0.8, "metal"), "weld": (0.62, 0.6, "metal"), "mask": (0.52, 0.7, "metal"),
    "strap": (0.78, 0.0, "leather"), "wrap": (0.94, 0.0, "cloth"), "blackened": (0.58, 0.75, "metal"), "bell": (0.55, 0.85, "metal"), "bell_edge": (0.42, 0.9, "metal"),
    "brass": (0.50, 0.9, "metal"), "coat": (0.93, 0.0, "cloth"), "char": (0.90, 0.1, "metal"), "hot_low": (0.70, 0.2, "metal"), "hot": (0.62, 0.2, "metal"),
    "bell_in": (0.92, 0.2, "metal"), "beam": (0.86, 0.0, "leather"), "rag_dark": (0.93, 0.0, "cloth"), "rag_red": (0.92, 0.0, "cloth"),
})


class Foe(forge.Boss):
    keep = 1.0   # part de triangles gardée par pièce : assez pour la courbe, rien de trop à l'image

    prefix = "enm"
    tex = 2048
    max_tris = 20000
    glow_strength = 3.0
    samples = 4   # arêtes et creux font déjà 8 à 12 tirages par échantillon

    def add_bm(self, bm, kind, bone, bevel=0.0, recalc=True, smooth=False):
        tris = sum(len(f.verts) - 2 for f in bm.faces)
        if self.keep < 1.0 and tris >= 40 and kind != "glow":
            before = bpy.data.meshes.new("avant")
            bm.to_mesh(before)
            ob = bpy.data.objects.new("avant", before)
            bpy.context.scene.collection.objects.link(ob)
            mod = ob.modifiers.new("moins", "DECIMATE")
            mod.ratio = self.keep
            after = bpy.data.meshes.new_from_object(ob.evaluated_get(bpy.context.evaluated_depsgraph_get()))
            bm.clear()
            bm.from_mesh(after)
            bpy.data.objects.remove(ob)
            bpy.data.meshes.remove(before)
            bpy.data.meshes.remove(after)
        return super().add_bm(bm, kind, bone, bevel, recalc, smooth)


def turned(rows, sides, kind, bone, B, thick=0.0, at=(0, 0, 0)):
    """Pièce tournée autour de Z : rows = [(z, rayon)] ; thick > 0 : tôle ouverte."""
    n = len(rows) - 1

    def fn(u, v):
        k = v * n
        i = min(int(k), n - 1)
        z = rows[i][0] + (rows[i + 1][0] - rows[i][0]) * (k - i)
        r = rows[i][1] + (rows[i + 1][1] - rows[i][1]) * (k - i)
        a = 2 * math.pi * u
        return (at[0] + math.cos(a) * r, at[1] + math.sin(a) * r, at[2] + z)
    return shell(B, fn, sides, n, thick, kind, bone)


def weld(B, pts, r, bone, seed=0, kind="weld", res=4):
    """Cordon de soudure : des écailles serrées, jamais un tube."""
    rng = random.Random(seed)
    line = [Vector(p) for p in pts]
    fine = [line[i].lerp(line[i + 1], k / res) for i in range(len(line) - 1) for k in range(res)] + [line[-1]]
    loft(B, fine, [r * (1.25 if k % 2 else 0.8) * rng.uniform(0.85, 1.15) for k in range(len(fine))], kind, bone, sides=4)


def round_about(c, rx, ry, n=20, rot=(0, 0, 0), a0=0.0, a1=360.0, rise=0.0):
    """Points d'un tour autour de c, incliné par rot ; rise : montée totale (spirale)."""
    m = be.mtx(tuple(c), rot)
    return [m @ Vector((math.cos(math.radians(a0 + (a1 - a0) * k / n)) * rx, math.sin(math.radians(a0 + (a1 - a0) * k / n)) * ry, rise * k / n)) for k in range(n + 1)]


def coil(B, p, q, R, r, turns, kind, bone, per=10):
    """Ressort tendu de p à q."""
    p, q = Vector(p), Vector(q)
    axis = (q - p).normalized()
    u = axis.cross(Vector((0, 1, 0))).normalized()
    v = axis.cross(u)
    n = turns * per
    loft(B, [p.lerp(q, k / n) + (u * math.cos(2 * math.pi * k / per) + v * math.sin(2 * math.pi * k / per)) * R for k in range(n + 1)], [r] * (n + 1), kind, bone, sides=5)


def strap(B, pts, wide, bone, kind="strap", buckle=None, up=(0, -1, 0), thick=0.011, res=4):
    """Lanière plate qui suit pts ; buckle : place de la boucle (indice)."""
    loft(B, pts, [(wide / 2, thick)] * len(pts), kind, bone, sides=6, power=6, res=res, up=up)
    if buckle is not None:
        a, b = Vector(pts[max(buckle - 1, 0)]), Vector(pts[min(buckle + 1, len(pts) - 1)])
        d = (b - a).normalized() * wide * 0.55
        c = Vector(pts[buckle]) + Vector(up).normalized() * thick * 1.3
        side = d.cross(Vector(up)).normalized() * wide * 0.62
        for e, f in ((c - d - side, c - d + side), (c + d - side, c + d + side), (c - d - side, c + d - side), (c - d + side, c + d + side), (c - d * 0.9, c + d * 0.2)):
            between(B, e, f, 0.009, "needle", bone, sides=6)


def wraps(B, p, q, r0, r1, turns, bone, seed=0, kind="wrap", flat=1.0):
    """Bandes de toile serrées autour d'un membre, chacune un peu de travers."""
    rng = random.Random(seed)
    p, q = Vector(p), Vector(q)
    axis = (q - p).normalized()
    u = axis.cross(Vector((0, 1, 0))).normalized()
    v = axis.cross(u)
    for k in range(turns):
        t = (k + 0.5) / turns
        c, R = p.lerp(q, t), (r0 + (r1 - r0) * t) * rng.uniform(1.03, 1.10)
        h = (q - p).length / turns * 0.62
        tilt, turn = rng.uniform(0.12, 0.34) * h * 2, rng.uniform(0, 6.28)
        ring = [c + (u * math.cos(a) + v * math.sin(a) * flat) * R + axis * (math.sin(a + turn) * tilt) for a in (2 * math.pi * i / 10 for i in range(11))]
        loft(B, ring, [(h * rng.uniform(0.8, 1.0), 0.011)] * 11, kind, bone, sides=5, power=5, up=tuple(ring[0] - c))


def cloth(B, fn, bone, kind, nu=20, nv=12, tear=0.16, seed=0, thick=0.012):
    """Étoffe : fn(u, v) → point ; son bord bas (v = 1) est déchiré en langues inégales."""
    rng = random.Random(seed)
    jag = [rng.uniform(-1, 1) * (1.0 if i % 2 else 0.35) for i in range(nu + 1)]

    def torn(u, v):
        x = u * nu
        i = min(int(x), nu - 1)
        cut = jag[i] + (jag[i + 1] - jag[i]) * (x - i)
        return fn(u, v * (1.0 + tear * cut * v * v))
    shell(B, torn, nu, nv, thick, kind, bone)


def mixed(*poses):
    out = {}
    for p in poses:
        out.update(p)
    return out


# --- Arpenteur --------------------------------------------------------------------------------------------------------

HINGE = 2.30


def build_arpenteur():
    B = Foe("arpenteur", (0.61, 0.30, 1.0))
    B.keep = 0.72
    feet = {1: Vector((0.62, -0.10, 0.0)), -1: Vector((-0.62, 0.10, 0.0))}

    def leg(s):
        bone = "leg_L" if s > 0 else "leg_R"
        top, foot = Vector((0.07 * s, 0, HINGE)), feet[int(s)]
        at = lambda t: top.lerp(foot, t)  # noqa: E731
        # fourche plate, serrée par un manchon : la branche d'un compas, pas une jambe
        for side in (-1, 1):
            off = Vector((0, 0.055 * side, 0))
            loft(B, [at(0.02) + off, at(0.12) + off, at(0.30) + off * 0.9, at(0.47) + off * 0.8], [(0.10, 0.022), (0.088, 0.024), (0.070, 0.022), (0.058, 0.02)], "steel", bone, sides=12, power=6, res=3)
            # filet en relief le long de la plaque, et son cordon de soudure au manchon
            face = Vector((0, 0.024 * side, 0))
            loft(B, [at(0.06) + off + face, at(0.24) + off * 0.95 + face, at(0.42) + off * 0.85 + face], [(0.022, 0.008), (0.026, 0.009), (0.016, 0.008)], "blackened", bone, sides=6, res=3)
            for t in (0.085, 0.20, 0.25, 0.36):
                sphere(B, 0.013, tuple(at(t) + off + face * 1.35 + Vector((0.045 * s, 0, 0))), "needle", bone, u=6, v=4)
        for t in (0.16, 0.30):
            bolt(B, at(t), 0.036, "needle", bone, axis="y", depth=0.18, sides=12)
            cyl(B, 0.052, 0.145, tuple(at(t)), "blackened", bone, rot=(90, 0, 0), sides=14, bevel=0.006)
        # entretoises croisées entre les deux plaques
        for a, b in ((0.19, 0.27), (0.27, 0.19)):
            between(B, at(a) + Vector((0, -0.05, 0)), at(b) + Vector((0, 0.05, 0)), 0.013, "f_rouille", bone, sides=6)
        loft(B, [at(0.42), at(0.435), at(0.45), at(0.49), at(0.53), at(0.545), at(0.56)], [0.075, 0.092, 0.105, 0.098, 0.105, 0.092, 0.07], "brass", bone, sides=20)
        for t, rr_ in ((0.452, 0.106), (0.528, 0.106)):
            weld(B, round_about(at(t), rr_, rr_, 16, rot=(0, -12 * s, 0)), 0.009, bone, seed=int(t * 1000), res=2)
        k = at(0.49)
        cyl(B, 0.028, 0.20, tuple(k + Vector((0.13 * s, 0, 0))), "needle", bone, rot=(0, 90, 0), sides=12)
        coil(B, k + Vector((0.095 * s, 0, 0)), k + Vector((0.215 * s, 0, 0)), 0.041, 0.0075, 5, "steel", bone)
        box(B, (0.03, 0.17, 0.075), tuple(k + Vector((0.235 * s, 0, 0))), "blackened", bone, bevel=0.012)
        for e in (-1, 1):   # oreilles de la vis papillon
            sphere(B, 0.036, tuple(k + Vector((0.238 * s, 0.085 * e, 0))), "blackened", bone, scale=(0.5, 1, 1.15), u=10, v=7)
        # lanière de cuir : elle serre la branche, un bout pend
        strap(B, [p for p in round_about(at(0.345), 0.098, 0.082, 14, rot=(0, -20 * s, 0), a0=-90, a1=270, rise=0.03)], 0.045, bone, buckle=1, up=(0, -1, 0), res=1)
        strap(B, [at(0.35) + Vector((0.02 * s, -0.09, 0)), at(0.37) + Vector((0.05 * s, -0.115, -0.05)), at(0.40) + Vector((0.045 * s, -0.10, -0.14)), at(0.42) + Vector((0.065 * s, -0.12, -0.21))], 0.040, bone)
        # pointe sèche : claire, elle dit où il pose le pied ; graduée, ébréchée au fil
        loft(B, [at(0.53), at(0.56), at(0.60), at(0.64), at(0.86), at(0.95), at(1.0)], [0.052, 0.064, 0.064, 0.055, 0.036, 0.020, 0.004], "needle", bone, sides=14)
        for n_ in range(9):
            t = 0.70 + 0.022 * n_
            r_ = 0.0535 + (0.036 - 0.0535) * (t - 0.66) / 0.20
            band(B, tuple(at(t)), r_ + 0.003, r_ + 0.003, 0.007 if n_ % 4 else 0.014, "blackened", bone, sides=12, rot=(0, -15 * s, 0))
        band(B, tuple(at(0.66)), 0.068, 0.068, 0.035, "blackened", bone, sides=18)
        weld(B, round_about(at(0.575), 0.066, 0.066, 14), 0.007, bone, seed=5, res=2)
    mirror(leg)

    # charnière : deux joues et la vis, dents d'arrêt derrière
    H = (0, 0, HINGE)
    cyl(B, 0.225, 0.20, H, "steel", "hips", rot=(90, 0, 0), sides=36, bevel=0.02)
    cyl(B, 0.13, 0.28, H, "blackened", "hips", rot=(90, 0, 0), sides=24, bevel=0.02)
    cyl(B, 0.055, 0.34, H, "needle", "hips", rot=(90, 0, 0), sides=6)
    torus(B, 0.205, 0.012, (0, -0.10, HINGE), "blackened", "hips", rot=(90, 0, 0), U=36, V=6)
    torus(B, 0.150, 0.014, (0, -0.10, HINGE), "brass", "hips", rot=(90, 0, 0), U=30, V=6)
    gear(B, 0.30, 22, 0.05, (0, 0.10, HINGE), "f_rouille", "hips", rot=(90, 0, 0), depth=0.12)
    gear(B, 0.13, 12, 0.04, (0.27, 0.115, HINGE + 0.20), "brass", "hips", rot=(90, 10, 0), depth=0.16)
    rivet_ring(B, (0, -0.105, HINGE), 0.18, 12, "needle", "hips", r=0.016)
    # cliquet et son ressort : ils tombent sur les dents d'arrêt
    between(B, (-0.30, 0.10, HINGE + 0.24), (-0.23, 0.10, HINGE + 0.14), 0.020, "needle", "hips", sides=8, r2=0.010)
    coil(B, (-0.33, 0.10, HINGE + 0.23), (-0.24, 0.10, HINGE + 0.32), 0.022, 0.006, 5, "steel", "hips", per=8)
    # arc gradué : la troisième barre du A, il dépasse les deux branches
    R, n = 1.02, 28
    arc = [(math.sin(a) * R, 0.0, HINGE - math.cos(a) * R) for a in (math.radians(-47 + 94 * i / n) for i in range(n + 1))]
    loft(B, arc, [(0.018, 0.05)] * (n + 1), "brass", "hips", sides=10, power=6, up=(0, 0, 1))
    for e in (-1, 1):   # deux nervures : une cornière laminée, pas une planche
        loft(B, [(p[0] * (1 + 0.016 * e), -0.045, HINGE + (p[2] - HINGE) * (1 + 0.016 * e)) for p in arc], [0.008] * (n + 1), "blackened", "hips", sides=5, up=(0, 0, 1))
    for i in range(0, n + 1):
        a = math.radians(-47 + 94 * i / n)
        d = Vector((math.sin(a), 0, -math.cos(a)))
        long = i % 7 == 0
        between(B, Vector(H) + d * (R + 0.03), Vector(H) + d * (R + (0.17 if long else 0.10 if i % 2 == 0 else 0.07)), 0.012 if long else 0.008, "needle", "hips", sides=5, bevel=0.0)
    for s in (-1, 1):   # bouts de l'arc : contrepoids
        sphere(B, 0.065, arc[0 if s < 0 else -1], "blackened", "hips", u=16, v=11)
        band(B, arc[1 if s < 0 else -2], 0.045, 0.075, 0.03, "f_rouille", "hips", axis="x", sides=12)

    # tête : une loupe au bout d'un col, capuchon de tôle derrière, poignée moletée du compas au sommet
    between(B, (0, 0, HINGE + 0.18), (0, -0.05, HINGE + 0.42), 0.040, "blackened", "hips", sides=14)
    for k in range(5):   # col annelé
        z = 0.21 + 0.042 * k
        torus(B, 0.044, 0.013, (0, -0.05 * k / 5, HINGE + z), "steel", "hips", U=16, V=6)
    E = (0, -0.10, HINGE + 0.55)
    torus(B, 0.165, 0.03, E, "brass", "Head", rot=(78, 0, 0), U=28, V=7)
    torus(B, 0.128, 0.014, (0, -0.118, HINGE + 0.553), "steel", "Head", rot=(78, 0, 0), U=30, V=6)
    torus(B, 0.092, 0.010, (0, -0.122, HINGE + 0.552), "blackened", "Head", rot=(78, 0, 0), U=24, V=6)
    cyl(B, 0.14, 0.03, (0, -0.095, HINGE + 0.55), "bell_in", "Head", rot=(78, 0, 0), sides=28)
    sphere(B, 0.062, (0, -0.125, HINGE + 0.55), "glow", "Head", u=16, v=10, scale=(1, 0.5, 1))
    for k in range(8):   # vis du cercle
        a = 2 * math.pi * (k + 0.5) / 8
        sphere(B, 0.013, (math.cos(a) * 0.166, -0.125 + math.sin(a) * 0.035, HINGE + 0.555 + math.sin(a) * 0.163), "blackened", "Head", u=6, v=4)
    # sourcil de tôle : deux volets rivés, il a l'air de viser
    for e in (-1, 1):
        loft(B, [(0.02 * e, -0.17, HINGE + 0.675), (0.10 * e, -0.165, HINGE + 0.705), (0.20 * e, -0.12, HINGE + 0.735), (0.27 * e, -0.05, HINGE + 0.775)], [(0.030, 0.010), (0.042, 0.011), (0.036, 0.010), (0.008, 0.005)], "steel", "Head", sides=8, power=4, res=3, up=(0, -1, 0.3))
    sph_plate(B, (0, -0.02, HINGE + 0.53), (0.24, 0.27, 0.27), (-25, 205), (-25, 88), 0.02, "steel", "Head", nu=26, nv=12, lip=0.12)
    weld(B, [(0.0, -0.02 + 0.275 * math.cos(b), HINGE + 0.53 + 0.275 * math.sin(b)) for b in (math.radians(-15 + 100 * k / 12) for k in range(13))], 0.010, "Head", seed=8, res=2)
    for az in (0, 40, 140, 180):
        a, b = math.radians(az), math.radians(-12)
        sphere(B, 0.014, (math.cos(a) * 0.262 * math.cos(b), -0.02 + math.sin(a) * 0.292 * math.cos(b), HINGE + 0.53 + 0.27 * math.sin(b)), "needle", "Head", u=6, v=4)
    grip = [(0, 0.02, HINGE + 0.76), (0, 0.03, HINGE + 0.80), (0, 0.05, HINGE + 1.00), (0, 0.05, HINGE + 1.04)]
    loft(B, grip, [0.03, 0.046, 0.046, 0.025], "blackened", "Head", sides=16)
    for k in range(6):   # moletage
        torus(B, 0.047, 0.008, (0, 0.032 + 0.0035 * k, HINGE + 0.82 + 0.032 * k), "steel", "Head", U=16, V=5)

    # fil à plomb : la seule chose qui pende, violet au bout
    chain(B, [(0, -0.17, HINGE - 0.12), (0, -0.17, 1.42)], "needle", "Chain", link=0.075, wire=0.012, sides=(8, 4))
    loft(B, [(0, -0.17, 1.43), (0, -0.17, 1.38), (0, -0.17, 1.28), (0, -0.17, 1.20)], [0.03, 0.075, 0.085, 0.045], "brass", "Plumb", sides=18, res=2)
    torus(B, 0.083, 0.008, (0, -0.17, 1.30), "needle", "Plumb", U=20, V=6)
    loft(B, [(0, -0.17, 1.20), (0, -0.17, 1.14), (0, -0.17, 1.00)], [0.05, 0.042, 0.004], "glow", "Plumb", sides=12)
    # manteau de relevés : une toile à gros plis qui traîne derrière la charnière, une seconde, plus claire, dessous
    def drape(wide, long, back, waves, phase):
        def fn(u, v):
            x = (u - 0.5) * (wide * (0.55 + 0.45 * v ** 0.7))
            fold = math.sin(u * math.pi * waves + phase) * (0.012 + 0.055 * v)
            return (x, back + 0.06 * v + fold + 0.05 * math.sin(math.pi * u), HINGE + 0.05 - long * v)
        return fn
    cloth(B, drape(0.52, 1.02, 0.155, 7, 0.4), "Rag", "rag_dark", nu=26, nv=14, seed=3)
    cloth(B, drape(0.34, 1.22, 0.125, 5, 1.7), "Rag", "wrap", nu=16, nv=12, tear=0.10, seed=11)
    strap(B, [(-0.19, 0.13, HINGE + 0.07), (0, 0.20, HINGE + 0.05), (0.19, 0.13, HINGE + 0.07)], 0.06, "hips", up=(0, 1, 0), buckle=1)

    rig = be.make_rig([("root", (0, 0, 0), None), ("hips", H, "root"), ("Head", (0, -0.03, HINGE + 0.36), "hips"),
                       ("leg_L", H, "hips"), ("leg_R", H, "hips"), ("Chain", (0, -0.17, HINGE - 0.12), "hips"),
                       ("Plumb", (0, -0.17, 1.42), "Chain"), ("Rag", (0, 0.15, HINGE + 0.02), "hips")])
    rest = {}
    idle = {"hips@loc": (0, 0, -0.02), "hips": (1, 3, 0), "Head": (2, -10, 6), "Chain": (3, 0, 3), "Plumb": (2, 0, 2), "Rag": (-3, 0, 0)}
    idle2 = {"hips": (0, -2, 0), "Head": (-3, 12, -4), "Chain": (-3, 0, -2), "Plumb": (-2, 0, -2)}

    def pivot(ph):   # une pointe plantée, le corps tourne dessus et pose l'autre devant
        return {"hips": (5, -16 * ph, 2 * ph), "hips@loc": (0, 0, -0.10), "leg_L": (-20 * ph, 0, 2), "leg_R": (20 * ph, 0, -2),
                "Head": (-3, 13 * ph, 0), "Chain": (12, 0, 5 * ph), "Plumb": (6, 0, 0), "Rag": (-14, 0, 5 * ph)}

    def passing(ph):
        return {"hips": (6, 0, -5 * ph), "hips@loc": (0, 0, 0.05), "leg_L": (0, 0, -6), "leg_R": (0, 0, 6),
                ("leg_R@loc" if ph > 0 else "leg_L@loc"): (0, 0, 0.20), "Chain": (-6, 0, -4 * ph), "Plumb": (-4, 0, 0), "Rag": (-10, 0, 0)}
    # Trace : il se referme et se hisse, puis s'ouvre d'un coup sec
    shut = {"hips@loc": (0, -0.05, 0.07), "hips": (-6, 0, 0), "leg_L": (2, 0, -14.5), "leg_R": (-2, 0, 14.5), "Head": (24, 0, 0), "Chain": (10, 0, 0), "Rag": (4, 0, 0)}
    shut2 = mixed(shut, {"hips@loc": (0, -0.07, 0.10), "hips": (-9, 0, 0), "Head": (30, 0, 0)})
    split = {"hips@loc": (0, 0.08, -0.46), "hips": (14, 0, 0), "leg_L": (-14, 0, 24), "leg_R": (-14, 0, -24), "Head": (12, 0, 0), "Chain": (-30, 0, 0), "Plumb": (-24, 0, 0), "Rag": (-34, 0, 0)}
    settle = {"hips@loc": (0, 0.04, -0.34), "hips": (9, 0, 0), "leg_L": (-9, 0, 18), "leg_R": (-9, 0, -18), "Head": (4, 0, 0), "Chain": (8, 0, 0), "Rag": (-6, 0, 0)}
    # Pointe : il lève une branche en arrière, puis la darde droit devant
    cock = {"hips@loc": (0.12, -0.12, -0.04), "hips": (-12, -10, -7), "leg_L": (10, 0, 4), "leg_R": (58, 0, -10), "Head": (14, 8, 0), "Chain": (12, 0, 6), "Rag": (10, 0, 0)}
    cock2 = mixed(cock, {"leg_R": (66, 0, -12), "hips": (-15, -12, -8)})
    lunge = {"hips@loc": (0.05, 0.34, -0.26), "hips": (16, 8, 0), "leg_L": (12, 0, 4), "leg_R": (-88, 0, -4), "Head": (-8, 0, 0), "Chain": (-22, 0, 0), "Rag": (-30, 0, 0)}
    hit = {"hips": (-12, 8, 6), "hips@loc": (0, -0.06, -0.05), "leg_L": (10, 0, 3), "leg_R": (12, 0, -4), "Head": (-20, 0, 12), "Chain": (26, 0, 10), "Plumb": (18, 0, 0)}
    # Mort : la charnière lâche, les deux branches s'ouvrent à plat
    slack = {"hips": (34, 6, 3), "hips@loc": (0, 0.30, -0.5), "leg_L": (6, 0, 26), "leg_R": (2, 0, -24), "Head": (26, 0, 0), "Chain": (-30, 0, 20), "Rag": (-20, 0, 0)}
    flat = {"hips": (84, 10, 0), "hips@loc": (0, 0.70, -2.0), "leg_L": (-2, 0, 44), "leg_R": (-1, 0, -40), "Head": (-30, 26, 0),
            "Chain": (4, 0, 34), "Plumb": (0, 0, 20), "Rag": (4, 0, 0)}
    clips = {
        "idle": (2.6, [(0, rest), (0.35, idle), (0.7, idle2), (1, rest)]),
        "move": (1.05, [(0, pivot(1)), (0.25, passing(1)), (0.5, pivot(-1)), (0.75, passing(-1)), (1, pivot(1))]),
        "attack_windup": (0.7, [(0, rest), (0.45, shut), (1, shut2)]),
        "attack": (0.8, [(0, shut2), (0.10, split), (0.32, split), (0.5, settle), (1, rest)]),
        "point_windup": (0.8, [(0, rest), (0.6, cock), (1, cock2)]),
        "point": (0.9, [(0, cock2), (0.12, lunge), (0.4, lunge), (1, rest)]),
        "hit": (0.34, [(0, rest), (0.3, hit), (1, rest)]),
        "death": (1.2, [(0, rest), (0.14, hit), (0.42, slack), (0.72, flat), (0.80, mixed(flat, {"hips": (80, 10, 0)})), (1, flat)]),
    }
    return B, rig, clips


# --- Bourdon ----------------------------------------------------------------------------------------------------------

BELL = [(0.60, 0.80), (0.68, 0.78), (0.84, 0.66), (1.06, 0.565), (1.36, 0.50), (1.64, 0.465), (1.80, 0.41), (1.90, 0.28), (1.93, 0.08)]


def bell_r(z):
    for (z0, r0), (z1, r1) in zip(BELL, BELL[1:]):
        if z <= z1:
            return r0 + (r1 - r0) * max(0.0, z - z0) / (z1 - z0)
    return BELL[-1][1]


def build_bourdon():
    B = Foe("bourdon", (1.0, 0.13, 0.06))
    B.keep = 0.56
    turned(BELL, 52, "bell", "torso", B)
    turned([(0.60, 0.795), (0.64, 0.70), (0.95, 0.52), (1.60, 0.40), (1.78, 0.05)], 32, "bell_in", "torso", B)
    # filets et bourrelet : la moulure d'une vraie cloche
    for z, w in ((0.665, 0.040), (0.95, 0.018), (1.02, 0.018), (1.58, 0.018), (1.66, 0.026)):
        torus(B, bell_r(z) + 0.004, w, (0, 0, z), "bell_edge", "torso", U=44, V=5)
    # frise de fonte : des clous de coffrage tout autour
    for i in range(30):
        a = 2 * math.pi * i / 30
        box(B, (0.030, 0.035 if i % 3 else 0.055, 0.085 if i % 3 else 0.13), (math.cos(a) * (bell_r(1.50) + 0.012), math.sin(a) * (bell_r(1.50) + 0.012), 1.50), "bell_edge", "torso", rot=(0, 0, math.degrees(a)), bevel=0.006)

    def on_bell(az, z, out=0.0):
        a, rr_ = math.radians(az), bell_r(z) + out
        return Vector((math.cos(a) * rr_, math.sin(a) * rr_, z))
    # vieilles réparations : des rapiéçages de tôle rivés et soudés sur la fonte, hors du passage des fêlures
    for az0, az1, z0, z1, kind in ((8, 46, 0.80, 1.12, "steel"), (118, 158, 1.08, 1.46, "f_rouille"), (62, 88, 0.76, 0.98, "blackened"), (196, 214, 1.10, 1.40, "steel")):
        shell(B, lambda u, v: on_bell(az0 + (az1 - az0) * u, z0 + (z1 - z0) * v, 0.022 + 0.004 * math.sin(9 * u + 7 * v)), 10, 6, 0.018, kind, "torso")
        edge = [on_bell(az0 + (az1 - az0) * k / 6, z0, 0.018) for k in range(7)] + [on_bell(az1, z0 + (z1 - z0) * k / 4, 0.018) for k in range(1, 5)]
        edge += [on_bell(az1 + (az0 - az1) * k / 6, z1, 0.018) for k in range(1, 7)] + [on_bell(az0, z1 + (z0 - z1) * k / 4, 0.018) for k in range(1, 5)]
        weld(B, edge, 0.011, "torso", seed=int(az0), res=2)
        for u, v in ((0.12, 0.14), (0.88, 0.14), (0.12, 0.86), (0.88, 0.86), (0.5, 0.14), (0.5, 0.86)):
            sphere(B, 0.017, tuple(on_bell(az0 + (az1 - az0) * u, z0 + (z1 - z0) * v, 0.034)), "needle", "torso", u=6, v=4)
    # lèvre ébréchée : la gueule a sonné contre tout
    for az in (20, 75, 140, 205, 250, 300, 338):
        p_ = on_bell(az, 0.62, 0.01)
        box(B, (0.10, 0.05, 0.05), tuple(p_), "bell_edge", "torso", rot=(0, 25, az + 90), bevel=0.012)
    # deux lanières de cuir passées sur l'épaule de la cloche, avec leur boucle
    for az in (-150, -30):
        strap(B, [on_bell(az + 6 * math.sin(k), z, 0.016) for k, z in enumerate((1.70, 1.55, 1.40, 1.24, 1.08))], 0.075, "torso", buckle=2, up=(math.cos(math.radians(az)), math.sin(math.radians(az)), 0))
    # gueule : braise au fond, battant court
    cyl(B, 0.25, 0.03, (0, 0, 1.52), "glow", "torso", sides=12)
    between(B, (0, 0, 1.55), (0, 0, 0.98), 0.05, "steel", "Clapper", sides=12)
    sphere(B, 0.15, (0, 0, 0.92), "steel", "Clapper", u=20, v=14)
    # joug : la poutre qui lui fait des épaules, sanglée de fer
    # trois madriers boulonnés, aux bouts fendus et inégaux
    for k, (y, z, w, h, x0, x1) in enumerate(((-0.075, 2.10, 0.145, 0.29, -0.95, 0.90), (0.085, 2.115, 0.15, 0.27, -0.90, 0.94), (0.0, 2.30, 0.24, 0.15, -0.44, 0.42))):
        n_ = 9
        rng_ = random.Random(40 + k)
        loft(B, [(x0 + (x1 - x0) * i / n_, y + rng_.uniform(-0.006, 0.006), z + rng_.uniform(-0.008, 0.008)) for i in range(n_ + 1)],
             [(w / 2 * (0.90 if i in (0, n_) else rng_.uniform(0.96, 1.03)), h / 2 * (0.90 if i in (0, n_) else rng_.uniform(0.96, 1.03))) for i in range(n_ + 1)], "beam", "torso", sides=14, power=7, up=(0, 0, 1))
        for q_ in range(3):   # fentes du bois
            zz = z + h * (q_ - 1) * 0.26
            loft(B, [(x0 + 0.05 + 0.2 * q_, y - w / 2 - 0.001, zz), (x0 + 0.35 + 0.2 * q_, y - w / 2 - 0.003, zz + 0.012), (x0 + 0.62 + 0.2 * q_, y - w / 2, zz + 0.004)], [(0.003, 0.004), (0.009, 0.006), (0.002, 0.003)], "bell_in", "torso", sides=5, res=2)
    for x in (-0.80, -0.34, 0.34, 0.80):
        loft(B, [(x - 0.045, 0.02, 2.105), (x + 0.045, 0.02, 2.105)], [(0.185, 0.185)] * 2, "steel", "torso", sides=16, power=8, up=(0, 0, 1), bevel=0.008)
        rivets(B, [(x, -0.172, 2.20), (x, -0.172, 2.105), (x, -0.172, 2.01)], (0, -1, 0), "needle", "torso", r=0.022)
        weld(B, [(x + 0.05, -0.158, 1.96), (x + 0.05, -0.168, 2.10), (x + 0.05, -0.158, 2.25)], 0.009, "torso", seed=int(x * 100))
    # corde de levage : enroulée sur le joug, un bout pend dans le dos
    for x in (-0.585, -0.545, -0.505):
        loft(B, [(x, math.cos(a) * 0.185 + 0.01, 2.108 + math.sin(a) * 0.175) for a in (2 * math.pi * k / 18 for k in range(19))], [0.021] * 19, "wrap", "torso", sides=7, up=(1, 0, 0))
    loft(B, [(-0.52, 0.20, 2.10), (-0.50, 0.25, 1.96), (-0.53, 0.24, 1.80), (-0.49, 0.30, 1.66)], [0.021, 0.021, 0.021, 0.030], "wrap", "torso", sides=7, res=4)
    for s in (-1, 1):   # anses de la couronne
        torus(B, 0.12, 0.038, (0.15 * s, 0, 1.96), "f_fer", "torso", rot=(90, 0, 0), U=22, V=8)
    # œil : une seule fente rouge dans la moulure haute, basse sous le joug
    box(B, (0.40, 0.05, 0.05), (0, -bell_r(1.74) - 0.01, 1.74), "glow", "torso", bevel=0.0)
    sph_plate(B, (0, -0.02, 1.72), (0.50, 0.52, 0.20), (-140, -40), (18, 60), 0.035, "steel", "torso", nu=22, nv=7)
    rivets(B, [tuple(on_bell(az, 1.80, 0.055)) for az in (-130, -110, -90, -70, -50)], (0, -0.7, 0.7), "needle", "torso", r=0.018)
    # fêlures : elles s'allument une à une, de la gueule vers l'épaule
    paths = [(-96, [(0, .72), (5, .90), (-4, 1.02), (3, 1.20)]), (-62, [(0, .72), (-6, .88), (4, 1.05), (-2, 1.30), (5, 1.46)]),
             (-128, [(0, .72), (6, .92), (-3, 1.10), (5, 1.34), (-2, 1.52)]), (-84, [(0, 1.18), (-7, 1.32), (4, 1.45), (-3, 1.62)]),
             (-108, [(0, 1.14), (5, 1.30), (-6, 1.44), (2, 1.64)])]
    rng = random.Random(7)

    def vein(bone, az, pts, wide):
        """Une fente dans la fonte : bord cassé, largeur irrégulière, extrémités en pointe."""
        line, radii = [], []
        for k, (da, z) in enumerate(pts):
            a, r = math.radians(az + da), bell_r(z) + 0.004
            line.append((math.cos(a) * r, math.sin(a) * r, z))
            radii.append(max(0.004, wide * (1 - k / (len(pts) - 1)) ** 0.6 * rng.uniform(0.55, 1.25)))
        # Du froid au chaud : fonte brûlée, rouge sombre, rouge vif, puis le cœur qui éclaire
        for kind, wider, more, out in (("char", 1.75, 0.016, 0.006), ("hot_low", 1.35, 0.009, 0.0085), ("hot", 1.05, 0.004, 0.011), ("glow", 0.72, 0.0, 0.0145)):
            loft(B, line, [(w * wider + more * (0.6 + 0.8 * (j % 2)), out) for j, w in enumerate(radii)], kind, bone, sides=4, up=(math.cos(math.radians(az)), math.sin(math.radians(az)), 0))

    for i, (az, pts) in enumerate(paths, 1):
        fine = []
        for (d0, z0), (d1, z1) in zip(pts, pts[1:]):
            for k in range(3):
                t = k / 3
                fine.append((d0 + (d1 - d0) * t + (rng.uniform(-1.6, 1.6) if k else 0), z0 + (z1 - z0) * t))
        fine.append(pts[-1])
        vein("Crack%d" % i, az, fine, 0.030)
        for k in (2, 5):   # deux éclats partent de la fente
            d0, z0 = fine[k]
            side = 1 if (k + i) % 2 else -1
            vein("Crack%d" % i, az, [(d0, z0), (d0 + side * 4, z0 + 0.035), (d0 + side * 6.5, z0 + 0.10), (d0 + side * 10, z0 + 0.12)], 0.013)
    # roue de clocher, côté gauche
    W = (1.06, 0.04, 2.02)
    torus(B, 0.56, 0.045, W, "f_rouille", "Wheel", rot=(0, 90, 0), U=44, V=8)
    torus(B, 0.605, 0.014, (1.09, 0.04, 2.02), "steel", "Wheel", rot=(0, 90, 0), U=44, V=5)
    torus(B, 0.605, 0.014, (1.03, 0.04, 2.02), "steel", "Wheel", rot=(0, 90, 0), U=44, V=5)
    for k in range(4):
        a = math.radians(45 * k + 15)
        d = Vector((0, math.cos(a), math.sin(a))) * 0.55
        between(B, Vector(W) - d, Vector(W) + d, 0.028, "steel", "Wheel", sides=10)
        for e in (-1, 1):
            sphere(B, 0.045, tuple(Vector(W) + d * 0.96 * e), "blackened", "Wheel", u=10, v=7)
    cyl(B, 0.10, 0.20, W, "steel", "Wheel", rot=(0, 90, 0), sides=20)
    cyl(B, 0.055, 0.26, W, "needle", "Wheel", rot=(0, 90, 0), sides=6)
    chain(B, [(1.06, -0.52, 1.95), (1.06, -0.54, 1.00)], "steel", "Rope", link=0.10, wire=0.02, sides=(8, 4))
    # bras droit : il tient le battant de la grande cloche
    S_, C_, P_ = Vector((-0.97, 0.02, 2.08)), Vector((-1.06, -0.06, 1.44)), Vector((-1.08, -0.30, 0.86))
    loft(B, [S_, S_.lerp(C_, 0.25), S_.lerp(C_, 0.6), C_], [0.088, 0.105, 0.088, 0.070], "blackened", "arm_R", sides=16, res=2)
    sphere(B, 0.17, tuple(S_), "f_rouille", "arm_R", u=20, v=14)
    sph_plate(B, tuple(S_ + Vector((-0.02, 0, 0.0))), (0.22, 0.23, 0.22), (60, 300), (-8, 80), 0.022, "steel", "arm_R", nu=18, nv=8, lip=0.10)   # épaulière de tôle
    for az in (90, 140, 180, 220, 270):
        a = math.radians(az)
        sphere(B, 0.016, tuple(S_ + Vector((-0.02 + math.cos(a) * 0.235, math.sin(a) * 0.245, 0.0))), "needle", "arm_R", u=6, v=4)
    # vérin le long du bras, son flexible derrière
    between(B, S_.lerp(C_, 0.22) + Vector((0, -0.12, 0)), S_.lerp(C_, 0.62) + Vector((0, -0.115, 0)), 0.034, "steel", "arm_R", sides=12)
    between(B, S_.lerp(C_, 0.62) + Vector((0, -0.115, 0)), S_.lerp(C_, 0.92) + Vector((0, -0.09, 0)), 0.017, "needle", "arm_R", sides=8)
    loft(B, [S_ + Vector((0, 0.14, -0.06)), S_.lerp(C_, 0.4) + Vector((0, 0.18, 0)), S_.lerp(C_, 0.9) + Vector((0, 0.09, 0))], [0.022] * 3, "bell_in", "arm_R", sides=8, res=4)
    sphere(B, 0.10, tuple(C_), "steel", "forearm_R", u=16, v=11)
    cyl(B, 0.058, 0.24, tuple(C_), "needle", "forearm_R", rot=(0, 90, 0), sides=8)
    loft(B, [C_, C_.lerp(P_, 0.3), C_.lerp(P_, 0.8), P_], [0.070, 0.095, 0.108, 0.090], "blackened", "forearm_R", sides=16, res=2)
    wraps(B, C_.lerp(P_, 0.38), C_.lerp(P_, 0.80), 0.106, 0.112, 5, "forearm_R", seed=4)
    # poing : quatre doigts de fonte refermés sur le manche
    box(B, (0.18, 0.20, 0.15), (-1.08, -0.31, 0.84), "blackened", "forearm_R", rot=(-20, 0, 0), bevel=0.035)
    for k in range(4):
        z = 0.895 - 0.042 * k
        loft(B, [(-1.17, -0.33 - 0.012 * k, z), (-1.165, -0.425 - 0.012 * k, z), (-1.08, -0.455 - 0.012 * k, z), (-1.01, -0.42 - 0.012 * k, z)], [0.022, 0.024, 0.023, 0.017], "steel", "forearm_R", sides=8, res=2, up=(0, 0, 1))
    between(B, (-1.08, -0.16, 1.10), (-1.08, -0.52, 0.42), 0.042, "needle", "forearm_R", sides=12)
    loft(B, [(-1.08, -0.48, 0.50), (-1.08, -0.52, 0.42), (-1.08, -0.60, 0.27), (-1.08, -0.68, 0.12), (-1.08, -0.71, 0.05)], [0.07, 0.17, 0.225, 0.16, 0.05], "f_rouille", "forearm_R", sides=24, res=2, up=(1, 0, 0))
    ax_ = Vector((0, -0.42, -0.90)).normalized()
    for o, rr_ in ((-0.13, 0.185), (0.0, 0.232), (0.13, 0.188)):   # cercles de frappe du battant
        c_ = Vector((-1.08, -0.60, 0.27)) + ax_ * o
        band(B, tuple(c_), rr_, rr_, 0.035, "steel", "forearm_R", sides=24, rot=(-25, 0, 0))
    # jambes courtes et lourdes : elles sortent de la gueule

    def leg(s):
        th, sn = ("thigh_L", "shin_L") if s > 0 else ("thigh_R", "shin_R")
        loft(B, [(0.27 * s, 0.03, 0.88), (0.285 * s, 0.02, 0.72), (0.30 * s, 0.01, 0.58), (0.31 * s, 0.0, 0.46)], [0.125, 0.150, 0.135, 0.105], "blackened", th, sides=16, res=2)
        wraps(B, (0.285 * s, 0.02, 0.76), (0.303 * s, 0.005, 0.56), 0.150, 0.135, 3, th, seed=6 + int(s))
        cyl(B, 0.12, 0.27, (0.31 * s, 0.0, 0.44), "f_rouille", sn, rot=(0, 90, 0), sides=20)
        cyl(B, 0.055, 0.32, (0.31 * s, 0.0, 0.44), "needle", sn, rot=(0, 90, 0), sides=6)
        loft(B, [(0.31 * s, 0.02, 0.46), (0.312 * s, 0.02, 0.36), (0.32 * s, 0.01, 0.14)], [(0.11, 0.11), (0.14, 0.14), (0.165, 0.165)], "blackened", sn, sides=18, power=4, res=2)
        # jambière : une tôle bombée rivée devant, un cordon au milieu
        shell(B, lambda u, v: (0.316 * s + math.sin(math.radians(-62 + 124 * u)) * (0.155 + 0.035 * v), 0.01 - math.cos(math.radians(-62 + 124 * u)) * (0.165 + 0.035 * v) - 0.02 * math.sin(math.pi * v), 0.50 - 0.36 * v), 14, 8, 0.02, "steel", sn)
        weld(B, [(0.314 * s, -0.182 - 0.02 * math.sin(math.pi * k / 6) - 0.035 * k / 6, 0.49 - 0.34 * k / 6) for k in range(7)], 0.009, sn, seed=3, res=2)
        rivets(B, [(0.316 * s + e * 0.105, -0.135 - 0.03 * q_, 0.45 - 0.26 * q_) for e in (-1, 1) for q_ in (0, 1)], (0, -1, 0), "needle", sn, r=0.018)
        # sabot articulé : semelle, coque, trois orteils de fonte
        loft(B, [(0.33 * s, 0.21, 0.05), (0.33 * s, 0.10, 0.075), (0.33 * s, -0.10, 0.085), (0.33 * s, -0.27, 0.06)], [(0.15, 0.05), (0.18, 0.075), (0.185, 0.085), (0.165, 0.055)], "blackened", sn, sides=16, power=5, res=2, up=(0, 0, 1))
        for k in (-1, 0, 1):
            loft(B, [(0.33 * s + 0.11 * k, -0.22, 0.075), (0.33 * s + 0.115 * k, -0.32, 0.068), (0.33 * s + 0.12 * k, -0.40, 0.035)], [(0.05, 0.05), (0.052, 0.052), (0.030, 0.026)], "steel", sn, sides=10, power=4, res=2, up=(0, 0, 1))
    mirror(leg)

    T = (0, 0, 1.22)
    bones = [("root", (0, 0, 0), None), ("hips", (0, 0.02, 0.86), "root"), ("torso", T, "hips"),
             ("Clapper", (0, 0, 1.55), "torso"), ("Wheel", W, "torso"), ("Rope", (1.06, -0.52, 1.95), "torso"),
             ("arm_R", (-0.97, 0.02, 2.08), "torso"), ("forearm_R", (-1.06, -0.06, 1.44), "arm_R"),
             ("thigh_L", (0.27, 0.03, 0.86), "hips"), ("shin_L", (0.31, 0, 0.45), "thigh_L"),
             ("thigh_R", (-0.27, 0.03, 0.86), "hips"), ("shin_R", (-0.31, 0, 0.45), "thigh_R")]
    bones += [("Crack%d" % i, T, "torso") for i in range(1, 6)]
    rig = be.make_rig(bones)
    rest = {}
    idle = {"torso": (3, 0, 3), "hips@loc": (0, 0, -0.02), "arm_R": (-4, 0, -2), "Clapper": (0, 0, -8), "Rope": (0, 0, -4)}
    idle2 = {"torso": (-1, 0, -3), "hips@loc": (0, 0, -0.01), "arm_R": (3, 0, 2), "Clapper": (0, 0, 8), "Rope": (0, 0, 4)}

    def waddle(ph):   # la cloche balance, les jambes suivent
        return {"hips": (3, 6 * ph, 0), "hips@loc": (0.03 * ph, 0, -0.05), "torso": (5, 0, 8 * ph), "Clapper": (6, 0, -26 * ph), "Wheel": (24 * ph, 0, 0), "Rope": (8, 0, -9 * ph),
                "arm_R": (-16 * ph, 0, -3), "forearm_R": (-10, 0, 0), "thigh_L": (-26 * ph, 0, 0), "shin_L": (10 if ph > 0 else 30, 0, 0),
                "thigh_R": (26 * ph, 0, 0), "shin_R": (30 if ph > 0 else 10, 0, 0)}

    def waddle_up(ph):
        return mixed(waddle(ph), {"hips@loc": (0.05 * ph, 0, 0.03), "torso": (3, 0, -2 * ph), "Clapper": (0, 0, 14 * ph), "thigh_L": (-8 * ph, 0, 0), "thigh_R": (8 * ph, 0, 0),
                                  "shin_L": (34 if ph < 0 else 10, 0, 0), "shin_R": (34 if ph > 0 else 10, 0, 0)})
    brace = {"thigh_L": (-20, 0, 6), "shin_L": (30, 0, 0), "thigh_R": (-8, 0, -6), "shin_R": (26, 0, 0)}
    # Balancement : le battant part de loin derrière et fauche devant
    back = mixed(brace, {"hips@loc": (0, -0.05, -0.08), "hips": (0, -14, 0), "torso": (-4, -44, 6), "arm_R": (26, 0, -52), "forearm_R": (-16, 0, -16), "Clapper": (10, 0, 20), "Wheel": (-60, 0, 0)})
    back2 = mixed(back, {"torso": (-6, -52, 7), "arm_R": (34, 0, -60)})
    sweep = mixed(brace, {"hips@loc": (0, 0.10, -0.12), "hips": (4, 12, 0), "torso": (12, 46, -6), "arm_R": (-82, 0, -26), "forearm_R": (-2, 0, 0), "Clapper": (-14, 0, -30), "Wheel": (70, 0, 0), "Rope": (-20, 0, 24)})
    thru = mixed(brace, {"hips@loc": (0, 0.06, -0.10), "hips": (4, 20, 0), "torso": (10, 66, -4), "arm_R": (-52, 0, -14), "forearm_R": (-24, 0, 0), "Clapper": (0, 0, 22), "Wheel": (110, 0, 0), "Rope": (0, 0, -16)})
    # Note de trop : il bascule en arrière et braque la gueule
    rear = mixed(brace, {"hips@loc": (0, -0.12, -0.10), "torso": (26, 0, 0), "torso@loc": (0, -0.05, 0.0), "arm_R": (10, 0, -30), "Clapper": (-20, 0, 0)})
    aim = mixed(brace, {"hips@loc": (0, -0.16, -0.16), "torso": (-72, 0, 0), "torso@loc": (0, -0.18, 0.16), "arm_R": (40, 0, -40), "forearm_R": (-20, 0, 0), "Clapper": (62, 0, 0), "Wheel": (-120, 0, 0), "Rope": (70, 0, 0)})
    aim2 = mixed(aim, {"torso": (-78, 0, 0), "torso@loc": (0, -0.24, 0.18), "Clapper": (70, 0, 0)})
    toll = mixed(brace, {"hips@loc": (0, 0.10, -0.12), "torso": (-66, 0, 0), "torso@loc": (0, 0.22, 0.12), "arm_R": (40, 0, -64), "forearm_R": (30, 0, -30), "Clapper": (112, 0, 0), "Wheel": (60, 0, 0), "Rope": (66, 0, 0)})
    ring = mixed(toll, {"torso": (-70, 0, 4), "Clapper": (76, 0, 20), "torso@loc": (0, 0.10, 0.14)})
    hit = {"torso": (-13, 6, 6), "hips@loc": (0, -0.05, -0.02), "Clapper": (34, 0, -20), "arm_R": (18, 0, -22), "forearm_R": (-20, 0, 0), "Rope": (20, 0, 0)}
    knee = {"hips@loc": (0, 0.04, -0.30), "torso": (16, 0, 14), "thigh_L": (-58, 0, 0), "shin_L": (104, 0, 0), "thigh_R": (-50, 0, 0), "shin_R": (100, 0, 0), "arm_R": (-40, 0, -34), "forearm_R": (-34, 0, 0), "Clapper": (-20, 0, -30)}
    # Mort : la cloche verse sur le flanc et roule d'un quart
    down = {"hips@loc": (0.25, 0.05, -0.36), "hips": (0, 0, 44), "torso": (4, 24, 38), "thigh_L": (-34, 0, 24), "shin_L": (50, 0, 0), "thigh_R": (-10, 0, 62), "shin_R": (30, 0, 0),
            "arm_R": (-20, 0, -168), "forearm_R": (0, 0, 0), "Clapper": (0, 0, -70), "Wheel": (80, 0, 0), "Rope": (0, 0, -90)}
    clips = {
        "idle": (2.4, [(0, rest), (0.3, idle), (0.7, idle2), (1, rest)]),
        "move": (1.0, [(0, waddle(1)), (0.25, waddle_up(1)), (0.5, waddle(-1)), (0.75, waddle_up(-1)), (1, waddle(1))]),
        "attack_windup": (0.75, [(0, rest), (0.65, back), (1, back2)]),
        "attack": (0.95, [(0, back2), (0.12, sweep), (0.24, thru), (0.5, thru), (1, rest)]),
        "overload_windup": (0.95, [(0, rest), (0.22, rear), (0.62, aim), (1, aim2)]),
        "overload": (1.1, [(0, aim2), (0.08, toll), (0.2, ring), (0.32, toll), (0.45, ring), (0.6, ring), (1, rest)]),
        "hit": (0.32, [(0, rest), (0.3, hit), (1, rest)]),
        "death": (1.3, [(0, rest), (0.15, hit), (0.42, knee), (0.72, down), (0.82, mixed(down, {"torso": (4, 24, 32)})), (1, down)]),
    }
    return B, rig, clips


# --- Glaneur ----------------------------------------------------------------------------------------------------------

def build_glaneur():
    B = Foe("glaneur", (1.0, 0.20, 0.08))
    B.keep = 0.52
    # buste plié à angle droit sous la charge : une veste à gros plis, des sangles qui la scient
    core = [(0, 0.10, 0.84), (0, 0.06, 0.98), (0, -0.02, 1.13), (0, -0.14, 1.27), (0, -0.30, 1.36)]

    def coat(u, v):
        k = v * (len(core) - 1)
        i = min(int(k), len(core) - 2)
        c = Vector(core[i]).lerp(Vector(core[i + 1]), k - i)
        rx = (0.215, 0.235, 0.265, 0.285, 0.12)
        ry = (0.165, 0.175, 0.185, 0.175, 0.11)
        a = 2 * math.pi * u
        fold = 1.0 + 0.045 * math.sin(a * 7 + 5 * v) * (1 - 0.5 * v) + 0.03 * math.sin(16 * v + 2 * a)
        lean_ = 0.5 * v
        x, y = math.cos(a) * (rx[i] + (rx[i + 1] - rx[i]) * (k - i)) * fold, math.sin(a) * (ry[i] + (ry[i + 1] - ry[i]) * (k - i)) * fold
        return (c.x + x, c.y + y * math.cos(lean_), c.z + y * math.sin(lean_))
    shell(B, coat, 28, 12, 0.0, "coat", "torso")
    strap(B, [(0.27 * math.cos(a), 0.05 + 0.20 * math.sin(a), 0.99 + 0.05 * math.sin(a)) for a in (math.radians(-90 + 360 * k / 18) for k in range(19))], 0.065, "torso", buckle=1, res=1)
    for e in (-1, 1):   # baudrier croisé
        strap(B, [(0.20 * e, 0.02, 1.36), (0.13 * e, -0.20, 1.30), (0.0, -0.215, 1.17), (-0.14 * e, -0.17, 1.04)], 0.055, "torso", buckle=2 if e > 0 else None, up=(0, -0.9, -0.4))
    for x, z, w in ((0.20, 0.93, 0.085), (-0.21, 0.94, 0.10), (-0.10, 0.92, 0.07)):   # sacoches à la ceinture
        rbox(B, (w, 0.07, 0.11), (x, -0.13, z), "strap", "torso", rot=(-8, 0, 0), power=5, sides=12)
        rbox(B, (w * 1.06, 0.078, 0.04), (x, -0.133, z + 0.045), "strap", "torso", rot=(-8, 0, 0), power=5, sides=12)
        sphere(B, 0.011, (x, -0.178, z + 0.03), "needle", "torso", u=6, v=4)
    # tête : la pelle à charbon relevée en visière. Dessous, un vrai visage : un masque de fer blanchi, levé vers toi
    loft(B, [(0, -0.12, 1.50), (0, -0.28, 1.575), (0, -0.46, 1.62), (0, -0.66, 1.64), (0, -0.80, 1.625)], [(0.12, 0.10), (0.19, 0.085), (0.245, 0.040), (0.255, 0.014), (0.225, 0.008)], "steel", "head", sides=22, power=4, res=3, up=(0, 0, 1))
    for e in (-1, 1):   # bords relevés de la pelle
        loft(B, [(0.17 * e, -0.26, 1.60), (0.235 * e, -0.46, 1.655), (0.25 * e, -0.68, 1.665), (0.215 * e, -0.80, 1.64)], [0.013, 0.018, 0.016, 0.008], "blackened", "head", sides=8, res=3, up=(0, 0, 1))
    between(B, (0, -0.20, 1.56), (0, 0.06, 1.72), 0.034, "beam", "head", sides=12)
    band(B, (0, -0.17, 1.578), 0.043, 0.043, 0.05, "f_rouille", "head", sides=14, rot=(-58, 0, 0))
    rivets(B, [(x, -0.36, 1.665) for x in (-0.12, -0.04, 0.04, 0.12)], (0, -0.2, 1), "needle", "head", r=0.016)
    loft(B, [(0, -0.20, 1.44), (0, -0.33, 1.47), (0, -0.44, 1.45), (0, -0.47, 1.36), (0, -0.44, 1.29)], [(0.13, 0.12), (0.155, 0.13), (0.14, 0.10), (0.115, 0.085), (0.06, 0.05)], "bell_in", "head", sides=18, res=2)
    face = lambda x, z, d=0.0: (x, -0.555 - d + 0.75 * x * x + 0.35 * (1.52 - z) ** 2 * 4 * 0.3, z)  # noqa: E731

    def mask(u, v):
        z = 1.555 - 0.275 * v
        w = 0.128 * (1 - 0.10 * v - 0.48 * v ** 3)
        x = (u * 2 - 1) * w
        ax_, brow = abs(x), math.exp(-((z - 1.500) / 0.018) ** 2) * 0.020
        socket = 0.050 * math.exp(-((ax_ - 0.056) / 0.026) ** 2 - ((z - 1.462) / 0.021) ** 2)
        nose = 0.034 * math.exp(-(x / 0.017) ** 2) * max(0.0, min(1.0, (1.495 - z) / 0.075)) * (1.0 if z > 1.405 else max(0.0, (z - 1.385) / 0.02))
        cheek = 0.016 * math.exp(-((ax_ - 0.075) / 0.024) ** 2 - ((z - 1.405) / 0.022) ** 2)
        jaw = -0.012 * math.exp(-((z - 1.355) / 0.018) ** 2)
        return face(x, z, brow + nose + cheek + jaw - socket)
    shell(B, mask, 26, 22, 0.0, "mask", "head")
    for s in (-1, 1):
        sphere(B, 0.024, face(0.056 * s, 1.462, -0.040), "glow", "head", u=12, v=8, scale=(1.25, 0.7, 0.8))
        strap(B, [face(0.112 * s, 1.46, 0.004), (0.150 * s, -0.42, 1.475), (0.140 * s, -0.28, 1.50)], 0.026, "head", up=(s, -0.3, 0))
    for k in range(5):   # bouche : une grille de respirateur
        x = -0.036 + 0.018 * k
        between(B, face(x, 1.372, 0.006), face(x * 0.85, 1.318, 0.004), 0.0055, "blackened", "head", sides=6)
    weld(B, [face(0.095, 1.52, 0.004), face(0.066, 1.495, 0.022), face(0.080, 1.43, 0.012), face(0.062, 1.36, 0.003)], 0.006, "head", seed=9, res=5)

    def scarf(u, v):   # écharpe : elle ferme le cou
        a = 2 * math.pi * u
        b = 2 * math.pi * v
        r0 = 0.062 + 0.012 * math.sin(3 * a + 1) + 0.006 * math.sin(9 * a)
        return (math.cos(a) * (0.165 + math.cos(b) * r0), -0.26 + math.sin(a) * (0.135 + math.cos(b) * r0), 1.345 + 0.05 * math.sin(a) + math.sin(b) * r0 * 0.8)
    shell(B, scarf, 30, 9, 0.0, "rag_red", "torso")

    # hotte de fer : lames verticales, cercles, fond plein ; plus large que lui
    lean = math.radians(17)
    base = Vector((0, 0.30, 0.86))
    ax = Vector((0, math.sin(lean), math.cos(lean)))
    side_y = Vector((0, math.cos(lean), -math.sin(lean)))
    top_h = 1.42

    def rr(t):
        return 0.27 + 0.35 * t ** 0.8

    def hp(a, t, k=1.0):
        return base + ax * (top_h * t) + Vector((math.cos(a), 0, 0)) * (rr(t) * k) + side_y * (math.sin(a) * rr(t) * 0.82 * k)
    shell(B, lambda u, v: hp(2 * math.pi * u, v * 0.80, 0.93), 28, 4, 0.0, "bell_in", "Hotte")
    prism(B, [(math.cos(2 * math.pi * i / 12) * 0.27, math.sin(2 * math.pi * i / 12) * 0.22) for i in range(12)], 0.04, "f_fer", "Hotte", be.mtx(tuple(base), (-17, 0, 0)))
    rng = random.Random(21)
    for i in range(14):
        a = 2 * math.pi * (i + 0.5) / 14
        tip = 1.0 + (0.04 if i % 3 else 0.12) + rng.uniform(-0.02, 0.03)
        kind = ("f_rouille", "steel", "blackened")[i % 3]
        loft(B, [hp(a + rng.uniform(-0.02, 0.02), t, 1.0 + rng.uniform(-0.012, 0.012)) for t in (0.0, 0.18, 0.36, 0.54, 0.74, 0.92)] + [hp(a, tip, 1.02)],
             [(0.046, 0.012), (0.049, 0.012), (0.053, 0.013), (0.055, 0.013), (0.055, 0.013), (0.053, 0.012), (0.040, 0.007)], kind, "Hotte", sides=8, power=6, up=tuple(Vector((math.cos(a), 0, 0)) + side_y * math.sin(a)))
        for t in (0.16, 0.52, 0.93):
            sphere(B, 0.014, tuple(hp(a, t, 1.0) + (hp(a, t, 1.0) - (base + ax * (top_h * t))).normalized() * 0.036), "needle", "Hotte", u=6, v=4)
    for t, w in ((0.16, 0.05), (0.52, 0.05), (0.93, 0.075)):
        c = base + ax * (top_h * t)
        band(B, tuple(c), rr(t) + 0.03, rr(t) * 0.82 + 0.03, w, "steel", "Hotte", sides=32, rot=(-17, 0, 0))
    # osier de fil de fer tressé entre les lames, et une tôle rapportée, soudée de travers
    for t in (0.26, 0.34, 0.42, 0.62, 0.70, 0.78):
        loft(B, [hp(2 * math.pi * k / 28, t, 1.0 + (0.045 if k % 4 < 2 else -0.045)) for k in range(29)], [0.0095] * 29, "blackened", "Hotte", sides=3, up=tuple(ax))
    for a0, a1, t0, t1, kind in ((0.7, 1.5, 0.56, 0.86, "mask"), (3.5, 4.1, 0.22, 0.48, "f_rouille")):
        shell(B, lambda u, v: hp(a0 + (a1 - a0) * u, t0 + (t1 - t0) * v + 0.02 * u, 1.075), 8, 5, 0.014, kind, "Hotte")
        weld(B, [hp(a0 + (a1 - a0) * k / 5, t0 + 0.02 * k / 5, 1.085) for k in range(6)] + [hp(a1, t0 + 0.02 + (t1 - t0) * k / 4, 1.085) for k in range(1, 5)] + [hp(a1 + (a0 - a1) * k / 5, t1 + 0.02 * (1 - k / 5), 1.085) for k in range(1, 6)], 0.010, "Hotte", seed=int(a0 * 10))
    # il a pendu ses trouvailles : une gamelle, un clou de rail, un grelot de chaîne
    for a, t, kind in ((-0.3, 0.50, "steel"), (3.3, 0.55, "mask"), (2.4, 0.18, "f_rouille")):
        h = hp(a, t, 1.16)
        between(B, hp(a, t, 1.05), h, 0.010, "needle", "Hotte", sides=6)
        chain(B, [tuple(h), tuple(h + Vector((0, 0, -0.14)))], "steel", "Hotte", link=0.05, wire=0.009, sides=(8, 4))
        turned([(0.0, 0.015), (-0.01, 0.045), (-0.06, 0.075), (-0.11, 0.082), (-0.115, 0.07), (-0.06, 0.06)], 16, kind, "Hotte", B, at=tuple(h + Vector((0, 0, -0.14))))
    for s in (-1, 1):   # bretelles de chaîne
        chain(B, [(0.20 * s, 0.20, 1.52), (0.23 * s, -0.10, 1.44), (0.20 * s, -0.20, 1.20), (0.18 * s, 0.10, 1.00)], "steel", "torso", link=0.085, wire=0.018, sides=(8, 4))
        strap(B, [(0.20 * s, 0.17, 1.47), (0.235 * s, -0.03, 1.43), (0.225 * s, -0.17, 1.30), (0.20 * s, -0.12, 1.10)], 0.075, "torso", up=(0.3 * s, -0.5, 0.8))

    # débris : chacun change la silhouette du bord
    top = base + ax * top_h
    # 1 lame brisée plantée de travers
    d = (ax + Vector((0.42, 0, 0))).normalized()
    p = top + Vector((0.20, -0.05, 0))
    loft(B, [p - d * 0.35, p + d * 0.25, p + d * 0.52, p + d * 0.60], [(0.075, 0.016), (0.07, 0.016), (0.05, 0.014), (0.004, 0.004)], "needle", "Scrap1", sides=8, power=1.3, res=3, up=(0, -1, 0))
    loft(B, [p - d * 0.30 + Vector((0, -0.018, 0)), p + d * 0.45 + Vector((0, -0.016, 0))], [(0.018, 0.006), (0.010, 0.005)], "blackened", "Scrap1", sides=6)
    # 2 roue dentée
    gear(B, 0.30, 14, 0.07, tuple(top + Vector((-0.24, 0.05, 0.10))), "f_rouille", "Scrap2", rot=(72, 20, 14), depth=0.2, hole=0.09)
    # 3 tuyau coudé
    q = top + Vector((-0.05, 0.22, -0.2))
    forge.pipe(B, [q, q + Vector((-0.05, 0.05, 0.46)), q + Vector((-0.16, 0.05, 0.66)), q + Vector((-0.40, 0.02, 0.70))], 0.062, "steel", "Scrap3", sides=16, flange="blackened", res=5)
    # 4 faux d'un Faucheur, la pointe en l'air
    f = top + Vector((0.22, 0.20, -0.1))
    loft(B, [f, f + Vector((0.05, 0.02, 0.42)), f + Vector((0.22, 0.0, 0.76)), f + Vector((0.52, -0.02, 0.90))], [(0.06, 0.018), (0.095, 0.018), (0.075, 0.016), (0.006, 0.006)], "mask", "Scrap4", sides=8, power=1.3, res=5, up=(0, -1, 0))
    # 5 plaque de Tank dressée derrière tout le reste
    m = be.mtx(tuple(top + Vector((-0.10, 0.26, 0.30))), (80, 6, 0))
    prism(B, [(-0.34, -0.5), (0.34, -0.5), (0.42, 0.10), (0.24, 0.52), (-0.20, 0.60), (-0.42, 0.18)], 0.06, "f_rouille", "Scrap5", m, bevel=0.015)
    for x, y in ((-0.26, -0.40), (0.26, -0.40), (0.32, 0.06), (-0.32, 0.12), (0.18, 0.42), (-0.14, 0.48)):   # rivets de la plaque, et sa déchirure
        for e in (-1, 1):
            sphere(B, 0.026, tuple(m @ Vector((x, y, 0.034 * e))), "needle", "Scrap5", u=6, v=4)
    weld(B, [m @ Vector(q_) for q_ in ((-0.34, -0.10, 0.034), (-0.12, 0.02, 0.034), (0.02, -0.06, 0.034), (0.30, 0.10, 0.034))], 0.014, "Scrap5", seed=2)

    # bras : longs, manches bouffantes serrées de toile, gants de fer aux doigts refermés
    def sleeve(bone, p, q, r0, r1, seed):
        p, q = Vector(p), Vector(q)
        n_ = 9
        g = random.Random(seed)
        loft(B, [p.lerp(q, k / n_) for k in range(n_ + 1)], [(r0 + (r1 - r0) * k / n_) * (1.14 if k % 2 else 0.94) * g.uniform(0.96, 1.05) for k in range(n_ + 1)], "coat", bone, sides=14)

    def fist(bone, c, along, seed):
        """Poing : paume et quatre doigts à deux phalanges qui serrent un axe `along`."""
        c, along = Vector(c), Vector(along).normalized()
        out = along.cross(Vector((1, 0, 0))).normalized()
        side = along.cross(out)
        sphere(B, 0.058, tuple(c - out * 0.035), "blackened", bone, u=14, v=9, scale=(1.05, 1, 1.15))
        for k in range(4):
            o = c + along * (0.045 - 0.030 * k)
            loft(B, [o - out * 0.05 + side * 0.045, o + side * 0.058 + out * 0.012, o + out * 0.055 + side * 0.012, o + out * 0.045 - side * 0.030], [0.016, 0.0175, 0.016, 0.010], "steel", bone, sides=8, res=2, up=tuple(along))
        loft(B, [c - out * 0.05 - side * 0.03 + along * 0.05, c - side * 0.055 + along * 0.04, c + out * 0.04 - side * 0.035 + along * 0.02], [0.018, 0.018, 0.011], "steel", bone, sides=8, res=2, up=tuple(along))
    for sd, arm, fore, elbow, wrist in ((1, "arm_L", "forearm_L", (0.40, -0.18, 1.00), (0.24, -0.36, 1.18)), (-1, "arm_R", "forearm_R", (-0.44, -0.16, 0.98), (-0.50, -0.50, 0.92))):
        top_ = (0.27 * sd, -0.10, 1.34)
        sleeve(arm, top_, elbow, 0.080, 0.062, 3 + sd)
        sph_plate(B, top_, (0.135, 0.135, 0.125), (-100 + (0 if sd > 0 else 100), 100 + (0 if sd > 0 else 160)), (-20, 85), 0.016, "f_rouille", arm, nu=16, nv=8, lip=0.14)
        strap(B, round_about(Vector(top_).lerp(Vector(elbow), 0.42), 0.088, 0.088, 14, rot=(0, 24 * -sd, 0)), 0.034, arm, res=1, up=(0, 0, 1))
        sphere(B, 0.064, elbow, "steel", fore, u=14, v=9)
        loft(B, [elbow, tuple(Vector(elbow).lerp(Vector(wrist), 0.35)), tuple(Vector(elbow).lerp(Vector(wrist), 0.8)), wrist], [0.050, 0.068, 0.056, 0.044], "blackened", fore, sides=14, res=2)
        wraps(B, Vector(elbow).lerp(Vector(wrist), 0.30), Vector(elbow).lerp(Vector(wrist), 0.86), 0.068, 0.054, 5, fore, seed=12 + sd)
    fist("forearm_L", (0.23, -0.385, 1.20), (0.15, -0.5, 0.85), 1)
    fist("forearm_R", (-0.50, -0.525, 0.92), (0, -0.18, 1.42), 2)
    # croc de chiffonnier : manche de bois, grand crochet de fer
    loft(B, [(-0.50, -0.42, 0.10), (-0.505, -0.46, 0.45), (-0.495, -0.51, 0.85), (-0.505, -0.56, 1.20), (-0.50, -0.60, 1.52)], [0.027, 0.032, 0.029, 0.033, 0.030], "beam", "Croc", sides=12, res=4)
    wraps(B, (-0.50, -0.535, 1.02), (-0.50, -0.565, 1.24), 0.034, 0.034, 5, "Croc", seed=31, kind="strap")
    band(B, (-0.50, -0.59, 1.44), 0.045, 0.045, 0.07, "f_rouille", "Croc", sides=16)
    spike(B, (-0.50, -0.42, 0.14), (-0.50, -0.41, 0.07), 0.030, "needle", "Croc", sides=10)
    weld(B, round_about((-0.50, -0.593, 1.48), 0.046, 0.046, 12), 0.008, "Croc", seed=1, res=2)
    loft(B, [(-0.50, -0.59, 1.45), (-0.50, -0.62, 1.66), (-0.50, -0.78, 1.82), (-0.50, -0.98, 1.76), (-0.50, -1.04, 1.58), (-0.50, -0.95, 1.46)], [0.045, 0.05, 0.052, 0.048, 0.034, 0.004], "needle", "Croc", sides=12, power=2.6, res=4, up=(1, 0, 0))
    # jambes maigres, haillons
    def leg(s):
        th, sn = ("thigh_L", "shin_L") if s > 0 else ("thigh_R", "shin_R")
        # pantalon ample qui casse au genou, mollet bandé, gros brodequin : une jambe, pas un tube
        hip_, knee_, ankle = Vector((0.13 * s, 0.10, 0.88)), Vector((0.18 * s, -0.02, 0.46)), Vector((0.19 * s, 0.07, 0.12))
        g = random.Random(50 + int(s))
        path = [hip_.lerp(knee_, k / 9) + Vector((0, 0.012 * math.sin(k * 2.2), 0)) for k in range(10)]
        loft(B, path, [(0.112 + 0.012 * math.sin(k * 0.9) - 0.0035 * k) * (1.10 if k % 2 else 0.95) * g.uniform(0.97, 1.05) for k in range(10)], "coat", th, sides=16)
        strap(B, round_about(hip_.lerp(knee_, 0.55), 0.112, 0.112, 14, rot=(14, 0, 0)), 0.034, th, res=1, up=(0, 0, 1))
        sph_plate(B, tuple(knee_ + Vector((0, -0.012, 0))), (0.088, 0.098, 0.105), (-165, -15), (-60, 62), 0.018, "steel", sn, nu=14, nv=9)
        sphere(B, 0.018, tuple(knee_ + Vector((0, -0.118, 0))), "needle", sn, u=6, v=4)
        loft(B, [knee_, knee_.lerp(ankle, 0.22) + Vector((0, 0.022, 0)), knee_.lerp(ankle, 0.45) + Vector((0, 0.020, 0)), knee_.lerp(ankle, 0.8), ankle], [0.066, 0.082, 0.078, 0.056, 0.054], "coat", sn, sides=14, res=2)
        wraps(B, knee_.lerp(ankle, 0.26) + Vector((0, 0.018, 0)), knee_.lerp(ankle, 0.92), 0.084, 0.060, 6, sn, seed=60 + int(s))
        loft(B, [(0.19 * s, 0.13, 0.085), (0.19 * s, 0.06, 0.105), (0.19 * s, -0.05, 0.090), (0.195 * s, -0.15, 0.072), (0.20 * s, -0.215, 0.050)], [(0.058, 0.070), (0.074, 0.088), (0.080, 0.072), (0.082, 0.056), (0.058, 0.034)], "strap", sn, sides=16, power=3, res=3, up=(0, 0, 1))
        loft(B, [(0.19 * s, 0.145, 0.018), (0.19 * s, 0.03, 0.018), (0.195 * s, -0.13, 0.018), (0.20 * s, -0.225, 0.020)], [(0.062, 0.018), (0.080, 0.018), (0.092, 0.018), (0.060, 0.018)], "blackened", sn, sides=12, power=4, res=3, up=(0, 0, 1))
        sph_plate(B, (0.198 * s, -0.150, 0.045), (0.090, 0.090, 0.058), (-180, 0), (0, 80), 0.010, "steel", sn, nu=14, nv=6)
        strap(B, round_about((0.19 * s, 0.045, 0.115), 0.076, 0.088, 14, rot=(-24, 0, 0)), 0.030, sn, res=1, up=(0, 0, 1))
    mirror(leg)

    def apron(wide, long, y, waves, phase, sign, z0=1.0):
        def fn(u, v):
            x = (u - 0.5) * wide * (0.80 + 0.30 * v)
            return (x, y + sign * (0.10 * v + 0.05 * math.cos((u - 0.5) * 2.4)) + math.sin(u * math.pi * waves + phase) * (0.006 + 0.030 * v), z0 - long * v)
        return fn
    cloth(B, apron(0.40, 0.46, -0.055, 6, 0.3, -1), "rag", "rag_red", nu=22, nv=12, seed=5)
    cloth(B, apron(0.50, 0.54, 0.20, 7, 1.1, 1), "hips", "coat", nu=24, nv=12, seed=9)
    cloth(B, apron(0.30, 0.66, 0.17, 5, 2.0, 1), "hips", "wrap", nu=14, nv=10, seed=14)

    HB = tuple(base + ax * 0.55)
    bones = [("root", (0, 0, 0), None), ("hips", (0, 0.08, 0.88), "root"), ("torso", (0, 0.06, 0.98), "hips"), ("head", (0, -0.26, 1.42), "torso"),
             ("Hotte", HB, "torso"), ("arm_L", (0.27, -0.10, 1.34), "torso"), ("forearm_L", (0.40, -0.18, 1.00), "arm_L"),
             ("arm_R", (-0.27, -0.10, 1.34), "torso"), ("forearm_R", (-0.44, -0.16, 0.98), "arm_R"), ("Croc", (-0.50, -0.53, 0.92), "forearm_R"),
             ("rag", (0, -0.07, 0.98), "hips"), ("thigh_L", (0.13, 0.10, 0.86), "hips"), ("shin_L", (0.18, -0.02, 0.46), "thigh_L"),
             ("thigh_R", (-0.13, 0.10, 0.86), "hips"), ("shin_R", (-0.18, -0.02, 0.46), "thigh_R")]
    bones += [("Scrap%d" % i, tuple(top), "Hotte") for i in range(1, 6)]
    rig = be.make_rig(bones)
    rest = {}
    idle = {"torso": (4, 0, 0), "hips@loc": (0, 0, -0.03), "head": (-6, 16, 0), "Hotte": (-2, 0, 2), "arm_R": (4, 0, 0), "rag": (3, 0, 0)}
    idle2 = {"torso": (1, 4, 0), "head": (4, -18, 0), "Hotte": (1, 0, -2), "arm_R": (-3, 0, 0)}

    def trudge(ph):
        return {"hips@loc": (0.02 * ph, 0, -0.05), "hips": (4, 7 * ph, 0), "torso": (6, -5 * ph, 4 * ph), "head": (-6, 0, 0), "Hotte": (3, 0, -5 * ph), "rag": (-14, 0, 0),
                "thigh_L": (-32 * ph, 0, 0), "shin_L": (12 if ph > 0 else 34, 0, 0), "thigh_R": (32 * ph, 0, 0), "shin_R": (34 if ph > 0 else 12, 0, 0),
                "arm_R": (12 * ph, 0, 0), "forearm_R": (-16, 0, 0), "Croc": (-10 * ph, 0, 0)}

    def trudge_up(ph):
        return mixed(trudge(ph), {"hips@loc": (0.03 * ph, 0, 0.02), "Hotte": (-3, 0, 3 * ph), "thigh_L": (-8 * ph, 0, 0), "thigh_R": (8 * ph, 0, 0),
                                  "shin_L": (44 if ph < 0 else 14, 0, 0), "shin_R": (44 if ph > 0 else 14, 0, 0)})
    brace = {"thigh_L": (-30, 0, 0), "shin_L": (34, 0, 0), "thigh_R": (14, 0, 0), "shin_R": (22, 0, 0)}
    raise_ = mixed(brace, {"hips@loc": (0, -0.06, -0.08), "hips": (0, -16, 0), "torso": (-14, -26, 0), "head": (6, 30, 0), "arm_R": (-70, 0, -50), "forearm_R": (-10, 0, -20), "Croc": (46, 0, 0), "Hotte": (6, 0, 4)})
    raise2 = mixed(raise_, {"torso": (-18, -32, 0), "arm_R": (-84, 0, -58), "Croc": (56, 0, 0)})
    rake = mixed(brace, {"hips@loc": (0, 0.16, -0.14), "hips": (6, 4, 0), "torso": (16, 12, 0), "head": (-16, -10, 0), "arm_R": (-66, 0, -6), "forearm_R": (-6, 0, 0), "Croc": (102, 0, 0), "Hotte": (-8, 0, -4)})
    drag = mixed(brace, {"hips@loc": (0, 0.04, -0.12), "hips": (4, 20, 0), "torso": (12, 40, 0), "head": (-12, -28, 0), "arm_R": (-16, 0, 14), "forearm_R": (-30, 0, 0), "Croc": (84, 0, 0)})
    # Déverse : il ploie, puis plonge en avant ; la hotte lui passe par-dessus la tête
    sink = mixed(brace, {"hips@loc": (0, -0.10, -0.16), "torso": (-22, 0, 0), "head": (14, 0, 0), "Hotte": (-10, 0, 0), "arm_L": (-24, 0, 0), "arm_R": (30, 0, -14)})
    sink2 = mixed(sink, {"hips@loc": (0, -0.13, -0.20), "torso": (-27, 0, 0), "Hotte": (-13, 0, 0)})
    dump = mixed(brace, {"hips@loc": (0, 0.14, -0.14), "torso": (46, 0, 0), "head": (-26, 0, 0), "Hotte": (52, 0, 0), "Hotte@loc": (0, 0.10, 0.22), "arm_L": (-50, 0, -10), "arm_R": (30, 0, -30)})
    dump2 = mixed(dump, {"torso": (42, 0, 0), "Hotte": (58, 0, 5)})
    hit = {"torso": (-12, 8, 0), "hips@loc": (0, -0.05, -0.02), "head": (-18, 0, 8), "Hotte": (-9, 0, 6), "arm_R": (16, 0, -12)}
    knee = {"hips@loc": (0, 0.04, -0.36), "torso": (14, 0, 0), "head": (20, 0, 0), "thigh_L": (-60, 0, 0), "shin_L": (112, 0, 0), "thigh_R": (-54, 0, 0), "shin_R": (108, 0, 0), "arm_R": (-20, 0, -20), "Hotte": (8, 0, 0)}
    # Mort : écrasé par sa charge
    crushed = {"hips@loc": (0, 0.10, -0.62), "hips": (50, 0, 0), "torso": (34, 0, 5), "head": (-78, 16, 0), "thigh_L": (-104, 0, 12), "shin_L": (126, 0, 0), "thigh_R": (-96, 0, -16), "shin_R": (128, 0, 0),
               "arm_L": (-128, 0, 34), "arm_R": (-140, 0, -20), "Croc": (-34, 0, 0), "Hotte": (-8, 10, -14), "rag": (4, 0, 0)}
    clips = {
        "idle": (2.4, [(0, rest), (0.35, idle), (0.7, idle2), (1, rest)]),
        "move": (0.86, [(0, trudge(1)), (0.25, trudge_up(1)), (0.5, trudge(-1)), (0.75, trudge_up(-1)), (1, trudge(1))]),
        "attack_windup": (0.7, [(0, rest), (0.6, raise_), (1, raise2)]),
        "attack": (0.85, [(0, raise2), (0.12, rake), (0.3, rake), (0.5, drag), (1, rest)]),
        "dump_windup": (1.0, [(0, rest), (0.6, sink), (1, sink2)]),
        "dump": (1.2, [(0, sink2), (0.14, dump), (0.22, dump2), (0.30, dump), (0.38, dump2), (0.6, dump), (1, rest)]),
        "hit": (0.32, [(0, rest), (0.3, hit), (1, rest)]),
        "death": (1.2, [(0, rest), (0.16, hit), (0.42, knee), (0.74, crushed), (0.82, mixed(crushed, {"Hotte": (-14, 10, -10)})), (1, crushed)]),
    }
    return B, rig, clips


BUILDS = {"arpenteur": build_arpenteur, "bourdon": build_bourdon, "glaneur": build_glaneur}


def grounded(add_clips):
    """Remonte ou descend le bassin de chaque pose clé pour que le corps touche le sol sans y entrer. Les bras, le croc et
    ce qui pend ne comptent pas : c'est leur pose qu'il faut corriger, elle est signalée."""
    def lowest(rig, pose, free):
        for pb in rig.pose.bones:
            pb.rotation_mode, pb.location, pb.rotation_quaternion = "QUATERNION", (0, 0, 0), (1, 0, 0, 0)
        for key, v in pose.items():
            bone, _, chan = key.partition("@")
            if chan == "loc":
                rig.pose.bones[bone].location = (v[0], v[2], v[1])
            elif not chan:
                rig.pose.bones[bone].rotation_quaternion = be.local_quat(*v)
        bpy.context.view_layer.update()
        body = next(o for o in rig.children if o.type == "MESH")
        names = [g.name for g in body.vertex_groups]
        posed = body.evaluated_get(bpy.context.evaluated_depsgraph_get()).data
        z, tips = {}, {}
        for v, flat in zip(posed.vertices, body.data.vertices):
            bone, at = names[flat.groups[0].group], body.matrix_world @ v.co
            if at.z < z.get(bone, 9.0):
                z[bone], tips[bone] = at.z, (at.x, at.y)
        return min(h for b, h in z.items() if b not in free), min((h, b) for b, h in z.items()), tips

    def halfway(a, b):
        return {k: tuple((p + q) / 2 for p, q in zip(a.get(k, (0, 0, 0)), b.get(k, (0, 0, 0)))) for k in {*a, *b}}

    def tween(a, b, k):
        return {q: tuple(m + (n - m) * k for m, n in zip(a.get(q, (0, 0, 0)), b.get(q, (0, 0, 0)))) for q in {*a, *b}}

    def add(rig, clips, interp=None):
        rest = lowest(rig, {}, ())[2]
        for name, (length, keys) in clips.items():
            free = ("arm_L", "arm_R", "forearm_L", "forearm_R", "Croc", "Clapper", "Rope", "Wheel", "Rag", "Chain", "Plumb")
            out = []
            compass = name == "move" and "leg_L" in rig.pose.bones
            if compass:   # une clé toutes les images : la pointe plantée recule tout droit, à vitesse constante
                keys = [(a + (b - a) * k / 8, tween(p, q, k / 8)) for (a, p), (b, q) in zip(keys, keys[1:]) for k in range(8)] + keys[-1:]
                span = {}
                for bone, t0 in (("leg_L", 0.0), ("leg_R", 0.5)):
                    span[bone] = [lowest(rig, next(p for t, p in keys if abs(t - at) < 1e-6), free)[2][bone] for at in (t0, t0 + 0.5)]
                both = lowest(rig, next(p for t, p in keys if abs(t - 0.5) < 1e-6), free)[2]
                half = abs(both["leg_L"][0] - both["leg_R"][0]) / 2   # l'écart des pointes au relais : le bassin ne saute pas d'un appui à l'autre
            elif name == "move":   # la jambe tourne d'une pose à l'autre : son bout décrit un arc, le bassin doit le suivre
                keys = [k for (t0, a), (t1, b) in zip(keys, keys[1:]) for k in ((t0, a), ((t0 + t1) / 2, halfway(a, b)))] + keys[-1:]
            for t, pose in keys:
                low, worst, tips = lowest(rig, pose, free)
                x, y, z = pose.get("hips@loc", (0, 0, 0))
                if compass:   # il pivote autour de la pointe plantée, pas autour de lui-même
                    bone, k = ("leg_L", t * 2) if t <= 0.5 else ("leg_R", t * 2 - 1)
                    first, last = span[bone]
                    x -= tips[bone][0] - math.copysign(half, rest[bone][0])
                    y += tips[bone][1] - (first[1] + (last[1] - first[1]) * k)   # l'avant est -Y
                out.append((t, {**pose, "hips@loc": (x, y, z - low)}))
                if worst[0] - min(low, 0) < -0.06:
                    print("SOUS LE SOL %s %.2f : %s à %.2f m" % (name, t, worst[1], worst[0] - low))
            clips[name] = (length, out)
        for pb in rig.pose.bones:
            pb.location, pb.rotation_quaternion = (0, 0, 0), (1, 0, 0, 0)
        # Le compas marche comme un métronome : la pointe plantée recule à vitesse constante, sinon elle patine
        add_clips(rig, clips, interp or ({"move": {"*": "LINEAR"}} if "leg_L" in rig.pose.bones else None))
    return add


def light_up(path, paint=None):
    """Le maître d'Unreal multiplie la lueur par une texture (noire par défaut) : la matière « lueur » reçoit une image
    blanche, sa couleur reste dans les facteurs."""
    import json
    import struct
    import tempfile
    from glb_add_relief import CHUNK_BIN, CHUNK_JSON, GLB_MAGIC, add_image, pad4, read_glb
    gltf, binary = read_glb(path)
    white = bpy.data.images.new("blanc", 8, 8, alpha=False)
    white.generated_color = (1, 1, 1, 1)
    with tempfile.TemporaryDirectory() as folder:
        white.filepath_raw, white.file_format = os.path.join(folder, "blanc.png"), "PNG"
        white.save()
        if paint:   # une lueur peinte (dégradé, veines) plutôt qu'un aplat
            paint(white.filepath_raw)
        binary, index = add_image(gltf, binary, white.filepath_raw, "blanc")
    for mat in gltf["materials"]:
        if mat["name"].endswith("_lueur"):
            mat["emissiveTexture"] = {"index": index}
            mat["pbrMetallicRoughness"]["baseColorTexture"] = {"index": index}
    binary = pad4(binary)
    gltf["buffers"][0]["byteLength"] = len(binary)
    js = pad4(json.dumps(gltf, separators=(",", ":")).encode("utf-8"), b" ")
    with open(path, "wb") as f:
        f.write(struct.pack("<III", GLB_MAGIC, 2, 28 + len(js) + len(binary)))
        f.write(struct.pack("<II", len(js), CHUNK_JSON) + js + struct.pack("<II", len(binary), CHUNK_BIN) + binary)


def main():
    args = sys.argv[1:]
    shots = args[args.index("--preview") + 1:] if "--preview" in args else None
    wanted = [a for a in args if a in BUILDS] or list(BUILDS)
    be.add_clips = grounded(be.add_clips)
    for key in wanted:
        bpy.ops.wm.read_factory_settings(use_empty=True)
        ep._IMAGES.clear()
        bpy.context.scene.render.fps = be.FPS
        B, rig, clips = BUILDS[key]()
        if shots is not None:
            forge.preview(B, rig, clips, shots or ["face@", "dos@"], size_px=560, samples=8)
        else:
            path = os.path.join(OUT, "enm_%s.glb" % key)
            be.finish(B, rig, clips, path)
            light_up(path)


if __name__ == "__main__":
    main()
