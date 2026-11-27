"""Nature du Radôme 12 (2026-11-26), d'après la planche design/art/PNG/arene_radome_12_jour.png : rochers sculptés,
touffes d'herbe sèche, plaques de neige (semés par le jeu autour de la piste), et la chaîne de montagnes du fond
(anneau de relief à crêtes d'érosion, neige portée par le shader du jeu).

- env_radome_nature.glb : rocher_1 … rocher_8 (≈ 500-1 000 triangles, lissés, strates), touffe_1 … touffe_3, neige_1 … neige_3,
  chacun centré à l'origine, posé au sol.
- env_radome_montagnes.glb : un anneau de relief (rayon intérieur 650 m, extérieur 1 150 m).
Lancement : python3 tools/blender/radome/build_nature.py
"""
import math
import os
import random
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import bpy  # noqa: E402
import bmesh  # noqa: E402
from mathutils import Vector, noise  # noqa: E402

from kit import OUT, reset  # noqa: E402


def _mat(ob, name):
    ob.data.materials.append(bpy.data.materials[name])


def rock(index, seed):
    """Rocher : icosphère déformée par un bruit à crêtes, aplatie, base enfouie, facettes nettes."""
    random.seed(seed)
    bpy.ops.mesh.primitive_ico_sphere_add(subdivisions=4, radius=1.0)
    ob = bpy.context.active_object
    ob.name = f"rocher_{index}"
    off = Vector((random.random() * 50, random.random() * 50, random.random() * 50))
    sx, sy, sz = 1.0 + random.random() * 0.8, 0.8 + random.random() * 0.6, 0.45 + random.random() * 0.35
    for v in ob.data.vertices:
        p = v.co.copy()
        n = noise.multi_fractal(p * 1.3 + off, 0.9, 2.1, 4)
        ridge = 1.0 - abs(noise.noise(p * 2.7 + off))
        r = 0.75 + 0.35 * n + 0.18 * ridge
        q = p * r
        q.x *= sx
        q.y *= sy
        q.z = max(q.z * sz, -0.25)
        # pans de cassure : aplatit les points proches de quelques plans tirés au hasard
        v.co = q
    for _ in range(3):
        nrm = Vector((random.uniform(-1, 1), random.uniform(-1, 1), random.uniform(-0.2, 1))).normalized()
        d = random.uniform(0.55, 0.8)
        for v in ob.data.vertices:
            k = v.co.dot(nrm)
            if k > d:
                v.co -= nrm * (k - d)
    # Strates : légère ondulation horizontale (roche sédimentaire usée par le gel)
    for v in ob.data.vertices:
        v.co.z += 0.04 * math.sin(v.co.z * 9.0 + noise.noise(v.co * 2.0 + off) * 3.0)
    dec = ob.modifiers.new("dec", "DECIMATE")
    dec.ratio = 0.4
    bpy.ops.object.modifier_apply(modifier="dec")
    for p in ob.data.polygons:
        p.use_smooth = True
    # lissage par angle : arêtes vives gardées au-delà de 50°
    ob.data.set_sharp_from_angle(angle=math.radians(50.0)) if hasattr(ob.data, "set_sharp_from_angle") else None
    _mat(ob, "roche")
    return ob


def tuft(index, seed):
    """Touffe d'herbe sèche : brins triangulaires courbés, en éventail (géométrie, sans transparence)."""
    random.seed(seed)
    bm = bmesh.new()
    blades = 14 + index * 4
    for _ in range(blades):
        a = random.uniform(0, math.tau)
        r0 = random.uniform(0.0, 0.18)
        h = random.uniform(0.25, 0.55)
        lean = random.uniform(0.15, 0.45)
        w = random.uniform(0.02, 0.035)
        base = Vector((math.cos(a) * r0, math.sin(a) * r0, 0))
        out = Vector((math.cos(a), math.sin(a), 0))
        side = Vector((-math.sin(a), math.cos(a), 0)) * w
        mid = base + out * lean * 0.4 * h + Vector((0, 0, h * 0.55))
        tip = base + out * lean * h + Vector((0, 0, h))
        v = [bm.verts.new(base - side), bm.verts.new(base + side), bm.verts.new(mid + side * 0.6),
             bm.verts.new(mid - side * 0.6), bm.verts.new(tip)]
        bm.faces.new((v[0], v[1], v[2], v[3]))
        bm.faces.new((v[3], v[2], v[4]))
    me = bpy.data.meshes.new(f"touffe_{index}")
    bm.to_mesh(me)
    bm.free()
    ob = bpy.data.objects.new(f"touffe_{index}", me)
    bpy.context.collection.objects.link(ob)
    _mat(ob, "herbe")
    return ob


def snow(index, seed):
    """Plaque de neige : disque irrégulier, bombé, bord aminci."""
    random.seed(seed)
    bm = bmesh.new()
    seg = 24
    rings = 4
    center = bm.verts.new((0, 0, 0.06))
    prev = None
    first_ring = []
    rr = [1.0 + 0.35 * noise.noise(Vector((math.cos(math.tau * i / seg) * 1.5, math.sin(math.tau * i / seg) * 1.5, seed)))
          for i in range(seg)]
    sx, sy = random.uniform(1.2, 2.4), random.uniform(0.8, 1.6)
    for k in range(1, rings + 1):
        t = k / rings
        ring = []
        for i in range(seg):
            a = math.tau * i / seg
            r = rr[i] * t
            ring.append(bm.verts.new((math.cos(a) * r * sx, math.sin(a) * r * sy, 0.06 * (1 - t * t) + 0.005)))
        if prev is None:
            for i in range(seg):
                bm.faces.new((center, ring[i], ring[(i + 1) % seg]))
        else:
            for i in range(seg):
                bm.faces.new((prev[i], ring[i], ring[(i + 1) % seg], prev[(i + 1) % seg]))
        prev = ring
    me = bpy.data.meshes.new(f"neige_{index}")
    bm.to_mesh(me)
    bm.free()
    ob = bpy.data.objects.new(f"neige_{index}", me)
    bpy.context.collection.objects.link(ob)
    _mat(ob, "neige")
    return ob


def mountains():
    """Anneau de relief : bruit à crêtes (« ridged multifractal ») + vallées, plus haut au milieu de l'anneau."""
    bm = bmesh.new()
    cols, rows = 360, 28
    inner, outer = 650.0, 1150.0
    grid = []
    for j in range(rows + 1):
        v = j / rows
        row = []
        for i in range(cols):
            a = math.tau * i / cols
            r = inner + (outer - inner) * v
            p = Vector((math.cos(a) * r, math.sin(a) * r, 0)) * 0.004
            ridge = noise.ridged_multi_fractal(p, 1.0, 2.0, 6, 1.0, 2.0)
            hill = noise.multi_fractal(p * 0.5 + Vector((7, 3, 1)), 0.8, 2.0, 4)
            env = math.sin(v * math.pi) ** 0.7
            h = (ridge * 120.0 + hill * 60.0) * env
            if v < 0.08:
                h *= v / 0.08
            row.append(bm.verts.new((math.cos(a) * r, math.sin(a) * r, max(h, 0.0) - 3.0)))
        grid.append(row)
    for j in range(rows):
        for i in range(cols):
            a, b = grid[j][i], grid[j][(i + 1) % cols]
            c, d = grid[j + 1][(i + 1) % cols], grid[j + 1][i]
            bm.faces.new((a, d, c, b))
    me = bpy.data.meshes.new("montagnes")
    bm.to_mesh(me)
    bm.free()
    ob = bpy.data.objects.new("montagnes", me)
    bpy.context.collection.objects.link(ob)
    _mat(ob, "roche")
    for p in me.polygons:
        p.use_smooth = True
    return ob


def export(path):
    bpy.ops.object.select_all(action="SELECT")
    tris = sum(len(p.vertices) - 2 for ob in bpy.data.objects for p in ob.data.polygons)
    os.makedirs(OUT, exist_ok=True)
    bpy.ops.export_scene.gltf(filepath=path, export_format="GLB", export_apply=True, export_yup=True)
    print("MODULE", os.path.basename(path), "triangles", tris)


if __name__ == "__main__":
    reset()
    for k in range(8):
        rock(k + 1, 11 + k * 7)
    for k in range(3):
        tuft(k + 1, 5 + k)
    for k in range(3):
        snow(k + 1, 3 + k)
    export(os.path.join(OUT, "env_radome_nature.glb"))
    reset()
    mountains()
    export(os.path.join(OUT, "env_radome_montagnes.glb"))
