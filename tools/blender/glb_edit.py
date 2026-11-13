"""Lecture, retouche et écriture d'un fichier GLB sans repasser par un export Blender : le maillage, le squelette et
les animations qu'on ne touche pas restent identiques à l'octet près.

Sert à remplacer les textures d'un matériau (couleur, émission), à régler ses facteurs, et à remplacer le maillage
d'un nœud par un maillage construit en numpy. Bibliothèque pure Python (json, struct, numpy, Pillow).

Exemple :
    glb = Glb.load("chr_severe_rig.glb")
    glb.set_texture("Severe", "baseColor", webp_bytes(albedo_rgb), "albedo")
    glb.set_texture("Severe", "emissive", webp_bytes(emission_rgb), "emission")
    glb.material("Severe")["emissiveFactor"] = [1, 1, 1]
    glb.save("chr_severe_rig.glb")
"""
import io
import json
import struct

import numpy as np

SLOTS = {
    "baseColor": ("pbrMetallicRoughness", "baseColorTexture"),
    "metallicRoughness": ("pbrMetallicRoughness", "metallicRoughnessTexture"),
    "emissive": (None, "emissiveTexture"),
    "normal": (None, "normalTexture"),
    "occlusion": (None, "occlusionTexture"),
}
COMPONENT = {np.dtype("float32"): 5126, np.dtype("uint32"): 5125, np.dtype("uint16"): 5123}
ACCESSOR_TYPE = {1: "SCALAR", 2: "VEC2", 3: "VEC3", 4: "VEC4"}


def webp_bytes(image_bgr, quality=92):
    """Encode une image OpenCV (BGR ou BGRA) en WebP."""
    from PIL import Image
    rgb = image_bgr[..., [2, 1, 0, 3]] if image_bgr.shape[2] == 4 else image_bgr[..., ::-1]
    out = io.BytesIO()
    Image.fromarray(np.ascontiguousarray(rgb)).save(out, "WEBP", quality=quality, method=6)
    return out.getvalue()


class Glb:
    def __init__(self, gltf, views):
        self.json = gltf
        self.views = views      # octets de chaque bufferView, dans l'ordre de json["bufferViews"]

    @staticmethod
    def load(path):
        data = open(path, "rb").read()
        json_len = struct.unpack_from("<I", data, 12)[0]
        gltf = json.loads(data[20:20 + json_len])
        start = 20 + json_len + 8
        binary = data[start:start + struct.unpack_from("<I", data, 20 + json_len)[0]]
        views = [bytes(binary[v.get("byteOffset", 0):v.get("byteOffset", 0) + v["byteLength"]])
                 for v in gltf.get("bufferViews", [])]
        return Glb(gltf, views)

    # --- accès ---------------------------------------------------------------------------------------------------
    def material(self, name):
        """Matériau par nom, ou par indice quand le GLB ne nomme pas ses matériaux."""
        if isinstance(name, int):
            return self.json["materials"][name]
        return next(m for m in self.json["materials"] if m.get("name") == name)

    def node(self, name):
        return next(n for n in self.json["nodes"] if n.get("name") == name)

    def node_index(self, name):
        return next(i for i, n in enumerate(self.json["nodes"]) if n.get("name") == name)

    def world_matrix(self, index):
        """Matrice monde au repos (4×4, convention colonne) du nœud `index`."""
        parents = {}
        for i, n in enumerate(self.json["nodes"]):
            for child in n.get("children", []):
                parents[child] = i
        matrix = np.eye(4)
        while index is not None:
            matrix = _local_matrix(self.json["nodes"][index]) @ matrix
            index = parents.get(index)
        return matrix

    # --- textures ------------------------------------------------------------------------------------------------
    def _add_view(self, data, extra=None):
        view = {"buffer": 0, "byteLength": len(data)}
        view.update(extra or {})
        self.json.setdefault("bufferViews", []).append(view)
        self.views.append(bytes(data))
        return len(self.views) - 1

    def add_texture(self, data, name, mime="image/webp"):
        """Ajoute une image (octets WebP ou PNG) et sa texture ; renvoie l'indice de la texture."""
        self.json.setdefault("images", []).append({"bufferView": self._add_view(data), "mimeType": mime, "name": name})
        image = len(self.json["images"]) - 1
        if not self.json.get("samplers"):
            self.json["samplers"] = [{"magFilter": 9729, "minFilter": 9987}]
        texture = {"sampler": 0}
        if mime == "image/webp":
            texture["extensions"] = {"EXT_texture_webp": {"source": image}}
            for key in ("extensionsUsed", "extensionsRequired"):
                if "EXT_texture_webp" not in self.json.setdefault(key, []):
                    self.json[key].append("EXT_texture_webp")
        else:
            texture["source"] = image
        self.json.setdefault("textures", []).append(texture)
        return len(self.json["textures"]) - 1

    def set_texture(self, material_name, slot, data, name, mime="image/webp"):
        """Remplace la texture `slot` (baseColor, emissive…) du matériau par l'image fournie."""
        group, key = SLOTS[slot]
        material = self.material(material_name)
        target = material.setdefault(group, {}) if group else material
        target[key] = {"index": self.add_texture(data, name, mime)}

    def clear_texture(self, material_name, slot):
        group, key = SLOTS[slot]
        material = self.material(material_name)
        (material.get(group, {}) if group else material).pop(key, None)

    def set_emissive_strength(self, material_name, strength):
        material = self.material(material_name)
        material.setdefault("extensions", {})["KHR_materials_emissive_strength"] = {"emissiveStrength": strength}
        if "KHR_materials_emissive_strength" not in self.json.setdefault("extensionsUsed", []):
            self.json["extensionsUsed"].append("KHR_materials_emissive_strength")

    # --- maillages -----------------------------------------------------------------------------------------------
    def _add_accessor(self, array, target=None, with_bounds=False):
        array = np.ascontiguousarray(array)
        view = self._add_view(array.tobytes(), {"target": target} if target else None)
        accessor = {"bufferView": view, "componentType": COMPONENT[array.dtype], "count": len(array),
                    "type": ACCESSOR_TYPE[1 if array.ndim == 1 else array.shape[1]]}
        if with_bounds:
            accessor["min"] = [float(v) for v in array.min(0)]
            accessor["max"] = [float(v) for v in array.max(0)]
        self.json.setdefault("accessors", []).append(accessor)
        return len(self.json["accessors"]) - 1

    def add_material(self, material):
        self.json.setdefault("materials", []).append(material)
        return len(self.json["materials"]) - 1

    def set_node_mesh(self, node_name, positions, normals, uvs, indices, material_index, mesh_name=None):
        """Donne au nœud un nouveau maillage (repère glTF : Y vers le haut). L'ancien est retiré à l'écriture."""
        primitive = {
            "attributes": {
                "POSITION": self._add_accessor(positions.astype(np.float32), 34962, True),
                "NORMAL": self._add_accessor(normals.astype(np.float32), 34962),
                "TEXCOORD_0": self._add_accessor(uvs.astype(np.float32), 34962),
            },
            "indices": self._add_accessor(indices.astype(np.uint32), 34963),
            "material": material_index,
        }
        self.json.setdefault("meshes", []).append({"name": mesh_name or node_name, "primitives": [primitive]})
        self.node(node_name)["mesh"] = len(self.json["meshes"]) - 1

    # --- écriture ------------------------------------------------------------------------------------------------
    def _compact(self):
        """Retire maillages, matériaux, textures, images, accesseurs et vues que plus rien n'utilise."""
        g = self.json
        mesh_map = _remap(g, "meshes", {n["mesh"] for n in g["nodes"] if "mesh" in n})
        for n in g["nodes"]:
            if "mesh" in n:
                n["mesh"] = mesh_map[n["mesh"]]
        used = {p["material"] for m in g.get("meshes", []) for p in m["primitives"] if "material" in p}
        material_map = _remap(g, "materials", used)
        for m in g.get("meshes", []):
            for p in m["primitives"]:
                if "material" in p:
                    p["material"] = material_map[p["material"]]
        refs = []
        for m in g.get("materials", []):
            for group, key in SLOTS.values():
                holder = m.get(group, {}) if group else m
                if key in holder:
                    refs.append(holder[key])
        texture_map = _remap(g, "textures", {r["index"] for r in refs})
        for r in refs:
            r["index"] = texture_map[r["index"]]

        def source(texture):
            return texture.get("extensions", {}).get("EXT_texture_webp", texture)

        image_map = _remap(g, "images", {source(t)["source"] for t in g.get("textures", [])})
        for t in g.get("textures", []):
            source(t)["source"] = image_map[source(t)["source"]]
        accessors = set()
        for m in g.get("meshes", []):
            for p in m["primitives"]:
                accessors.update(p["attributes"].values())
                if "indices" in p:
                    accessors.add(p["indices"])
                for target in p.get("targets", []):
                    accessors.update(target.values())
        for s in g.get("skins", []):
            if "inverseBindMatrices" in s:
                accessors.add(s["inverseBindMatrices"])
        for a in g.get("animations", []):
            for s in a["samplers"]:
                accessors.update([s["input"], s["output"]])
        accessor_map = _remap(g, "accessors", accessors)
        for m in g.get("meshes", []):
            for p in m["primitives"]:
                p["attributes"] = {k: accessor_map[v] for k, v in p["attributes"].items()}
                if "indices" in p:
                    p["indices"] = accessor_map[p["indices"]]
                for target in p.get("targets", []):
                    for k in target:
                        target[k] = accessor_map[target[k]]
        for s in g.get("skins", []):
            if "inverseBindMatrices" in s:
                s["inverseBindMatrices"] = accessor_map[s["inverseBindMatrices"]]
        for a in g.get("animations", []):
            for s in a["samplers"]:
                s["input"], s["output"] = accessor_map[s["input"]], accessor_map[s["output"]]
        views = {a["bufferView"] for a in g.get("accessors", []) if "bufferView" in a}
        views |= {i["bufferView"] for i in g.get("images", []) if "bufferView" in i}
        keep = sorted(views)
        view_map = {old: new for new, old in enumerate(keep)}
        g["bufferViews"] = [g["bufferViews"][i] for i in keep]
        self.views = [self.views[i] for i in keep]
        for a in g.get("accessors", []):
            if "bufferView" in a:
                a["bufferView"] = view_map[a["bufferView"]]
        for i in g.get("images", []):
            if "bufferView" in i:
                i["bufferView"] = view_map[i["bufferView"]]
        if not any("EXT_texture_webp" in t.get("extensions", {}) for t in g.get("textures", [])):
            for key in ("extensionsUsed", "extensionsRequired"):
                if "EXT_texture_webp" in g.get(key, []):
                    g[key].remove("EXT_texture_webp")
                if key in g and not g[key]:
                    del g[key]

    def save(self, path):
        self._compact()
        chunks, offset = [], 0
        for view, data in zip(self.json["bufferViews"], self.views):
            pad = (-offset) % 4
            chunks.append(b"\x00" * pad)
            offset += pad
            view["byteOffset"] = offset
            view["byteLength"] = len(data)
            chunks.append(data)
            offset += len(data)
        binary = b"".join(chunks)
        binary += b"\x00" * ((-len(binary)) % 4)
        self.json["buffers"] = [{"byteLength": len(binary)}]
        text = json.dumps(self.json, separators=(",", ":"), ensure_ascii=False).encode("utf-8")
        text += b" " * ((-len(text)) % 4)
        total = 12 + 8 + len(text) + 8 + len(binary)
        with open(path, "wb") as out:
            out.write(struct.pack("<4sII", b"glTF", 2, total))
            out.write(struct.pack("<I4s", len(text), b"JSON"))
            out.write(text)
            out.write(struct.pack("<I4s", len(binary), b"BIN\x00"))
            out.write(binary)


def _remap(gltf, key, used):
    """Garde les éléments utilisés de gltf[key] ; renvoie {ancien indice: nouvel indice}."""
    keep = sorted(i for i in used if i is not None)
    mapping = {old: new for new, old in enumerate(keep)}
    if key in gltf:
        gltf[key] = [gltf[key][i] for i in keep]
        if not gltf[key]:
            del gltf[key]
    return mapping


def _local_matrix(node):
    if "matrix" in node:
        return np.array(node["matrix"], dtype=np.float64).reshape(4, 4).T
    t = np.array(node.get("translation", [0, 0, 0]), dtype=np.float64)
    x, y, z, w = node.get("rotation", [0, 0, 0, 1])
    s = np.array(node.get("scale", [1, 1, 1]), dtype=np.float64)
    rotation = np.array([
        [1 - 2 * (y * y + z * z), 2 * (x * y - z * w), 2 * (x * z + y * w)],
        [2 * (x * y + z * w), 1 - 2 * (x * x + z * z), 2 * (y * z - x * w)],
        [2 * (x * z - y * w), 2 * (y * z + x * w), 1 - 2 * (x * x + y * y)],
    ])
    matrix = np.eye(4)
    matrix[:3, :3] = rotation * s
    matrix[:3, 3] = t
    return matrix


def set_local_matrix(node, matrix):
    """Remplace la transformation locale du nœud (non animé) par une matrice 4×4."""
    for key in ("translation", "rotation", "scale"):
        node.pop(key, None)
    node["matrix"] = [float(v) for v in np.asarray(matrix).T.reshape(-1)]
