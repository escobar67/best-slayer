#!/usr/bin/env python3
"""Pose la VRAIE cape v27 dans le GLB de jeu du Fantassin (2026-11-27, retour de Juan David : « la cape n'est pas du
tout une cape mais une texture collée au personnage »).

  python3 -I tools/art/cape_fantassin_glb.py <glb_jeu_v22> <cape27.glb> <cape27_normal.png> <dossier_sortie> [dossier_atlas]

([dossier_atlas] = dossier des textures `chr_fantassin_anim_tissu*.webp`, par défaut celui du GLB de jeu.)

Entrées : le GLB de jeu v22 (sans os de cape v27), la cape exportée de Blender par
`tools/blender/fantassin_refonte/v27/v27_cape.py` (armature complète + maillage `Cape27`) et sa carte normale des
froissés (1024, repère tangent OpenGL). Sorties dans <dossier_sortie> : `chr_fantassin_anim.glb` et les quatre textures
`chr_fantassin_anim_cape[_n|_orm|_emission].webp` (1024).

- Os : les 12 os `cape_{d,m,g}_{1..4}` (3 chaînes de 4, parent `mixamorig:Hips`) sont ajoutés au squelette et à la
  peau, avec leurs matrices de liaison. Les 70 os existants doivent avoir EXACTEMENT le même repos dans les deux
  fichiers (contrôlé, écart affiché) : sinon arrêt.
- Maillage : le nœud `Cape` (contrat de nœuds inchangé) reçoit le maillage `Cape27` ; os du maillage renumérotés vers
  la peau du jeu. L'ancien maillage `Cape20` et ses données sont retirés du tampon.
- Matière `M27F_CAPE` : réglages de `M21F_TISSU` (émission x6), textures propres à la cape. Moitié gauche = endroit
  (îlot turquoise de l'atlas `tissu` v22), moitié droite = envers et tranche (îlot bordeaux = doublure). Normale =
  atlas fondu avec les froissés cuits (« whiteout »). Faces simples (le tissu a une épaisseur, plus besoin du double
  face).
- Animations, autres nœuds, matières : inchangés.
"""
import json
import os
import struct
import sys
from io import BytesIO

import numpy as np
from PIL import Image

NEW_BONES = ["cape_%s_%d" % (c, k) for c in "dmg" for k in range(1, 5)]
PREFIX = "chr_fantassin_anim_"
# Îlots de l'atlas `tissu` v22 (2048) : endroit turquoise, doublure bordeaux (pixels, x0, y0, x1, y1)
OUTER_BOX = (37, 1375, 412, 1900)
INNER_BOX = (700, 1300, 1100, 1850)
SIZE = 1024
## Force des froissés cuits dans la normale (1 = carte brute : rayures trop régulières vues de dos en mouvement)
BAKE_STRENGTH = 0.45
## Part de la cuisse dans la bande des fesses (sous la racine des chaînes), voir `main`
LEG_BLEND = 0.5


def load(path):
    data = open(path, "rb").read()
    jlen = struct.unpack("<I", data[12:16])[0]
    js = json.loads(data[20:20 + jlen])
    o = 20 + jlen
    blen = struct.unpack("<I", data[o:o + 4])[0]
    return js, bytearray(data[o + 8:o + 8 + blen])


COMP = {5126: ("f4", 4), 5123: ("u2", 2), 5125: ("u4", 4), 5121: ("u1", 1)}
NCOMP = {"SCALAR": 1, "VEC2": 2, "VEC3": 3, "VEC4": 4, "MAT4": 16}


def read_acc(js, bin_, i):
    a = js["accessors"][i]
    v = js["bufferViews"][a["bufferView"]]
    dt, size = COMP[a["componentType"]]
    n = NCOMP[a["type"]]
    off = v.get("byteOffset", 0) + a.get("byteOffset", 0)
    stride = v.get("byteStride", size * n)
    if stride == size * n:
        arr = np.frombuffer(bytes(bin_[off:off + a["count"] * stride]), dtype=dt)
    else:
        raw = np.frombuffer(bytes(bin_[off:off + a["count"] * stride]), dtype="u1").reshape(a["count"], stride)
        arr = raw[:, :size * n].copy().view(dt)
    return arr.reshape(a["count"], n) if n > 1 else arr.reshape(a["count"])


def trs(n):
    return (np.array(n.get("translation", [0, 0, 0])), np.array(n.get("rotation", [0, 0, 0, 1])),
            np.array(n.get("scale", [1, 1, 1])))


class Out:
    """Tampon reconstruit : seules les vues encore utilisées sont recopiées."""

    def __init__(self, js, bin_):
        self.js = js
        self.bin = bin_

    def add(self, arr, comp, typ, target=None, minmax=False):
        js = self.js
        while len(self.bin) % 4:
            self.bin.append(0)
        arr = np.ascontiguousarray(arr)
        view = {"buffer": 0, "byteOffset": len(self.bin), "byteLength": arr.nbytes}
        if target:
            view["target"] = target
        js["bufferViews"].append(view)
        self.bin += arr.tobytes()
        a = {"bufferView": len(js["bufferViews"]) - 1, "componentType": comp, "count": int(arr.shape[0]), "type": typ}
        if minmax:
            a["min"] = [float(x) for x in arr.min(axis=0)]
            a["max"] = [float(x) for x in arr.max(axis=0)]
        js["accessors"].append(a)
        return len(js["accessors"]) - 1

    def compact(self):
        """Retire accesseurs et vues que plus rien n'utilise (ancien maillage de cape, ancienne matrice de liaison)."""
        js = self.js
        used = set()
        for m in js["meshes"]:
            for p in m["primitives"]:
                used.update(p["attributes"].values())
                if "indices" in p:
                    used.add(p["indices"])
        for s in js.get("skins", []):
            used.add(s["inverseBindMatrices"])
        for an in js.get("animations", []):
            for s in an["samplers"]:
                used.update((s["input"], s["output"]))
        acc_map = {}
        accs = []
        for i, a in enumerate(js["accessors"]):
            if i in used:
                acc_map[i] = len(accs)
                accs.append(a)
        views_used = {a["bufferView"] for a in accs}
        views_used |= {im["bufferView"] for im in js.get("images", []) if "bufferView" in im}
        out = bytearray()
        view_map = {}
        views = []
        for i, v in enumerate(js["bufferViews"]):
            if i not in views_used:
                continue
            while len(out) % 4:
                out.append(0)
            chunk = self.bin[v.get("byteOffset", 0): v.get("byteOffset", 0) + v["byteLength"]]
            nv = dict(v)
            nv["byteOffset"] = len(out)
            out += chunk
            view_map[i] = len(views)
            views.append(nv)
        for a in accs:
            a["bufferView"] = view_map[a["bufferView"]]
        for im in js.get("images", []):
            if "bufferView" in im:
                im["bufferView"] = view_map[im["bufferView"]]
        js["accessors"] = accs
        js["bufferViews"] = views
        for m in js["meshes"]:
            for p in m["primitives"]:
                p["attributes"] = {k: acc_map[v] for k, v in p["attributes"].items()}
                if "indices" in p:
                    p["indices"] = acc_map[p["indices"]]
        for s in js.get("skins", []):
            s["inverseBindMatrices"] = acc_map[s["inverseBindMatrices"]]
        for an in js.get("animations", []):
            for s in an["samplers"]:
                s["input"] = acc_map[s["input"]]
                s["output"] = acc_map[s["output"]]
        self.bin = out


# --- Textures ---------------------------------------------------------------------------------------------------------

def _crop(path, box, w, h, mode="RGB"):
    im = Image.open(path).convert(mode)
    return np.asarray(im.crop(box).resize((w, h), Image.LANCZOS), dtype=np.float32) / 255.0


def _halves(path, mode="RGB"):
    a = _crop(path, OUTER_BOX, SIZE // 2, SIZE, mode)
    b = _crop(path, INNER_BOX, SIZE // 2, SIZE, mode)
    return np.concatenate([a, b], axis=1)


def _webp(arr, path, lossless=False):
    im = Image.fromarray(np.clip(arr * 255.0 + 0.5, 0, 255).astype(np.uint8))
    buf = BytesIO()
    im.save(buf, "WEBP", quality=92, method=6, lossless=lossless)
    open(path, "wb").write(buf.getvalue())
    return len(buf.getvalue())


def _fill(arr, mask):
    """Bouche les trous de l'atlas (marges noires entre îlots) par peinture de raccord (OpenCV Telea)."""
    import cv2
    img = np.clip(arr * 255.0 + 0.5, 0, 255).astype(np.uint8)
    out = cv2.inpaint(img, mask.astype(np.uint8), 9, cv2.INPAINT_TELEA)
    return out.astype(np.float32) / 255.0


def textures(tissu_dir, normal_png, out_dir):
    base = os.path.join(tissu_dir, PREFIX + "tissu")
    alb = _halves(base + ".webp")
    import cv2
    hole = (alb.max(axis=-1) < 0.035).astype(np.uint8)
    hole = cv2.dilate(hole, np.ones((5, 5), np.uint8))
    alb = _fill(alb, hole)
    # Ourlet usé : le bas de la cape (endroit et envers) s'assombrit sur les 12 derniers % (crasse, brûlure)
    v = np.linspace(0.0, 1.0, SIZE)[:, None, None]
    grime = 1.0 - 0.35 * np.clip((v - 0.86) / 0.12, 0.0, 1.0)
    alb *= grime
    orm = _fill(_halves(base + "_orm.webp"), hole)
    emi = _fill(_halves(base + "_emission.webp"), hole)
    n_atlas = _fill(_halves(base + "_n.webp"), hole) * 2.0 - 1.0
    # Fissures turquoise : les craquelures cyan de l'endroit luisent vers l'ourlet déchiré (planche de référence)
    crack = np.clip(((alb[..., 1] + alb[..., 2]) * 0.5 - alb[..., 0] - 0.10) * 6.0, 0.0, 1.0)
    crack[:, SIZE // 2:] = 0.0
    ramp = np.clip((v[..., 0] - 0.55) / 0.35, 0.0, 1.0)
    emi = np.maximum(emi, alb / grime * (crack * ramp * 1.6)[..., None])
    n_bake = np.asarray(Image.open(normal_png).convert("RGB").resize((SIZE, SIZE), Image.LANCZOS),
                        dtype=np.float32) / 255.0 * 2.0 - 1.0
    n_bake[..., :2] *= BAKE_STRENGTH
    # Fondu « whiteout » (repère tangent, OpenGL des deux côtés)
    n = np.stack([n_atlas[..., 0] + n_bake[..., 0], n_atlas[..., 1] + n_bake[..., 1],
                  n_atlas[..., 2] * n_bake[..., 2]], axis=-1)
    n /= np.linalg.norm(n, axis=-1, keepdims=True) + 1e-8
    report = {}
    for suffix, arr in (("", alb), ("_n", n * 0.5 + 0.5), ("_orm", orm), ("_emission", emi)):
        name = PREFIX + "cape" + suffix + ".webp"
        report[name] = _webp(arr, os.path.join(out_dir, name), lossless=False)
    return report


# --- Fusion ----------------------------------------------------------------------------------------------------------

def main():
    game_path, cape_path, normal_png, out_dir = sys.argv[1:5]
    js, bin_ = load(game_path)
    cjs, cbin = load(cape_path)
    os.makedirs(out_dir, exist_ok=True)
    gidx = {n.get("name"): i for i, n in enumerate(js["nodes"])}
    cidx = {n.get("name"): i for i, n in enumerate(cjs["nodes"])}
    if "cape_m_1" in gidx:
        sys.exit("le GLB de jeu a déjà les os de cape v27 : repartir du GLB v22 (git show <commit>:<chemin>)")
    skin = js["skins"][0]
    cskin = cjs["skins"][0]
    # 1. Repos identiques pour les os communs
    worst = 0.0
    for j in skin["joints"]:
        name = js["nodes"][j]["name"]
        a, b = trs(js["nodes"][j]), trs(cjs["nodes"][cidx[name]])
        q1, q2 = a[1], b[1]
        worst = max(worst, float(np.abs(a[0] - b[0]).max()), float(min(np.abs(q1 - q2).max(), np.abs(q1 + q2).max())))
    if worst > 1e-4:
        sys.exit("repos différents entre le jeu et la cape (écart %.6f) : exporter la cape depuis le rig v22" % worst)
    # 2. Nouveaux os : nœuds, parents, peau
    parent_of = {}
    for i, n in enumerate(cjs["nodes"]):
        for c in n.get("children", []):
            parent_of[c] = i
    out = Out(js, bin_)
    c_ibm = read_acc(cjs, cbin, cskin["inverseBindMatrices"])
    g_ibm = read_acc(js, bin_, skin["inverseBindMatrices"])
    new_ibm = [g_ibm]
    for name in NEW_BONES:
        cn = cjs["nodes"][cidx[name]]
        node = {k: cn[k] for k in ("name", "translation", "rotation", "scale") if k in cn}
        js["nodes"].append(node)
        gidx[name] = len(js["nodes"]) - 1
    for name in NEW_BONES:
        parent = cjs["nodes"][parent_of[cidx[name]]]["name"]
        js["nodes"][gidx[parent]].setdefault("children", []).append(gidx[name])
        skin["joints"].append(gidx[name])
        new_ibm.append(c_ibm[cskin["joints"].index(cidx[name])][None, :])
    skin["inverseBindMatrices"] = out.add(np.concatenate(new_ibm).astype(np.float32), 5126, "MAT4")
    # 3. Maillage
    joint_map = np.array([skin["joints"].index(gidx[cjs["nodes"][j]["name"]]) for j in cskin["joints"]],
                         dtype=np.uint16)
    cmesh = cjs["meshes"][cjs["nodes"][cidx["Cape27"]]["mesh"]]
    assert len(cmesh["primitives"]) == 1, "un seul matériau attendu sur Cape27"
    cp = cmesh["primitives"][0]
    attrs = {}
    for key in ("POSITION", "NORMAL", "TEXCOORD_0", "TANGENT"):
        if key in cp["attributes"]:
            arr = read_acc(cjs, cbin, cp["attributes"][key]).astype(np.float32)
            typ = {"POSITION": "VEC3", "NORMAL": "VEC3", "TEXCOORD_0": "VEC2", "TANGENT": "VEC4"}[key]
            attrs[key] = out.add(arr, 5126, typ, 34962, minmax=key == "POSITION")
    joints = joint_map[read_acc(cjs, cbin, cp["attributes"]["JOINTS_0"]).astype(np.int64)]
    attrs["JOINTS_0"] = out.add(joints.astype(np.uint16), 5123, "VEC4", 34962)
    w = read_acc(cjs, cbin, cp["attributes"]["WEIGHTS_0"]).astype(np.float32)
    w /= w.sum(axis=1, keepdims=True)
    # Bande sous la racine des chaînes (fesses) : le pantalon suit les cuisses, la cape non (poids des jambes retirés
    # dans Blender) -> la cuisse qui recule à la course traversait la cape près de la racine (mesuré : 1 à 3 sommets,
    # jusqu'à 4,6 cm). On y mêle une part de la cuisse du même côté, nulle au centre, maximale à 0,9 m.
    pos = read_acc(cjs, cbin, cp["attributes"]["POSITION"]).astype(np.float32)
    h = pos[:, 1]                                          # glTF : Y en haut (hauteur au repos, m)
    band = np.clip((0.975 - h) / 0.075, 0.0, 1.0) * np.clip((h - 0.80) / 0.06, 0.0, 1.0)
    side = np.clip(np.abs(pos[:, 0]) / 0.08, 0.0, 1.0)
    w_leg = LEG_BLEND * band * side
    left = gidx["mixamorig:LeftUpLeg"] if "mixamorig:LeftUpLeg" in gidx else None
    right = gidx["mixamorig:RightUpLeg"] if "mixamorig:RightUpLeg" in gidx else None
    n_leg = 0
    for i in np.nonzero(w_leg > 1e-3)[0]:
        leg_joint = skin["joints"].index(left if pos[i, 0] > 0 else right)
        slot = int(np.argmin(w[i]))
        w[i, slot] = 0.0
        w[i] *= (1.0 - w_leg[i]) / max(float(w[i].sum()), 1e-6)
        w[i, slot] = w_leg[i]
        joints[i, slot] = leg_joint
        n_leg += 1
    attrs["WEIGHTS_0"] = out.add(w, 5126, "VEC4", 34962)
    idx = read_acc(cjs, cbin, cp["indices"]).astype(np.uint32)
    ind = out.add(idx.astype(np.uint16) if idx.max() < 65535 else idx, 5123 if idx.max() < 65535 else 5125,
                  "SCALAR", 34963)
    # 4. Matière et textures
    atlas_dir = sys.argv[5] if len(sys.argv) > 5 else os.path.dirname(os.path.abspath(game_path))
    tex_report = textures(atlas_dir, normal_png, out_dir)
    first_img = len(js["images"])
    for suffix in ("", "_n", "_orm", "_emission"):
        js["images"].append({"name": "cape" + suffix, "uri": PREFIX + "cape" + suffix + ".webp",
                             "mimeType": "image/webp"})
        js["textures"].append({"sampler": 0, "extensions": {"EXT_texture_webp": {"source": len(js["images"]) - 1}}})
    t0 = len(js["textures"]) - 4
    tissu = next(m for m in js["materials"] if m["name"] == "M21F_TISSU")
    mat = json.loads(json.dumps(tissu))
    mat["name"] = "M27F_CAPE"
    mat["doubleSided"] = False
    mat["pbrMetallicRoughness"]["baseColorTexture"] = {"index": t0}
    mat["normalTexture"] = {"index": t0 + 1}
    mat["pbrMetallicRoughness"]["metallicRoughnessTexture"] = {"index": t0 + 2}
    mat["emissiveTexture"] = {"index": t0 + 3}
    js["materials"].append(mat)
    prim = {"attributes": attrs, "indices": ind, "material": len(js["materials"]) - 1}
    js["meshes"].append({"name": "Cape27", "primitives": [prim]})
    cape_node = js["nodes"][gidx["Cape"]]
    old_mesh = cape_node["mesh"]
    cape_node["mesh"] = len(js["meshes"]) - 1
    # Ancien maillage retiré (les index de maillage des autres nœuds suivent)
    del js["meshes"][old_mesh]
    for n in js["nodes"]:
        if "mesh" in n and n["mesh"] > old_mesh:
            n["mesh"] -= 1
    out.compact()
    while len(out.bin) % 4:
        out.bin.append(0)
    js["buffers"] = [{"byteLength": len(out.bin)}]
    js["asset"]["generator"] = js["asset"].get("generator", "") + " + tools/art/cape_fantassin_glb.py"
    jb = json.dumps(js, separators=(",", ":")).encode()
    while len(jb) % 4:
        jb += b" "
    glb = struct.pack("<III", 0x46546C67, 2, 12 + 8 + len(jb) + 8 + len(out.bin))
    glb += struct.pack("<II", len(jb), 0x4E4F534A) + jb + struct.pack("<II", len(out.bin), 0x004E4942) + bytes(out.bin)
    open(os.path.join(out_dir, "chr_fantassin_anim.glb"), "wb").write(glb)
    print(json.dumps({"glb_octets": len(glb), "os": len(skin["joints"]), "ecart_repos": worst,
                      "cape_triangles": int(idx.size // 3), "sommets_cuisse": n_leg, "cape_sommets": int(w.shape[0]),
                      "textures": tex_report, "premiere_image": first_img}, ensure_ascii=False, indent=1))


if __name__ == "__main__":
    main()
