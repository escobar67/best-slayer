"""Ennemis au squelette simplifié (Tank, Fissureur, Grand Recycleur) : les mêmes outils que les héros, sans os Mixamo.

Le reciblage d'Unreal (recibler_packs.py > SIMPLES) donne des poses brutes ; ici on lit, on penche, on repose au sol et on écrit cuit/*.json.
"""
import json
import os
import struct

import numpy as np

from controler_packs import FPS, Pack, inv, load, mul, sample, smooth_signs, turn

SOLES = {"tank": ("shin_L", "shin_R"), "fissureur": ("shin_L", "shin_R", "forearm_L", "forearm_R"), "grand_recycleur": ("foot_L", "foot_R")}


class Monster(Pack):
    def __init__(self, folder, glb=None):
        self.folder, self.who = folder, os.path.basename(os.path.normpath(folder))
        self.survey = load(os.path.join(folder, "releve.json"))
        self.ref = {k: np.array(v) for k, v in self.survey[self.who]["os"].items()}
        with open(glb or os.environ["BS_HEROS_GLB"], "rb") as handle:
            data = handle.read()
        size = struct.unpack("<I", data[12:16])[0]
        self.gltf, self.bin = json.loads(data[20:20 + size]), data[28 + size:]
        nodes = self.gltf["nodes"]
        self.parent = {nodes[c]["name"]: n["name"] for n in nodes for c in n.get("children", []) if "mesh" not in nodes[c]}
        self.skin = list(self.meshes())
        self.under = {}                    # points de chaque semelle, dans le repère de son os
        for part in self.skin:
            own = np.array(part["joints"])[np.arange(len(part["p"])), part["weights"].argmax(1)]
            for bone in SOLES[self.who]:
                p = part["p"][own == part["names"].index(bone)][:, :3] * 100
                if len(p):
                    p = np.stack([p[:, 0], p[:, 2], p[:, 1]], 1)          # GLB (x, haut, avant) vers Unreal (x, avant, haut)
                    p = p[p[:, 2] < p[:, 2].min() + 4]
                    here = self.ref[bone]
                    self.under[bone] = turn(np.repeat(inv(here[3:])[None], len(p), 0), p - here[:3])

    def low(self, dst):
        """Hauteur de la semelle la plus basse, par image."""
        out = []
        for bone, points in self.under.items():
            keys = dst[bone]
            out.append(np.min([keys[:, 2] + turn(keys[:, 3:], np.repeat(p[None], len(keys), 0))[:, 2] for p in points[:: max(len(points) // 24, 1)]], 0))
        return np.stack(out)

    def raw(self, name):
        data, _, dst = self.clip(name)
        return data["cible"]["duree_s"], self.down(dst)

    def down(self, dst):
        """Repère du composant vers repères locaux."""
        out = {}
        for bone, keys in dst.items():
            up = self.parent.get(bone)
            out[bone] = keys if up not in dst else np.concatenate([turn(inv(dst[up][:, 3:]), keys[:, :3] - dst[up][:, :3]), smooth_signs(mul(inv(dst[up][:, 3:]), keys[:, 3:]))], 1)
        return out


if __name__ == "__main__":
    import sys
    from PIL import Image, ImageDraw
    folder, out, mode, *names = sys.argv[1:]
    from controler_packs import draw
    m = Monster(folder)
    top = max(part["p"][:, 1].max() for part in m.skin) * 100
    big = max(top, max(np.ptp(part["p"][:, 0]) for part in m.skin) * 75) / 195
    W, H = 170, 215
    sheet = Image.new("RGB", (W * 16, (H + 18) * len(names)), (18, 18, 20))
    pen = ImageDraw.Draw(sheet)
    for r, name in enumerate(names):
        length, tracks = m.raw(name) if mode == "brut" else m.model_clip(name) if mode == "modele" else (lambda d: (d["info"]["duree_s"], {k: np.array(v) for k, v in d["os_locaux"].items()}))(load(os.path.join(folder, "cuit", name + ".json")))
        dst = m.world(tracks, tracks)
        n = len(next(iter(dst.values())))
        pen.text((4, r * (H + 18) + 3), "{}  {:.2f} s  semelle {:.0f} à {:.0f} cm".format(name, length, m.low(dst).min(0).min(), m.low(dst).min(0).max()), fill="white")
        for k in range(8):
            f = int(round(k * (n - 1) / 7))
            look = np.array([0, 0, top * 0.55])
            for v, eye in enumerate(([60, -430, 60], [-430, 60, 10])):
                shot = draw(m.skin, dst, f, look + np.array(eye, float) * big * 1.15, look, 27, (W * 2, H * 2))
                sheet.paste(Image.fromarray(shot).resize((W, H)), ((k + 8 * v) * W, r * (H + 18) + 18))
                pen.text(((k + 8 * v) * W + 3, r * (H + 18) + 20), "{:.2f}".format(f / (n - 1) * length), fill=(190, 190, 190))
    sheet.save(out, quality=82)
