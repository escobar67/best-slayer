"""Allège les cartes d'un GLB propre à Unreal (contrôle AAA R86), maillages et matériaux recopiés à l'identique.

- Couleur, ORM, émission : JPEG qualité 90, sans sous-échantillonnage de la couleur, à la taille d'origine.
- Normales : PNG sans perte, réduites à normal_max pixels de côté, vecteurs moyennés puis renormalisés.

Usage : python3 unreal/tools/glb_lighten.py <fichier.glb> [normal_max=1024]   (réécrit le fichier sur place)
"""
import io
import json
import struct
import sys

import numpy as np
from PIL import Image

from glb_webp_to_png import CHUNK_BIN, CHUNK_JSON, GLB_MAGIC, pad4, read_glb


def half_normal(img):
    """Réduit la carte de moitié : moyenne des vecteurs de chaque bloc 2 × 2, remise à la longueur 1."""
    v = np.asarray(img, np.float32) / 127.5 - 1.0
    v = (v[0::2, 0::2] + v[1::2, 0::2] + v[0::2, 1::2] + v[1::2, 1::2]) / 4.0
    v /= np.maximum(np.linalg.norm(v, axis=2, keepdims=True), 1e-6)
    return Image.fromarray(np.uint8(np.clip(np.rint((v + 1.0) * 127.5), 0, 255)))


def encode(raw, normal, normal_max):
    img = Image.open(io.BytesIO(raw))
    if img.mode in ("RGBA", "LA", "P"):
        return None   # transparence : on ne touche pas
    img = img.convert("RGB")
    out = io.BytesIO()
    if normal:
        while max(img.size) > normal_max and img.width % 2 == 0 and img.height % 2 == 0:
            img = half_normal(img)
        img.save(out, "PNG", optimize=True)
        return out.getvalue(), "image/png"
    img.save(out, "JPEG", quality=90, subsampling=0, optimize=True)
    return out.getvalue(), "image/jpeg"


def lighten(path, normal_max=1024):
    gltf, binary = read_glb(path)
    normals = {gltf["textures"][m["normalTexture"]["index"]]["source"]
               for m in gltf.get("materials", []) if "normalTexture" in m}
    replaced = {}
    views = gltf["bufferViews"]
    for i, img in enumerate(gltf.get("images", [])):
        # Un JPEG est déjà allégé : le recompresser l'abîmerait à chaque passage
        if "bufferView" not in img or (img.get("mimeType") != "image/png"):
            continue
        view = views[img["bufferView"]]
        start = view.get("byteOffset", 0)
        raw = binary[start: start + view["byteLength"]]
        new = encode(raw, i in normals, normal_max)
        if new is not None and len(new[0]) < len(raw):
            replaced[img["bufferView"]], img["mimeType"] = new
    chunks, size = [], 0
    for i, view in enumerate(views):
        start = view.get("byteOffset", 0)
        chunk = replaced.get(i, binary[start: start + view["byteLength"]])
        view["byteOffset"], view["byteLength"] = size, len(chunk)
        chunk = pad4(chunk)
        chunks.append(chunk)
        size += len(chunk)
    gltf["buffers"][0]["byteLength"] = size
    js = pad4(json.dumps(gltf, separators=(",", ":"), ensure_ascii=False).encode("utf-8"), b" ")
    with open(path, "wb") as f:
        f.write(struct.pack("<III", GLB_MAGIC, 2, 12 + 8 + len(js) + 8 + size))
        f.write(struct.pack("<II", len(js), CHUNK_JSON) + js)
        f.write(struct.pack("<II", size, CHUNK_BIN) + b"".join(chunks))
    return len(replaced)


if __name__ == "__main__":
    count = lighten(sys.argv[1], int(sys.argv[2]) if len(sys.argv) > 2 else 1024)
    print(f"{sys.argv[1]} : {count} carte(s) allégée(s)")
