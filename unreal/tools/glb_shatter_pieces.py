"""Pièces d'un boss qui se brise, en maillages fixes (sans Unreal, Python seul).

À sa mort, l'Astrarique perd ses vingt et une pièces. Sans ces maillages, le jeu montre une copie du boss ENTIER par pièce
(BSBossRemains, repli), soit environ 890 000 triangles à l'éclatement ; avec eux, chaque triangle n'existe qu'une fois.

Une pièce = un os de `bosses.json > <boss> > model > shatter > pieces` et ses descendants, sauf une autre pièce (même règle
que glb_piece_boxes.py). Un triangle va à la pièce dont les os le portent le plus. Chaque pièce est un nœud à son nom, en
pose de repos, l'articulation à l'origine. Ni os, ni texture : BSBossRemains lui donne le matériau du boss.

Même découpe pour le maillon que la chaîne du Contremaître recopie quand il lance son crochet (models.json > chain_of,
BSBossChain) : le seul os `bosses.json > <boss> > grappin_chaine > link_bone`, sans la suite de la chaîne.

  python glb_shatter_pieces.py <id dans models.json> <sortie.glb>
"""
import json
import os
import sys
import tempfile

TOOLS = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.normpath(os.path.join(TOOLS, "..", ".."))
sys.path.insert(0, TOOLS)
import glb_rest_pose as rest  # noqa: E402 — module voisin (lecture et écriture des GLB)

UINT = 5125


def pieces_glb(source, pieces, keep=None):
    """GLB des pièces de `source` (seulement celles de keep, si donné) ; renvoie (glb, {pièce: triangles})."""
    handle, posed = tempfile.mkstemp(suffix=".glb")
    os.close(handle)
    try:
        rest.fix(source, posed)  # sommets en pose de repos
        body = rest.Glb(*rest.read_glb(posed))
    finally:
        os.remove(posed)
    nodes = body.gltf["nodes"]
    parent = {c: i for i, n in enumerate(nodes) for c in n.get("children", [])}
    names = [n.get("name", "") for n in nodes]

    def world(i):
        m = rest.mat_from_node(nodes[i])
        while i in parent:
            i = parent[i]
            m = rest.mat_mul(rest.mat_from_node(nodes[i]), m)
        return m

    def piece_of(i):
        while i is not None:
            if names[i] in pieces:
                return names[i]
            i = parent.get(i)
        return None

    out = rest.Glb({"asset": {"version": "2.0", "generator": "glb_shatter_pieces.py"}, "scene": 0, "scenes": [{"nodes": []}], "nodes": [], "meshes": [],
                    "materials": [{"name": "corps", "doubleSided": True}], "accessors": [], "bufferViews": [], "buffers": [{"byteLength": 0}]}, b"")
    corners = {name: [] for name in pieces}
    for node in range(len(nodes)):
        if "mesh" not in nodes[node] or "skin" not in nodes[node]:
            continue
        place = world(node)
        owner = [piece_of(j) for j in body.gltf["skins"][nodes[node]["skin"]]["joints"]]
        for prim in body.gltf["meshes"][nodes[node]["mesh"]]["primitives"]:
            if prim.get("mode", 4) != 4 or "indices" not in prim or prim.get("material", 0) != 0:
                raise ValueError("primitive non gérée (triangles indexés, un seul matériau)")
            attrs = prim["attributes"]
            points = [rest.transform(place, v, 1.0) for v in body.read(attrs["POSITION"])]
            normals = []
            for v in body.read(attrs["NORMAL"]):
                n = rest.transform(place, v, 0.0)
                size = sum(c * c for c in n) ** 0.5 or 1.0
                normals.append([c / size for c in n])
            uvs = rest.read_any(body, attrs["TEXCOORD_0"])
            pull = []
            for js, ws in zip(rest.read_any(body, attrs["JOINTS_0"]), rest.read_any(body, attrs["WEIGHTS_0"])):
                held = {}
                for j, w in zip(js, ws):
                    if w > 0:
                        held[owner[int(j)]] = held.get(owner[int(j)], 0.0) + w
                pull.append(held)
            index = [int(r[0]) for r in rest.read_any(body, prim["indices"])]
            for t in range(0, len(index), 3):
                total = {}
                for v in index[t:t + 3]:
                    for name, w in pull[v].items():
                        total[name] = total.get(name, 0.0) + w
                best = min(total, key=lambda name: (-total[name], str(name)))
                if best is not None:
                    corners[best] += [(tuple(points[v]), tuple(normals[v]), tuple(uvs[v])) for v in index[t:t + 3]]
    counts = {}
    for name in keep or pieces:
        if not corners[name]:
            raise ValueError("pièce sans triangle : {}".format(name))
        joint = world(names.index(name))[12:15]
        order, index = {}, []
        for corner in corners[name]:
            index.append([order.setdefault(corner, len(order))])
        attrs = {"POSITION": out.add([[p[a] - joint[a] for a in range(3)] for p, _, _ in order], "VEC3", with_bounds=True),
                 "NORMAL": out.add([n for _, n, _ in order], "VEC3"), "TEXCOORD_0": out.add([uv for _, _, uv in order], "VEC2")}
        out.gltf["meshes"].append({"name": name, "primitives": [{"attributes": attrs, "indices": add_indices(out, index), "material": 0}]})
        out.gltf["nodes"].append({"name": name, "mesh": len(out.gltf["meshes"]) - 1})
        out.gltf["scenes"][0]["nodes"].append(len(out.gltf["nodes"]) - 1)
        counts[name] = len(index) // 3
    return out, counts


def add_indices(glb, index):
    import struct
    data = b"".join(struct.pack("<I", i[0]) for i in index)
    glb.gltf["bufferViews"].append({"buffer": 0, "byteOffset": len(glb.bin), "byteLength": len(data)})
    glb.bin += data
    glb.gltf["accessors"].append({"bufferView": len(glb.gltf["bufferViews"]) - 1, "componentType": UINT, "count": len(index), "type": "SCALAR"})
    return len(glb.gltf["accessors"]) - 1


def cut_of(model, models, bosses):
    """Découpe demandée par models.json : (GLB du boss, os qui se partagent les triangles, pièces gardées)."""
    boss = model.get("chain_of") or model["shatter_of"]
    source = os.path.join(ROOT, "assets", "models", *models[boss]["path"].split("/")) + ".glb"
    if "chain_of" in model:
        chain = bosses[boss]["grappin_chaine"]
        pieces, keep = chain["bones"], [chain["link_bone"]]
    else:
        pieces = keep = bosses[boss]["model"]["shatter"]["pieces"]
    if model["parts"] != keep:
        raise ValueError("models.json > {} > parts ne suit plus bosses.json > {}".format(model["id"], boss))
    return source, pieces, keep


def main(model_id, path):
    with open(os.path.join(TOOLS, "models.json"), encoding="utf-8") as f:
        models = {m["id"]: m for m in json.load(f)["models"]}
    with open(os.path.join(ROOT, "assets", "data", "bosses.json"), encoding="utf-8") as f:
        glb, counts = pieces_glb(*cut_of(models[model_id], models, json.load(f)))
    os.makedirs(os.path.dirname(os.path.abspath(path)), exist_ok=True)
    glb.write(path)
    print("{} : {} pièces, {} triangles".format(path, len(counts), sum(counts.values())))


if __name__ == "__main__":
    main(sys.argv[1], sys.argv[2])
