"""Remet dans un GLB réexporté par Blender les images d'origine, octet pour octet (même nom d'image) : la recuisson
des clips (anime_boss_tripo.py --recuire) réencode sinon chaque texture WEBP avec perte.
Usage : python3 tools/blender/garder_textures_glb.py <origine.glb> <recuit.glb>   (réécrit recuit.glb)
"""
import json
import struct
import sys


def read(path):
    f = open(path, "rb").read()
    n = struct.unpack("<I", f[12:16])[0]
    gltf = json.loads(f[20:20 + n])
    off = 20 + n
    blen = struct.unpack("<I", f[off:off + 4])[0]
    return gltf, f[off + 8:off + 8 + blen]


def view(gltf, binary, i):
    bv = gltf["bufferViews"][i]
    o = bv.get("byteOffset", 0)
    return binary[o:o + bv["byteLength"]]


def main():
    src, dst = sys.argv[-2], sys.argv[-1]
    old, old_bin = read(src)
    new, new_bin = read(dst)
    by_name = {im["name"]: view(old, old_bin, im["bufferView"]) for im in old.get("images", [])}
    datas = [view(new, new_bin, i) for i in range(len(new["bufferViews"]))]
    for im in new.get("images", []):
        if im["name"] not in by_name:
            sys.exit(f"image {im['name']} absente de {src}")
        datas[im["bufferView"]] = by_name[im["name"]]
        im["mimeType"] = next(o["mimeType"] for o in old["images"] if o["name"] == im["name"])
    out = bytearray()
    for bv, data in zip(new["bufferViews"], datas):
        out += b"\0" * (-len(out) % 4)
        bv["byteOffset"] = len(out)
        bv["byteLength"] = len(data)
        out += data
    out += b"\0" * (-len(out) % 4)
    new["buffers"][0]["byteLength"] = len(out)
    js = json.dumps(new, separators=(",", ":")).encode()
    js += b" " * (-len(js) % 4)
    total = 12 + 8 + len(js) + 8 + len(out)
    with open(dst, "wb") as f:
        f.write(struct.pack("<III", 0x46546C67, 2, total))
        f.write(struct.pack("<II", len(js), 0x4E4F534A) + js)
        f.write(struct.pack("<II", len(out), 0x004E4942) + out)
    print(f"{len(new.get('images', []))} images d'origine remises -> {dst} ({total} octets)")


if __name__ == "__main__":
    main()
