"""Défauts d'une étoffe sur les vrais gestes, en chiffres : où un bras la traverse, où elle ne bouge pas.

Usage : python mesurer.py <heros> <prepare.glb> [geste …]      (il faut bpy, numpy et g++)
Chaque geste est joué comme en jeu : attente, geste, retour à l'attente (la course et la glisse : en avançant).
bras g/d : triangles du bras (de l'épaule aux doigts) qui coupent le tissu, moyenne des images et pire image ; raideur : ce que
chaque rang d'os tourne par rapport au buste, en degrés (écart type), du haut vers l'ourlet.
"""
import sys

import numpy as np
import bpy  # noqa: F401  (mathutils)
from mathutils.bvhtree import BVHTree

import cloth_scene as C

RATE = 30
MOVES = {"run": 7.0, "Float": 6.5, "kit__dash": 20.0, "Dash": 20.0, "kit__dash_attack": 6.0, "kit__run_start": 4.0}
REST = {"fantassin": "posture__idle", "severe": "banque__Spell_Simple_Idle_Loop"}


def shares(model, part, wanted):
    return (part["weights"] * np.array([wanted(n) for n in model.names])[part["joints"]]).sum(1)


class Meter:
    def __init__(self, hero, path):
        self.hero, self.model = hero, C.Model(path)
        self.cloth = C.cloth_bones(hero)
        self.sheet, self.arms = [], {"g": [], "d": []}
        for part in self.model.parts:
            woven = shares(self.model, part, lambda n: n in self.cloth)
            hit = woven[part["triangles"]].min(1) > 0.5
            self.sheet.append((part, part["triangles"][hit]))
            for side, word in (("g", "Left"), ("d", "Right")):
                limb = shares(self.model, part, lambda n: n.startswith("mixamorig_" + word) and any(k in n for k in ("Arm", "Hand"))
                              and not n.endswith("Shoulder"))
                self.arms[side].append((part, part["triangles"][limb[part["triangles"]].min(1) > 0.6]))
        self.chains = {}
        for i, n in enumerate(self.model.names):
            if n in self.cloth:
                stem, rank = n.rsplit("_", 1)
                self.chains.setdefault(stem, []).append((int(rank), i))
        self.chains = {k: [i for _, i in sorted(v)] for k, v in self.chains.items()}
        self.rest_hits = {s: self.crossed(self.model.rest)[s] for s in self.arms}

    def tree(self, pose, pieces, cache):
        points, faces, at = [], [], 0
        for part, tri in pieces:
            if len(tri):
                key = id(part)
                if key not in cache:
                    cache[key] = self.model.skin(pose, part)[0]
                points.append(cache[key])
                faces.append(tri + at)
                at += len(cache[key])
        return BVHTree.FromPolygons(np.concatenate(points).tolist(), np.concatenate(faces).tolist()) if points else None

    def crossed(self, pose):
        cache = {}
        cloth = self.tree(pose, self.sheet, cache)
        out = {}
        for side, pieces in self.arms.items():
            limb = self.tree(pose, pieces, cache)
            out[side] = {a for a, _ in limb.overlap(cloth)} if limb else set()
        return out

    def turns(self, poses):
        """Écart type de la direction de chaque os d'étoffe vue du buste, par rang."""
        rows = {}
        chest = self.model.names.index("mixamorig_Spine")
        for pose in poses:
            g = self.model.globals(pose)
            r = g[chest][:3, :3] / np.linalg.norm(g[chest][:3, 0])
            for name, bones in self.chains.items():
                for a, b in zip(bones, bones[1:]):
                    d = g[b][:3, 3] - g[a][:3, 3]
                    rows.setdefault((name, bones.index(a)), []).append(r.T @ d / np.linalg.norm(d))
        out = {}
        for (name, rank), dirs in rows.items():
            dirs = np.array(dirs)
            mean = dirs.mean(0)
            out.setdefault(rank, []).append(np.degrees(np.sqrt((np.arccos(np.clip(dirs @ (mean / np.linalg.norm(mean)), -1, 1)) ** 2).mean())))
        return [round(float(np.mean(out[k])), 1) for k in sorted(out)]

    def bend(self, pose):
        """Pli moyen entre deux os qui se suivent, du haut vers l'ourlet (degrés) : près de zéro, la toile est une planche."""
        g = self.model.globals(pose)[:, :3, 3]
        rows = []
        for bones in self.chains.values():
            d = np.diff(g[bones], axis=0)
            d /= np.linalg.norm(d, axis=1, keepdims=True)
            rows.append(np.degrees(np.arccos(np.clip((d[1:] * d[:-1]).sum(1), -1, 1))))
        most = max(map(len, rows))
        return np.array([np.mean([r[k] for r in rows if len(r) > k]) for k in range(most)])

    def play(self, clip):
        self.model.clip(clip, 0.0, False)
        length = min(self.model.tracks[clip][1], 3.0)
        idle, speed = REST[self.hero], MOVES.get(clip, 0.0)
        loop = clip in ("run", "Float") or "idle" in clip.lower()
        C.SCENES[self.hero]["_"] = [(0.5, idle, True, 0, 0, 0), (2.0 if clip in ("run", "Float") else length, clip, loop, speed, 0, 0), (0.5, idle, True, 0, 0, 0)]
        frames = C.track(self.model, self.hero, "_", RATE)
        return C.simulate(self.model, self.hero, frames)[0]


def main(hero, path, *clips):
    meter = Meter(hero, path)
    print("au repos du modèle : bras g {} d {}".format(*(len(meter.rest_hits[s]) for s in "gd")))
    for clip in clips or [a["name"] for a in meter.model.gltf["animations"] if a["name"].startswith(("kit__", "posture__", "proc__", "quaternius__", "run", "Float", "banque__Spell", "Hover", "death", "Death", "Dash", "Crown", "Cast"))]:
        poses = meter.play(clip)
        hits = [meter.crossed(p) for p in poses[::2]]
        n = {s: [len(h[s]) for h in hits] for s in "gd"}
        print("{:26s} bras g {:5.1f} / {:4d} à {:.2f} s   d {:5.1f} / {:4d} à {:.2f} s   raideur {}".format(
            clip, *sum(((np.mean(n[s]), max(n[s]), np.argmax(n[s]) * 2 / RATE) for s in "gd"), ()), meter.turns(poses)), flush=True)


if __name__ == "__main__":
    main(*sys.argv[1:])
