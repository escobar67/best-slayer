"""Découpe un maillage skinné en morceaux, un matériau par morceau (sans Unreal, Python seul).

Sert à l'arrivée du Grand Recycleur, qui se construit pièce par pièce : chaque groupe d'os de
`bosses.json > grand_recycleur > arrival > lego > parts` devient une section « piece<matériau>_pNN » (NN = rang de la pièce),
que le jeu montre ou cache d'un bloc (USkinnedMeshComponent::ShowMaterialSection), sans matériau spécial.
Un triangle va à la pièce dont les os le portent le plus : bords nets, aucun sommet étiré vers un os caché.
Même géométrie, mêmes textures ; à lancer après glb_rest_pose.py. Sans effet sur un GLB déjà découpé.

  python glb_split_parts.py <id du modèle dans models.json> <fichier.glb>      (découpe sur place)
"""
import copy
import json
import os
import re
import struct
import sys

TOOLS = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, TOOLS)
import glb_rest_pose as rest  # noqa: E402 — module voisin (lecture et écriture des GLB)

BYTES = {5120: 1, 5121: 1, 5122: 2, 5123: 2, 5125: 4, 5126: 4}
SUFFIX = re.compile(r"_p\d\d$")


def raw_rows(glb, index):
    """Octets de chaque élément d'un accesseur, tels quels."""
    acc = glb.gltf["accessors"][index]
    if "sparse" in acc:
        raise ValueError("accesseur {} creux : non géré".format(index))
    size = BYTES[acc["componentType"]] * rest.SIZES[acc["type"]]
    view = glb.gltf["bufferViews"][acc["bufferView"]]
    start = view.get("byteOffset", 0) + acc.get("byteOffset", 0)
    stride = view.get("byteStride", size)
    return acc, [bytes(glb.bin[start + i * stride:start + i * stride + size]) for i in range(acc["count"])]


def add_rows(glb, like, rows, target):
    """Nouvel accesseur du même type que `like`, avec ces éléments (alignés sur 4 octets)."""
    size = len(rows[0])
    stride = (size + 3) // 4 * 4 if target == 34962 else size
    while len(glb.bin) % 4:
        glb.bin.append(0)
    offset = len(glb.bin)
    for row in rows:
        glb.bin += row + b"\0" * (stride - size)
    view = {"buffer": 0, "byteOffset": offset, "byteLength": len(glb.bin) - offset, "target": target}
    if stride != size:
        view["byteStride"] = stride
    glb.gltf["bufferViews"].append(view)
    acc = {k: v for k, v in like.items() if k in ("componentType", "type", "normalized")}
    acc.update({"bufferView": len(glb.gltf["bufferViews"]) - 1, "count": len(rows)})
    if like.get("componentType") == 5126 and "min" in like:
        n = rest.SIZES[like["type"]]
        values = [struct.unpack("<%df" % n, r) for r in rows]
        acc["min"] = [min(v[i] for v in values) for i in range(n)]
        acc["max"] = [max(v[i] for v in values) for i in range(n)]
    glb.gltf["accessors"].append(acc)
    return len(glb.gltf["accessors"]) - 1


def split(glb, parts):
    """Découpe chaque maillage skinné ; renvoie {pièce: nombre de triangles}."""
    g = glb.gltf
    counts = {}
    if any(SUFFIX.search(m.get("name", "")) for m in g.get("materials", [])):
        return counts
    part_of_name = {bone: p for p, bones in enumerate(parts) for bone in bones}
    for node in [n for n in g["nodes"] if "skin" in n and "mesh" in n]:
        joints = g["skins"][node["skin"]]["joints"]
        lost = [g["nodes"][j].get("name") for j in joints if g["nodes"][j].get("name") not in part_of_name]
        if lost:
            raise ValueError("os sans pièce : {}".format(", ".join(map(str, lost))))
        part_of_joint = [part_of_name[g["nodes"][j]["name"]] for j in joints]
        out = []
        for prim in g["meshes"][node["mesh"]]["primitives"]:
            if prim.get("mode", 4) != 4 or "indices" not in prim or prim.get("targets"):
                raise ValueError("primitive non gérée (triangles indexés sans déformation attendus)")
            influence = []
            sets = sorted(k for k in prim["attributes"] if k.startswith("JOINTS_"))
            tables = [(rest.read_any(glb, prim["attributes"][k]), rest.read_any(glb, prim["attributes"]["WEIGHTS_" + k[7:]])) for k in sets]
            for v in range(len(tables[0][0])):
                w = {}
                for js, ws in tables:
                    for j, x in zip(js[v], ws[v]):
                        if x > 0:
                            p = part_of_joint[int(j)]
                            w[p] = w.get(p, 0.0) + x
                influence.append(w)
            index = [int(r[0]) for r in rest.read_any(glb, prim["indices"])]
            triangles = {}
            for t in range(0, len(index), 3):
                tri = index[t:t + 3]
                total = {}
                for v in tri:
                    for p, x in influence[v].items():
                        total[p] = total.get(p, 0.0) + x
                best = min(total, key=lambda p: (-total[p], p))
                triangles.setdefault(best, []).extend(tri)
            columns = {name: raw_rows(glb, a) for name, a in prim["attributes"].items()}
            for p in sorted(triangles):
                used = sorted(set(triangles[p]))
                new_index = {v: i for i, v in enumerate(used)}
                material = copy.deepcopy(g["materials"][prim["material"]])
                # Nom court : setup_materials.py coupe à 60 caractères le nom des instances
                material["name"] = "piece{}_p{:02d}".format(prim["material"], p)
                g["materials"].append(material)
                piece = {k: v for k, v in prim.items() if k not in ("attributes", "indices", "material")}
                piece["attributes"] = {name: add_rows(glb, acc, [rows[v] for v in used], 34962) for name, (acc, rows) in columns.items()}
                piece["indices"] = add_rows(glb, {"componentType": 5125, "type": "SCALAR"},
                                            [struct.pack("<I", new_index[v]) for v in triangles[p]], 34963)
                piece["material"] = len(g["materials"]) - 1
                out.append(piece)
                counts[p] = counts.get(p, 0) + len(triangles[p]) // 3
        g["meshes"][node["mesh"]]["primitives"] = out
    # Matériaux d'origine retirés : ils n'habillent plus rien et donneraient des emplacements vides à l'import
    kept = sorted({pr["material"] for m in g["meshes"] for pr in m["primitives"] if "material" in pr})
    renumber = {old: new for new, old in enumerate(kept)}
    g["materials"] = [g["materials"][i] for i in kept]
    for m in g["meshes"]:
        for pr in m["primitives"]:
            if "material" in pr:
                pr["material"] = renumber[pr["material"]]
    return counts


def parts_of(model):
    """Groupes d'os nommés par models.json > split_parts {file, key}."""
    ref = model["split_parts"]
    with open(os.path.join(TOOLS, "..", "..", "assets", "data", ref["file"]), encoding="utf-8") as f:
        data = json.load(f)
    for key in ref["key"].split("."):
        data = data[key]
    return data


def main(model_id, path):
    with open(os.path.join(TOOLS, "models.json"), encoding="utf-8") as f:
        model = next(m for m in json.load(f)["models"] if m["id"] == model_id)
    parts = parts_of(model)
    glb = rest.Glb(*rest.read_glb(path))
    counts = split(glb, parts)
    if not counts:
        print("{} : déjà découpé".format(path))
        return
    empty = [p for p in range(len(parts)) if not counts.get(p)]
    if empty:
        raise ValueError("pièces sans triangle : {}".format(empty))
    glb.write(path)
    print("{} : {} pièces, {} triangles".format(path, len(counts), sum(counts.values())))


if __name__ == "__main__":
    main(sys.argv[1], sys.argv[2])
