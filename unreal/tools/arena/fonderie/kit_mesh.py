"""Outils de maillage du kit de la Fonderie (Python de Blender, `pip install bpy`).

Repère d'un module, comme `BSArenaSpace::SidePointGodot` : x le long du mur, y vers le haut, z vers l'extérieur depuis la face
du muret (mètres). L'export glTF le garde tel quel ; Unreal l'importe en X = x, Y = z, Z = y (×100).

Couleurs de sommet lues par M_FonderieKit (blanc = aucun effet, donc un import sans couleurs reste correct) :
  R = occlusion (1 ouvert), G = 1 - usure des arêtes, B = 1 - mousse et crasse, A = variation propre à la pièce.
"""
import math
import random

import bmesh
import bpy
import numpy as np
from mathutils import Matrix, Vector
from mathutils.bvhtree import BVHTree


def V(x, y, z):
    """Point du module (x, y haut, z dehors) → Blender (Z haut)."""
    return Vector((x, -z, y))


class Kit:
    """Un module : des primitives rangées par matière dans un seul bmesh."""

    def __init__(self, name, seed=1):
        self.name = name
        self.rng = random.Random(seed * 7919 + sum(map(ord, name)))
        self.bm = bmesh.new()
        self.mats = []
        self.edge = self.bm.faces.layers.int.new("usure")
        self.part = self.bm.faces.layers.int.new("piece")
        self.fixed = self.bm.faces.layers.int.new("uvfixe")   # 1 : uv de la face déjà posées ; 2 : uv du monde sans décalage
        self.uv = self.bm.loops.layers.uv.new("UVMap")
        self.count = 0
        self.posees = set()   # pièces minces posées à plat : sans ombre cuite sur ce qu'elles couvrent (une dalle n'a que ses coins pour la porter)

    # --- bas niveau -------------------------------------------------------------------------------------------------
    def mat(self, name):
        if name not in self.mats:
            self.mats.append(name)
        return self.mats.index(name)

    def _close(self, geom_faces, mat, bevel=0.0, seg=1, fixed=0, sharp=30.0):
        """Matière, chanfrein des arêtes vives, numéro de pièce."""
        self.count += 1
        i = self.mat(mat)
        faces = [f for f in geom_faces if f.is_valid]
        for f in faces:
            f.material_index = i
            f[self.part] = self.count
            f[self.fixed] = fixed
            f.smooth = True
        if bevel > 0.0:
            edges = set()
            for f in faces:
                for e in f.edges:
                    if len(e.link_faces) == 2 and e.calc_face_angle(0.0) > math.radians(sharp):
                        edges.add(e)
            if edges:
                r = bmesh.ops.bevel(self.bm, geom=list(edges), offset=bevel, offset_type="OFFSET", segments=seg, profile=0.6,
                                    affect="EDGES", clamp_overlap=True, material=-1)
                for f in r["faces"]:
                    f[self.edge] = 1
                    f[self.part] = self.count
                    f[self.fixed] = fixed
                    f.material_index = i
                    f.smooth = True
        return self.count

    def hull(self, mat, bottom, top, bevel=0.0, seg=1, fixed=0):
        """Prisme entre deux contours de même nombre de points (listes de V)."""
        n = len(bottom)
        a = [self.bm.verts.new(p) for p in bottom]
        b = [self.bm.verts.new(p) for p in top]
        faces = [self.bm.faces.new(a[::-1]), self.bm.faces.new(b)]
        for k in range(n):
            faces.append(self.bm.faces.new((a[k], a[(k + 1) % n], b[(k + 1) % n], b[k])))
        bmesh.ops.recalc_face_normals(self.bm, faces=faces)
        return self._close(faces, mat, bevel, seg, fixed)

    # --- volumes ----------------------------------------------------------------------------------------------------
    def box(self, mat, c, s, bevel=0.02, rot=(0, 0, 0), seg=1, taper=1.0, jitter=0.0, fixed=0):
        """Boîte : centre c, taille s (x, y, z), rotations en degrés autour de x, y, z ; taper = largeur du haut."""
        m = Matrix.Rotation(math.radians(rot[1]), 3, "Z") @ Matrix.Rotation(math.radians(rot[0]), 3, "X") @ Matrix.Rotation(math.radians(-rot[2]), 3, "Y")
        pts = []
        for y in (-0.5, 0.5):
            k = taper if y > 0 else 1.0
            ring = []
            for x, z in ((-0.5, -0.5), (0.5, -0.5), (0.5, 0.5), (-0.5, 0.5)):
                p = V(x * s[0] * k, y * s[1], z * s[2] * k)
                if jitter:
                    p += Vector((self.rng.uniform(-jitter, jitter), self.rng.uniform(-jitter, jitter), self.rng.uniform(-jitter, jitter)))
                ring.append(V(*c) + m @ p)
            pts.append(ring)
        return self.hull(mat, pts[0], pts[1], min(bevel, min(s) * 0.45), seg, fixed)

    def beam(self, mat, a, b, w, h, bevel=0.01, up=(0, 1, 0)):
        """Barre de section w × h entre deux points."""
        pa, pb = V(*a), V(*b)
        d = (pb - pa).normalized()
        u = V(*up)
        side = d.cross(u)
        if side.length < 1e-4:
            side = d.cross(Vector((1, 0, 0)))
        side.normalize()
        u = side.cross(d).normalized()
        ring = [(-w / 2, -h / 2), (w / 2, -h / 2), (w / 2, h / 2), (-w / 2, h / 2)]
        return self.hull(mat, [pa + side * x + u * y for x, y in ring], [pb + side * x + u * y for x, y in ring], bevel)

    def ibeam(self, mat, a, b, w, h, t=0.03, up=(0, 1, 0)):
        """Profilé en I : âme et deux ailes."""
        u = np.array(up, float)
        pa, pb = np.array(a, float), np.array(b, float)
        self.beam(mat, a, b, t, h - t, 0.006, up)
        for s in (-1, 1):
            o = u * s * (h - t) / 2
            self.beam(mat, pa + o, pb + o, w, t, 0.008, up)

    def lathe(self, mat, base, axis, profile, seg=24, bevel=0.0, caps=True, start=0.0):
        """Solide de révolution : profil [(rayon, hauteur)] le long de axis depuis base."""
        o, d = V(*base), V(*axis).normalized()
        ref = Vector((0, 0, 1)) if abs(d.z) < 0.9 else Vector((1, 0, 0))
        e1 = d.cross(ref).normalized()
        e2 = d.cross(e1).normalized()
        rings = []
        for r, h in profile:
            rings.append([self.bm.verts.new(o + d * h + (e1 * math.cos(start + 2 * math.pi * k / seg) + e2 * math.sin(start + 2 * math.pi * k / seg)) * max(r, 1e-3))
                          for k in range(seg)])
        faces = []
        for a, b in zip(rings, rings[1:]):
            for k in range(seg):
                faces.append(self.bm.faces.new((a[k], a[(k + 1) % seg], b[(k + 1) % seg], b[k])))
        if caps:
            faces.append(self.bm.faces.new(rings[0][::-1]))
            faces.append(self.bm.faces.new(rings[-1]))
        bmesh.ops.recalc_face_normals(self.bm, faces=faces)
        return self._close(faces, mat, bevel, 1, 0, 40.0)

    def cyl(self, mat, a, b, r, seg=20, bevel=0.012, r2=None):
        a, b = np.array(a, float), np.array(b, float)
        d = b - a
        return self.lathe(mat, a, d, [(r, 0.0), (r if r2 is None else r2, float(np.linalg.norm(d)))], seg, bevel)

    def pipe(self, mat, pts, r, seg=16, bend=None, collar=None, collar_mat=None):
        """Conduite coudée : segments droits, coudes en arc, brides aux coudes et aux bouts."""
        bend = bend or r * 2.2
        P = [np.array(p, float) for p in pts]
        path, joints = [P[0]], [(P[0], P[1] - P[0])]
        for k in range(1, len(P) - 1):
            d0, d1 = P[k] - P[k - 1], P[k + 1] - P[k]
            l0, l1 = np.linalg.norm(d0), np.linalg.norm(d1)
            d0, d1 = d0 / l0, d1 / l1
            c = min(bend, l0 * 0.48, l1 * 0.48)
            s, e = P[k] - d0 * c, P[k] + d1 * c
            joints += [(s, d0), (e, d1)]
            for t in np.linspace(0, 1, 7):
                path.append((1 - t) ** 2 * s + 2 * t * (1 - t) * P[k] + t * t * e)
        path.append(P[-1])
        joints.append((P[-1], P[-1] - P[-2]))
        # balayage à repère transporté
        pv = [V(*p) for p in path]
        rings, normal = [], None
        for k, p in enumerate(pv):
            d = (pv[min(k + 1, len(pv) - 1)] - pv[max(k - 1, 0)]).normalized()
            if normal is None:
                ref = Vector((0, 0, 1)) if abs(d.z) < 0.9 else Vector((1, 0, 0))
                normal = d.cross(ref).normalized()
            normal = (normal - d * normal.dot(d)).normalized()
            other = d.cross(normal)
            rings.append([self.bm.verts.new(p + (normal * math.cos(2 * math.pi * j / seg) + other * math.sin(2 * math.pi * j / seg)) * r) for j in range(seg)])
        faces = [self.bm.faces.new((a[j], a[(j + 1) % seg], b[(j + 1) % seg], b[j])) for a, b in zip(rings, rings[1:]) for j in range(seg)]
        faces += [self.bm.faces.new(rings[0][::-1]), self.bm.faces.new(rings[-1])]
        bmesh.ops.recalc_face_normals(self.bm, faces=faces)
        self._close(faces, mat)
        cr = collar if collar is not None else r * 1.32
        if cr > 0:
            for p, d in joints:
                self.flange(collar_mat or mat, p, d, cr, r * 0.42)

    def flange(self, mat, p, d, r, t, bolts=8):
        """Bride boulonnée centrée en p, axe d."""
        p, d = np.array(p, float), np.array(d, float)
        d = d / np.linalg.norm(d)
        self.lathe(mat, p - d * t / 2, d, [(r, 0), (r, t)], 20, min(0.012, t * 0.3))
        self.bolt_ring(mat, p + d * t / 2, d, r * 0.86, bolts, max(0.012, r * 0.09))

    def bolt(self, mat, p, d, r, hexa=True):
        p, d = np.array(p, float), np.array(d, float)
        if hexa:
            self.lathe(mat, p, d, [(r, 0), (r, r * 0.7), (r * 0.72, r * 1.0)], 6)
        else:
            self.lathe(mat, p, d, [(r, 0), (r * 0.8, r * 0.45), (r * 0.35, r * 0.68)], 7)

    def bolt_ring(self, mat, c, d, r, n, br, hexa=True, start=0.0):
        c, d = np.array(c, float), np.array(d, float)
        d = d / np.linalg.norm(d)
        ref = np.array([0, 1.0, 0]) if abs(d[1]) < 0.9 else np.array([1.0, 0, 0])
        e1 = np.cross(d, ref)
        e1 /= np.linalg.norm(e1)
        e2 = np.cross(d, e1)
        for k in range(n):
            a = start + 2 * math.pi * k / n
            self.bolt(mat, c + (e1 * math.cos(a) + e2 * math.sin(a)) * r, d, br, hexa)

    def rivets(self, mat, a, b, d, step, r):
        """Ligne de rivets de a à b, têtes tournées vers d."""
        a, b = np.array(a, float), np.array(b, float)
        n = max(int(np.linalg.norm(b - a) / step), 1)
        for k in range(n + 1):
            self.bolt(mat, a + (b - a) * k / n, d, r, False)

    def blob(self, mat, c, r, squash=0.7, rough=0.25):
        """Bloc irrégulier (braise, gravat, scorie)."""
        g = bmesh.ops.create_icosphere(self.bm, subdivisions=1, radius=1.0)
        q = Matrix.Rotation(self.rng.uniform(0, 6.28), 3, "Z") @ Matrix.Rotation(self.rng.uniform(0, 3.1), 3, "X")
        faces = set()
        for v in g["verts"]:
            k = 1.0 + self.rng.uniform(-rough, rough)
            p = q @ (v.co * k)
            v.co = V(*c) + Vector((p.x * r, p.y * r, p.z * r * squash))
            faces.update(v.link_faces)
        self._close(list(faces), mat, 0.0)
        for f in faces:
            f.smooth = False

    def quad(self, mat, pts, uvs, smooth=False):
        """Face simple à uv imposées (gueule, vapeur)."""
        f = self.bm.faces.new([self.bm.verts.new(V(*p)) for p in pts])
        self._close([f], mat, fixed=1)
        for loop, uv in zip(f.loops, uvs):
            loop[self.uv].uv = uv
        f.smooth = smooth
        return f

    def join(self, other_obj, rename):
        """Ajoute un objet Blender déjà fait (modèles du jeu Godot) ; rename(nom de matière) → matière du kit."""
        me = other_obj.data
        before = len(self.bm.faces)
        tmp = bmesh.new()
        tmp.from_mesh(me)
        tmp.transform(other_obj.matrix_world)
        islands = {}
        vm = {v.index: self.bm.verts.new(v.co) for v in tmp.verts}
        self.count += 1
        base = self.count
        for f in tmp.faces:
            try:
                g = self.bm.faces.new([vm[v.index] for v in f.verts])
            except ValueError:
                continue
            g.material_index = self.mat(rename(me.materials[f.material_index].name if me.materials else other_obj.name))
            g.smooth = f.smooth
            g[self.part] = base + (f.index // 40) % 7
        tmp.free()
        return len(self.bm.faces) - before

    # --- finition ---------------------------------------------------------------------------------------------------
    def grid_cut(self, step, mats=None):
        """Coupe les grandes faces par des plans réguliers : l'occlusion et la crasse par sommet ont assez de points."""
        idx = None if mats is None else {self.mat(m) for m in mats}
        faces = [f for f in self.bm.faces if (idx is None or f.material_index in idx) and f[self.fixed] != 1]
        if not faces:
            return
        co = np.array([v.co[:] for f in faces for v in f.verts])
        lo, hi = co.min(0), co.max(0)
        for axis in range(3):
            n = Vector([1.0 if a == axis else 0.0 for a in range(3)])
            x = math.floor(lo[axis] / step) * step + step
            while x < hi[axis] - 1e-3:
                sel = []
                for f in self.bm.faces:
                    if (idx is None or f.material_index in idx) and f[self.fixed] != 1:
                        c = [v.co[axis] for v in f.verts]
                        if min(c) < x - 0.02 and max(c) > x + 0.02 and max(c) - min(c) > step * 0.8:
                            sel.append(f)
                if sel:
                    geom = set(sel)
                    for f in sel:
                        geom.update(f.edges)
                        geom.update(f.verts)
                    bmesh.ops.bisect_plane(self.bm, geom=list(geom), dist=1e-5, plane_co=n * x, plane_no=n)
                x += step

    def finish(self, ground=True, moss=0.0, moss_top=1.2, ao_dist=1.6, rays=20, moss_mats=("Pierre", "Dalle", "PierreSombre"),
               raw=False):
        """uv en mètres, occlusion, usure, mousse ; retourne l'objet Blender."""
        bm = self.bm
        if raw:   # grains : uv et couleurs déjà posées
            me = bpy.data.meshes.new(self.name)
            bm.to_mesh(me)
            for name in self.mats:
                me.materials.append(bpy.data.materials.get(name) or bpy.data.materials.new(name))
            me.color_attributes.active_color = me.color_attributes["Color"]
            for a in ("usure", "piece", "uvfixe"):
                if a in me.attributes:
                    me.attributes.remove(me.attributes[a])
            ob = bpy.data.objects.new(self.name, me)
            bpy.context.scene.collection.objects.link(ob)
            bm.free()
            return ob
        bmesh.ops.triangulate(bm, faces=[f for f in bm.faces if len(f.verts) > 4])
        bm.normal_update()
        bm.verts.ensure_lookup_table()
        rng = self.rng
        # uv : projection sur la face la plus proche, décalage propre à chaque pièce (deux pièces voisines ne se répètent pas)
        off = {}
        for f in bm.faces:
            if f[self.fixed] == 1:
                continue
            pid = f[self.part]
            if pid not in off:
                off[pid] = (0.0, 0.0) if f[self.fixed] == 2 else (rng.uniform(0, 9), rng.uniform(0, 9))
            o = off[pid]
            n = f.normal
            ax = max(range(3), key=lambda a: abs(n[a]))
            for loop in f.loops:
                p = loop.vert.co
                uv = (p.y, p.z) if ax == 0 else ((p.x, p.z) if ax == 1 else (p.x, p.y))
                loop[self.uv].uv = (uv[0] + o[0], -uv[1] + o[1])
        # occlusion : rayons cosinus depuis chaque coin (sommet, normale de la face lissée)
        verts = [v.co.copy() for v in bm.verts]
        polys = [[v.index for v in f.verts] for f in bm.faces if f[self.part] not in self.posees]
        if ground:
            b = len(verts)
            verts += [Vector((-60, -60, -0.002)), Vector((60, -60, -0.002)), Vector((60, 60, -0.002)), Vector((-60, 60, -0.002))]
            polys.append([b, b + 1, b + 2, b + 3])
        tree = BVHTree.FromPolygons(verts, polys)
        dirs = []
        for k in range(rays):
            u, v = (k + 0.5) / rays, (k * 0.618034) % 1.0
            r, t = math.sqrt(u), 2 * math.pi * v
            dirs.append((r * math.cos(t), r * math.sin(t), math.sqrt(1 - u)))
        cache = {}

        def occlusion(p, n):
            key = (round(p.x, 3), round(p.y, 3), round(p.z, 3), round(n.x, 1), round(n.y, 1), round(n.z, 1))
            if key in cache:
                return cache[key]
            t = n.orthogonal().normalized()
            b = n.cross(t)
            o = p + n * 0.012
            s = 0.0
            for d in dirs:
                hit = tree.ray_cast(o, t * d[0] + b * d[1] + n * d[2], ao_dist)
                s += 1.0 if hit[0] is None else min(hit[3] / ao_dist, 1.0) ** 1.0
            cache[key] = s / rays
            return cache[key]

        me = bpy.data.meshes.new(self.name)
        tone = {}
        colors = []
        moss_idx = {self.mats.index(m) for m in moss_mats if m in self.mats}
        for f in bm.faces:
            pid = f[self.part]
            if pid not in tone:
                tone[pid] = rng.random()
            c = f.calc_center_median()
            for loop in f.loops:
                p = loop.vert.co
                q = p.lerp(c, 0.12)
                ao = occlusion(q, f.normal)
                wear = 1.0 if f[self.edge] else 0.0
                m = 0.0
                if moss > 0 and f.material_index in moss_idx:
                    low = max(0.0, 1.0 - p.z / moss_top)
                    up = max(0.0, f.normal.z)
                    m = moss * min(1.0, (low ** 1.5) * 0.9 + up * 0.55) * (0.35 + 0.65 * tone[pid])
                colors.append((ao, 1.0 - wear, 1.0 - m, tone[pid]))
        bm.to_mesh(me)
        for name in self.mats:
            me.materials.append(bpy.data.materials.get(name) or bpy.data.materials.new(name))
        attr = me.color_attributes.new("Color", "FLOAT_COLOR", "CORNER")
        attr.data.foreach_set("color", np.array(colors, np.float32).ravel())
        me.color_attributes.active_color = attr
        me.color_attributes.render_color_index = 0
        for a in ("usure", "piece", "uvfixe"):
            if a in me.attributes:
                me.attributes.remove(me.attributes[a])
        me.set_sharp_from_angle(angle=math.radians(38))
        ob = bpy.data.objects.new(self.name, me)
        bpy.context.scene.collection.objects.link(ob)
        mod = ob.modifiers.new("Normales", "WEIGHTED_NORMAL")
        mod.keep_sharp = True
        mod.weight = 80
        dg = bpy.context.evaluated_depsgraph_get()
        done = bpy.data.meshes.new_from_object(ob.evaluated_get(dg), preserve_all_data_layers=True, depsgraph=dg)
        ob.modifiers.clear()
        done.name = self.name
        ob.data = done
        bm.free()
        return ob
