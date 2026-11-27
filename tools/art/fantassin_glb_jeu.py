#!/usr/bin/env python3
"""GLB de JEU du Fantassin depuis le GLB d'essai de Blender (v22, 2026-11-27).

  python3 -I tools/art/fantassin_glb_jeu.py <glb_essai_v22> <ancien_glb_jeu> <dossier_sortie> [taille_max]

- Textures : PNG embarqués -> WebP EXTERNES `chr_fantassin_anim_<nom>.webp` (EXT_texture_webp, côte à côte avec le
  GLB, comme les autres héros), 2048 max. Rien n'est embarqué deux fois (Godot n'a pas à les extraire).
- Animations : les 10 clips Mixamo de l'ancien GLB de jeu (idle, run, attack_1..3, throw, dash, jump, hit, death)
  sont RECIBLÉS sur le squelette v22 (repos différents : rouleaux d'os jusqu'à 94°, membres plus longs). Méthode
  par os, dans le repère du rig : G_nouveau = D * A * G_repos_nouveau, avec D = G_ancien * G_repos_ancien^-1 (geste
  de l'ancien clip) et A = arc qui amène la direction de l'os au repos du nouveau sur celle de l'ancien (les deux
  repos n'ont pas tout à fait la même posture). Bassin : décalage de l'ancien clip mis à l'échelle de la hauteur
  de hanche. Les DOIGTS ne sont pas animés : la main droite v22 est fermée sur la poignée AU REPOS ; reprendre les
  pistes de doigts Mixamo la fermerait une deuxième fois (handoff-fantassin-3d.md § v22). Main droite : rotation
  constante de 52,5° (repère de la main) pour que la LAME garde la direction de l'ancien modèle dans chaque clip.
- Épée : axe de la lame ramené sur +Y du nœud `Epee` (dans le GLB de Blender il suivait -Z), rendu identique.
- Nœuds, os, poids, matières : ceux du GLB v22, inchangés.
- Ensuite : `godot --headless --path . -s tools/art/recibler_ultime_fantassin.gd` (clip d'ultime) puis
  `godot --headless --path . -s tools/qa/verif_fantassin_v22.gd` (contrôle).
"""
import json
import os
import struct
import sys
from io import BytesIO

import numpy as np
from PIL import Image
from scipy.spatial.transform import Rotation as R, Slerp

PREFIX = "chr_fantassin_anim_"
BONES = ["Hips", "Spine", "Spine1", "Spine2", "Neck", "Head",
         "LeftShoulder", "LeftArm", "LeftForeArm", "LeftHand",
         "RightShoulder", "RightArm", "RightForeArm", "RightHand",
         "LeftUpLeg", "LeftLeg", "LeftFoot", "LeftToeBase",
         "RightUpLeg", "RightLeg", "RightFoot", "RightToeBase"]
# Os -> os dont la direction sert à aligner les deux repos
AIM = {"Hips": "Spine", "Spine": "Spine1", "Spine1": "Spine2", "Spine2": "Neck", "Neck": "Head",
       "Head": "HeadTop_End",
       "LeftShoulder": "LeftArm", "LeftArm": "LeftForeArm", "LeftForeArm": "LeftHand", "LeftHand": "LeftHandIndex1",
       "RightShoulder": "RightArm", "RightArm": "RightForeArm", "RightForeArm": "RightHand",
       "RightHand": "RightHandIndex1",
       "LeftUpLeg": "LeftLeg", "LeftLeg": "LeftFoot", "LeftFoot": "LeftToeBase", "LeftToeBase": "LeftToe_End",
       "RightUpLeg": "RightLeg", "RightLeg": "RightFoot", "RightFoot": "RightToeBase",
       "RightToeBase": "RightToe_End"}
M = "mixamorig:"


def load(path):
    data = open(path, "rb").read()
    jlen = struct.unpack("<I", data[12:16])[0]
    js = json.loads(data[20:20 + jlen])
    o = 20 + jlen
    blen = struct.unpack("<I", data[o:o + 4])[0]
    return js, data[o + 8:o + 8 + blen]


def accessor(js, bin_, i):
    a = js["accessors"][i]
    v = js["bufferViews"][a["bufferView"]]
    n = {"SCALAR": 1, "VEC3": 3, "VEC4": 4}[a["type"]]
    off = v.get("byteOffset", 0) + a.get("byteOffset", 0)
    arr = np.frombuffer(bin_, dtype=np.float32, count=a["count"] * n, offset=off)
    return arr.reshape(a["count"], n) if n > 1 else arr


class Rig:
    """Repos d'un rig glTF : transformées locales et globales (repère du nœud racine `Fantassin_Rig` exclu)."""

    def __init__(self, js):
        self.js = js
        self.idx = {n.get("name"): i for i, n in enumerate(js["nodes"])}
        self.parent = {}
        for i, n in enumerate(js["nodes"]):
            for c in n.get("children", []):
                self.parent[c] = i
        self.root = self.idx["Fantassin_Rig"]

    def local(self, i):
        n = self.js["nodes"][i]
        return (np.array(n.get("translation", [0, 0, 0]), float),
                R.from_quat(n.get("rotation", [0, 0, 0, 1])))

    def chain(self, i):
        out = []
        while i != self.root:
            out.append(i)
            i = self.parent[i]
        return out[::-1]

    def glob(self, i, override=None):
        """Position et rotation globales (repère du rig) ; override = {nœud: (t, r)} pour une pose."""
        t, r = np.zeros(3), R.identity()
        for k in self.chain(i):
            lt, lr = override[k] if override and k in override else self.local(k)
            t = t + r.apply(lt)
            r = r * lr
        return t, r


def sample(js, bin_, an, times):
    """{(nœud, chemin): valeurs aux instants `times`}."""
    out = {}
    for c in an["channels"]:
        s = an["samplers"][c["sampler"]]
        t = accessor(js, bin_, s["input"]).astype(float)
        v = accessor(js, bin_, s["output"]).astype(float)
        path = c["target"]["path"]
        step = s.get("interpolation", "LINEAR") == "STEP"
        if len(t) == 1 or step:
            k = np.clip(np.searchsorted(t, times, side="right") - 1, 0, len(t) - 1)
            vals = v[k]
        elif path == "rotation":
            tt = np.clip(times, t[0], t[-1])
            vals = Slerp(t, R.from_quat(v))(tt).as_quat()
        else:
            vals = np.stack([np.interp(times, t, v[:, d]) for d in range(v.shape[1])], 1)
        out[(c["target"]["node"], path)] = vals
    return out


def retarget(old_js, old_bin, new_js):
    old, new = Rig(old_js), Rig(new_js)
    clips = []
    # Alignement des repos : A par os (repère du rig)
    align = {}
    for b in BONES:
        po, _ = old.glob(old.idx[M + b])
        co, _ = old.glob(old.idx[M + AIM[b]])
        pn, _ = new.glob(new.idx[M + b])
        cn, _ = new.glob(new.idx[M + AIM[b]])
        vo = (co - po) / np.linalg.norm(co - po)
        vn = (cn - pn) / np.linalg.norm(cn - pn)
        axis = np.cross(vn, vo)
        ang = np.arctan2(np.linalg.norm(axis), np.dot(vn, vo))
        align[b] = R.from_rotvec(axis / max(np.linalg.norm(axis), 1e-9) * ang) if ang > 1e-6 else R.identity()
    # Main droite : la lame doit garder la direction pour laquelle les clips ont été faits. Sans correction, la prise
    # v22 (lame sortant du poing autrement que l'ancien modèle) décale la lame de ~52° dans TOUS les clips (épée à
    # l'horizontale au repos au lieu d'être levée). K = rotation constante dans le repère de la main qui ramène l'axe
    # de la lame v22 sur celui de l'ancienne ; le poignet se plie d'autant, la prise (doigts fermés) est gardée.
    _, go = old.glob(old.idx[M + "RightHand"])
    _, gn = new.glob(new.idx[M + "RightHand"])
    c_hand = go.inv() * align["RightHand"] * gn
    e_old = old.local(old.idx["Epee"])[1]
    e_new = new.local(new.idx["Epee"])[1]
    want = (c_hand.inv() * e_old).apply([0, 1, 0])
    have = e_new.apply([0, 1, 0])
    axis = np.cross(have, want)
    ang = np.arctan2(np.linalg.norm(axis), np.dot(have, want))
    k_hand = R.from_rotvec(axis / max(np.linalg.norm(axis), 1e-9) * ang)
    hip_old = old.glob(old.idx[M + "Hips"])[0]
    hip_new = new.glob(new.idx[M + "Hips"])[0]
    # hauteur de hanche : composante « haut » dans le repère du rig = celle qui sépare la hanche du pied
    foot_old = old.glob(old.idx[M + "LeftFoot"])[0]
    foot_new = new.glob(new.idx[M + "LeftFoot"])[0]
    k_height = np.linalg.norm(hip_new - foot_new) / np.linalg.norm(hip_old - foot_old)
    report = {"k_hanche": round(float(k_height), 4),
              "poignet_lame_deg": round(float(ang * 57.2958), 1),
              "alignement_deg": {b: round(float(align[b].magnitude() * 57.2958), 1) for b in BONES}}
    for an in old_js["animations"]:
        times = np.unique(np.concatenate([accessor(old_js, old_bin, s["input"]) for s in an["samplers"]]))
        times = times.astype(float)
        ch = sample(old_js, old_bin, an, times)
        rot_keys = {b: [] for b in BONES}
        hip_keys = []
        for fi in range(len(times)):
            pose_old = {}
            for (node, path), vals in ch.items():
                t, r = pose_old.get(node, old.local(node))
                if path == "rotation":
                    r = R.from_quat(vals[fi])
                elif path == "translation":
                    t = vals[fi]
                pose_old[node] = (t, r)
            pose_new = {}
            for b in BONES:   # ordre parent -> enfant
                io, inn = old.idx[M + b], new.idx[M + b]
                _, g_old = old.glob(io, pose_old)
                _, g_old_rest = old.glob(io)
                _, g_new_rest = new.glob(inn)
                g_new = g_old * g_old_rest.inv() * align[b] * g_new_rest
                if b == "RightHand":
                    g_new = g_new * k_hand
                par = new.parent[inn]
                _, g_par = new.glob(par, pose_new) if par != new.root else (None, R.identity())
                lr = g_par.inv() * g_new
                pose_new[inn] = (new.local(inn)[0], lr)
                rot_keys[b].append(lr.as_quat())
            # bassin : décalage de l'ancien clip, à l'échelle
            t_old = pose_old.get(old.idx[M + "Hips"], old.local(old.idx[M + "Hips"]))[0]
            t_new = new.local(new.idx[M + "Hips"])[0] + (t_old - old.local(old.idx[M + "Hips"])[0]) * k_height
            hip_keys.append(t_new)
        clips.append((an["name"], times, rot_keys, np.array(hip_keys)))
    return clips, report


def fix_sword_axis(js, out):
    node = next(n for n in js["nodes"] if n.get("name") == "Epee")
    rx = R.from_euler("x", -90, degrees=True)
    node["rotation"] = list((R.from_quat(node.get("rotation", [0, 0, 0, 1])) * rx).as_quat())
    inv = rx.inv()
    done = set()
    buf = bytearray(out)
    for prim in js["meshes"][node["mesh"]]["primitives"]:
        for attr in ("POSITION", "NORMAL", "TANGENT"):
            ai = prim["attributes"].get(attr)
            if ai is None or ai in done:
                continue
            done.add(ai)
            a = js["accessors"][ai]
            v = js["bufferViews"][a["bufferView"]]
            assert v.get("byteStride") in (None, 12, 16) and a["componentType"] == 5126
            n = 4 if a["type"] == "VEC4" else 3
            off = v["byteOffset"] + a.get("byteOffset", 0)
            arr = np.frombuffer(bytes(buf[off: off + a["count"] * n * 4]), dtype=np.float32).reshape(-1, n).copy()
            arr[:, :3] = inv.apply(arr[:, :3].astype(float))
            buf[off: off + arr.nbytes] = arr.astype(np.float32).tobytes()
            if attr == "POSITION":
                a["min"], a["max"] = arr.min(0).tolist(), arr.max(0).tolist()
    return buf


def webp_bytes(png, max_size, normal):
    im = Image.open(BytesIO(png))
    im.load()
    mode = "RGBA" if im.mode in ("RGBA", "LA") and np.array(im.getchannel("A")).min() < 250 else "RGB"
    im = im.convert(mode)
    if max(im.size) > max_size:
        im = im.resize((max_size, max_size), Image.LANCZOS)
    buf = BytesIO()
    im.save(buf, "WEBP", quality=92 if normal else 85, method=6)
    return buf.getvalue(), im.size


def short_name(name):
    """chr_fantassin_v22_peau_albedo -> peau ; …_normal -> peau_n ; …_emission -> peau_emission ; …_orm -> peau_orm."""
    base = name.split("_", 3)[3] if name.startswith("chr_fantassin_v") else name
    for suf, rep in (("_albedo", ""), ("_normal", "_n"), ("_emission", "_emission"), ("_orm", "_orm")):
        if base.endswith(suf):
            return base[: -len(suf)] + rep
    return base


def main():
    src, old_path, out_dir = sys.argv[1:4]
    max_size = int(sys.argv[4]) if len(sys.argv) > 4 else 2048
    js, bin_ = load(src)
    old_js, old_bin = load(old_path)
    os.makedirs(out_dir, exist_ok=True)
    normal_imgs = set()
    for m in js["materials"]:
        if "normalTexture" in m:
            normal_imgs.add(js["textures"][m["normalTexture"]["index"]]["source"])
    # 1. Images -> WebP externes
    image_views = set()
    tex_report = []
    for i, img in enumerate(js["images"]):
        v = js["bufferViews"][img["bufferView"]]
        png = bin_[v.get("byteOffset", 0): v.get("byteOffset", 0) + v["byteLength"]]
        data, size = webp_bytes(png, max_size, i in normal_imgs)
        fname = PREFIX + short_name(img["name"]) + ".webp"
        open(os.path.join(out_dir, fname), "wb").write(data)
        image_views.add(img["bufferView"])
        js["images"][i] = {"name": short_name(img["name"]), "uri": fname, "mimeType": "image/webp"}
        tex_report.append((fname, size, len(data)))
    for t in js["textures"]:
        s = t.pop("source")
        t["extensions"] = {"EXT_texture_webp": {"source": s}}
    js.setdefault("extensionsUsed", [])
    if "EXT_texture_webp" not in js["extensionsUsed"]:
        js["extensionsUsed"].append("EXT_texture_webp")
    # 2. Tampon reconstruit sans les images
    out = bytearray()
    remap = {}
    views = []
    for i, v in enumerate(js["bufferViews"]):
        if i in image_views:
            continue
        chunk = bin_[v.get("byteOffset", 0): v.get("byteOffset", 0) + v["byteLength"]]
        while len(out) % 4:
            out.append(0)
        nv = dict(v)
        nv["byteOffset"] = len(out)
        out += chunk
        remap[i] = len(views)
        views.append(nv)
    js["bufferViews"] = views
    for a in js["accessors"]:
        if "bufferView" in a:
            a["bufferView"] = remap[a["bufferView"]]
    # 3. Épée : dans le GLB de Blender sa lame suit -Z du nœud (le +Y de Blender) ; le jeu attend la lame sur +Y du
    #    nœud `Epee` (player.gd > _fit_sword, hero_animator.gd > _build_plunge_poses, pose_builder_test). On tourne
    #    le repère du nœud de -90° autour de X et les sommets de +90° : rendu identique, axe +Y = vers la pointe.
    out = fix_sword_axis(js, out)
    # 4. Clips reciblés
    clips, report = retarget(old_js, old_bin, js)
    idx = {n.get("name"): i for i, n in enumerate(js["nodes"])}

    def add_acc(arr, typ):
        nonlocal out
        while len(out) % 4:
            out.append(0)
        arr = np.ascontiguousarray(arr, dtype=np.float32)
        js["bufferViews"].append({"buffer": 0, "byteOffset": len(out), "byteLength": arr.nbytes})
        out += arr.tobytes()
        a = {"bufferView": len(js["bufferViews"]) - 1, "componentType": 5126, "count": int(arr.shape[0]),
             "type": typ}
        if typ == "SCALAR":
            a["min"], a["max"] = [float(arr.min())], [float(arr.max())]
        js["accessors"].append(a)
        return len(js["accessors"]) - 1

    js["animations"] = []
    for name, times, rot_keys, hips in clips:
        inp = add_acc(times, "SCALAR")
        samplers, channels = [], []
        for b in BONES:
            q = np.array(rot_keys[b])
            # continuité des quaternions (pas de saut de signe)
            for k in range(1, len(q)):
                if np.dot(q[k], q[k - 1]) < 0:
                    q[k] = -q[k]
            samplers.append({"input": inp, "output": add_acc(q, "VEC4"), "interpolation": "LINEAR"})
            channels.append({"sampler": len(samplers) - 1, "target": {"node": idx[M + b], "path": "rotation"}})
        samplers.append({"input": inp, "output": add_acc(hips, "VEC3"), "interpolation": "LINEAR"})
        channels.append({"sampler": len(samplers) - 1, "target": {"node": idx[M + "Hips"], "path": "translation"}})
        js["animations"].append({"name": name, "samplers": samplers, "channels": channels})
    while len(out) % 4:
        out.append(0)
    js["buffers"] = [{"byteLength": len(out)}]
    js["asset"]["generator"] = js["asset"].get("generator", "") + " + tools/art/fantassin_glb_jeu.py"
    jb = json.dumps(js, separators=(",", ":")).encode()
    while len(jb) % 4:
        jb += b" "
    glb = struct.pack("<III", 0x46546C67, 2, 12 + 8 + len(jb) + 8 + len(out))
    glb += struct.pack("<II", len(jb), 0x4E4F534A) + jb + struct.pack("<II", len(out), 0x004E4942) + bytes(out)
    open(os.path.join(out_dir, "chr_fantassin_anim.glb"), "wb").write(glb)
    total = len(glb) + sum(r[2] for r in tex_report)
    print(json.dumps({"glb_octets": len(glb), "textures": [(f, list(s), n) for f, s, n in tex_report],
                      "total_octets": total, "clips": [c[0] for c in clips], **report}, ensure_ascii=False,
                     indent=1))


if __name__ == "__main__":
    main()
