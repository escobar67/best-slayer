"""Pose de liaison = pose de repos, pour l'import glTF d'Unreal (Python 3 hors moteur, après glb_webp_to_png.py).

Le GLB du Fantassin exporté par Godot (export_fantassin_glb.gd) a des matrices de liaison (inverseBindMatrices)
qui ne correspondent pas à la pose de repos des os : sommets centrés sur l'origine (-0,86 à +0,86 m), alors que
le personnage skinné en pose de repos va de 0 à 1,71 m. Godot et le glTF jouent la pose de repos ; Interchange
prend la pose de liaison comme pose de référence du SkeletalMesh : le Fantassin arrivait enfoncé de 86 cm dans le
sol (pivot au centre du corps). Ce script skinne chaque sommet en pose de repos (somme pondérée par os) et remplace
les matrices de liaison par inverse(monde de l'os au repos) × monde du nœud du maillage. Les sommets restent
exprimés dans l'espace du nœud du maillage (Interchange applique la transformation de ce nœud, ici la rotation
de l'Armature héritée de Blender) : skinnés au repos, ils retombent exactement sur la pose de repos du jeu.
Sans effet sur un GLB où les deux poses coïncident.
Helpers matriciels et accesseurs repris du correctif glb_unreal_fixes.py d'une session précédente (non commité).

Usage : py unreal/tools/glb_rest_pose.py <entrée.glb> <sortie.glb>   (entrée et sortie peuvent être égales)
"""
import struct
import sys

from glb_webp_to_png import CHUNK_BIN, CHUNK_JSON, GLB_MAGIC, pad4, read_glb

FLOAT, USHORT = 5126, 5123
SIZES = {"SCALAR": 1, "VEC2": 2, "VEC3": 3, "VEC4": 4, "MAT4": 16}


# --- Matrices 4×4 en liste de 16 flottants, ordre colonne (comme glTF) ---
def mat_mul(a, b):
    return [sum(a[k * 4 + r] * b[c * 4 + k] for k in range(4)) for c in range(4) for r in range(4)]


def mat_from_node(node):
    if "matrix" in node:
        return list(node["matrix"])
    x, y, z, w = node.get("rotation", [0, 0, 0, 1])
    sx, sy, sz = node.get("scale", [1, 1, 1])
    tx, ty, tz = node.get("translation", [0, 0, 0])
    r = [1 - 2 * (y * y + z * z), 2 * (x * y + z * w), 2 * (x * z - y * w),
         2 * (x * y - z * w), 1 - 2 * (x * x + z * z), 2 * (y * z + x * w),
         2 * (x * z + y * w), 2 * (y * z - x * w), 1 - 2 * (x * x + y * y)]
    return [r[0] * sx, r[1] * sx, r[2] * sx, 0, r[3] * sy, r[4] * sy, r[5] * sy, 0,
            r[6] * sz, r[7] * sz, r[8] * sz, 0, tx, ty, tz, 1]


def mat_inverse_affine(m):
    """Inverse d'une matrice affine (rotation × échelle + translation)."""
    a = [[m[c * 4 + r] for c in range(3)] for r in range(3)]
    det = (a[0][0] * (a[1][1] * a[2][2] - a[1][2] * a[2][1]) - a[0][1] * (a[1][0] * a[2][2] - a[1][2] * a[2][0])
           + a[0][2] * (a[1][0] * a[2][1] - a[1][1] * a[2][0]))
    inv = [[(a[(c + 1) % 3][(r + 1) % 3] * a[(c + 2) % 3][(r + 2) % 3]
             - a[(c + 1) % 3][(r + 2) % 3] * a[(c + 2) % 3][(r + 1) % 3]) / det for c in range(3)] for r in range(3)]
    t = [m[12], m[13], m[14]]
    it = [-sum(inv[r][k] * t[k] for k in range(3)) for r in range(3)]
    return [inv[0][0], inv[1][0], inv[2][0], 0, inv[0][1], inv[1][1], inv[2][1], 0,
            inv[0][2], inv[1][2], inv[2][2], 0, it[0], it[1], it[2], 1]


def transform(m, v, w):
    return [sum(m[c * 4 + r] * (v[c] if c < 3 else w) for c in range(4)) for r in range(3)]


# --- Lecture / écriture d'accesseurs ---
class Glb:
    def __init__(self, gltf, binary):
        self.gltf, self.bin = gltf, bytearray(binary)

    def read(self, index):
        acc = self.gltf["accessors"][index]
        if acc.get("componentType") != FLOAT or "sparse" in acc:
            raise ValueError("accesseur {} non géré (type {}, sparse={})".format(index, acc.get("componentType"), "sparse" in acc))
        n = SIZES[acc["type"]]
        view = self.gltf["bufferViews"][acc["bufferView"]]
        start = view.get("byteOffset", 0) + acc.get("byteOffset", 0)
        stride = view.get("byteStride", 4 * n)
        return [list(struct.unpack_from("<%df" % n, self.bin, start + i * stride)) for i in range(acc["count"])]

    def add(self, values, kind, component=FLOAT, with_bounds=False):
        n = SIZES[kind]
        fmt = "<%d%s" % (n, "f" if component == FLOAT else "H")
        data = b"".join(struct.pack(fmt, *v) for v in values)
        while len(self.bin) % 4:
            self.bin.append(0)
        self.gltf["bufferViews"].append({"buffer": 0, "byteOffset": len(self.bin), "byteLength": len(data)})
        self.bin += data
        acc = {"bufferView": len(self.gltf["bufferViews"]) - 1, "componentType": component, "count": len(values), "type": kind}
        if with_bounds:
            acc["min"] = [min(v[i] for v in values) for i in range(n)]
            acc["max"] = [max(v[i] for v in values) for i in range(n)]
        self.gltf["accessors"].append(acc)
        return len(self.gltf["accessors"]) - 1

    def write(self, path):
        while len(self.bin) % 4:
            self.bin.append(0)
        self.gltf["buffers"][0]["byteLength"] = len(self.bin)
        import json
        js = pad4(json.dumps(self.gltf, separators=(",", ":")).encode("utf-8"), b" ")
        with open(path, "wb") as f:
            f.write(struct.pack("<III", GLB_MAGIC, 2, 12 + 8 + len(js) + 8 + len(self.bin)))
            f.write(struct.pack("<II", len(js), CHUNK_JSON) + js)
            f.write(struct.pack("<II", len(self.bin), CHUNK_BIN) + bytes(self.bin))



def read_any(glb, index):
    """Accesseur entier (JOINTS_0) ou flottant normalisé ou non (WEIGHTS_0), lu en flottants."""
    acc = glb.gltf["accessors"][index]
    fmt = {5121: "B", 5123: "H", 5125: "I", 5126: "f"}[acc["componentType"]]
    n = SIZES[acc["type"]]
    view = glb.gltf["bufferViews"][acc["bufferView"]]
    size = struct.calcsize(fmt)
    start = view.get("byteOffset", 0) + acc.get("byteOffset", 0)
    stride = view.get("byteStride", n * size)
    scale = {5121: 255.0, 5123: 65535.0}.get(acc["componentType"], 1.0) if acc.get("normalized") else 1.0
    return [[x / scale for x in struct.unpack_from("<%d%s" % (n, fmt), glb.bin, start + i * stride)] for i in range(acc["count"])]


TOLERANCE = 1e-4


def skin_attached(glb):
    """Maillages accrochés à un os sans skin (épée dans la main, lames dans le dos) → skinnés à 100 % sur cet os,
    dans le skin du corps. Interchange 5.9 ne fusionne pas toujours ces maillages au SkeletalMesh malgré
    convert_statics_in_bone_hierarchy_to_skeletals : les lames du Fantassin sortaient en StaticMesh à part, absentes
    du héros. À appeler APRÈS fix() : les matrices de liaison du skin valent alors inverse(repos de l'os) × monde du
    nœud du corps, donc un sommet exprimé dans l'espace du nœud du corps retombe exactement à sa place au repos.
    Le nœud converti devient frère du nœud du corps (même transformation locale). Idempotent."""
    g = glb.gltf
    nodes = g["nodes"]
    changes = []
    for s, skin in enumerate(g.get("skins", [])):
        parent = {c: i for i, n in enumerate(nodes) for c in n.get("children", [])}

        def world(i):
            m = mat_from_node(nodes[i])
            while i in parent:
                i = parent[i]
                m = mat_mul(mat_from_node(nodes[i]), m)
            return m

        body = next((i for i, n in enumerate(nodes) if n.get("skin") == s and "mesh" in n), None)
        if body is None:
            continue
        joints = skin["joints"]
        to_body = mat_inverse_affine(world(body))
        for i, n in enumerate(nodes):
            if "mesh" not in n or "skin" in n or parent.get(i) not in joints:
                continue
            joint = joints.index(parent[i])
            m = mat_mul(to_body, world(i))
            for prim in g["meshes"][n["mesh"]]["primitives"]:
                attrs = prim["attributes"]
                positions = [transform(m, v[:3], 1.0) for v in glb.read(attrs["POSITION"])]
                attrs["POSITION"] = glb.add(positions, "VEC3", with_bounds=True)
                for key, kind in (("NORMAL", "VEC3"), ("TANGENT", "VEC4")):
                    if key in attrs:
                        res = []
                        for v in glb.read(attrs[key]):
                            t = transform(m, v[:3], 0.0)
                            length = sum(c * c for c in t) ** 0.5 or 1.0
                            res.append([c / length for c in t] + ([v[3]] if kind == "VEC4" else []))
                        attrs[key] = glb.add(res, kind)
                attrs["JOINTS_0"] = glb.add([[joint, 0, 0, 0]] * len(positions), "VEC4", component=USHORT)
                attrs["WEIGHTS_0"] = glb.add([[1.0, 0.0, 0.0, 0.0]] * len(positions), "VEC4")
            nodes[parent[i]]["children"].remove(i)
            for key in ("matrix", "translation", "rotation", "scale"):
                n.pop(key, None)
                if key in nodes[body]:
                    n[key] = list(nodes[body][key])
            holder = parent.get(body)
            if holder is None:
                g["scenes"][g.get("scene", 0)]["nodes"].append(i)
            else:
                nodes[holder]["children"].append(i)
            n["skin"] = s
            # La pose de l'accessoire est désormais cuite dans ses sommets. Les pistes
            # de fixation de l'épée exportées par Godot lui appliqueraient un second décalage.
            for anim in g.get("animations", []):
                anim["channels"] = [c for c in anim["channels"] if c["target"].get("node") != i]
            changes.append("{} : skinné sur l'os {}".format(n.get("name", i), nodes[joints[joint]].get("name")))
            parent = {c: k for k, nd in enumerate(nodes) for c in nd.get("children", [])}
    return changes


def rotate_quaternion(a, b):
    x, y, z, w = a
    i, j, k, r = b
    return [w*i + x*r + y*k - z*j, w*j + y*r + z*i - x*k,
            w*k + z*r + x*j - y*i, w*r - x*i - y*j - z*k]


def bake_mesh_space(glb, skin, users, mesh_world):
    """Interchange lit les poses animées en espace monde glTF. Y placer aussi les sommets
    et les matrices de liaison, sans la double rotation des parents Node et Armature."""
    g = glb.gltf
    # Les parents fixes du bassin et des maillages portent les mêmes rotations.
    # Reporter celles-ci sur la pose de référence ET toutes les clés du bassin.
    nodes = g["nodes"]
    parents = {child: i for i, node in enumerate(nodes) for child in node.get("children", [])}
    hips = skin["joints"][0]
    if parents[hips] != parents[users[0]]:
        raise ValueError("Fantassin : le corps et le bassin doivent partager le même repère")
    rotation = [0, 0, 0, 1]
    current = hips
    while current in parents:
        current = parents[current]
        ancestor = nodes[current]
        if any(key in ancestor for key in ("translation", "scale", "matrix")):
            raise ValueError("Fantassin : transformation inattendue sur " + ancestor["name"])
        rotation = rotate_quaternion(ancestor.pop("rotation", [0, 0, 0, 1]), rotation)

    def convert(key, value):
        if key == "translation":
            return transform(mesh_world, value, 1.0)
        return rotate_quaternion(rotation, value)

    for key in ("translation", "rotation"):
        nodes[hips][key] = convert(key, nodes[hips][key])
    for anim in g["animations"]:
        for channel in anim["channels"]:
            target = channel["target"]
            if target["node"] == hips and target["path"] in ("translation", "rotation"):
                sampler = anim["samplers"][channel["sampler"]]
                values = [convert(target["path"], v) for v in glb.read(sampler["output"])]
                sampler["output"] = glb.add(values, "VEC3" if target["path"] == "translation" else "VEC4")

    roots = g["scenes"][g.get("scene", 0)]["nodes"]
    for i in users:
        node = g["nodes"][i]
        for parent in g["nodes"]:
            if i in parent.get("children", []):
                parent["children"].remove(i)
        if i not in roots:
            roots.append(i)
        for key in ("matrix", "translation", "rotation", "scale"):
            node.pop(key, None)
        for prim in g["meshes"][node["mesh"]]["primitives"]:
            attrs = prim["attributes"]
            for key in ("POSITION", "NORMAL", "TANGENT"):
                if key not in attrs:
                    continue
                points = [transform(mesh_world, v[:3], float(key == "POSITION")) + v[3:]
                          for v in glb.read(attrs[key])]
                attrs[key] = glb.add(points, "VEC4" if key == "TANGENT" else "VEC3", with_bounds=key == "POSITION")
    inverse = mat_inverse_affine(mesh_world)
    matrices = glb.read(skin["inverseBindMatrices"])
    skin["inverseBindMatrices"] = glb.add([mat_mul(m, inverse) for m in matrices], "MAT4")


def fix(src, dst):
    glb = Glb(*read_glb(src))
    g = glb.gltf
    nodes = g["nodes"]
    parent = {c: i for i, n in enumerate(nodes) for c in n.get("children", [])}

    def world(i):
        m = mat_from_node(nodes[i])
        while i in parent:
            i = parent[i]
            m = mat_mul(mat_from_node(nodes[i]), m)
        return m

    changes = []
    for s, skin in enumerate(g.get("skins", [])):
        ibms = glb.read(skin["inverseBindMatrices"])
        users = [i for i, n in enumerate(nodes) if n.get("skin") == s and "mesh" in n]
        if not users:
            continue
        mesh_world = world(users[0])
        if any(max(abs(a - b) for a, b in zip(world(u), mesh_world)) > TOLERANCE for u in users[1:]):
            changes.append("skin {} : nœuds de maillage aux transformations différentes, non corrigé".format(s))
            continue
        to_local = mat_inverse_affine(mesh_world)
        rest = [world(j) for j in skin["joints"]]
        # Sommet de liaison → espace du nœud du maillage, pose de repos (par os) ; identité si les poses coïncident.
        skinning = [mat_mul(to_local, mat_mul(r, b)) for r, b in zip(rest, ibms)]
        identity = [1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1]
        drift = max(abs(a - b) for m in skinning for a, b in zip(m, identity))
        if drift < TOLERANCE:
            continue
        meshes = sorted({nodes[u]["mesh"] for u in users})
        for mi in meshes:
            for prim in g["meshes"][mi]["primitives"]:
                attrs = prim["attributes"]
                joints = read_any(glb, attrs["JOINTS_0"])
                weights = read_any(glb, attrs["WEIGHTS_0"])

                def skin_vec(values, w_comp):
                    out = []
                    for v, js, ws in zip(values, joints, weights):
                        acc = [0.0, 0.0, 0.0]
                        for j, w in zip(js, ws):
                            if w:
                                t = transform(skinning[int(j)], v[:3], w_comp)
                                acc = [acc[c] + w * t[c] for c in range(3)]
                        out.append(acc)
                    return out

                attrs["POSITION"] = glb.add(skin_vec(glb.read(attrs["POSITION"]), 1.0), "VEC3", with_bounds=True)
                for key, kind in (("NORMAL", "VEC3"), ("TANGENT", "VEC4")):
                    if key in attrs:
                        src_vals = glb.read(attrs[key])
                        res = []
                        for v, t in zip(src_vals, skin_vec(src_vals, 0.0)):
                            length = sum(c * c for c in t) ** 0.5 or 1.0
                            res.append([c / length for c in t] + ([v[3]] if kind == "VEC4" else []))
                        attrs[key] = glb.add(res, kind)
                # Les morph targets éventuels ne sont pas reskinnés : on le signale.
                if prim.get("targets"):
                    changes.append("attention : morph targets non convertis (maillage {})".format(mi))
        skin["inverseBindMatrices"] = glb.add([mat_mul(mat_inverse_affine(r), mesh_world) for r in rest], "MAT4")
        changes.append("skin {} : pose de liaison remplacée par la pose de repos (écart {:.3f}, maillages {})".format(s, drift, meshes))
    changes += skin_attached(glb)
    if nodes[0].get("name") == "Fantassin_Tripo":
        for s, skin in enumerate(g["skins"]):
            users = [i for i, n in enumerate(nodes) if n.get("skin") == s and "mesh" in n]
            if users and users[0] in parent:
                bake_mesh_space(glb, skin, users, world(users[0]))
                changes.append("Fantassin : maillages et liaisons en espace monde")
    glb.write(dst)
    return changes


if __name__ == "__main__":
    done = fix(sys.argv[1], sys.argv[2])
    print("{} : {}".format(sys.argv[2], "; ".join(done) if done else "pose de liaison déjà égale à la pose de repos"))
