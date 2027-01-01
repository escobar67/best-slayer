"""Ennemis au squelette simplifié (Tank, Fissureur, Grand Recycleur) : les mêmes outils que les héros, sans os Mixamo.

Le reciblage d'Unreal (recibler_packs.py > SIMPLES) donne des poses brutes ; ici on lit, on penche, on repose au sol et on écrit cuit/*.json.
"""
import json
import os
import struct

import numpy as np

from controler_packs import FPS, SWAP, Pack, between, inv, lean, load, mul, quat, sample, smooth_signs, turn

PELVIS = {"fissureur": "body", "tireur": "body", "petard": "body", "astrarique": "hover", "mere_crachat": "pelvis"}
SOLES = {"tireur": ("leg_FL", "leg_FR", "leg_ML", "leg_MR", "leg_BL", "leg_BR"), "petard": ("leg_L", "leg_R"), "arpenteur": ("leg_L", "leg_R"), "bourdon": ("shin_L", "shin_R"), "glaneur": ("shin_L", "shin_R"), "astrarique": (),
         "mere_crachat": ("foot_F_L", "foot_F_R", "foot_B_L", "foot_B_R"), "tank": ("shin_L", "shin_R"), "fissureur": ("shin_L", "shin_R", "forearm_L", "forearm_R"), "grand_recycleur": ("foot_L", "foot_R")}


class Monster(Pack):
    def __init__(self, folder, glb=None):
        self.folder, self.who = folder, os.path.basename(os.path.normpath(folder))
        self.pelvis = PELVIS.get(self.who, "hips")
        with open(glb or os.environ["BS_HEROS_GLB"], "rb") as handle:
            data = handle.read()
        size = struct.unpack("<I", data[12:16])[0]
        self.gltf, self.bin = json.loads(data[20:20 + size]), data[28 + size:]
        nodes = self.gltf["nodes"]
        self.parent = {nodes[c]["name"]: n["name"] for n in nodes for c in n.get("children", []) if "mesh" not in nodes[c]}
        self.skin = list(self.meshes())
        survey = os.path.join(folder, "releve.json")
        self.ref = {k: np.array(v) for k, v in load(survey)[self.who]["os"].items()} if os.path.exists(survey) else self.bind()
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

    def bind(self):
        """Pose de repos lue dans le GLB : même repère que le relevé d'Unreal (contrôlé sur le Fissureur et le Tank)."""
        skin, out = self.gltf["skins"][0], {}
        ibm = self.accessor(skin["inverseBindMatrices"]).reshape(-1, 4, 4).transpose(0, 2, 1).astype(float)
        for q, back in zip(skin["joints"], ibm):
            m = SWAP @ np.linalg.inv(back) @ SWAP
            spin = m[:3, :3] / np.linalg.norm(m[:3, :3], axis=0)
            out[self.gltf["nodes"][q]["name"]] = np.concatenate([m[:3, 3] * 100, quat(spin)])
        return out

    def low(self, dst):
        """Hauteur de la semelle la plus basse, par image."""
        out = []
        for bone, points in self.under.items():
            keys = dst[bone]
            out.append(np.min([keys[:, 2] + turn(keys[:, 3:], np.repeat(p[None], len(keys), 0))[:, 2] for p in points[:: max(len(points) // 24, 1)]], 0))
        return np.stack(out) if out else np.zeros((1, len(next(iter(dst.values())))))      # monstre sans pied (Astrarique)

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


class Forge:
    """Composition et écriture des gestes d'un monstre : mêmes fichiers que Kitchen (cuit/*.json, table des clips, note)."""
    def __init__(self, folder):
        self.m, self.folder = Monster(folder), folder
        os.makedirs(os.path.join(folder, "cuit"), exist_ok=True)
        self.cache, self.ready, self.report, self.table = {}, {}, {}, {}

    def take(self, name):
        if name not in self.cache:
            self.cache[name] = self.m.raw(name)
        return self.cache[name]

    def bend(self, tracks, bone, axis, deg):
        return lean(self.m, tracks, bone, axis, deg)

    def over(self, low, high, root="torso", w=1.0):
        """Bassin et jambes de `low`, buste (orientation dans le monde) et bras de `high`."""
        below, above, out = self.m.world(low, low), self.m.world(high, high), dict(low)
        chain, todo = [], [root]
        while todo:
            bone = todo.pop()
            chain.append(bone)
            todo += [b for b, up in self.m.parent.items() if up == bone and b in low]
        for bone in chain:
            keys = high[bone]
            if bone == root:
                up = self.m.parent[bone]
                keys = np.concatenate([low[bone][:, :3], smooth_signs(mul(inv(below[up][:, 3:]), above[bone][:, 3:]))], 1)
            out[bone] = between(low[bone], keys, w)
        return out

    def ground(self, tracks, loop=False, every=True):
        """Repose la semelle la plus basse au sol ; `every` : aussi quand elle flotte, sinon seulement quand elle s'enfonce."""
        low = self.m.low(self.m.world(tracks, tracks)).min(0)
        tracks = {b: v.copy() for b, v in tracks.items()}
        tracks[self.m.pelvis][:, 2] -= low if every else np.minimum(low, 0)
        return tracks

    def above(self, tracks):
        """Point le plus bas de tout le maillage, par image (mort, coup au sol)."""
        dst, out = self.m.world(tracks, tracks), None
        for part in self.m.skin:
            own = np.array(part["joints"])[np.arange(len(part["p"])), part["weights"].argmax(1)]
            p = np.stack([part["p"][:, 0], part["p"][:, 2], part["p"][:, 1]], 1) * 100
            for i, bone in enumerate(part["names"]):
                mine = p[own == i][::7]
                if len(mine) and bone in dst:
                    rest = self.m.ref[bone]
                    local = turn(np.repeat(inv(rest[3:])[None], len(mine), 0), mine - rest[:3])
                    z = np.array([(q[2] + turn(np.repeat(q[None, 3:], len(local), 0), local)[:, 2]).min() for q in dst[bone]])
                    out = z if out is None else np.minimum(out, z)
        return out

    def keep(self, name, source, tracks, loop=False, impact=None, hand=None, sizes=None):
        """`sizes` : taille d'un os et de ce qu'il porte, par image ({os: [1, …]}), pour un corps qui gonfle."""
        n = len(tracks[self.m.pelvis])
        if n % 2 == 0:                         # nombre pair d'intervalles : exigé par la compression d'Unreal
            tracks = {b: np.concatenate([k, k[-1:]]) for b, k in tracks.items()}
            n += 1
            sizes = {b: np.append(v, v[-1]) for b, v in (sizes or {}).items()}
        dst = self.m.world(tracks, tracks)
        info = dict(source=source, images_par_s=FPS, duree_s=round((n - 1) / FPS, 4), boucle=loop, semelle_cm=[round(float(x), 1) for x in (self.m.low(dst).min(), self.m.low(dst).min(0).max())])
        spins = {b: np.degrees(2 * np.arccos(np.clip(np.abs(np.sum(k[1:, 3:] * k[:-1, 3:], 1)), 0, 1))) for b, k in dst.items()}
        worst = max(spins, key=lambda b: spins[b].max())
        info["saut_max_deg_par_image"] = [worst, round(float(spins[worst].max())), round(float(spins[worst].argmax() / FPS), 2)]
        if loop:
            info["raccord_boucle_cm"] = round(float(max(np.linalg.norm(k[0, :3] - k[-1, :3]) for k in dst.values())), 2)
        if impact is not None:
            info["impact_s"] = impact
        self.ready[name], self.report[name] = (info["duree_s"], tracks), info
        self.table[name] = {"meta": {"impact": impact} if impact is not None else {}, "loop": loop}
        with open(os.path.join(self.folder, "cuit", name + ".json"), "w", encoding="utf-8") as handle:
            json.dump({"info": info, "os_locaux": {b: np.round(k, 5).tolist() for b, k in tracks.items()}, "tailles": {b: np.round(v, 4).tolist() for b, v in (sizes or {}).items()}}, handle)
        print("{:16}{:6.3f} s  semelle {}  saut {}  {}".format(name, info["duree_s"], info["semelle_cm"], info["saut_max_deg_par_image"], source))

    def finish(self, who, source, out_json, notes):
        with open(notes, "w", encoding="utf-8", newline="\n") as handle:
            json.dump({"gestes": self.report}, handle, ensure_ascii=False, indent=1)
        with open(out_json, "w", encoding="utf-8", newline="\n") as handle:
            json.dump({"_doc": "Gestes {} ({}) : boucles et instant d'impact (s). Les clips restent sur le PC (licence).".format(who, source), "clips": self.table}, handle, ensure_ascii=False, indent=1)
            handle.write("\n")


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
