"""Soude les normales du GLB préparé aux coutures d'UV (contrôle AAA R21, facettes du Tireur et du Tank).

Un atlas Tripo est fait de milliers de petits îlots d'UV : chaque sommet est dédoublé à chaque bord d'îlot, et les
copies d'un même point ne portent pas toujours la même normale (4 % des copies du Tireur et du Tank s'écartent de plus
de 25°). Chaque écart dessine un pli de lumière le long du bord de l'îlot : le modèle paraît taillé à facettes de près.
Ici, les copies d'un même point proches de proche en proche (angle_deg, 60° par défaut) prennent une seule normale,
leur moyenne : les plis d'îlot disparaissent, les vraies arêtes vives (plus de angle_deg) restent. Positions, UV, poids et
nombre de sommets ne changent pas ; les tangentes sont recalculées par Unreal (le GLB n'en porte pas).
Les GLB du jeu Godot ne changent pas : seulement le GLB préparé de SourceArt/ (prepare-models.ps1, models.json >
smooth_normals). Python 3, bibliothèque standard.

Usage : py unreal/tools/glb_smooth_normals.py <glb> [angle_deg]   (le GLB est modifié en place)
"""
import json
import math
import struct
import sys

GLB_MAGIC = 0x46546C67
CHUNK_JSON = 0x4E4F534A
CHUNK_BIN = 0x004E4942
FLOAT = 5126


def read_glb(path):
    data = open(path, "rb").read()
    magic, _version, _length = struct.unpack_from("<III", data, 0)
    if magic != GLB_MAGIC:
        raise ValueError(path + " n'est pas un GLB")
    js_len, kind = struct.unpack_from("<II", data, 12)
    if kind != CHUNK_JSON:
        raise ValueError(path + " : premier bloc non JSON")
    gltf = json.loads(data[20:20 + js_len].decode("utf-8"))
    offset = 20 + js_len
    bin_len, _kind = struct.unpack_from("<II", data, offset)
    return gltf, bytearray(data[offset + 8:offset + 8 + bin_len]), data[:offset + 8 + bin_len]


def _view(gltf, accessor_index):
    """(début, pas) des éléments VEC3 flottants d'un accesseur dans le bloc binaire."""
    acc = gltf["accessors"][accessor_index]
    if acc.get("type") != "VEC3" or acc.get("componentType") != FLOAT or "sparse" in acc or "bufferView" not in acc:
        raise ValueError("accesseur {} : VEC3 flottant dense attendu".format(accessor_index))
    view = gltf["bufferViews"][acc["bufferView"]]
    return view.get("byteOffset", 0) + acc.get("byteOffset", 0), view.get("byteStride") or 12, acc["count"]


def _read(binary, start, stride, count):
    return [struct.unpack_from("<3f", binary, start + i * stride) for i in range(count)]


def smooth(positions, normals, angle_deg=60.0):
    """Normales soudées : les copies d'un même point (au 1e-5 près) sont réunies en paquets de proche en proche (moins de
    angle_deg entre deux copies) ; chaque paquet prend la moyenne de ses normales. Un paquet = une seule normale, donc
    aucun pli à l'intérieur ; deux paquets restent une arête vive. Pure. Renvoie (normales, nombre de sommets changés)."""
    cos_max = math.cos(math.radians(angle_deg))
    groups = {}
    for i, p in enumerate(positions):
        groups.setdefault((round(p[0], 5), round(p[1], 5), round(p[2], 5)), []).append(i)
    out = list(normals)
    changed = 0
    for members in groups.values():
        if len(members) < 2:
            continue
        parent = {i: i for i in members}

        def root(i):
            while parent[i] != i:
                parent[i] = parent[parent[i]]
                i = parent[i]
            return i

        for a in range(len(members)):
            na = normals[members[a]]
            for b in range(a + 1, len(members)):
                nb = normals[members[b]]
                if na[0] * nb[0] + na[1] * nb[1] + na[2] * nb[2] >= cos_max:
                    parent[root(members[a])] = root(members[b])
        sums = {}
        for i in members:
            n = normals[i]
            s = sums.setdefault(root(i), [0.0, 0.0, 0.0])
            s[0], s[1], s[2] = s[0] + n[0], s[1] + n[1], s[2] + n[2]
        for i in members:
            sx, sy, sz = sums[root(i)]
            length = math.sqrt(sx * sx + sy * sy + sz * sz)
            if length > 1e-8:
                new = (sx / length, sy / length, sz / length)
                ni = normals[i]
                if abs(new[0] - ni[0]) + abs(new[1] - ni[1]) + abs(new[2] - ni[2]) > 1e-6:
                    changed += 1
                out[i] = new
    return out, changed


def smooth_glb(path, angle_deg=60.0):
    gltf, binary, _ = read_glb(path)
    total = 0
    done = set()
    for mesh in gltf.get("meshes", []):
        for prim in mesh.get("primitives", []):
            attrs = prim.get("attributes", {})
            if "NORMAL" not in attrs or "POSITION" not in attrs or attrs["NORMAL"] in done:
                continue
            done.add(attrs["NORMAL"])
            p_start, p_stride, count = _view(gltf, attrs["POSITION"])
            n_start, n_stride, n_count = _view(gltf, attrs["NORMAL"])
            if n_count != count:
                raise ValueError("{} : POSITION et NORMAL de tailles différentes".format(mesh.get("name")))
            normals, changed = smooth(_read(binary, p_start, p_stride, count), _read(binary, n_start, n_stride, count), angle_deg)
            for i, n in enumerate(normals):
                struct.pack_into("<3f", binary, n_start + i * n_stride, *n)
            total += changed
    with open(path, "r+b") as f:
        data = bytearray(f.read())
        js_len = struct.unpack_from("<I", data, 12)[0]
        start = 20 + js_len + 8
        data[start:start + len(binary)] = binary
        f.seek(0)
        f.write(data)
    return total


if __name__ == "__main__":
    angle = float(sys.argv[2]) if len(sys.argv) > 2 else 60.0
    print("{} : {} normales soudées aux coutures (angle {}°)".format(sys.argv[1], smooth_glb(sys.argv[1], angle), angle))
