"""Copie un GLB du jeu Godot en remplaçant ses textures WebP (EXT_texture_webp, embarquées ou à côté du GLB) par des images standard embarquées
(PNG pour les normales et la transparence, JPEG qualité 95 pour le reste).

L'import glTF d'Unreal (Interchange) ne garantit pas le WebP : on lui donne un GLB standard.
Usage : python3 unreal/tools/glb_webp_to_png.py <entrée.glb> <sortie.glb>
Tout le reste du fichier (maillages, squelette, animations, matériaux) est recopié à l'identique.
"""
import io
import json
import os
import struct
import sys

from PIL import Image

GLB_MAGIC = 0x46546C67
CHUNK_JSON = 0x4E4F534A
CHUNK_BIN = 0x004E4942


def read_glb(path):
    data = open(path, "rb").read()
    magic, _version, _length = struct.unpack_from("<III", data, 0)
    if magic != GLB_MAGIC:
        raise ValueError(f"{path} n'est pas un GLB")
    offset, gltf, binary = 12, None, b""
    while offset < len(data):
        length, kind = struct.unpack_from("<II", data, offset)
        chunk = data[offset + 8: offset + 8 + length]
        if kind == CHUNK_JSON:
            gltf = json.loads(chunk)
        elif kind == CHUNK_BIN:
            binary = chunk
        offset += 8 + length
    return gltf, binary


def encode(img, name):
    """PNG pour les normales et les images avec transparence (aucune perte), JPEG qualité 95 pour le reste
    (couleur, ORM, émission) : poids raisonnable pour le dépôt, sans artefact visible."""
    img.load()
    lossless = name.lower().endswith(("_n", "normal")) or img.mode in ("RGBA", "LA", "P")
    if lossless and img.mode in ("RGBA", "LA") and img.getextrema()[-1] == (255, 255):
        img = img.convert("RGB")
        lossless = name.lower().endswith(("_n", "normal"))
    out = io.BytesIO()
    if lossless:
        img.save(out, "PNG", optimize=True)
        return out.getvalue(), "image/png"
    img.convert("RGB").save(out, "JPEG", quality=95, subsampling=0, optimize=True)
    return out.getvalue(), "image/jpeg"


def pad4(b, fill=b"\0"):
    return b + fill * ((4 - len(b) % 4) % 4)


def convert(src, dst):
    gltf, binary = read_glb(src)
    views = gltf.get("bufferViews", [])
    images = gltf.get("images", [])

    # Nouvelles données des images WebP, par index de bufferView.
    replaced = {}
    for img in images:
        if img.get("mimeType") == "image/webp" and "bufferView" in img:
            v = views[img["bufferView"]]
            start = v.get("byteOffset", 0)
            raw = binary[start: start + v["byteLength"]]
            replaced[img["bufferView"]], img["mimeType"] = encode(Image.open(io.BytesIO(raw)), img.get("name", ""))
        elif "uri" in img and not img["uri"].startswith("data:"):
            # Image externe posée à côté du GLB (export Godot) : convertie et embarquée dans le GLB.
            path = os.path.join(os.path.dirname(os.path.abspath(src)), img.pop("uri"))
            views.append({"buffer": 0, "byteLength": 0})
            img["bufferView"] = len(views) - 1
            replaced[img["bufferView"]], img["mimeType"] = encode(Image.open(path), img.get("name", ""))

    # Reconstruit le buffer binaire vue par vue (alignement 4 octets).
    new_bin = b""
    for i, v in enumerate(views):
        start = v.get("byteOffset", 0)
        chunk = replaced[i] if i in replaced else binary[start: start + v["byteLength"]]
        new_bin = pad4(new_bin)
        v["byteOffset"] = len(new_bin)
        v["byteLength"] = len(chunk)
        new_bin += chunk
    new_bin = pad4(new_bin)
    gltf["buffers"][0]["byteLength"] = len(new_bin)

    # Les textures pointaient l'image via l'extension WebP : on repasse à la source standard.
    for tex in gltf.get("textures", []):
        ext = tex.get("extensions", {}).pop("EXT_texture_webp", None)
        if ext is not None:
            tex["source"] = ext["source"]
        if "extensions" in tex and not tex["extensions"]:
            del tex["extensions"]
    for key in ("extensionsUsed", "extensionsRequired"):
        if key in gltf:
            gltf[key] = [e for e in gltf[key] if e != "EXT_texture_webp"]
            if not gltf[key]:
                del gltf[key]

    js = pad4(json.dumps(gltf, separators=(",", ":")).encode("utf-8"), b" ")
    total = 12 + 8 + len(js) + 8 + len(new_bin)
    with open(dst, "wb") as f:
        f.write(struct.pack("<III", GLB_MAGIC, 2, total))
        f.write(struct.pack("<II", len(js), CHUNK_JSON) + js)
        f.write(struct.pack("<II", len(new_bin), CHUNK_BIN) + new_bin)
    return len(replaced)


if __name__ == "__main__":
    n = convert(sys.argv[1], sys.argv[2])
    print(f"{sys.argv[2]} : {n} image(s) WebP converties")
