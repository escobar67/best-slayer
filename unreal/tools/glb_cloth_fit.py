"""Contrôle de l'étoffe posée par glb_cloth.py, sans Blender ni numpy : le modèle est mis dans les poses de ses propres
clips, l'étoffe poussée jusqu'aux bornes de sa simulation (etoffes.json > max_swing_deg, max_side_deg).
- `stretched` : triangles qui y deviennent des rideaux (une arête de plus de LONG_M, étirée de plus de RATIO fois) ;
- `crumbs` : miettes qui ne touchent plus rien et flotteraient à côté du héros.
"""
import bisect
import math

from glb_rest_pose import mat_from_node, mat_inverse_affine, mat_mul, transform

LONG_M = 0.06
RATIO = 3.0
# Balancements essayés tour à tour : (part de max_swing_deg vers l'arrière, négatif : vers l'avant ; part de max_side_deg)
SWINGS = [(1.0, 0.0), (0.7, 1.0), (0.7, -1.0), (0.35, 0.5), (0.0, 0.0), (-0.5, -0.6), (-0.8, 0.0)]
# Buste plus couché que cela (cosinus à la verticale) : pose ignorée
LAID_COS = 0.6
# Instants lus dans chaque clip, en part de sa durée
MOMENTS = (0.3, 0.62, 0.95)


def unit(v):
    size = math.sqrt(sum(c * c for c in v)) or 1.0
    return [c / size for c in v]


def cross(a, b):
    return [a[1] * b[2] - a[2] * b[1], a[2] * b[0] - a[0] * b[2], a[0] * b[1] - a[1] * b[0]]


def turn_about(axis, angle, at):
    """Matrice (colonnes) : rotation autour d'un axe unitaire passant par `at`."""
    x, y, z = axis
    c, s = math.cos(angle), math.sin(angle)
    k = 1.0 - c
    m = [c + x * x * k, y * x * k + z * s, z * x * k - y * s, 0, x * y * k - z * s, c + y * y * k, z * y * k + x * s, 0,
         x * z * k + y * s, y * z * k - x * s, c + z * z * k, 0, 0, 0, 0, 1]
    moved = transform(m, at, 0.0)
    m[12:15] = [at[i] - moved[i] for i in range(3)]
    return m


def arc(a, b, at):
    axis = cross(a, b)
    size = math.sqrt(sum(c * c for c in axis))
    if size < 1e-9:
        return turn_about([1.0, 0.0, 0.0], 0.0, at)
    return turn_about([c / size for c in axis], math.atan2(size, sum(p * q for p, q in zip(a, b))), at)


class Rig:
    """Squelette, clips et chaînes d'étoffe d'un GLB ; chains : [(noms d'os, points glTF)]."""

    def __init__(self, glb, chains, swing_deg, side_deg):
        self.glb, self.nodes = glb, glb.gltf["nodes"]
        self.joints = glb.gltf["skins"][0]["joints"]
        self.binds = glb.read(glb.gltf["skins"][0]["inverseBindMatrices"])
        self.up = {c: i for i, n in enumerate(self.nodes) for c in n.get("children", [])}
        by_name = {self.nodes[j]["name"]: j for j in self.joints}
        self.cloth = {}
        for names, points in chains:
            for name, a, b in zip(names, points, points[1:]):
                self.cloth[by_name[name]] = unit([b[k] - a[k] for k in range(3)])
        self.swing, self.side = math.radians(swing_deg), math.radians(side_deg)

    def curves(self, clip):
        out = {}
        for channel in clip["channels"]:
            sampler = clip["samplers"][channel["sampler"]]
            if channel["target"].get("path") in ("rotation", "translation", "scale"):
                times = [t[0] for t in self.glb.read(sampler["input"])]
                values = self.glb.read(sampler["output"])
                if sampler.get("interpolation") == "CUBICSPLINE":
                    values = values[1::3]
                out.setdefault(channel["target"]["node"], {})[channel["target"]["path"]] = (times, values)
        return out

    @staticmethod
    def sample(times, values, t):
        k = min(max(bisect.bisect_right(times, t) - 1, 0), len(times) - 1)
        n = min(k + 1, len(times) - 1)
        f = 0.0 if n == k else (t - times[k]) / (times[n] - times[k])
        a, b = values[k], values[n]
        sign = -1.0 if len(a) == 4 and sum(p * q for p, q in zip(a, b)) < 0 else 1.0
        mixed = [p * (1 - f) + sign * q * f for p, q in zip(a, b)]
        return unit(mixed) if len(a) == 4 else mixed

    def pose(self, curves, t, back, side):
        """Une matrice (os × liaison) par os de la peau."""
        done = {}
        a, b = back * self.swing, side * self.side

        def swung(rest):
            """Direction au repos, renversée vers l'arrière (−Z glTF) puis de côté."""
            y, z = rest[1] * math.cos(a) - rest[2] * math.sin(a), rest[1] * math.sin(a) + rest[2] * math.cos(a)
            return [rest[0] * math.cos(b) - y * math.sin(b), rest[0] * math.sin(b) + y * math.cos(b), z]

        def world(i):
            if i not in done:
                node = self.nodes[i]
                if i in curves:
                    node = dict(node)
                    for path, (times, values) in curves[i].items():
                        node[path] = self.sample(times, values, t)
                m = mat_from_node(node)
                if i in self.up:
                    m = mat_mul(world(self.up[i]), m)
                if i in self.cloth:   # même geste que BSHeroCloth::Write : l'os tourne au plus court vers sa direction
                    now = unit(transform(m, transform(self.rest_turn(i), self.cloth[i], 0.0), 0.0))
                    m = mat_mul(arc(now, unit(swung(self.cloth[i])), m[12:15]), m)
                done[i] = m
            return done[i]

        return [mat_mul(world(j), bind) for j, bind in zip(self.joints, self.binds)]

    def lean(self, pose):
        """Cosinus entre le buste (bassin → haut du dos) et la verticale."""
        names = [self.nodes[j]["name"] for j in self.joints]
        if not {"mixamorig_Hips", "mixamorig_Spine2"} <= set(names):
            return 1.0
        low, high = (names.index("mixamorig_" + n) for n in ("Hips", "Spine2"))
        at = [transform(pose[k], self.home(k), 1.0) for k in (low, high)]
        return unit([b - a for a, b in zip(*at)])[1]

    def home(self, k):
        """Point de liaison d'un os (inverse de sa matrice de liaison)."""
        return mat_inverse_affine(self.binds[k])[12:15]

    def rest_turn(self, i):
        """Monde → repère de l'os au repos (rotation), gardé en mémoire."""
        kept = self.__dict__.setdefault("rests", {})
        if i not in kept:
            m, k = mat_from_node(self.nodes[i]), i
            while k in self.up:
                k = self.up[k]
                m = mat_mul(mat_from_node(self.nodes[k]), m)
            c = [unit(m[0:3]), unit(m[4:7]), unit(m[8:11])]
            kept[i] = [c[0][0], c[1][0], c[2][0], 0, c[0][1], c[1][1], c[2][1], 0, c[0][2], c[1][2], c[2][2], 0, 0, 0, 0, 1]
        return kept[i]

    def poses(self, still=False):
        """Poses d'essai ; still : corps au repos, l'étoffe seule balancée."""
        if still:
            return [self.pose({}, 0.0, *swing) for swing in SWINGS]
        out, turn = [], 0
        for clip in self.glb.gltf.get("animations", []):
            curves = self.curves(clip)
            length = max((times[-1] for one in curves.values() for times, _ in one.values()), default=0.0)
            for part in MOMENTS:
                pose = self.pose(curves, length * part, *SWINGS[turn % len(SWINGS)])
                turn += 1
                # Héros couché (mort, chute) : l'étoffe est par terre, ses bornes ne disent plus rien
                if self.lean(pose) > LAID_COS:
                    out.append(pose)
        return out


def stretched(faces, points, rest, weights, poses, ratio=RATIO, long_m=LONG_M):
    """Rangs de `faces` (triplets de points) étirés dans une pose au moins. points : liaison ; rest : monde ; weights :
    [(os, poids)] par point."""
    edges = {}
    for n, face in enumerate(faces):
        for a, b in ((face[0], face[1]), (face[1], face[2]), (face[2], face[0])):
            edges.setdefault((a, b) if a < b else (b, a), []).append(n)
    limits = [(a, b, max(ratio * math.dist(rest[a], rest[b]), long_m) ** 2) for a, b in edges]
    used = sorted({v for edge in edges for v in edge})
    bad = set()
    for pose in poses:
        at = {}
        for v in used:
            x, y, z = points[v]
            px = py = pz = 0.0
            for j, w in weights[v]:
                m = pose[j]
                px += w * (m[0] * x + m[4] * y + m[8] * z + m[12])
                py += w * (m[1] * x + m[5] * y + m[9] * z + m[13])
                pz += w * (m[2] * x + m[6] * y + m[10] * z + m[14])
            at[v] = (px, py, pz)
        kept = []
        for edge in limits:
            p, q = at[edge[0]], at[edge[1]]
            if (p[0] - q[0]) ** 2 + (p[1] - q[1]) ** 2 + (p[2] - q[2]) ** 2 > edge[2]:
                bad.update(edges[edge[:2]])
            else:
                kept.append(edge)
        limits = kept
    return bad


def crumbs(faces, rest, gap, most, inside):
    """Rangs des faces des petites pièces (moins de `most` triangles, entières dans une zone d'étoffe) à plus de `gap`
    mètres de tout le reste : rien ne les porte."""
    up = {}

    def root(i):
        while up.setdefault(i, i) != i:
            up[i] = up[up[i]]
            i = up[i]
        return i

    for a, b, c in faces:
        up[root(b)] = root(a)
        up[root(c)] = root(a)
    pieces = {}
    for n, face in enumerate(faces):
        pieces.setdefault(root(face[0]), []).append(n)
    small = {r: ns for r, ns in pieces.items() if len(ns) < most and all(inside(rest[v]) for n in ns for v in faces[n])}
    if not small:
        return set()
    # Voisins par cases de la taille de l'écart
    cells = {}
    for v in up:
        cells.setdefault(tuple(int(math.floor(c / gap)) for c in rest[v]), []).append(v)
    links = {r: r for r in pieces}

    def group(r):
        while links[r] != r:
            r = links[r]
        return r

    for r, ns in small.items():
        for v in {v for n in ns for v in faces[n]}:
            x, y, z = (int(math.floor(c / gap)) for c in rest[v])
            for near in (o for i in (-1, 0, 1) for j in (-1, 0, 1) for k in (-1, 0, 1) for o in cells.get((x + i, y + j, z + k), ())):
                if root(near) != r and math.dist(rest[v], rest[near]) < gap:
                    links[group(root(near))] = group(r)
    size = {}
    for r, ns in pieces.items():
        size[group(r)] = size.get(group(r), 0) + len(ns)
    return {n for r, ns in small.items() if size[group(r)] < most for n in ns}
