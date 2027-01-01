"""Corrige et contrôle, hors d'Unreal, les gestes passés sur le Fantassin par recibler_packs.py ; dessine un aperçu rapide.

Usage (Python 3, numpy, Pillow) :
  python controler_packs.py <Saved/reciblage> corriger            corrige/*.json : main droite, avant-bras, poing fermé
        BS_PRISE=e (défaut) : lame du pack, poignet au plus WRIST_MAX degrés plus plié que dans le pack ; le reste devient un
        décalage de la lame, lissé, BLADE_MAX degrés au plus. Pieds : jamais sous le sol, verrouillés quand le pack les pose.
        Autres prises, pour comparer : a lame exacte au poignet ; b poignet du pack, lame décalée ; c poignet du pack, épée tournée dans le
        poing ; d comme c, avec WRIST_MAX degrés au plus pris par le poignet
  python controler_packs.py <Saved/reciblage> comparer <image.jpg> <chiffres.json> <pack__geste>   les quatre prises côte à côte
  python controler_packs.py <Saved/reciblage> mesurer <sortie.json>   durée, impact, racine, défauts par geste (après correction)
  python controler_packs.py <Saved/reciblage> lot <image.jpg> <chiffres.json> <pack__geste> [...]   corrige, mesure et dessine :
        6 instants vus de trois quarts arrière, puis la main d'épée à l'impact
  python controler_packs.py <Saved/reciblage> verifier   compare les os relus dans Unreal après « appliquer » aux os corrigés
  python controler_packs.py <Saved/reciblage> apercu <image.jpg> <pack__geste> [...]   8 poses par geste, trois quarts et caméra de jeu
Repère : composant d'Unreal, cm, le Fantassin regarde +Y, sa gauche est +X. Quaternions (x, y, z, w).
"""
import io
import json
import os
import struct
import sys

import numpy as np

HERE = os.path.dirname(os.path.abspath(__file__))
GLB = os.path.join(HERE, "..", "props", "chr_fantassin_tripo_jeu.glb")
# Réglages par héros. Le dossier de travail dit lequel : Saved/reciblage (Fantassin) ou Saved/reciblage/<héros>.
# arme : lit garde et pointe dans presentation.json ; sinon la « lame » des mesures va du poignet `main` au bout de ses doigts.
# vole : jamais de pied posé (le jeu ajoute la hauteur de vol, cm). GLB : BS_HEROS_GLB pour les héros dont le modèle reste sur le PC.
HEROES = {"fantassin": {"glb": GLB, "corps": "Fantassin", "arme": True, "vole": 0.0, "taille": 1.088},
          "severe": {"glb": os.environ.get("BS_HEROS_GLB", ""), "corps": None, "arme": False, "main": "Right", "vole": 22.0, "taille": 1.0},
          "breche": {"glb": os.environ.get("BS_HEROS_GLB", ""), "corps": None, "arme": False, "main": "Right", "vole": 0.0, "taille": 1.075},
          "demain_9": {"glb": os.environ.get("BS_HEROS_GLB", ""), "corps": None, "arme": False, "main": "Right", "vole": 0.0, "taille": 0.893}}
for monstre in ("faucheur", "contremaitre"):      # ennemis au squelette Mixamo : mêmes outils que les héros
    HEROES[monstre] = {"glb": os.environ.get("BS_HEROS_GLB", ""), "corps": None, "arme": False, "main": "Right", "vole": 0.0, "taille": 1.0}
CLOTH = ("robe_", "traine_", "voile_")        # os de tissu, laissés au jeu (Data/etoffes.json)
PRESENTATION = os.path.join(HERE, "..", "..", "BestSlayer", "Data", "presentation.json")
M = "mixamorig_"
HAND, FOREARM = M + "RightHand", M + "RightForeArm"
TWIST_SHARE = 0.5              # part de la torsion du poignet rendue à l'avant-bras (le Fantassin n'a pas d'os de torsion)
WRIST_MAX = 20.0               # prise d : flexion ajoutée au poignet, degrés
HANDLE_BACK, HANDLE_RADIUS, FINGER_RADIUS = 13.5, 1.9, 0.75   # cm : milieu du poing derrière la garde ; fantassin_sans_cape.py
BLADE_MAX, FLEX_MAX = 20.0, 80.0      # prise e : décalage de lame au plus, flexion totale au plus (degrés)
PLANT_SPEED, PLANT_HEIGHT = 12.0, 3.0  # pied posé dans le pack : avant-pied plus lent (cm/s) et plus bas (cm) que cela
EASE = 6                               # images d'entrée et de sortie du verrouillage d'un pied
LOOPS = {"Idle", "Idle_TravelMode", "Jog_Fwd", "Sprint_Fwd", "TravelMode_Fwd", "RMB_Targeting", "Jump_Apex", "Jump_Fall", "Stun_Idle", "Stun_Loop",
         "Ability_Q_Targeting"}
# Corps en capsules : (os, os, rayon cm)
BODY = [(M + "Hips", M + "Spine2", 12.0), (M + "Spine2", M + "Neck", 12.0), (M + "Head", M + "HeadTop_End", 8.0)]
LEGS = [(M + s + a, M + s + b, r) for s in ("Left", "Right") for a, b, r in (("UpLeg", "Leg", 7.0), ("Leg", "Foot", 4.5))]


def mul(a, b):
    ax, ay, az, aw = np.moveaxis(a, -1, 0)
    bx, by, bz, bw = np.moveaxis(b, -1, 0)
    return np.stack([aw * bx + ax * bw + ay * bz - az * by, aw * by - ax * bz + ay * bw + az * bx,
                     aw * bz + ax * by - ay * bx + az * bw, aw * bw - ax * bx - ay * by - az * bz], -1)


def inv(q):
    return q * np.array([-1, -1, -1, 1.0])


def turn(q, v):
    v = np.broadcast_to(v, q.shape[:-1] + (3,))
    t = 2 * np.cross(q[..., :3], v)
    return v + q[..., 3:] * t + np.cross(q[..., :3], t)


def unit(v):
    return v / np.maximum(np.linalg.norm(v, axis=-1, keepdims=True), 1e-9)


def matrix(q):
    return np.stack([turn(q, e) for e in np.eye(3)], -1)


def quat(m):
    """Matrices de rotation -> quaternions (Shepperd, vectorisé)."""
    m = np.asarray(m)
    t = np.stack([m[..., 0, 0] - m[..., 1, 1] - m[..., 2, 2], m[..., 1, 1] - m[..., 0, 0] - m[..., 2, 2],
                  m[..., 2, 2] - m[..., 0, 0] - m[..., 1, 1], m[..., 0, 0] + m[..., 1, 1] + m[..., 2, 2]], -1)
    k = np.empty(m.shape[:-2] + (4, 4))
    k[..., 0, 1] = k[..., 1, 0] = m[..., 0, 1] + m[..., 1, 0]
    k[..., 0, 2] = k[..., 2, 0] = m[..., 0, 2] + m[..., 2, 0]
    k[..., 1, 2] = k[..., 2, 1] = m[..., 1, 2] + m[..., 2, 1]
    k[..., 0, 3] = k[..., 3, 0] = m[..., 2, 1] - m[..., 1, 2]
    k[..., 1, 3] = k[..., 3, 1] = m[..., 0, 2] - m[..., 2, 0]
    k[..., 2, 3] = k[..., 3, 2] = m[..., 1, 0] - m[..., 0, 1]
    for i in range(4):
        k[..., i, i] = t[..., i]
    return np.linalg.eigh(k)[1][..., -1]


def runs(mask):
    """Suites de vrais : [(début, fin exclue)]."""
    edge = np.diff(np.r_[0, np.asarray(mask).astype(int), 0])
    return list(zip(np.flatnonzero(edge == 1), np.flatnonzero(edge == -1)))


def ease(x):
    x = np.clip(x, 0, 1)
    return x * x * (3 - 2 * x)


def soften(v, loop, bound, reach=5):
    """Lisse sans franchir la borne : extremum glissant, puis moyenne en cloche de même portée."""
    mode = "wrap" if loop and len(v) > 2 * reach else "edge"
    def slide(x):
        return np.stack([np.pad(x, reach, mode=mode)[i:i + len(x)] for i in range(2 * reach + 1)])
    bell = np.exp(-0.5 * (np.arange(-reach, reach + 1) / (reach / 2)) ** 2)
    return (slide(bound(slide(v), axis=0)) * (bell / bell.sum())[:, None]).sum(0)


def arc(a, b):
    """Plus court chemin de la direction a à la direction b."""
    a, b = unit(a), unit(b)
    return unit(np.concatenate([np.cross(a, b), 1 + (a * b).sum(1, keepdims=True)], 1))


def basis(first, second):
    a = unit(first)
    b = unit(second - (second * a).sum(-1, keepdims=True) * a)
    return np.stack([a, b, np.cross(a, b)], -1)


def smooth_signs(q):
    q = q.copy()
    for i in range(1, len(q)):
        if (q[i] * q[i - 1]).sum() < 0:
            q[i] = -q[i]
    return q


def load(path):
    with open(path, encoding="utf-8") as handle:
        return json.load(handle)


class Pack:
    pelvis = M + "Hips"
    def __init__(self, folder):
        self.folder = folder
        self.survey = load(os.path.join(folder, "releve.json"))
        who = os.path.basename(os.path.normpath(folder))
        self.who = who if who in HEROES else "fantassin"
        self.setup = HEROES[self.who]
        self.armed = self.setup["arme"]
        self.ref = {k: np.array(v) for k, v in self.survey[self.who]["os"].items()}
        self.striker = HAND if self.armed else M + self.setup["main"] + "Hand"
        if self.armed:
            weapon = load(PRESENTATION)["models"][self.who]["weapon"]
            self.guard, self.tip = np.array(weapon["guard_m"]) * 100, np.array(weapon["tip_m"]) * 100
        else:                                  # du poignet au bout du majeur
            self.guard = np.zeros(3)
            self.tip = turn(inv(self.ref[self.striker][3:]), self.ref[self.striker + "Middle3"][:3] - self.ref[self.striker][:3]) * 1.15
        self.pivot = self.guard - unit(self.tip - self.guard) * HANDLE_BACK
        self.finger = turn(inv(self.ref[HAND][3:]), self.ref[HAND + "Middle1"][:3] - self.ref[HAND][:3])
        with open(self.setup["glb"], "rb") as handle:
            data = handle.read()
        size = struct.unpack("<I", data[12:16])[0]
        self.gltf, self.bin = json.loads(data[20:20 + size]), data[28 + size:]
        nodes = self.gltf["nodes"]
        for node in nodes:                     # « mixamorig:Hips » devient « mixamorig_Hips » à l'import d'Unreal
            node["name"] = node.get("name", "").replace(":", "_")
        self.parent = {nodes[c]["name"]: n["name"] for n in nodes for c in n.get("children", [])}

    def names(self, only=()):
        found = sorted(f[:-5] for f in os.listdir(os.path.join(self.folder, "poses")) if f.endswith(".json"))
        return [n for n in found if not only or n in only]

    def clip(self, name, corrected=True):
        data = load(os.path.join(self.folder, "poses", name + ".json"))
        src = {k: np.array(v) for k, v in data["source"]["os"].items()}
        dst = {k: np.array(v) for k, v in data["cible"]["os"].items()}
        fixed = os.path.join(self.folder, "corrige", name + ".json")
        if corrected and os.path.exists(fixed):
            dst = self.world(dst, {k: np.array(v) for k, v in load(fixed)["os_locaux"].items()})
        return data, src, dst

    def world(self, dst, local):
        """Remonte les os locaux corrigés (et leurs enfants) dans le repère du composant."""
        out, order = {}, list(dst)
        for bone in order:
            up = self.parent.get(bone)
            if up not in dst:
                out[bone] = local.get(bone, dst[bone])
                continue
            if bone in local:
                rel = local[bone]
            else:
                rel = np.concatenate([turn(inv(dst[up][:, 3:]), dst[bone][:, :3] - dst[up][:, :3]), mul(inv(dst[up][:, 3:]), dst[bone][:, 3:])], 1)
            q = mul(out[up][:, 3:], rel[:, 3:])
            out[bone] = np.concatenate([out[up][:, :3] + turn(out[up][:, 3:], rel[:, :3]), q], 1)
        return out

    def source_blade(self, pack, src):
        """Garde et pointe de la lame du pack."""
        if pack == "greystone":
            return src["sword_bottom"][:, :3], src["sword_top"][:, :3]
        arm = self.survey["kwang"]["arme"]
        points = []
        for key in ("FX_weapon_base", "FX_weapon_tip"):
            bone, where = arm[key]
            points.append(src[bone][:, :3] + turn(src[bone][:, 3:], np.array(where)))
        return points

    def blade(self, dst, sword=None):
        """Garde et pointe ; sword : rotation de l'épée dans le poing (prises c et d), autour du milieu de la fusée."""
        h = dst[self.striker]
        points = np.stack([self.guard, self.tip])
        if sword is not None:
            points = turn(np.repeat(np.array(sword)[None], 2, 0), points - self.pivot) + self.pivot
        return h[:, :3] + turn(h[:, 3:], points[0]), h[:, :3] + turn(h[:, 3:], points[1])

    def sword(self, name):
        path = os.path.join(self.folder, "corrige", name + ".json")
        return load(path).get("epee") if os.path.exists(path) else None

    def fix(self, name, grip="e"):
        """Main droite. Départ : la main du pack, doigts sur doigts et paume sur paume (poignet naturel). L'écart qui reste
        entre les deux lames est pris par le poignet (a), laissé (b), pris par l'épée dans le poing (c) ou partagé (d).
        La moitié de la torsion du poignet passe dans l'avant-bras ; poing fermé sur la fusée (fist)."""
        data, src, dst = self.clip(name, corrected=False)
        if not self.armed:                     # mains nues : on garde les bras et les doigts du pack
            local = {} if self.setup["vole"] else self.feet(data, src, dst)
            return {"pack": data["pack"], "geste": data["geste"], "prise": "", "epee": None, "os_locaux": {k: np.round(v, 6).tolist() for k, v in local.items()}}
        base, top = self.source_blade(data["pack"], src)
        point = lambda b: src[b][:, :3]
        across = turn(inv(self.ref[HAND][3:]), self.ref[HAND + "Pinky1"][:3] - self.ref[HAND + "Index1"][:3])
        natural = basis(point("middle_01_r") - point("hand_r"), point("pinky_01_r") - point("index_01_r")) @ basis(self.finger[None], across[None])[0].T
        want, have = unit(top - base), natural @ unit(self.tip - self.guard)
        angle = np.arccos(np.clip((want * have).sum(1), -1, 1))
        axis = unit(np.cross(have, want))
        if grip == "e":
            share = self.soft_share(data["cible"]["duree_s"] / max(len(angle) - 1, 1), data["geste"] in LOOPS, src, dst, natural, axis, angle)
        else:
            share = {"a": angle, "b": 0 * angle, "c": 0 * angle, "d": np.minimum(angle, np.radians(WRIST_MAX))}[grip]
        bend = np.concatenate([axis * np.sin(share / 2)[:, None], np.cos(share / 2)[:, None]], 1)
        hand = mul(bend, quat(natural))
        sword = None
        if grip in "cd":
            local = unit(turn(inv(hand), want).mean(0))
            blade = unit(self.tip - self.guard)
            sword = np.append(np.cross(blade, local), 1 + blade @ local)
            sword = (sword / np.linalg.norm(sword)).round(6).tolist()
        fore = dst[FOREARM][:, 3:]
        axis = unit(turn(inv(fore), dst[HAND][:, :3] - dst[FOREARM][:, :3]))
        twist = self.twist(fore, hand, axis)
        half = twist * TWIST_SHARE / 2
        new_fore = mul(fore, np.concatenate([axis * np.sin(half)[:, None], np.cos(half)[:, None]], 1))
        up = dst[M + "RightArm"]
        local = {FOREARM: np.concatenate([turn(inv(up[:, 3:]), dst[FOREARM][:, :3] - up[:, :3]), smooth_signs(mul(inv(up[:, 3:]), new_fore))], 1),
                 HAND: np.concatenate([turn(inv(new_fore), dst[HAND][:, :3] - dst[FOREARM][:, :3]), smooth_signs(mul(inv(new_fore), hand))], 1)}
        for bone, pose in self.fist().items():
            local[bone] = np.repeat(pose[None], len(hand), 0)
        local.update(self.feet(data, src, dst))
        return {"pack": data["pack"], "geste": data["geste"], "prise": grip, "epee": sword, "pivot_cm": self.pivot.round(3).tolist(),
                "os_locaux": {k: np.round(v, 6).tolist() for k, v in local.items()}}

    def fist(self):
        """Poing droit fermé sur la fusée : pour chaque doigt, les trois plis (et un léger écart) qui posent phalanges et bout sur
        la fusée sans y entrer. Même doigté pour tous les gestes ; le pouce garde celui de GARDE."""
        cache = os.path.join(self.folder, "poing.json")       # calcul de quelques secondes : à effacer si le modèle change
        if not hasattr(self, "_fist") and os.path.exists(cache):
            saved = load(cache)
            self._fist, self.fist_report = {b: np.array(v) for b, v in saved["os"].items()}, saved["rapport"]
        if hasattr(self, "_fist"):
            return self._fist
        out = {b: np.array(k[0]) for b, k in load(os.path.join(self.folder, "garde.json"))["os"].items() if b != HAND}
        way = unit(self.tip - self.guard)
        home = inv(self.ref[HAND][3:])
        place = {b: turn(home, self.ref[b][:3] - self.ref[HAND][:3]) for b in self.ref if b.startswith(HAND)}
        spin = {b: mul(home, self.ref[b][3:]) for b in place}
        row = unit(place[HAND + "Pinky1"] - place[HAND + "Index1"])
        about = lambda axis, deg: np.append(axis * np.sin(np.radians(deg) / 2), np.cos(np.radians(deg) / 2))
        away = lambda x: np.linalg.norm((x - self.pivot) - ((x - self.pivot) @ way)[..., None] * way, axis=-1)
        touch = HANDLE_RADIUS + FINGER_RADIUS
        first = place[HAND + "Middle2"] - place[HAND + "Middle1"]
        sign = 1 if away(place[HAND + "Middle1"] + turn(about(row, 60), first)) < away(place[HAND + "Middle1"] + turn(about(row, -60), first)) else -1
        self.fist_report = {}
        for finger in ("Index", "Middle", "Ring", "Pinky"):
            b = [HAND + finger + str(k) for k in (1, 2, 3, 4)]
            bones = [place[b[k + 1]] - place[b[k]] for k in range(3)]
            normal = unit(np.cross(row, unit(bones[0])))
            best = None
            for splay in (-12, -6, 0, 6, 12):
                side = about(normal, splay)
                for one in range(20, 96, 4):
                    q1 = mul(side, about(row, sign * one))
                    x1 = place[b[0]] + turn(q1, bones[0])
                    for two in range(20, 112, 4):
                        q2 = mul(q1, about(row, sign * two))
                        x2 = x1 + turn(q2, bones[1])
                        for three in range(15, 84, 6):
                            q3 = mul(q2, about(row, sign * three))
                            x3 = x2 + turn(q3, bones[2])
                            points = np.stack([(place[b[0]] + x1) / 2, x1, (x1 + x2) / 2, x2, (x2 + x3) / 2, x3])
                            gap = away(points) - touch
                            cost = (np.where(gap < 0, 4 * gap, gap)[1:] ** 2).sum() + 4 * max(-gap[0], 0) ** 2 + ((three - 0.6 * two) / 60) ** 2 + (splay / 25) ** 2
                            if best is None or cost < best[0]:
                                best = (cost, q1, q2, q3, gap, (one, two, three, splay))
            _, q1, q2, q3, gap, angles = best
            turns = [mul(q1, spin[b[0]]), mul(q2, spin[b[1]]), mul(q3, spin[b[2]]), mul(q3, spin[b[3]])]
            spots = [place[b[0]], place[b[0]] + turn(q1, bones[0])]
            spots += [spots[1] + turn(q2, bones[1])]
            spots += [spots[2] + turn(q3, bones[2])]
            base, seat = np.array([0, 0, 0, 1.0]), np.zeros(3)
            for k in range(4):
                out[b[k]] = np.concatenate([turn(inv(base), spots[k] - seat), mul(inv(base), turns[k])])
                base, seat = turns[k], spots[k]
            self.fist_report[finger] = {"plis_deg": list(angles[:3]), "jeu_bout_cm": round(float(gap[5]), 1), "jeu_phalanges_cm": [round(float(g), 1) for g in gap[1:5]]}
        self._fist = out
        with open(cache, "w", encoding="utf-8") as handle:
            json.dump({"rapport": self.fist_report, "os": {b: np.asarray(v).tolist() for b, v in out.items()}}, handle)
        return out

    def soft_share(self, step, loop, src, dst, natural, axis, angle):
        """Part de l'écart prise par le poignet : la plus grande qui respecte les limites de flexion, lissée sans les dépasser."""
        fore = unit(dst[HAND][:, :3] - dst[FOREARM][:, :3])
        limit = np.minimum(wrist(src["lowerarm_r"], src["hand_r"], src["middle_01_r"]) + WRIST_MAX, FLEX_MAX)
        low = np.maximum(angle - np.radians(BLADE_MAX), 0)
        tries = np.linspace(0, 1, 41)[:, None] * (angle - low) + low
        finger = natural @ unit(self.finger)
        flex = []
        for t in tries:
            q = np.concatenate([axis * np.sin(t / 2)[:, None], np.cos(t / 2)[:, None]], 1)
            flex.append(np.degrees(np.arccos(np.clip((turn(q, finger) * fore).sum(1), -1, 1))))
        flex = np.array(flex)
        good = flex <= limit
        best = np.where(good.any(0), len(tries) - 1 - np.argmax(good[::-1], 0), np.argmin(flex, 0))
        share = tries[best, np.arange(len(angle))]
        reach = max(1, int(round(0.05 / step)))
        # on lisse le décalage de la lame (angle - part) : l'angle du pack, lui, peut bouger vite (Kwang fait tourner son arme)
        off = np.minimum(soften(angle - share, loop, np.max, reach), angle)
        return (angle - off) * soften(self.held(src, len(angle)), loop, np.min, 2 * reach)

    def held(self, src, n):
        """1 quand le pack tient son arme, 0 quand elle flotte loin de la main (sprint et lancer de Kwang)."""
        if "sword_top" in src:
            return np.ones(n)
        base = self.source_blade("kwang", src)[0]
        return (np.linalg.norm(base - src["hand_r"][:, :3], axis=1) < 35).astype(float)

    # --- pieds -------------------------------------------------------------------------------------------------
    def soles(self):
        """Points de la semelle, dans le repère de l'os du pied ou des orteils (cm)."""
        if not hasattr(self, "_soles"):
            skin = self.gltf["skins"][0]
            names = [self.gltf["nodes"][q]["name"] for q in skin["joints"]]
            ibm = self.accessor(skin["inverseBindMatrices"]).reshape(-1, 4, 4).transpose(0, 2, 1).astype(float)
            at = next(m for m in self.gltf["meshes"] if self.setup["corps"] in (None, m["name"]))["primitives"][0]["attributes"]
            p = self.accessor(at["POSITION"]).astype(float)
            p = np.c_[p, np.ones(len(p))]
            main = self.accessor(at["JOINTS_0"]).astype(int)[np.arange(len(p)), self.accessor(at["WEIGHTS_0"]).argmax(1)]
            self._soles = {}
            for side in ("Left", "Right"):
                for bone in (M + side + "Foot", M + side + "ToeBase"):
                    k = names.index(bone)
                    q = p[main == k]
                    if not len(q):             # os sans peau à lui (orteils de Sévère) : le pied suffit
                        continue
                    q = (SWAP @ ibm[k] @ q.T).T[:, :3] * 100
                    world = self.ref[bone][:3] + turn(np.repeat(self.ref[bone][None, 3:], len(q), 0), q)
                    self._soles[bone] = q[world[:, 2] < world[:, 2].min() + 2.5][::3]
        return self._soles

    def sole_height(self, dst, side):
        """Hauteur du point le plus bas de la chaussure (cm), image par image."""
        low = []
        for bone in (b for b in (M + side + "Foot", M + side + "ToeBase") if b in self.soles()):
            q = self.soles()[bone]
            up = matrix(dst[bone][:, 3:])[:, 2, :]
            low.append(dst[bone][:, 2] + (up @ q.T).min(1))
        return np.min(low, 0)

    def planted(self, data, src, side):
        """Images où le pack garde l'avant-pied posé et immobile (suites d'au moins 3 images)."""
        e = side[0].lower()
        toe = src["ball_" + e][:, :3]
        n = len(toe)
        if n < 3:
            return np.zeros(n, bool)
        dt = data["cible"]["duree_s"] / (n - 1)
        v = np.linalg.norm(np.gradient(toe, dt, axis=0), axis=1)
        still = (v < PLANT_SPEED) & (toe[:, 2] < self.survey[data["pack"]]["os"]["ball_" + e][2] + PLANT_HEIGHT)
        for a, b in runs(still):
            if b - a < 3:
                still[a:b] = False
        return still

    def feet(self, data, src, dst):
        """Cinématique inverse à deux os : semelle au sol, pied posé immobile, entrée et sortie douces ; le pied garde son orientation."""
        loop = data["geste"] in LOOPS
        frames = len(dst[HAND])
        gap = max(2, int(round(EASE / 60 * (frames - 1) / data["cible"]["duree_s"]))) if frames > 1 else 1
        plans, drop = {}, np.zeros(frames)
        for side in ("Left", "Right"):
            up, knee, foot, toe = (M + side + b for b in ("UpLeg", "Leg", "Foot", "ToeBase"))
            low, still = self.sole_height(dst, side), self.planted(data, src, side)
            n = len(low)
            move, hold = np.zeros((n, 3)), still.astype(float)
            spans = runs(still)
            for k, (a, b) in enumerate(spans):
                want = np.zeros((b - a, 3))
                want[:, :2] = dst[toe][a:b, :2].mean(0) - dst[toe][a:b, :2]
                want[:, 2] = -low[a:b]
                move[a:b] = want
                before = a - (spans[k - 1][1] - 1) if k else gap + 1
                after = (spans[k + 1][0] - (b - 1)) if k + 1 < len(spans) else gap + 1
                for i in range(1, min(gap, before - 1) + 1):
                    if a - i >= 0:
                        move[a - i] += want[0] * ease(1 - i / min(gap + 1, before))
                        hold[a - i] = max(hold[a - i], ease(1 - i / min(gap + 1, before)))
                for i in range(1, min(gap, after - 1) + 1):
                    if b - 1 + i < n:
                        move[b - 1 + i] += want[-1] * ease(1 - i / min(gap + 1, after))
                        hold[b - 1 + i] = max(hold[b - 1 + i], ease(1 - i / min(gap + 1, after)))
            floor = soften(np.maximum(-low, 0), loop, np.max, 3)
            move[:, 2] = np.maximum(move[:, 2] + floor * (1 - hold), -low)      # posé : semelle à 0 ; en l'air : jamais dessous
            h, k0, a0 = dst[up][:, :3], dst[knee][:, :3], dst[foot][:, :3]
            goal = a0 + move
            l1, l2 = np.linalg.norm(k0 - h, axis=1), np.linalg.norm(a0 - k0, axis=1)
            flat = np.linalg.norm((goal - h)[:, :2], axis=1)
            most = np.sqrt(np.maximum(((l1 + l2) * 0.998) ** 2 - flat ** 2, 0))
            need = np.where(np.abs(move).max(1) > 0.01, (h[:, 2] - goal[:, 2]) - most, 0)     # jambe trop courte : le bassin descend
            drop = np.maximum(drop, np.clip(need, 0, 8))
            plans[side] = (up, knee, foot, h, k0, a0, goal, l1, l2)
        return self.bend(dst, plans, soften(drop, loop, np.max, gap))

    def bend(self, dst, plans, drop):
        """Plie les jambes pour amener chaque cheville à son but ; `drop` abaisse le bassin (cm par image)."""
        out = {}
        shift = np.stack([0 * drop, 0 * drop, -drop], 1)
        pelvis = dst[M + "Hips"].copy()
        pelvis[:, :3] += shift
        out[M + "Hips"] = pelvis
        for up, knee, foot, h, k0, a0, goal, l1, l2 in plans.values():
            h, k0 = h + shift, k0 + shift
            line = goal - h
            far = np.linalg.norm(line, axis=1)
            reach = np.clip(far, np.abs(l1 - l2) + 0.1, (l1 + l2) * 0.9995)
            way = unit(line)
            pole = k0 - h
            pole = unit(pole - (pole * way).sum(1)[:, None] * way)
            cos = np.clip((l1 ** 2 + reach ** 2 - l2 ** 2) / (2 * l1 * reach), -1, 1)
            k1 = h + way * (l1 * cos)[:, None] + pole * (l1 * np.sqrt(1 - cos ** 2))[:, None]
            a1 = h + way * reach[:, None]
            q_up = mul(arc(k0 - h, k1 - h), dst[up][:, 3:])
            q_knee = mul(arc(a0 + shift - k0, a1 - k1), dst[knee][:, 3:])
            hips = pelvis
            for bone, pq, pp, q, x in ((up, hips[:, 3:], hips[:, :3], q_up, h), (knee, q_up, h, q_knee, k1), (foot, q_knee, k1, dst[foot][:, 3:], a1)):
                out[bone] = np.concatenate([turn(inv(pq), x - pp), smooth_signs(mul(inv(pq), q))], 1)
        return out

    def twist(self, fore, hand, axis):
        """Torsion de la main autour de l'avant-bras depuis la pose de repos (radians, suivie d'une image à l'autre)."""
        rest = mul(inv(self.ref[FOREARM][3:]), self.ref[HAND][3:])
        rel = mul(mul(inv(fore), hand), inv(rest)[None])
        angle = np.unwrap(2 * np.arctan2((rel[:, :3] * axis).sum(1), rel[:, 3]))
        return angle - 2 * np.pi * np.round(np.median(angle) / (2 * np.pi))

    def compare(self, name):
        """Chiffres des quatre prises sur un geste : poignet, lame, jeu entre la fusée et les doigts."""
        out = {}
        for grip in "abcd":
            fixed = self.fix(name, grip)
            os.makedirs(os.path.join(self.folder, "corrige"), exist_ok=True)
            with open(os.path.join(self.folder, "corrige", name + ".json"), "w", encoding="utf-8") as handle:
                json.dump(fixed, handle)
            data, src, dst = self.clip(name)
            base, top = self.source_blade(data["pack"], src)
            guard, tip = self.blade(dst, fixed["epee"])
            off = np.degrees(np.arccos(np.clip((unit(tip - guard) * unit(top - base)).sum(1), -1, 1)))
            mine = wrist(dst[FOREARM], dst[HAND], dst[HAND + "Middle1"])
            theirs = wrist(src["lowerarm_r"], src["hand_r"], src["middle_01_r"])
            axis = unit(turn(inv(dst[FOREARM][:, 3:]), dst[HAND][:, :3] - dst[FOREARM][:, :3]))
            twist = np.abs(np.degrees(self.twist(dst[FOREARM][:, 3:], dst[HAND][:, 3:], axis)))
            way = unit(tip - guard)[0]
            middle = guard[0] - way * HANDLE_BACK
            gaps = {}
            for finger in ("Thumb", "Index", "Middle", "Ring", "Pinky"):
                joints = np.stack([dst["{}{}{}".format(HAND, finger, k)][0, :3] for k in (2, 3, 4)]) - middle
                gaps[finger] = round(float(np.linalg.norm(joints - (joints @ way)[:, None] * way, axis=1).mean() - HANDLE_RADIUS - FINGER_RADIUS), 1)
            stat = lambda v: [round(float(v.max()), 1), round(float(v.mean()), 1)]
            out[grip] = {"poignet_flexion_deg_max_moy": stat(mine), "flexion_pack_deg_max_moy": stat(theirs), "flexion_en_plus_deg_max_moy": stat(mine - theirs),
                         "poignet_torsion_deg_max_moy": stat(twist), "lame_ecart_deg_max_moy": stat(off),
                         "epee_tournee_deg": round(float(np.degrees(2 * np.arccos(min(1, abs(fixed["epee"][3]))))), 1) if fixed["epee"] else 0.0,
                         "jeu_doigts_fusee_cm": gaps}
            yield grip, out[grip], fixed["epee"], data, dst

    # --- contrôles ---------------------------------------------------------------------------------------------
    def measure(self, name):
        data, src, dst = self.clip(name)
        n, length = data["cible"]["images"], data["cible"]["duree_s"]
        dt = length / max(n - 1, 1)
        at = lambda b: dst[M + b][:, :3]
        base, top = self.source_blade(data["pack"], src)
        guard, tip = self.blade(dst, self.sword(name))
        off = np.degrees(np.arccos(np.clip((unit(tip - guard) * unit(top - base)).sum(1), -1, 1)))
        speed = np.linalg.norm(np.diff(tip, axis=0), axis=1) / dt if n > 1 else np.zeros(1)
        faults = {}

        def fault(key, mask, value=None):
            mask = np.asarray(mask)
            if mask.any():
                faults[key] = {"images": int(mask.sum()), "part": round(float(mask.mean()), 2)}
                if value is not None:
                    faults[key]["pire"] = round(float(value), 1)
        deep = depth(guard, tip, [(dst[a][:, :3], dst[b][:, :3], r) for a, b, r in BODY + LEGS], skip=0.12)
        fault("lame_sous_le_sol", tip[:, 2] < -2, -tip[:, 2].min())
        fault("lame_dans_le_corps", deep > 1.5, deep.max())
        palm = {s: (at(s + "Hand") + at(s + "HandMiddle1")) / 2 for s in ("Left", "Right")}
        for s in palm:
            inside = depth(palm[s], palm[s], [(dst[a][:, :3], dst[b][:, :3], r) for a, b, r in BODY], skip=0)
            fault("main_{}_dans_le_corps".format("gauche" if s == "Left" else "droite"), inside > 1.0, inside.max())
        head = (at("Head") + at("HeadTop_End")) / 2
        ahead = unit(turn(mul(dst[M + "Head"][:, 3:], inv(self.ref[M + "Head"][3:])[None]), np.array([0, 1.0, 0])))
        gap = palm["Left"] - head
        front, side = (gap * ahead).sum(1), np.linalg.norm(gap - (gap * ahead).sum(1)[:, None] * ahead, axis=1)
        fault("main_gauche_devant_le_visage", (front > 0) & (front < 45) & (side < 12))
        for s, e in (("Left", "l"), ("Right", "r")):
            mine, theirs = hinge(at(s + "Arm"), at(s + "ForeArm"), at(s + "Hand")), hinge(src["upperarm_" + e][:, :3], src["lowerarm_" + e][:, :3], src["hand_" + e][:, :3])
            turned = np.degrees(np.arccos(np.clip((mine[0] * theirs[0]).sum(1), -1, 1)))
            fault("coude_{}_retourne".format("gauche" if s == "Left" else "droit"), (turned > 60) & (mine[1] > 25) & (theirs[1] > 25), turned.max())
        bend = np.degrees(np.arccos(np.clip((unit(at("RightHand") - at("RightForeArm")) * unit(turn(dst[HAND][:, 3:], self.finger))).sum(1), -1, 1)))
        packs = np.degrees(np.arccos(np.clip((unit(src["hand_r"][:, :3] - src["lowerarm_r"][:, :3]) * unit(src["middle_01_r"][:, :3] - src["hand_r"][:, :3])).sum(1), -1, 1)))
        fault("poignet_droit_casse", bend > 75, bend.max())
        foot = {}
        for s, label in (("Left", "gauche"), ("Right", "droit")):
            low, still = self.sole_height(dst, s), self.planted(data, src, s)
            slip = max([np.linalg.norm(at(s + "ToeBase")[a:b, :2] - at(s + "ToeBase")[a:b, :2].mean(0), axis=1).max() for a, b in runs(still)], default=0.0)
            foot[label] = {"plus_bas_cm": round(float(low.min()), 2), "images_pose": int(still.sum()), "derive_pose_cm": round(float(slip), 2)}
            fault("pied_{}_sous_le_sol".format(label), low < -0.5, -low.min())
            fault("pied_{}_glisse".format(label), np.array([slip > 1.0]), slip)
            fault("pied_{}_pose_en_l_air".format(label), still & (low > 1.0), low[still].max() if still.any() else 0)
        jumps = np.zeros(n, bool)
        for mine, theirs in (("RightHand", "hand_r"), ("LeftHand", "hand_l"), ("RightForeArm", "lowerarm_r"), ("LeftForeArm", "lowerarm_l"), ("Head", "head"), ("LeftFoot", "foot_l"), ("RightFoot", "foot_r")):
            if n > 2:
                a, b = (np.linalg.norm(np.diff(x, 2, axis=0), axis=1) for x in (at(mine), src[theirs][:, :3]))
                jumps[1:-1] |= (a > 5) & (a > 2.2 * b)
        for mine, theirs in (("RightHand", "hand_r"), ("RightForeArm", "lowerarm_r"), ("RightArm", "upperarm_r"), ("LeftHand", "hand_l"), ("LeftForeArm", "lowerarm_l")):
            if n > 1:
                a, b = (np.degrees(2 * np.arccos(np.clip(np.abs((q[1:, 3:] * q[:-1, 3:]).sum(1)), 0, 1))) for q in (dst[M + mine], src[theirs]))
                jumps[1:] |= (a > 40) & (a > 1.5 * b + 15)      # en plus de ce que fait le pack
        fault("saut_entre_deux_images", jumps)
        way, theirs_way = unit(tip - guard), unit(top - base)
        bump = lambda w: np.degrees(np.linalg.norm(np.diff(w, 2, axis=0), axis=1))
        jerk = np.maximum(bump(way) - bump(theirs_way), 0) if n > 2 else np.zeros(1)      # secousse en plus de celle du pack
        fault("lame_a_coup", jerk > 6 * (dt * 60) ** 2, jerk.max())
        held = self.held(src, n)
        face = turn(mul(dst[M + "Hips"][:, 3:], inv(self.ref[M + "Hips"][3:])[None]), np.array([0, 1.0, 0]))
        yaw = np.degrees(np.unwrap(np.arctan2(-face[:, 0], face[:, 1])))
        root = src["root"][:, :3]
        hips = at("Hips")
        peak = min(int(np.argmax(speed)), n - 1)
        extra = {}
        if data["geste"] in LOOPS and n > 2:
            ground = []
            for s in ("Left", "Right"):
                step = np.diff(at(s + "ToeBase"), axis=0)[:, 1] / dt / 100
                ground += list(-step[self.sole_height(dst, s)[1:] < 1.5])
            gap = max(float(np.linalg.norm(dst[b][-1, :3] - dst[b][0, :3])) for b in dst)
            extra = {"boucle": {"cycle_s": length, "vitesse_au_sol_m_s": round(float(np.median(ground)), 2) if ground else None, "saut_debut_fin_cm": round(gap, 2)}}
        if held.min() < 1:
            extra["arme_du_pack_tenue"] = round(float(held.mean()), 2)      # le reste du temps elle flotte : la lame n'est pas suivie
            faults.pop("lame_a_coup", None)
        if held.max() < 1:
            off = 0 * off
        return {**extra, "pieds": foot, "bassin_rotation_deg": {"nette": round(float(yaw[-1] - yaw[0]), 0), "etendue": round(float(np.ptp(yaw)), 0)},
                "bassin_etendue_m": [round(float(v) / 100, 2) for v in np.ptp(hips, axis=0)],
                "lame_ecart_moyen_deg": round(float(off.mean()), 1), "lame_ecart_impact_deg": round(float(off[peak]), 1), "lame_secousse_deg": round(float(jerk.max()), 1),
                "flexion_en_plus_deg": round(float((bend - packs).max()), 1),
                "duree_s": length, "images": n, "impact_s": round(float((np.argmax(speed) + 0.5) * dt), 3), "rythme": rhythm(unit(tip - guard), speed, dt), "pointe_max_m_s": round(float(speed.max()) / 100, 1),
                "lame_ecart_deg": round(float(off.max()), 2), "poignet_deg": [round(float(bend.max()), 0), round(float(packs.max()), 0)],
                "racine_m": [round(float(v) / 100, 2) for v in (root[-1] - root[0])], "bassin_m": [round(float(v) / 100, 2) for v in (hips[-1] - hips[0])],
                "defauts": faults}

    # --- aperçu ------------------------------------------------------------------------------------------------
    def reach(self, tracks, goals, drop=None):
        """Renvoie les pistes avec les chevilles amenées à `goals` ({"Left"/"Right": images x 3}), pieds gardant leur orientation."""
        dst, plans = self.world(tracks, tracks), {}
        for side, goal in goals.items():
            up, knee, foot = (M + side + b for b in ("UpLeg", "Leg", "Foot"))
            h, k0, a0 = dst[up][:, :3], dst[knee][:, :3], dst[foot][:, :3]
            plans[side] = (up, knee, foot, h, k0, a0, goal, np.linalg.norm(k0 - h, axis=1), np.linalg.norm(a0 - k0, axis=1))
        return {**tracks, **self.bend(dst, plans, np.zeros(len(dst[HAND])) if drop is None else drop)}

    def locals(self, name):
        """Tous les os d'un geste corrigé, en repère local : (durée, {os: images x 7})."""
        data, _, dst = self.clip(name)
        out = {}
        for bone, pose in dst.items():
            up = self.parent.get(bone)
            out[bone] = pose if up not in dst else np.concatenate(
                [turn(inv(dst[up][:, 3:]), pose[:, :3] - dst[up][:, :3]), mul(inv(dst[up][:, 3:]), pose[:, 3:])], 1)
        return data["cible"]["duree_s"], out

    def baked(self, name):
        data = load(os.path.join(self.folder, "film" if name.startswith(("suite", "charge_vue")) else "cuit", name + ".json"))
        local = {b: np.array(k) for b, k in data["os_locaux"].items()}
        for bone, pose in self.ref.items():    # os de tissu, laissés au jeu : pose de repos, pour l'aperçu
            up = self.parent.get(bone)
            if bone.startswith(CLOTH) and bone not in local and up in self.ref:
                rel = np.concatenate([turn(inv(self.ref[up][3:]), pose[:3] - self.ref[up][:3]), mul(inv(self.ref[up][3:]), pose[3:])])
                local[bone] = np.repeat(rel[None], len(local[M + "Hips"]), 0)
        return data["info"], self.world(local, local)

    def accessor(self, i):
        a = self.gltf["accessors"][i]
        view = self.gltf["bufferViews"][a["bufferView"]]
        width = {"SCALAR": 1, "VEC2": 2, "VEC3": 3, "VEC4": 4, "MAT4": 16}[a["type"]]
        kind = {5126: "f4", 5123: "u2", 5121: "u1", 5125: "u4"}[a["componentType"]]
        start = view.get("byteOffset", 0) + a.get("byteOffset", 0)
        return np.frombuffer(self.bin, kind, width * a["count"], start).reshape(-1, width)

    def model_clip(self, name, fps=30):
        """Geste déjà dans le GLB du héros, en repère local d'Unreal : (durée, {os: images x 7})."""
        g, joints = self.gltf, [self.gltf["nodes"][q]["name"] for q in self.gltf["skins"][0]["joints"]]
        up = {c: i for i, n in enumerate(g["nodes"]) for c in n.get("children", [])}
        clip = next(a for a in g["animations"] if a["name"] == name)
        keys = {(c["target"]["node"], c["target"]["path"]): [self.accessor(clip["samplers"][c["sampler"]][k]).astype(float) for k in ("input", "output")] for c in clip["channels"]}
        length = max(k[0][-1, 0] for k in keys.values())
        n = int(round(length * fps)) + 1
        t = np.linspace(0, length, n)

        def world(i, moving, done):
            if i not in done:
                node, got = g["nodes"][i], {}
                for path, rest in (("translation", [0, 0, 0]), ("rotation", [0, 0, 0, 1]), ("scale", [1, 1, 1])):
                    if moving and (i, path) in keys:
                        at, v = keys[i, path]
                        v = smooth_signs(v) if path == "rotation" else v
                        got[path] = np.stack([np.interp(t, at[:, 0], c) for c in v.T], 1)
                    else:
                        got[path] = np.repeat(np.array(node.get(path, rest), float)[None], n, 0)
                m = np.repeat(np.eye(4)[None], n, 0)
                m[:, :3, :3] = np.stack([matrix(q) for q in unit(got["rotation"])]) * got["scale"][:, None]
                m[:, :3, 3] = got["translation"]
                done[i] = world(up[i], moving, done) @ m if i in up else m
            return done[i]

        def square(pose):
            m = np.eye(4)
            m[:3, :3], m[:3, 3] = matrix(pose[3:]), pose[:3] / 100
            return m

        ibm = self.accessor(g["skins"][0]["inverseBindMatrices"]).reshape(-1, 4, 4).transpose(0, 2, 1).astype(float)
        hips = joints.index(self.pelvis)
        tilt = np.rint(world(g["skins"][0]["joints"][hips], False, {})[0] @ ibm[hips])        # modèle rangé couché dans sa scène (Demain-9) : quart de tour à défaire
        tilt[:3, 3] = 0
        axes = square(self.ref[self.pelvis]) @ SWAP @ ibm[hips] @ np.linalg.inv(tilt)
        done, dst = {}, {}
        for i, bone in zip(g["skins"][0]["joints"], joints):
            if bone in self.ref:
                m = axes @ world(i, True, done) @ np.linalg.inv(SWAP)
                spin = m[:, :3, :3] / np.linalg.norm(m[:, :3, :3], axis=1, keepdims=True)
                dst[bone] = np.concatenate([m[:, :3, 3] * 100, smooth_signs(np.stack([quat(q) for q in spin]))], 1)
        out = {}
        for bone in self.ref:
            if bone in dst:
                over = self.parent.get(bone)
                out[bone] = dst[bone] if over not in dst else np.concatenate(
                    [turn(inv(dst[over][:, 3:]), dst[bone][:, :3] - dst[over][:, :3]), mul(inv(dst[over][:, 3:]), dst[bone][:, 3:])], 1)
        return float(length), out

    def meshes(self):
        from PIL import Image
        skin = self.gltf["skins"][0]
        names = [self.gltf["nodes"][q]["name"] for q in skin["joints"]]
        ibm = self.accessor(skin["inverseBindMatrices"]).reshape(-1, 4, 4).transpose(0, 2, 1).astype(float)
        for mesh in self.gltf["meshes"]:
            for part in mesh["primitives"]:
                at = part["attributes"]
                p = self.accessor(at["POSITION"]).astype(float)
                poids = self.accessor(at["WEIGHTS_0"]).astype(float)      # entiers normalisés ou nombres à virgule, selon le modèle
                pbr = self.gltf["materials"][part["material"]]["pbrMetallicRoughness"]
                texture = self.gltf["textures"][pbr["baseColorTexture"]["index"]]
                source = self.gltf["images"][texture["source"] if "source" in texture else texture["extensions"]["EXT_texture_webp"]["source"]]
                view = self.gltf["bufferViews"][source["bufferView"]]
                image = Image.open(io.BytesIO(self.bin[view.get("byteOffset", 0):view.get("byteOffset", 0) + view["byteLength"]])).convert("RGB").resize((1024, 1024))
                yield {"sword": mesh["name"] == "Epee", "p": np.c_[p, np.ones(len(p))], "joints": self.accessor(at["JOINTS_0"]).astype(int), "weights": poids / poids.sum(1, keepdims=True),
                       "uv": self.accessor(at["TEXCOORD_0"]).astype(float), "faces": self.accessor(part["indices"]).reshape(-1, 3).astype(int),
                       "image": np.asarray(image).astype(float) / 255, "names": names, "ibm": ibm}


def rhythm(way, speed, dt):
    """Rythme du coup : début de l'accélération (dernier passage sous 20 % de la vitesse maximale de la pointe avant le
    maximum), instant du maximum, retour sous 20 %, et angle balayé par la lame (degrés) entre ces instants."""
    if len(speed) < 2 or speed.max() < 1:
        return None
    peak = int(np.argmax(speed))
    slow = speed < 0.2 * speed.max()
    before, after = np.flatnonzero(slow[:peak]), np.flatnonzero(slow[peak:])
    start = int(before[-1]) + 1 if len(before) else 0
    end = peak + int(after[0]) if len(after) else len(speed)
    swept = np.degrees(np.arccos(np.clip((way[1:] * way[:-1]).sum(1), -1, 1)))
    steps = lambda seconds: round(float(seconds) * 60, 1)
    return {"acceleration_s": round(start * dt, 3), "vitesse_max_s": round((peak + 0.5) * dt, 3), "fin_frappe_s": round(end * dt, 3),
            "angle_avant_acceleration_deg": round(float(swept[:start].sum()), 0), "angle_acceleration_a_impact_deg": round(float(swept[start:peak + 1].sum()), 0),
            "angle_apres_impact_deg": round(float(swept[peak + 1:end].sum()), 0),
            "pas_60": {"elan_avant_acceleration": steps(start * dt), "acceleration_a_impact": steps((peak + 0.5 - start) * dt),
                       "impact_a_fin_frappe": steps((end - peak - 0.5) * dt), "retour": steps((len(speed) - end) * dt)}}


def depth(a, b, capsules, skip):
    """Profondeur (cm) du segment a-b dans les capsules, image par image ; skip = part du segment ignorée côté garde."""
    worst = np.full(len(a), -99.0)
    for t in np.linspace(skip, 1, 14) if skip else [0.0]:
        p = a + (b - a) * t
        for c, d, r in capsules:
            e = d - c
            u = np.clip(((p - c) * e).sum(1) / np.maximum((e * e).sum(1), 1e-6), 0, 1)
            worst = np.maximum(worst, r - np.linalg.norm(p - c - e * u[:, None], axis=1))
    return worst


def wrist(fore, hand, knuckle):
    """Angle entre l'avant-bras et la main (degrés)."""
    return np.degrees(np.arccos(np.clip((unit(hand[:, :3] - fore[:, :3]) * unit(knuckle[:, :3] - hand[:, :3])).sum(1), -1, 1)))


def hinge(a, b, c):
    """Axe du coude et flexion (degrés)."""
    u, v = unit(b - a), unit(c - b)
    return unit(np.cross(u, v)), np.degrees(np.arccos(np.clip((u * v).sum(1), -1, 1)))


SWAP = np.array([[1, 0, 0, 0], [0, 0, 1, 0], [0, 1, 0, 0], [0, 0, 0, 1.0]])


def draw(parts, dst, frame, eye, look, fov, size, sword=None, pivot=None, near=5):
    """Aperçu par points serrés et tampon de profondeur (numpy seul) : lit la pose, pas les matières."""
    w, h = size
    grip = np.eye(4)
    if sword is not None:
        grip[:3, :3] = matrix(np.array(sword))
        grip[:3, 3] = (pivot - grip[:3, :3] @ pivot) / 100
    forward = unit(look - eye)
    right = unit(np.cross(np.array([0, 0, 1.0]), forward))     # repère main gauche d'Unreal
    up = np.cross(forward, right)
    focal = w / 2 / np.tan(np.radians(fov) / 2)
    color, zbuf = np.full((h * w, 3), 0.11), np.full(h * w, 1e9)
    ys, xs = np.mgrid[0:h, 0:w]
    ray = forward + ((xs.ravel() + 0.5 - w / 2) / focal)[:, None] * right - ((ys.ravel() + 0.5 - h / 2) / focal)[:, None] * up
    down = ray[:, 2] < -1e-4
    t = np.where(down, -eye[2] / np.where(down, ray[:, 2], -1), 0)
    ground = eye + ray * t[:, None]
    tile = (np.floor(ground[:, 0] / 50) + np.floor(ground[:, 1] / 50)) % 2
    far = down & (t < 3000)
    color[far] = (0.17 + 0.03 * tile[far])[:, None]
    zbuf[far] = t[far]
    light = unit(np.array([0.5, 0.6, 0.9]))
    for part in parts:
        mats = np.zeros((len(part["names"]), 4, 4))
        for i, n in enumerate(part["names"]):
            m = np.eye(4)
            m[:3, :3], m[:3, 3] = matrix(dst[n][frame, 3:]), dst[n][frame, :3] / 100
            mats[i] = m @ (grip if part["sword"] else np.eye(4)) @ SWAP @ part["ibm"][i]
        v = np.einsum("nk,nkij,nj->ni", part["weights"], mats[part["joints"]], part["p"])[:, :3] * 100
        tri = v[part["faces"]]
        normal = unit(np.cross(tri[:, 1] - tri[:, 0], tri[:, 2] - tri[:, 0]))
        rel = tri - eye
        z = rel @ forward
        px = np.stack([(rel @ right) / z * focal + w / 2, -(rel @ up) / z * focal + h / 2], -1)
        area = np.abs(np.cross(np.c_[px[:, 1] - px[:, 0], np.zeros(len(px))], np.c_[px[:, 2] - px[:, 0], np.zeros(len(px))])[:, 2]) / 2
        shown = (z.min(1) > near) & (px[:, :, 0].max(1) > 0) & (px[:, :, 0].min(1) < w) & (px[:, :, 1].max(1) > 0) & (px[:, :, 1].min(1) < h)
        tri, normal, z, px, faces = tri[shown], normal[shown], z[shown], px[shown], part["faces"][shown]
        count = np.clip(np.ceil(area[shown] * 3) + 1, 1, 3000).astype(int)
        ids = np.repeat(np.arange(len(tri)), count)
        rng = np.random.default_rng(1)
        a, b = rng.random(len(ids)), rng.random(len(ids))
        flip = a + b > 1
        a[flip], b[flip] = 1 - a[flip], 1 - b[flip]
        c = 1 - a - b
        bary = np.stack([c, a, b], 1)
        p2, pz = (px[ids] * bary[:, :, None]).sum(1), (z[ids] * bary).sum(1)
        uv = (part["uv"][faces][ids] * bary[:, :, None]).sum(1) % 1
        tex = part["image"][(uv[:, 1] * 1023).astype(int), (uv[:, 0] * 1023).astype(int)]
        facing = np.abs(normal[ids] @ light)
        shade = tex * (0.45 + 0.9 * facing)[:, None]
        ix, iy = p2[:, 0].astype(int), p2[:, 1].astype(int)
        ok = (ix >= 0) & (ix < w) & (iy >= 0) & (iy < h) & (pz > 1)
        spot, pz, shade = (iy * w + ix)[ok], pz[ok], shade[ok]
        order = np.argsort(-pz)
        first = np.full(h * w, 1e9)
        np.minimum.at(first, spot, pz)
        color_new = color.copy()
        color_new[spot[order]] = shade[order]
        seen = first < zbuf
        color[seen], zbuf[seen] = color_new[seen], first[seen]
    return (np.clip(color, 0, 1) ** 0.8 * 255).astype(np.uint8).reshape(h, w, 3)


def preview(pack, path, names, poses=8, size=(230, 260)):
    from PIL import Image, ImageDraw, ImageFont
    parts = list(pack.meshes())
    font = ImageFont.truetype("arial.ttf", 17)
    sheet = Image.new("RGB", (size[0] * poses, (2 * size[1] + 26) * len(names)), (18, 18, 20))
    pen = ImageDraw.Draw(sheet)
    for r, name in enumerate(names):
        data, _, dst = pack.clip(name)
        n, dt = data["cible"]["images"], data["cible"]["duree_s"] / max(data["cible"]["images"] - 1, 1)
        top = r * (2 * size[1] + 26)
        sword = pack.sword(name)
        impact = pack.measure(name)["impact_s"]
        frames = sorted(set(np.linspace(0, n - 1, poses - 1).round().astype(int)) | {min(int(round(impact / dt)), n - 1)}) if n > 1 else [0]
        pen.text((8, top + 3), "{}   {:.2f} s   impact {:.2f} s".format(name.replace("__", " : "), data["cible"]["duree_s"], impact), fill=(235, 235, 235), font=font)
        for c, f in enumerate(frames[:poses]):
            hips = dst[M + "Hips"][f, :3] * np.array([1, 1, 0])
            for row, (eye, look, fov) in enumerate((((-190, 260, 150), (0, 0, 88), 48), ((-45, -330, 215), (-45, 60, 110), 48))):
                image = draw(parts, dst, f, hips + np.array(eye, float), hips + np.array(look, float), fov, (2 * size[0], 2 * size[1]), sword, pack.pivot)
                sheet.paste(Image.fromarray(image).resize(size, Image.LANCZOS), (c * size[0], top + 26 + row * size[1]))
            pen.text((c * size[0] + 6, top + 30), "{:.2f}".format(f * dt), fill=(255, 210, 90) if abs(f * dt - impact) < dt else (190, 190, 190), font=font)
    sheet.save(path, quality=84)


def side_by_side(pack, path, numbers, name, poses=6, size=(340, 300)):
    """Une ligne par prise : trois quarts, aux mêmes instants, puis gros plan de la main à l'impact."""
    from PIL import Image, ImageDraw, ImageFont
    parts, font, out = list(pack.meshes()), ImageFont.truetype("arial.ttf", 18), {}
    sheet = Image.new("RGB", (size[0] * (poses + 2), (size[1] + 28) * 4), (18, 18, 20))
    pen = ImageDraw.Draw(sheet)
    titles = {"a": "a. lame exacte, pliée au poignet", "b": "b. poignet du pack, lame décalée", "c": "c. poignet du pack, épée tournée dans le poing", "d": "d. partagé, 20° au plus au poignet"}
    for r, (grip, row, sword, data, dst) in enumerate(pack.compare(name)):
        out[grip] = row
        n, dt = data["cible"]["images"], data["cible"]["duree_s"] / max(data["cible"]["images"] - 1, 1)
        if r == 0:      # mêmes instants pour les quatre lignes : ceux de la lame exacte
            found = pack.measure(name)
        hit, beat = min(int(round(found["impact_s"] / dt)), n - 1), found["rythme"]
        marks = [0, beat["acceleration_s"], (beat["acceleration_s"] + found["impact_s"]) / 2, None, beat["fin_frappe_s"], (n - 1) * dt] if beat else [0]
        frames = [hit if m is None else min(int(round(m / dt)), n - 1) for m in marks][:poses]
        top = r * (size[1] + 28)
        pen.text((8, top + 4), "{}   flexion {:.0f}° (pack {:.0f}°)   écart de lame {:.0f}°".format(titles[grip], row["poignet_flexion_deg_max_moy"][0], row["flexion_pack_deg_max_moy"][0], row["lame_ecart_deg_max_moy"][0]), fill=(235, 235, 235), font=font)
        shots = [(f, None) for f in frames] + [(0, "main"), (hit, "main")]
        for c, (f, close) in enumerate(shots):
            hips = dst[M + "Hips"][f, :3] * np.array([1, 1, 0])
            eye, look, fov = hips + np.array([-215, 300, 150.0]), hips + np.array([0, 0, 85.0]), 42
            if close:
                look = dst[HAND][f, :3]
                eye, fov = look + np.array([-70, 60, 35.0]), 38
            image = draw(parts, dst, f, eye, look, fov, (2 * size[0], 2 * size[1]), sword, pack.pivot)
            sheet.paste(Image.fromarray(image).resize(size, Image.LANCZOS), (c * size[0], top + 28))
            pen.text((c * size[0] + 6, top + 32), "{:.2f}{}".format(f * dt, " main" if close else ""), fill=(255, 210, 90) if f == hit else (190, 190, 190), font=font)
    sheet.save(path, quality=86)
    with open(numbers, "w", encoding="utf-8", newline="\n") as handle:
        json.dump({"geste": name, "lame_exacte_prise_a": found, "prises": out}, handle, ensure_ascii=False, indent=1)


def sample(clip, times, loop=False):
    """Poses locales d'un geste à des instants quelconques."""
    length, tracks = clip
    out = {}
    for bone, keys in tracks.items():
        n = len(keys)
        at = np.asarray(times, float) / length * (n - 1)
        at = np.mod(at, n - 1) if loop else np.clip(at, 0, n - 1)
        i = np.minimum(at.astype(int), n - 2)
        out[bone] = between(keys[i], keys[i + 1], at - i)
    return out


def between(a, b, w):
    w = np.broadcast_to(np.asarray(w, float), (len(a),))[:, None]
    sign = np.where((a[:, 3:] * b[:, 3:]).sum(1, keepdims=True) < 0, -1.0, 1.0)
    return np.concatenate([a[:, :3] * (1 - w) + b[:, :3] * w, unit(a[:, 3:] * (1 - w) + sign * b[:, 3:] * w)], 1)


ENDS = [M + b for b in ("LeftFoot", "RightFoot", "LeftHand", "RightHand")]
FPS = 60


def gaps(a, i, b, j, bones=ENDS):
    return {k[len(M):]: round(float(np.linalg.norm(a[k][i, :3] - b[k][j, :3])), 1) for k in bones}


def windup(span, before, dip, at=0.65):
    """Instants source d'un élan : `before` secondes de geste étalées (ou serrées) sur `span`, ralenti `dip` au sommet, vitesse 1 à la fin."""
    t = np.linspace(0, span, 400)
    u = t / span
    end = 1 / (1 + np.exp(-(u - 0.9) / 0.03))
    rate = (1 - dip * np.exp(-((u - at) / 0.2) ** 2))
    low, high = 0.0, 40.0
    for _ in range(50):                        # vitesse de base qui consomme exactement `before`
        mid = (low + high) / 2
        speed = mid * rate * (1 - end) + end
        total = np.sum((speed[1:] + speed[:-1]) / 2 * np.diff(t))
        low, high = (mid, high) if total < before else (low, mid)
    return t, np.concatenate([[0], np.cumsum((speed[1:] + speed[:-1]) / 2 * np.diff(t))])


def calm(tracks, bones, reach=2):
    """Lisse un petit saut d'image du bras d'épée."""
    for bone in bones:
        keys = tracks[bone].copy()
        q = smooth_signs(keys[:, 3:])
        pad = np.pad(q, ((reach, reach), (0, 0)), mode="edge")
        w = np.exp(-0.5 * (np.arange(-reach, reach + 1) / 0.9) ** 2)
        tracks[bone] = np.concatenate([keys[:, :3], unit(sum(k * pad[i:i + len(q)] for i, k in enumerate(w / w.sum())))], 1)


def front(pack, dst, fps, near, floor=False):
    """Instant où la lame passe devant le héros : la pointe croise son plan médian (coup de côté) ou la hauteur du ventre (coup tombant)."""
    _, tip = pack.blade(dst)
    way = tip - dst[M + "Hips"][:, :3] * [1, 1, 0]
    c = int(round(near * fps))
    a, b = max(c - 7, 0), min(c + 7, len(tip) - 1)
    if floor:                                  # coup plongeant : la pointe touche le sol
        low = np.where(tip[c:c + 8, 2] < 25)[0]
        return ((c + low[0]) / fps if len(low) else None), "tombant, au sol"
    move = np.abs(np.diff(way[max(c - 2, 0):c + 3], axis=0)).sum(0)
    value = way[:, 2] - 100 if move[2] > move[0] else way[:, 0]
    found = [i + value[i] / (value[i] - value[i + 1]) for i in range(a, b) if value[i] * value[i + 1] <= 0 and way[i, 1] > 0 and value[i] != value[i + 1]]
    return (min(found, key=lambda i: abs(i - c)) / fps if found else None), ("tombant" if move[2] > move[0] else "de côté")


def join(parts):
    """Enchaîne des morceaux [(pistes, fondu en s)] : l'écart de pose à la couture s'efface en douceur, sans saut ni image double."""
    out = {b: k.copy() for b, k in parts[0][0].items()}
    for tracks, fade in parts[1:]:
        for bone, keys in tracks.items():
            last, q = out[bone][-1:], keys[:, 3:]
            w = 1 - ease(np.clip(np.arange(len(keys)) / max(fade * FPS, 1e-6), 0, 1))
            gap = mul(last[:, 3:], inv(q[:1]))
            gap = np.repeat(gap * (1 if gap[0, 3] >= 0 else -1), len(keys), 0)
            none = np.repeat(np.array([[0, 0, 0, 1.0]]), len(keys), 0)
            turned = mul(unit(none * (1 - w)[:, None] + gap * w[:, None]), q)
            moved = keys[:, :3] + (last[:, :3] - keys[:1, :3]) * w[:, None]
            out[bone] = np.concatenate([out[bone], np.concatenate([moved, turned], 1)[1:]])
    return out


def part(clip, stops):
    """Morceau d'un geste : stops = [(instant joué, instant source), …], vitesse constante entre deux."""
    n = int(round(stops[-1][0] * FPS))
    t = np.arange(n + 1) / FPS
    return sample(clip, np.interp(t, [a for a, _ in stops], [b for _, b in stops]))


def lean(pack, tracks, bone, axis, degrees):
    """Tourne un os (repère du héros : x gauche, y avant, z haut), enfants compris."""
    dst = pack.world(tracks, tracks)
    up = dst[pack.parent[bone]][:, 3:] if pack.parent[bone] in dst else np.repeat(np.array([[0, 0, 0, 1.0]]), len(dst[bone]), 0)
    half = np.radians(np.broadcast_to(np.asarray(degrees, float), (len(up),))) / 2
    spin = np.concatenate([np.asarray(axis, float)[None] * np.sin(half)[:, None], np.cos(half)[:, None]], 1)
    keys = tracks[bone].copy()
    keys[:, 3:] = mul(inv(up), mul(spin, dst[bone][:, 3:]))
    return {**tracks, bone: keys}


def aim(pack, tracks, bone, child, goal, w, limit=180):
    """Oriente l'os vers `goal` (repère du héros) par le plus court chemin ; w = part appliquée, par image."""
    dst = pack.world(tracks, tracks)
    now = np.subtract(*pack.blade(dst)[::-1]) if child == "lame" else dst[child][:, :3] - dst[bone][:, :3]
    now = now / np.linalg.norm(now, axis=1, keepdims=True)
    goal = np.broadcast_to(unit(np.atleast_2d(np.asarray(goal, float))), now.shape)
    axis = np.cross(now, goal)
    size = np.linalg.norm(axis, axis=1, keepdims=True)
    half = (np.minimum(np.arctan2(size[:, 0], (now * goal).sum(1)), np.radians(limit)) * w / 2)[:, None]
    spin = np.concatenate([axis / np.maximum(size, 1e-6) * np.sin(half), np.cos(half)], 1)
    keys = tracks[bone].copy()
    keys[:, 3:] = mul(spin, dst[bone][:, 3:])
    if pack.parent[bone] in dst:
        keys[:, 3:] = mul(inv(dst[pack.parent[bone]][:, 3:]), keys[:, 3:])
    return {**tracks, bone: keys}


def carry(pack, tracks, side, goal, elbow, w):
    """Amène la main à `goal` (repère du héros, fixe ou par image) ; le coude plie du côté `elbow`."""
    dst = pack.world(tracks, tracks)
    arm, fore, hand = (M + side + b for b in ("Arm", "ForeArm", "Hand"))
    top = dst[arm][:, :3]
    a, b = (np.linalg.norm(dst[k][:, :3] - dst[j][:, :3], axis=1) for j, k in ((arm, fore), (fore, hand)))
    way = np.broadcast_to(np.atleast_2d(np.asarray(goal, float)), top.shape) - top
    far = np.clip(np.linalg.norm(way, axis=1), np.abs(a - b) + 0.5, a + b - 0.5)
    way = unit(way)
    side_way = np.broadcast_to(np.atleast_2d(np.asarray(elbow, float)), top.shape)
    out = side_way - way * (way * side_way).sum(1, keepdims=True)
    along = (a * a + far * far - b * b) / (2 * far)
    bent = way * along[:, None] + unit(out) * np.sqrt(np.maximum(a * a - along * along, 0))[:, None]
    tracks = aim(pack, tracks, arm, fore, bent, w)
    return aim(pack, tracks, fore, hand, way * far[:, None] - bent, w)


def roll(pack, tracks, bone, axis, degrees):
    """Tourne un os autour d'un axe du repère du héros, donné par image."""
    dst = pack.world(tracks, tracks)
    half = np.radians(np.broadcast_to(np.asarray(degrees, float), (len(axis),)))[:, None] / 2
    turned = mul(np.concatenate([unit(axis) * np.sin(half), np.cos(half)], 1), dst[bone][:, 3:])
    keys = tracks[bone].copy()
    keys[:, 3:] = mul(inv(dst[pack.parent[bone]][:, 3:]), turned) if pack.parent[bone] in dst else turned
    return {**tracks, bone: keys}


def grip(pack, tracks, calm_pose, w, frame=-1):
    """La lame garde sa direction : la main tourne autour d'elle et l'avant-bras autour de lui-même, vers le poignet le plus naturel."""
    fore, one = M + "RightForeArm", {b: k[frame:][:1] for b, k in tracks.items()}

    def turned(t, a, b, w):
        if np.any(b):
            dst = pack.world(t, t)
            hand = dst[HAND][:, 3:]
            t = roll(pack, t, fore, dst[HAND][:, :3] - dst[fore][:, :3], b * w)
            keys = t[HAND].copy()
            keys[:, 3:] = mul(inv(pack.world(t, t)[fore][:, 3:]), hand)
            t = {**t, HAND: keys}
        guard, tip = pack.blade(pack.world(t, t))
        return roll(pack, t, HAND, tip - guard, a * w)

    def cost(t):
        gap = lambda bone: 2 * np.degrees(np.arccos(min(abs(float((t[bone][0, 3:] * calm_pose[bone][0, 3:]).sum())), 1.0)))
        dst = pack.world(t, t)
        bend = float(np.degrees(np.arccos(np.clip((unit(dst[HAND][:, :3] - dst[fore][:, :3]) * unit(dst[HAND + "Middle1"][:, :3] - dst[HAND][:, :3])).sum(), -1, 1))))
        return gap(HAND) + 0.5 * gap(fore) + 2 * bend

    best = min((cost(turned(one, a, b, 1.0)), abs(a) + abs(b), a, b) for a in range(-180, 180, 15) for b in range(-90, 91, 15))
    return turned(tracks, best[2], best[3], w)


def ramp(n, *stops):
    """Courbe douce par image, stops = [(instant, valeur), …]."""
    t, out = np.arange(n) / FPS, np.full(n, float(stops[0][1]))
    for (a, x), (b, y) in zip(stops, stops[1:]):
        out = np.where(t >= a, x + (y - x) * ease(np.clip((t - a) / (b - a), 0, 1)), out)
    return out


class Kitchen:
    """Outils de cuisson communs aux héros : gestes du pack en cache, contrôles, écriture de Saved/reciblage/.../cuit/*.json."""
    def __init__(self, folder, hero="greystone"):
        self.pack, self.folder, self.hero = Pack(folder), folder, hero
        for name in ("cuit", "film"):
            os.makedirs(os.path.join(folder, name), exist_ok=True)
        self.cache, self.ready, self.poses, self.report, self.table = {}, {}, {}, {}, {}

    def take(self, name, hero=None):
        hero = hero or self.hero
        if (hero, name) not in self.cache:
            self.cache[hero, name] = self.pack.locals(hero + "__" + name)
        return self.cache[hero, name]

    def save(self, where, name, info, tracks):
        with open(os.path.join(self.folder, where, name + ".json"), "w", encoding="utf-8") as handle:
            json.dump({"info": info, "os_locaux": {b: np.round(k, 5).tolist() for b, k in tracks.items() if not b.startswith(CLOTH)}}, handle)

    def soles(self, dst):
        return {side: self.pack.sole_height(dst, side) for side in ("Left", "Right")}

    def keep(self, name, source, tracks, fps=FPS, loop=False, impact=None, how="", feet=True, **more):
        n = len(tracks[HAND])
        if fps == FPS and n % 2 == 0:          # nombre pair d'intervalles : exigé par la compression d'Unreal
            tracks = {b: np.concatenate([k, k[-1:]]) for b, k in tracks.items()}
            n += 1
        dst, low = self.pack.world(tracks, tracks), None
        if feet:                               # aucun pied sous le sol : la jambe se plie de ce qu'il faut
            low = self.soles(dst)
            goals = {}
            for side, z in low.items():
                need = soften(np.maximum(-z, 0), loop, np.max, 3)
                goals[side] = dst[M + side + "Foot"][:, :3] + np.stack([0 * need, 0 * need, np.maximum(need, -z)], 1)
            if min(z.min() for z in low.values()) < -0.3:
                tracks = self.pack.reach(tracks, goals)
                dst = self.pack.world(tracks, tracks)
        self.poses[name] = dst
        guard, tip = self.pack.blade(dst)
        info = dict(source=source, images_par_s=fps, duree_s=round((n - 1) / fps, 4), boucle=loop,
                    pied_le_plus_bas_cm=round(float(min(z.min() for z in self.soles(dst).values())), 2),
                    lame_sous_le_sol_cm=round(float(max(-min(tip[:, 2].min(), guard[:, 2].min()), 0)), 1), **more)
        jumps = np.linalg.norm(np.diff(dst[HAND][:, :3], 2, axis=0), axis=1) if n > 3 else np.zeros(1)
        info["secousse_main_cm"] = round(float(jumps.max()), 1)
        if loop:
            info["raccord_boucle_cm"] = max(gaps(dst, 0, dst, n - 1).values())
        if impact is not None:
            speed = np.linalg.norm(np.gradient(tip, 1 / fps, axis=0), axis=1) / 100
            a, b = max(int((impact - 0.08) * fps), 0), int((impact + 0.08) * fps) + 1
            fast = (a + int(np.argmax(speed[a:b]))) / fps
            cross, kind = (impact, "donné") if how == "fixe" else front(self.pack, dst, fps, fast, how == "sol")
            info.update(impact_s=round(float(cross if cross is not None else fast), 3), impact_vitesse_max_s=round(fast, 3), coup=kind, pointe_max_m_s=round(float(speed.max()), 1))
        self.report[name], self.ready[name] = info, tracks
        self.table[name] = {"meta": {"impact": info["impact_s"]} if impact is not None else {}, "loop": loop}
        self.save("cuit", name, info, tracks)

    def at(self, name, second):
        got = sample((self.report[name]["duree_s"], self.ready[name]), [second])
        return got, self.pack.world(got, got)


HEAVY = (14, 16, 14, 8)      # coup lourd du Fantassin : bassin, buste, nuque, tête redressés (degrés)


def bake(folder, out_json, notes):
    """Gestes du jeu : extraits, boucles, élans retendus, enchaînements. Écrit Saved/reciblage/cuit/*.json, les chiffres du jeu et la note."""
    kitchen = Kitchen(folder)
    pack, ready, poses, report, table = kitchen.pack, kitchen.ready, kitchen.poses, kitchen.report, kitchen.table
    take, save, soles, keep, at = kitchen.take, kitchen.save, kitchen.soles, kitchen.keep, kitchen.at

    hit = lambda n: report[n]["impact_s"]
    trio = [HAND, M + "Hips", M + "LeftFoot", M + "RightFoot"]
    joins = {}
    idle, run = take("Idle"), take("TravelMode_Fwd")
    still = sample(idle, [0.0])
    home = lambda span: sample(idle, np.arange(int(round(span * FPS)) + 1) / FPS - span, True)      # retour : finit sur l'image 0 de l'attente
    turn = 2 * np.pi * np.arange(len(idle[1][HAND])) / (len(idle[1][HAND]) - 1)      # respiration et balancement ajoutés, nuls sur l'image 0 : les retours des gestes finissent dessus
    waves = max(1, int(round(idle[0] / 2.4)))
    breath, sway = 0.5 - 0.5 * np.cos(waves * turn), np.sin(waves * turn)
    planted = {s: pack.world(idle[1], idle[1])[M + s + "Foot"][:, :3].copy() for s in ("Left", "Right")}
    alive = {b: v.copy() for b, v in idle[1].items()}
    alive[M + "Hips"][:, :3] += np.stack([1.6 * sway, 0 * sway, -2.6 * breath], 1)
    for bone, axis, deg in (("Spine", (1, 0, 0), -2.0 * breath), ("Spine2", (1, 0, 0), 3.5 * breath), ("Spine1", (0, 0, 1), 2.5 * sway), ("RightArm", (0, 1, 0), 4.0 * breath), ("LeftArm", (0, 1, 0), -4.0 * breath)):
        alive = lean(pack, alive, M + bone, axis, deg)
    idle = (idle[0], pack.reach(alive, planted))
    keep("ual__Sword_Idle", "Greystone Idle, respiration et balancement amplifiés", idle[1], 30, True)

    # --- course ---
    span = 28 / FPS
    meet, rate = 0.9 * span, 1.12
    t = np.arange(int(round(span * FPS)) + 1) / FPS
    first = sample(take("TravelMode_Fwd_Start"), t * rate)
    world, best = pack.world(first, first), None
    for phase in np.linspace(0, run[0], 65)[:-1]:
        other = sample(run, phase + t - meet, True)
        far = pack.world(other, other)
        cost = sum(np.linalg.norm(world[b][9:25, :3] - far[b][9:25, :3], axis=1).mean() for b in ENDS)
        if best is None or cost < best[0]:
            best = (cost, phase, other)
    _, phase, _ = best
    dst = pack.world(run[1], run[1])
    way = dst[HAND][:, 1] - dst[M + "Hips"][:, 1]
    way = (way - (way.max() + way.min()) / 2) / ((way.max() - way.min()) / 2)                               # 1 : main d'épée devant, -1 : derrière
    swung = lean(pack, run[1], M + "RightArm", (1, 0, 0), 20 * way)                                         # balancement plus ample, opposé aux jambes ; la lame garde son assiette
    swung = lean(pack, swung, M + "RightForeArm", (1, 0, 0), 8 * way)
    swung = lean(pack, swung, HAND, (1, 0, 0), -20 * way)
    run = (run[0], lean(pack, swung, M + "LeftArm", (1, 0, 0), -10 * way))
    other = sample(run, phase + t - meet, True)
    mix = ease(np.clip((t - 0.12) / (meet - 0.12), 0, 1))
    loop_t = np.arange(int(round(run[0] * FPS)) + 1) / FPS

    def opened(tracks, w):
        """Lame ouverte de 20 degrés vers l'extérieur : bras 6, poignet 14. De dos, elle n'est plus vue en bout."""
        tracks = lean(pack, tracks, M + "RightArm", (0, 0, 1), 6 * w)
        return lean(pack, tracks, HAND, (0, 0, 1), 14 * w)

    keep("run", "Greystone TravelMode_Fwd, lame ouverte de 20°", opened(sample(run, phase - meet + loop_t, True), 1.0), loop=True,
         vitesse_sol_m_s=pack.measure("greystone__TravelMode_Fwd")["boucle"]["vitesse_au_sol_m_s"], origine_decalee_s=round(float((phase - meet) % run[0]), 4))
    keep("kit__run_start", "Greystone TravelMode_Fwd_Start, 0 à 0,52 s, lame ouverte de 20°", opened({b: between(first[b], other[b], mix) for b in first}, ramp(len(t), (0.02, 0), (0.25, 1))))
    t = np.arange(int(round(0.5 * FPS)) + 1) / FPS
    body, calmly = sample(take("TravelMode_Fwd_Stop"), 0.2 + t * 1.4), sample(idle, t - 0.5, True)
    halt = {b: between(body[b], calmly[b], ease(np.clip((t - 0.16) / 0.24, 0, 1))) for b in body}
    dst = pack.world(halt, halt)
    halt[M + "Hips"][:, 2] += ramp(len(t), (0, 0), (0.10, 6), (0.22, 6), (0.40, 0))                 # bassin moins bas, pieds inchangés
    halt = pack.reach(halt, {side: dst[M + side + "Foot"][:, :3] for side in ("Left", "Right")})
    keep("kit__run_stop", "Greystone TravelMode_Fwd_Stop, 0,2 à 0,8 s, garde dès 0,40 s", opened(halt, ramp(len(t), (0.06, 1), (0.36, 0))))
    joins["départ (90 %) vers course"] = gaps(at("kit__run_start", meet)[1], 0, at("run", meet)[1], 0)
    joins["arrêt (fin) vers attente"] = gaps(at("kit__run_stop", 0.5)[1], 0, at("ual__Sword_Idle", 0)[1], 0)

    # --- combo : la fin de chaque coup prépare l'élan du suivant ---
    one, two, heavy = take("Attack_A_Med"), take("Attack_B_Med"), take("Ability_R")
    raised = 0.165                             # B_Med : l'épée est remontée au-dessus de l'épaule
    first = part(one, [(0, 6 / FPS), (5 / FPS, 11 / FPS), (8 / FPS, 16 / FPS), (14 / FPS, 22 / FPS)])      # le jeu entre à 0,05 s de l'impact : la lame est encore derrière
    first = lean(pack, first, M + "Spine", (0, 0, 1), ramp(len(first[HAND]), (0, 25), (5 / FPS, 25), (8 / FPS, 0)))
    keep("kit__combo_1", "Greystone Attack_A_Med, buste armé de 25° de plus, puis élan de B_Med", join([
        (first, 0), (part(two, [(0, 0), (5 / FPS, raised)]), 5 / FPS), (home(0.55), 0.5)]), impact=8 / FPS)
    keep("kit__combo_2", "Greystone Attack_B_Med, élan resserré", part(two, [(0, 0), (raised, raised), (raised + 0.05, 0.264), (raised + 0.05 + two[0] - 0.264, two[0])]), impact=raised + 0.05)
    after = at("kit__combo_2", hit("kit__combo_2") + 0.18)[0]
    clock, src = windup(0.26, 0.70, 0.4)
    when = np.arange(int(1.2 * FPS) + 1) / FPS
    # la pose au sol du pack dure 0,5 s : on la traverse plus vite, puis retour en garde à la vitesse d'origine
    slam = sample(heavy, np.where(when < 0.26, 0.10 + np.interp(when, clock, src), np.interp(when - 0.26, [0, 0.20, 0.40, 1.0], [0.80, 1.00, 1.35, heavy[0]])))
    dst = pack.world(slam, slam)
    low = np.maximum(np.minimum(*soles(dst).values()), 0)
    slam[M + "Hips"] = slam[M + "Hips"] - np.pad((low * 0.4)[:, None], ((0, 0), (2, 4)))         # saut à 60 % de sa hauteur
    slam = lean(pack, slam, M + "Hips", (0, 0, 1), ramp(len(slam[HAND]), (0.10, 0), (0.32, 20), (0.75, 20), (1.05, 0)))      # la lame sort de derrière le corps
    slam = lean(pack, slam, M + "RightArm", (0, 0, 1), ramp(len(slam[HAND]), (0.20, 0), (0.28, 30), (0.52, 30), (0.80, 0)))      # la lame finit 30° plus à droite, hors du corps
    keep("kit__combo_3", "Greystone Ability_R, élan serré, saut à 60 %, bassin tourné de 20°", join([(after, 0), (slam, 0.12)]), impact=0.37, how="fixe")      # la lame est au sol à 0,383 : elle fend pendant la traînée, pas avant
    light = take("Attack_C_Med")
    calm(light[1], [M + "RightArm", M + "RightForeArm", HAND])
    joins["coup 1 (+0,18) vers coup 2 (-0,05)"] = gaps(at("kit__combo_1", hit("kit__combo_1") + 0.18)[1], 0, at("kit__combo_2", hit("kit__combo_2") - 0.05)[1], 0, trio)
    joins["coup 2 (+0,18) vers coup 3 (début)"] = gaps(pack.world(after, after), 0, at("kit__combo_3", 0)[1], 0, trio)
    joins["attente vers coup 1 (-0,05)"] = gaps(at("ual__Sword_Idle", 0)[1], 0, at("kit__combo_1", hit("kit__combo_1") - 0.05)[1], 0, trio)

    # --- charge, vrille, montant, après dash ---
    wide = take("Attack_PrimaryC")
    n = int(round(2.0 * FPS))
    held = {b: np.repeat(k, n + 1, 0) for b, k in sample(wide, [0.5]).items()}
    beat = np.arange(n + 1) / n * 2 * np.pi
    for bone, axis, size in ((M + "Spine", (1, 0, 0), 4.0 * np.sin(beat)), (M + "Spine2", (1, 0, 0), 3.0 * np.sin(beat - 0.6) + 3.0 * np.sin(0.6)),
                             (M + "RightArm", (0, 0, 1), 3.5 * np.sin(2 * beat) + 0.7 * np.sin(14 * beat)), (M + "Head", (1, 0, 0), -3.5 * np.sin(beat))):
        held = lean(pack, held, bone, axis, size)
    dst = pack.world(held, held)
    held[M + "Hips"][:, 2] -= 2.5 * (1 - np.cos(beat))                                                     # le bassin se ramasse puis remonte, pieds plantés
    held = pack.reach(held, {side: dst[M + side + "Foot"][:, :3] for side in ("Left", "Right")})
    keep("kit__charge_hold", "Greystone Attack_PrimaryC à 0,50 s, entrée 0,25 s puis tenue 2 s", join([(still, 0), (part(wide, [(0, 0.35), (0.25, 0.5)]), 0.22), (held, 0.0)]), tenue_s=[0.25, 2.25])
    joins["charge : début et fin de la tenue"] = gaps(at("kit__charge_hold", 0.25)[1], 0, at("kit__charge_hold", 2.25)[1], 0)
    loose = part(wide, [(0, 0.5), (0.20, 0.70), (0.25, 0.73)])
    loose = lean(pack, loose, M + "Spine", (0, 0, 1), ramp(len(loose[HAND]), (0.15, 0), (0.25, 30)))         # le buste reste vers la cible
    loose = join([(loose, 0), (home(0.42), 0.40)])
    n = len(loose[HAND])
    late = ramp(n, (0.15, 0), (0.40, 1), (0.64, 0))                                                          # après la frappe, hanches et épaules continuent de tourner
    dst = pack.world(loose, loose)
    feet = {side: dst[M + side + "Foot"][:, :3].copy() for side in ("Left", "Right")}
    for bone, size in ((M + "Hips", -16), (M + "Spine", -12), (M + "Spine2", -10), (M + "Head", 24)):
        loose = lean(pack, loose, bone, (0, 0, 1), size * late)
    loose = lean(pack, loose, M + "Spine", (1, 0, 0), -8 * late)
    over = ramp(n, (0.12, 0), (0.34, 1), (0.60, 0))[:, None]                                                 # le poids passe sur la jambe gauche, le pied droit suit
    ahead = feet["Left"] - loose[M + "Hips"][:, :3]
    loose[M + "Hips"][:, :3] += over * (ahead * [0.45, 0.45, 0] + [0, 0, -4])
    feet["Right"] += over * [9, 14, 0] + ramp(n, (0.16, 0), (0.25, 1), (0.34, 0))[:, None] * [0, 0, 5]
    loose = pack.reach(loose, feet)
    keep("kit__charge_release", "Greystone Attack_PrimaryC, 0,50 à 0,73 s, buste retenu de 30°, élan qui continue, puis garde", loose, impact=0.21, how="fixe")      # le jeu entre 0,05 s avant : la lame traverse (0,153) avec la traînée
    joins["charge (fin) vers relâché"] = gaps(at("kit__charge_hold", 2.25)[1], 0, at("kit__charge_release", 0)[1], 0)
    turnip = take("Ability_E")
    # armement jusqu'à 0,30 s (buste enroulé à gauche, bassin qui descend), coup de fouet vers la droite, bras tendu pendant le tour du jeu (0,30 à 0,60 s)
    coil = part(turnip, [(0, 0.10), (0.16, 0.245), (0.30, 0.285)])
    n = len(coil[HAND])
    coil = lean(pack, coil, M + "Spine", (0, 0, 1), ramp(n, (0.05, 0), (0.30, -22)))
    coil = lean(pack, coil, M + "Spine2", (1, 0, 0), ramp(n, (0.05, 0), (0.30, -8)))
    dst = pack.world(coil, coil)
    coil[M + "Hips"][:, 2] -= ramp(n, (0.05, 0), (0.30, 13))
    coil = pack.reach(coil, {side: dst[M + side + "Foot"][:, :3] for side in ("Left", "Right")})
    # fin du tour (0,53 s) : le coude plie et la garde revient vers 0,75 s ; l'élan emporte encore le buste, les genoux encaissent
    whirled = join([(still, 0), (coil, 0.10), (part(turnip, [(0, 0.535), (0.21, 0.545)]), 0.07), (home(0.48), 0.27)])
    n = len(whirled[HAND])
    late = ramp(n, (0.44, 0), (0.62, 1), (0.92, 0))
    for bone, size in ((M + "Spine", 14), (M + "Spine2", 8), (M + "Head", -14)):
        whirled = lean(pack, whirled, bone, (0, 0, 1), size * late)
    whirled = lean(pack, whirled, M + "Spine", (1, 0, 0), -7 * late)
    dst = pack.world(whirled, whirled)
    whirled[M + "Hips"][:, 2] -= 6 * late
    whirled = pack.reach(whirled, {side: dst[M + side + "Foot"][:, :3] for side in ("Left", "Right")})
    keep("kit__spin", "Greystone Ability_E : armement 0,30 s, bras tendu pendant le tour, coude plié dès 0,53 s", whirled, impact=0.37, how="fixe", tenue_s=[0.37, 0.53])
    rise = take("Ability_Q_Throw", "kwang")

    def airborne(tracks, when, w):
        """Jambes vivantes en l'air : genou gauche haut et jambe droite traînante, ciseau au sommet, puis les deux pieds se regroupent sous le bassin et cherchent le sol."""
        beat, late = when * 2 * np.pi / 0.9, ease(np.clip((when - 0.42) / 0.3, 0, 1))
        keys = {"LeftUpLeg": [(0.16, 0.95, -0.24), (0.18, 0.30, -0.94), (0.17, 0.70, -0.70)], "LeftLeg": [(0.04, -0.34, -0.94), (0.08, -0.88, -0.46), (0.05, -0.42, -0.91)],
                "RightUpLeg": [(-0.18, -0.24, -0.95), (-0.20, 0.72, -0.67), (-0.18, 0.52, -0.84)], "RightLeg": [(-0.08, -0.95, -0.28), (-0.06, -0.42, -0.90), (-0.06, -0.58, -0.81)]}
        for bone, (a, b, c) in keys.items():
            way = np.stack([np.interp(when, [0, 0.06, 0.22, 0.38], [a[i], a[i], b[i], c[i]]) for i in range(3)], 1)
            way[:, 1] += 0.14 * late * np.sin(beat + (3.1 if bone[0] == "R" else 0) + (0.9 if bone.endswith("tLeg") else 0))
            way = np.stack([soften(way[:, i], False, np.mean, 3) for i in range(3)], 1)
            tracks = aim(pack, tracks, M + bone, M + bone.replace("UpLeg", "Leg") if "Up" in bone else M + bone.replace("Leg", "Foot"), way, w)
        return tracks

    lifted = join([(part(rise, [(0, 0.255), (0.05, 0.325), (0.15, 0.43), (0.17, 0.44)]), 0), (home(0.45), 0.38)])
    n = len(lifted[HAND])
    lifted = airborne(lifted, np.zeros(n), ramp(n, (0.05, 0), (0.17, 1), (0.42, 1), (0.63, 0)))                 # le jeu le soulève dès l'impact : les jambes quittent la garde
    keep("kit__rising", "Kwang Ability_Q_Throw : coup de bas en haut, genou gauche qui monte", lifted, impact=0.05, how="fixe")
    keep("kit__dash_attack", "Greystone Attack_C_Med, balayage étalé sur l'avancée du jeu", join([
        (part(light, [(0, 0.17), (0.05, 0.205), (0.05 + 10 / FPS, 0.37), (0.30, 0.42)]), 0), (home(0.45), 0.4)]), impact=0.13, balayage_s=[0.05, 0.217])

    # --- lancer, ultime, plongée, dash ---
    def stand(tracks, plant, begins, span=0.16, lift=9):
        """Pieds plantés depuis `plant`, puis un pas levé chacun vers leur place de fin : la tenue basse se défait sans glisser."""
        now, f, goals = pack.world(tracks, tracks), int(round(plant * FPS)), {}
        size = len(tracks[HAND])
        for side, at in begins.items():
            own = now[M + side + "Foot"][:, :3]
            s = ramp(size, (at, 0), (at + span, 1))[:, None]
            goals[side] = np.where(np.arange(size)[:, None] < f, own, own[f] + s * (own[-1] - own[f]) + np.array([0, 0, lift]) * np.sin(np.pi * s))
        return pack.reach(tracks, goals)

    toss = part(take("Attack_D_Med"), [(0, 0.205), (0.05, 0.255), (0.30, 0.265)])
    n = len(toss[HAND])
    w = ramp(n, (0, 0.3), (0.05, 1))                                                          # l'effet part à l'appui : le clip s'ouvre bras déjà lancé
    toss = aim(pack, toss, M + "RightArm", M + "RightForeArm", (-0.12, 1, -0.02), w)          # bras tendu vers la cible, à hauteur d'épaule
    toss = aim(pack, toss, M + "RightForeArm", HAND, (-0.02, 1, 0.0), w)
    straight = {b: np.repeat(k, n, 0) for b, k in sample(take("Ability_E"), [0.54]).items()}      # poignet du pack quand la lame prolonge le bras
    toss[HAND] = between(toss[HAND], straight[HAND], w)
    toss = aim(pack, toss, HAND, "lame", (-0.05, 1, 0.05), w, 35)
    toss = join([(toss, 0), (home(0.45), 0.35)])
    soil = pack.world(toss, toss)
    after = ramp(len(toss[HAND]), (0.03, 0), (0.11, 1), (0.30, 0.7), (0.52, 0))                 # le corps suit le lancer, le bras reste tendu
    toss[M + "Hips"][:, :3] += after[:, None] * [0, 7, -5]
    toss = lean(pack, toss, M + "Spine", (1, 0, 0), -9 * after)
    toss = lean(pack, toss, M + "RightArm", (1, 0, 0), 9 * after)
    toss = pack.reach(toss, {side: soil[M + side + "Foot"][:, :3] for side in ("Left", "Right")})
    keep("kit__skill_throw", "Greystone Attack_D_Med ouvert bras lancé, tendu vers la cible dès 0,05 s, le corps suit", stand(toss, 0.06, {"Left": 0.40, "Right": 0.52}), impact=0.05, how="fixe", tenue_s=[0.05, 0.35])
    sky = take("Ability_Ultimate")
    keep("quaternius__ultimate_greystone", "Greystone Ability_Ultimate : épée au ciel puis plantée", join([
        (still, 0), (part(sky, [(0, 0.35), (0.16, 0.85), (0.24, 0.95)]), 0.12), (part(sky, [(0, 3.36), (0.06, 3.42), (0.68, 3.68), (1.30, 4.36)]), 0.06)]), impact=0.30, how="fixe", tenue_s=[0.30, 0.92])
    whirl = take("Ability_R", "kwang")
    vault = join([(still, 0), (part(whirl, [(0, 0.08), (0.16, 0.34), (0.30, 0.525), (0.36, 0.575), (1.34, 0.60)]), 0.10), (home(0.55), 0.42)])
    vault[M + "Hips"][:, 2] += 35 * ramp(len(vault[HAND]), (0.03, 0), (0.17, 1), (0.20, 1), (0.29, 0))       # bassin au sommet : 1,3 fois plus haut
    # après l'impact : les genoux s'écrasent, le souffle soulève le buste, puis le corps se redresse
    n = len(vault[HAND])
    sink = ramp(n, (0.30, 0), (0.335, 1), (0.39, 0.65), (0.46, 1), (1.36, 1), (1.66, 0))                                   # tenue basse, lame tendue, jusqu'à la dernière entaille (1,34 s)
    breath = ramp(n, (0.45, 0), (0.60, 1), (1.20, 1), (1.45, 0)) * np.sin((np.arange(n) / FPS - 0.45) * 2 * np.pi / 0.55)
    vault = lean(pack, vault, M + "Spine", (1, 0, 0), -12 * sink + 6 * breath)
    vault = lean(pack, vault, M + "Spine2", (1, 0, 0), -5 * sink + 5 * breath)
    drift = ramp(n, (0.29, 0), (0.46, 0.8), (1.30, 1.25), (1.70, 0))                                                       # l'élan emporte encore les épaules : jamais de pose figée
    for bone, size in ((M + "Spine", -14), (M + "Spine2", -8), (M + "Head", 16)):
        vault = lean(pack, vault, bone, (0, 0, 1), size * drift)
    vault = lean(pack, vault, M + "Head", (1, 0, 0), 12 * sink - 3 * breath)
    dst = pack.world(vault, vault)
    vault[M + "Hips"][:, 2] -= 12 * sink + 6 * ramp(n, (0.50, 0), (1.20, 1), (1.40, 1), (1.75, 0))
    vault = pack.reach(vault, {side: dst[M + side + "Foot"][:, :3] for side in ("Left", "Right")})
    vault = aim(pack, vault, HAND, "lame", np.stack([0 * sink + 0.87, 0.30 - 0.03 * breath, -0.26 - 0.03 * breath], 1), sink)                       # la pointe reste au-dessus du sol
    vault = aim(pack, vault, HAND, "lame", (0.25, 0.60, 0.76), ramp(n, (1.36, 0), (1.52, 1), (1.56, 1), (1.76, 0)))   # la lame se relève devant lui avant la garde
    keep("quaternius__ultimate", "Kwang Ability_R, élan resserré, saut rehaussé de 35 cm, pose basse lame tendue jusqu'à 1,36 s, puis redressement", stand(vault, 0.40, {"Left": 1.42, "Right": 1.56}), impact=0.30, how="fixe", tenue_s=[0.30, 1.36])
    dive = part(sky, [(0, 1.60), (0.5, 1.95)])
    dive[M + "Hips"][:, 2] = 100.0 + 2.0 * np.sin(np.linspace(0, np.pi, len(dive[HAND])))

    def stake(tracks, hand, w, elbow=0.1, frame=-1):
        """L'épée tenue comme un pieu devant le héros, penchée de 25° à droite : elle dépasse du corps, vue de dos."""
        tracks = carry(pack, tracks, "Right", hand, (-1.0, -0.3, elbow), w)
        return grip(pack, aim(pack, tracks, HAND, "lame", (-0.47, 0.10, -1.0), w), still, w, frame)

    n = len(dive[HAND])
    for bone, size in ((M + "Spine", -14), (M + "Spine2", -6), (M + "Head", 12)):                          # ramassé, la tête reste visible de dos
        dive = lean(pack, dive, bone, (1, 0, 0), np.full(n, float(size)))
    dst = pack.world(dive, dive)
    dive = pack.reach(dive, {side: dst[M + side + "Foot"][:, :3] + [0, up / 3, up] for side, up in (("Left", 22), ("Right", 12))})
    dive = stake(dive, (-20, 36, 92), np.ones(n))
    keep("proc__plunge_dive", "Greystone Ability_Ultimate, 1,60 à 1,95 s, corps ramassé, épée en pieu devant", dive)
    ram = part(sky, [(0, 3.38), (0.10, 3.44), (0.20, 3.50)])
    ram = stake(ram, (-10, 40, 72), np.ones(len(ram[HAND])), 0.9, 5)
    plant = join([({b: k[-1:] for b, k in dive.items()}, 0), (ram, 0.03), (home(0.55), 0.38)])
    n = len(plant[HAND])                       # la lame sort du sol coude près du corps, avant que le jeu ne reprenne l'attente (0,37 s)
    soil = pack.world(still, still)
    spots = {side: pack.world(plant, plant)[M + side + "Foot"][:, :3] for side in ("Left", "Right")}
    w = np.array([1.0, 1.0, 0.0])                                                              # les pieds tombent droit sur leur place de garde : rien ne glisse après le contact
    plant = pack.reach(plant, {side: v + (soil[M + side + "Foot"][0, :3] - v) * w for side, v in spots.items()})
    path = lambda *stops: np.stack([ramp(n, *[(t, p[i]) for t, p in stops]) for i in range(3)], 1)
    w = ramp(n, (0.19, 0), (0.24, 1), (0.50, 1), (0.64, 0))
    plant = carry(pack, plant, "Right", path((0.20, (-10, 40, 72)), (0.30, (-30, 12, 76)), (0.38, (-34, -2, 80)), (0.52, (-34.3, -23, 92.2))), path((0.19, (-1.0, -0.3, 0.9)), (0.32, (-0.4, -0.7, -1.0))), w)
    plant = aim(pack, plant, HAND, "lame", path((0.20, (-0.42, 0.09, -0.90)), (0.32, (-0.50, 0.68, -0.52)), (0.52, (-0.38, 0.85, -0.36))), w)
    plant = grip(pack, plant, still, ramp(n, (0.20, 0), (0.24, 1), (0.42, 1), (0.56, 0)), 16)
    keep("proc__plunge_plant", "Greystone Ability_Ultimate, 3,38 à 3,50 s, épée plantée devant, retirée dès 0,20 s, puis garde", plant, impact=0.07, how="fixe")
    dash = join([(still, 0), (part(take("Sprint_Fwd_Start", "kwang"), [(0, 0.30), (0.22, 0.55)]), 0.08)])
    n = len(dash[HAND])
    w = ease(np.clip(np.arange(n) / FPS / 0.07, 0, 1))
    dash = lean(pack, dash, M + "Spine", (1, 0, 0), -20 * w)
    dst = pack.world(dash, dash)
    dash = pack.reach(dash, {side: dst[M + side + "Foot"][:, :3] for side in ("Left", "Right")}, 12 * w)
    # l'épée sort du sol par le plus petit mouvement du bras et du poignet (poignet : 20 degrés au plus)
    best = None
    for axis in ((1, 0, 0), (0, 1, 0), (0.7, 0.7, 0), (0.7, -0.7, 0)):
        for arm in range(-40, 41, 10):
            for fore in range(-40, 41, 10):
                for wrist in (-20, -10, 0, 10, 20):
                    cost = abs(arm) + abs(fore) + abs(wrist)
                    if best and cost >= best[0]:
                        continue
                    trial = dash
                    for bone, size in ((M + "RightArm", arm), (M + "RightForeArm", fore), (HAND, wrist)):
                        trial = lean(pack, trial, bone, axis, size * w)
                    if pack.blade(pack.world(trial, trial))[1][:, 2].min() > 2:
                        best = (cost, trial, axis, arm, fore, wrist)
    print("dash, réglage du bras :", best and best[2:])
    dash = best[1] if best else dash
    keep("kit__dash", "Kwang Sprint_Fwd_Start, 0,30 à 0,55 s, bassin -12 cm, buste +20°", join([(dash, 0), (home(0.35), 0.32)]))

    # --- touches, saut, mort ---
    flinch = take("HitReact_Front")
    jolt = part(flinch, [(0, 0.11), (0.05, 0.19), (0.18, 0.29), (0.5, flinch[0])])                          # déjà en recul à la première image
    n = len(jolt[HAND])
    jolt = lean(pack, jolt, M + "Head", (1, 0, 0), ramp(n, (0, 6), (0.05, 14), (0.22, 0)))
    w = ramp(n, (0, 1), (0.20, 1), (0.34, 0))
    jolt = carry(pack, jolt, "Right", (-34, -62, 72), (-0.4, -1.0, 0.1), 0.8 * w)                            # épaule d'épée tirée en arrière, main basse
    jolt = aim(pack, jolt, HAND, "lame", (-0.70, 0.45, -0.52), w)                                            # l'épée ne monte pas
    clear = ramp(len(jolt[HAND]), (0, 0.7), (0.05, 0.7), (0.22, 0.7), (0.40, 0))      # même correction que le coup lourd : la tête reste visible de dos
    steps = {side: pack.world(jolt, jolt)[M + side + "Foot"][:, :3].copy() for side in ("Left", "Right")}
    for bone, deg in zip(("Hips", "Spine1", "Neck", "Head"), HEAVY):
        jolt = lean(pack, jolt, M + bone, (-1, 0, 0), deg * clear)
    jolt = pack.reach(jolt, steps)
    keep("kit__hit_front", "Greystone HitReact_Front, choc dès la première image, épée basse", jolt)
    slow = part(flinch, [(0, 0.07), (0.05, 0.18), (0.30, 0.33), (0.8, flinch[0])])        # le jeu le prend à 0,05 s : le recul y est déjà net
    base = {b: np.repeat(k, len(slow[HAND]), 0) for b, k in sample(flinch, [0.0]).items()}
    strong = {}
    for bone, keys in slow.items():
        q = mul(inv(base[bone][:, 3:]), keys[:, 3:])
        q = q * np.where(q[:, 3:] < 0, -1, 1)
        half = np.arccos(np.clip(q[:, 3:], -1, 1))
        big = 1.3 * half
        axis = q[:, :3] / np.maximum(np.sin(half), 1e-6)
        strong[bone] = np.concatenate([base[bone][:, :3] + 1.3 * (keys[:, :3] - base[bone][:, :3]), mul(base[bone][:, 3:], np.concatenate([axis * np.sin(big), np.cos(big)], 1))], 1)
    before = pack.world(slow, slow)
    goals = {side: before[M + side + "Foot"][:, :3].copy() for side in ("Left", "Right")}
    back = min(goals, key=lambda side: goals[side][0, 1])      # le pied arrière recule d'un pas pour encaisser
    n = len(slow[HAND])
    step = ramp(n, (0.02, 0), (0.13, 1), (0.42, 1), (0.66, 0))
    goals[back] += np.stack([0 * step, -25 * step, 9 * (ramp(n, (0.02, 0), (0.07, 1), (0.13, 0)) + ramp(n, (0.42, 0), (0.54, 1), (0.66, 0)))], 1)
    strong[M + "Hips"][:, 1] -= 11 * step
    strong = pack.reach(strong, goals, 3 * step)
    clear = ramp(n, (0, 0.5), (0.05, 1), (0.30, 1), (0.55, 0))      # de dos, la tête passait derrière l'épaule : buste redressé, nuque relevée
    for bone, axis, deg in (("Hips", (-1, 0, 0), HEAVY[0]), ("Spine1", (-1, 0, 0), HEAVY[1]), ("Neck", (-1, 0, 0), HEAVY[2]), ("Head", (-1, 0, 0), HEAVY[3])):
        strong = lean(pack, strong, M + bone, axis, deg * clear)
    strong = pack.reach(strong, goals, 3 * step)
    for bone in slow:                          # le poing reste fermé
        if bone.startswith(HAND) and bone != HAND:
            strong[bone] = slow[bone]
    keep("kit__hit_heavy", "Greystone HitReact_Front, 1,3 fois plus ample, ralenti, un pied recule de 25 cm", strong)
    leap, fall, land = take("Jump_Start"), take("Jump_Fall"), take("Jump_Recovery")
    when = np.arange(6 * FPS + 1) / FPS                                                                      # six secondes sans boucle : ramassé au sommet, puis les jambes cherchent le sol
    airy = sample(fall, when, True)
    n = len(airy[HAND])
    beat, drop = when * 2 * np.pi / 1.2, ramp(n, (0.04, 0), (0.46, 1))
    airy = airborne(airy, when, np.ones(n))
    airy = lean(pack, airy, M + "Spine", (1, 0, 0), -10 * drop)
    airy = lean(pack, airy, M + "Spine", (1, 0, 0), 2.5 * np.sin(beat))
    airy = lean(pack, airy, M + "Spine2", (0, 0, 1), 3.0 * np.sin(beat + 0.8))
    airy = carry(pack, airy, "Right", np.stack([-50 - 12 * drop - 3 * np.sin(beat + 0.5), -14 + 8 * drop + 4 * np.sin(beat), 108 + 26 * drop + 5 * np.sin(beat - 0.6)], 1), (-0.5, -1.0, 0.1), np.ones(n))
    airy = carry(pack, airy, "Left", np.stack([54 + 6 * drop, -4 + 6 * np.sin(beat + 1), 112 + 42 * drop + 5 * np.sin(beat)], 1), (0.5, -1.0, -0.2), 0.3 + 0.7 * drop)
    airy = aim(pack, airy, HAND, "lame", np.stack([-0.52 - 0.04 * np.sin(beat), 0 * beat + 0.72, -0.42 + 0.07 * np.sin(beat - 1.0)], 1), np.ones(n))
    airy = grip(pack, airy, still, np.ones(n), 0)
    fall = (fall[0], airy)
    spring = part(leap, [(0, 0), (leap[0], leap[0])])
    first = sample(fall, [0.0])
    n = len(spring[HAND])
    stance = {b: np.repeat(v, n, 0) for b, v in still.items()}                                               # départ de la garde, pieds au sol : le pack commence genoux sous le sol
    soil = {s: pack.world(stance, stance)[M + s + "Foot"][:, :3].copy() for s in ("Left", "Right")}
    stance[M + "Hips"][:, 2] -= ramp(n, (0, 20), (0.035, 24), (0.09, 0))
    stance = pack.reach(stance, soil)
    w = ramp(n, (0.05, 0), (0.17, 1))
    for bone in [M + "Hips"] + [M + s + b for s in ("Left", "Right") for b in ("UpLeg", "Leg", "Foot", "ToeBase")]:
        spring[bone] = between(stance[bone], spring[bone], w)
    w = ramp(len(spring[HAND]), (0.20, 0), (leap[0], 0.8))                                                   # le bras d'épée commence à redescendre en haut du saut
    for bone in (M + "RightArm", M + "RightForeArm", HAND):
        spring[bone] = between(spring[bone], np.repeat(first[bone], len(w), 0), w)
    spring = airborne(spring, np.zeros(n), ramp(n, (0.10, 0), (0.24, 1)))
    keep("kit__jump_start", "Greystone Jump_Start, bras d'épée qui redescend au sommet", spring)
    keep("ual__Jump_Loop", "Greystone Jump_Fall : ramassé, puis jambes vers le sol et bras qui montent", airy, feet=False)
    keep("kit__land", "Greystone Jump_Recovery", join([(sample(fall, [0.5]), 0), (part(land, [(0, 0.03), (land[0] - 0.03, land[0])]), 0.07)]))
    joins["chute vers réception"] = gaps(at("ual__Jump_Loop", 0.5)[1], 0, at("kit__land", 0)[1], 0)
    keep("death_greystone", "Greystone Death", part(take("Death"), [(0, 0), (take("Death")[0], take("Death")[0])]), feet=False)
    fallen = part(take("Death_Bwd", "kwang"), [(0, 0), (0.62, 0.62), (0.80, 0.70), (1.7, 0.72)])           # arrêté sur le dos, avant la roulade
    n = len(fallen[HAND])
    hips = fallen[M + "Hips"]
    hips[:, 1] = hips[0, 1] + (hips[:, 1] - hips[0, 1]) * 55 / abs(hips[-1, 1] - hips[0, 1])                # recul ramené à 55 cm
    laid = ramp(n, (0.50, 0), (0.80, 1))
    hips[:, 2] += (17 - hips[-1, 2]) * laid
    fallen = aim(pack, fallen, M + "Hips", M + "Spine2", (0.05, -1, 0.04), laid)                             # dos à plat
    fallen = aim(pack, fallen, M + "Spine2", M + "Head", (0.05, -1, 0.05), laid)
    for bone, a, b in ((M + "Hips", "LeftUpLeg", "RightUpLeg"), (M + "Spine2", "LeftArm", "RightArm")):      # ni sur le flanc : bassin puis épaules à l'horizontale
        dst = pack.world(fallen, fallen)
        side = dst[M + a][-1, :3] - dst[M + b][-1, :3]
        fallen = lean(pack, fallen, bone, (0, 1, 0), np.degrees(np.arctan2(side[2], side[0])) * laid)
    for side, x, late in (("Left", 0.16, 0.0), ("Right", -0.20, 0.07)):                                    # les jambes retombent l'une après l'autre
        drop = ramp(n, (0.52 + late, 0), (0.84 + late, 1))
        fallen = aim(pack, fallen, M + side + "UpLeg", M + side + "Leg", (x, 1, -0.02), drop)
        fallen = aim(pack, fallen, M + side + "Leg", M + side + "Foot", (x * 0.6, 1, -0.08), drop)
    fallen = carry(pack, fallen, "Right", (-62, float(hips[-1, 1]) - 30, 12), (-0.3, -1, 0), laid)          # bras d'épée ouvert, lame au sol
    fallen = grip(pack, aim(pack, fallen, HAND, "lame", (-0.75, 0.65, -0.03), laid), still, laid)
    for _ in range(6):                          # ce qui reste sous le sol : avant-bras et poignet se partagent le relevé
        dst = pack.world(fallen, fallen)
        guard, tip = pack.blade(dst)
        blade = tip - guard
        reach = np.linalg.norm(blade, axis=1)
        need = np.degrees(np.maximum(np.arcsin(np.clip((3 - guard[:, 2]) / reach, -1, 1)) - np.arcsin(np.clip(blade[:, 2] / reach, -1, 1)), 0))
        if need.max() < 0.3:
            break
        need = np.maximum(soften(need, False, np.max, 5), need)
        side = np.cross(blade, [0, 0, 1.0])
        side = side / np.maximum(np.linalg.norm(side, axis=1, keepdims=True), 1e-6)
        for bone, share in ((M + "RightForeArm", 0.6), (HAND, 0.4)):
            half = np.radians(need * share)[:, None] / 2
            up = dst[pack.parent[bone]][:, 3:]
            fallen[bone][:, 3:] = mul(inv(up), mul(np.concatenate([side * np.sin(half), np.cos(half)], 1), dst[bone][:, 3:]))
            dst = pack.world(fallen, fallen)
    dst = pack.world(fallen, fallen)
    fore, palm = dst[HAND][:, :3] - dst[M + "RightForeArm"][:, :3], dst[HAND + "Middle1"][:, :3] - dst[HAND][:, :3]
    bend = np.degrees(np.arccos(np.clip((fore * palm).sum(1) / np.linalg.norm(fore, axis=1) / np.linalg.norm(palm, axis=1), -1, 1)))
    keep("death", "Kwang Death_Bwd jusqu'à 0,72 s, recul de 55 cm, fini à plat sur le dos", fallen, feet=False, poignet_max_deg=round(float(bend.max()), 1), recul_cm=round(float(-dst[M + "Hips"][-1, 1]), 0))
    for n in ("kit__charge_release", "kit__spin", "kit__rising", "kit__dash_attack", "kit__skill_throw", "quaternius__ultimate", "quaternius__ultimate_greystone", "proc__plunge_plant", "kit__dash",
              "kit__hit_front", "kit__hit_heavy", "kit__land"):
        joins[n + " (fin) vers attente"] = gaps(at(n, report[n]["duree_s"])[1], 0, at("ual__Sword_Idle", 0)[1], 0)

    joins["entrée depuis l'attente"] = {n: gaps(at("ual__Sword_Idle", 0)[1], 0, at(n, 0)[1], 0, trio) for n in (
        "kit__combo_1", "kit__charge_hold", "kit__spin", "kit__rising", "kit__dash_attack", "kit__skill_throw", "quaternius__ultimate", "kit__dash", "kit__hit_front", "kit__jump_start", "death")}

    # --- les trois coups au rythme du jeu : 0,05 s d'élan, 0,18 s après l'impact, fondu de 0,05 s ---
    def cut(name, a, b):
        n = int(round((b - a) * FPS))
        return sample((report[name]["duree_s"], ready[name]), a + np.arange(n + 1) / FPS)

    for file, begin, text in (("suite_combo", hit("kit__combo_1") - 0.05, "attente, coups 1, 2, 3 au rythme actuel du jeu"),
                              ("suite_combo_elan", 0, "variante : coup 1 joué depuis son début")):
        chain = join([(still, 0), (cut("kit__combo_1", begin, hit("kit__combo_1") + 0.18), 0.05),
                      (cut("kit__combo_2", hit("kit__combo_2") - 0.05, hit("kit__combo_2") + 0.18), 0.05), (cut("kit__combo_3", 0, 0.94), 0.05)])
        save("film", file, {"source": text, "duree_s": (len(chain[HAND]) - 1) / FPS}, chain)

    with open(notes, "w", encoding="utf-8", newline="\n") as handle:
        json.dump({"gestes": report, "raccords_cm": joins}, handle, ensure_ascii=False, indent=1)
    if out_json != "-":
        data = load(out_json)
        data["clips"] = {k: v for k, v in data["clips"].items() if k not in ("kit__combo_3_lourd", "kit__combo_1_elan", "kit__combo_2_elan", "kit__combo_3_c_med", "quaternius__ultimate_kwang")}
        data["clips"].update(table)
        with open(out_json, "w", encoding="utf-8", newline="\n") as handle:
            json.dump(data, handle, ensure_ascii=False, indent=1)
            handle.write("\n")
    for k, v in report.items():
        print("{:28} {:6.3f} s  impact {}  pied {}  lame sous sol {}  secousse {}  boucle {}".format(k, v["duree_s"], v.get("impact_s", "-"), v["pied_le_plus_bas_cm"], v["lame_sous_le_sol_cm"], v["secousse_main_cm"], v.get("raccord_boucle_cm", "-")))
    for k, v in joins.items():
        print(k, v)


CAMERA = os.path.join(HERE, "..", "..", "..", "assets", "data", "hero_controller.json")


def film_tile(job):
    """Une image de film, vue de la caméra du jeu (hero_controller.json > camera)."""
    global _PACK
    folder, name, f, baked, size = job
    if _PACK is None:
        _PACK = Pack(folder)
        _PACK.parts = list(_PACK.meshes())
    dst = _PACK.baked(name)[1] if baked else _PACK.clip(name)[2]
    cam = load(CAMERA)["camera"]
    scale, fly = _PACK.setup["taille"], np.array([0, 0, _PACK.setup["vole"]])
    dst = {b: k + np.r_[fly, 0, 0, 0, 0] for b, k in dst.items()} if fly.any() else dst
    pitch, far = np.radians(-float(cam["pitch_deg"])), float(cam["distance"]) * 100 / scale
    pivot = np.array([-float(cam["shoulder_offset"]) * 100, 0, float(cam["pivot_height"]) * 100]) / scale
    eye = pivot + np.array([0, -np.cos(pitch) * far, np.sin(pitch) * far])
    look = np.array([dst[M + "Hips"][f, 0], dst[M + "Hips"][f, 1], 112.0])        # même place que la caméra du jeu, cadrée sur le héros
    return draw(_PACK.parts, dst, f, eye, look, 46, (2 * size[0], 2 * size[1]))


def film(folder, path, names, baked, size=(240, 230), count=12, step=None):
    """12 images par geste, à intervalles égaux, l'impact en jaune."""
    from concurrent.futures import ProcessPoolExecutor
    from PIL import Image, ImageDraw, ImageFont
    pack, font, high = Pack(folder), ImageFont.truetype("arial.ttf", 16), int(np.ceil(count / 6)) * size[1] + 26
    sheet = Image.new("RGB", (size[0] * 6, high * len(names)), (18, 18, 20))
    pen, jobs, marks = ImageDraw.Draw(sheet), [], []
    for r, name in enumerate(names):
        if baked:
            info, dst = pack.baked(name)
            n, length, hit, label = len(dst[HAND]), info["duree_s"], info.get("impact_s"), "{}   ({})".format(name, info["source"])
        else:
            data, found = pack.clip(name)[0], pack.measure(name)
            n, length, hit, label = data["cible"]["images"], data["cible"]["duree_s"], found["impact_s"], name.replace("__", " : ")
        end = min(length, (hit or 0) + 0.6) if hit else length      # un coup : on montre surtout l'élan et la frappe
        times = np.linspace(0, end, count)
        if step:
            times, hit = np.arange(count) * step, None
        if hit:
            times[int(np.argmin(np.abs(times - hit)))] = hit
        pen.text((8, r * high + 4), "{}   {:.2f} s{}".format(label, length, "   impact {:.2f} s".format(hit) if hit else ""), fill=(235, 235, 235), font=font)
        for c, t in enumerate(times):
            jobs.append((folder, name, min(int(round(t * (n - 1) / length)), n - 1), baked, size))
            marks.append(((c % 6) * size[0], r * high + 26 + (c // 6) * size[1], t, hit is not None and abs(t - hit) < 1e-6))
    with ProcessPoolExecutor(6) as pool:
        for (x, y, t, strong), image in zip(marks, pool.map(film_tile, jobs, chunksize=4)):
            sheet.paste(Image.fromarray(image).resize(size, Image.LANCZOS), (x, y))
            pen.text((x + 5, y + 3), "{:.2f}".format(t), fill=(255, 210, 90) if strong else (190, 190, 190), font=font)
    for quality in (86, 80, 72, 62, 50):
        sheet.save(path, quality=quality, optimize=True)
        if os.path.getsize(path) < 590_000:
            break


_PACK = None


def row_of(job):
    """Une ligne de planche (dans un processus à part) : correction, mesures, images."""
    global _PACK
    folder, name, size = job
    if _PACK is None:
        _PACK = Pack(folder)
        _PACK.parts = list(_PACK.meshes())
    pack = _PACK
    fixed = pack.fix(name)
    os.makedirs(os.path.join(folder, "corrige"), exist_ok=True)
    with open(os.path.join(folder, "corrige", name + ".json"), "w", encoding="utf-8") as handle:
        json.dump(fixed, handle)
    found = pack.measure(name)
    data, _, dst = pack.clip(name)
    n, dt, beat = data["cible"]["images"], data["cible"]["duree_s"] / max(data["cible"]["images"] - 1, 1), found["rythme"]
    hit = min(int(round(found["impact_s"] / dt)), n - 1)
    if data["geste"] in LOOPS or not beat or data["geste"].endswith(("_Start", "_Stop")):
        frames, hit = [int(round(f)) for f in np.linspace(0, n - 1, 7)[:6]], None
    else:
        a, e = int(round(beat["acceleration_s"] / dt)), int(round(beat["fin_frappe_s"] / dt))
        frames = [0, a, (a + hit) // 2, hit, min(e, n - 1), n - 1]
    tiles = []
    for f in frames + [hit or 0]:
        hips = dst[M + "Hips"][f, :3] * np.array([1, 1, 0])
        rise = np.array([0, 0, max(0.0, dst[M + "Hips"][f, 2] - 110)])      # la caméra suit un saut
        eye, look, fov = hips + rise + np.array([-150, -330, 205.0]), hips + rise + np.array([0, 40, 88.0]), 43
        if len(tiles) == 6:
            look = dst[HAND][f, :3]
            # côté paume : on voit les doigts fermés sur la fusée
            q = dst[HAND][f:f + 1, 3:]
            look = look + turn(q, pack.pivot + unit(pack.tip - pack.guard) * 4)[0]
            eye, fov = look + turn(q, np.array([0, 58.0, 0]))[0], 42
        image = draw(pack.parts, dst, f, eye, look, fov, (2 * size[0], 2 * size[1]), near=5 if len(tiles) < 6 else 40)
        tiles.append((f * dt, f == hit, image))
    return name, found, tiles


def batch(folder, path, numbers, names, size=(290, 270)):
    from concurrent.futures import ProcessPoolExecutor
    from PIL import Image, ImageDraw, ImageFont
    font, high = ImageFont.truetype("arial.ttf", 17), size[1] + 28
    sheet = Image.new("RGB", (size[0] * 7, high * len(names)), (18, 18, 20))
    pen, out = ImageDraw.Draw(sheet), {}
    pack = Pack(folder)
    pack.fist()
    report = pack.fist_report
    with ProcessPoolExecutor(min(6, len(names))) as pool:
        for r, (name, found, tiles) in enumerate(pool.map(row_of, [(folder, n, size) for n in names])):
            out[name], beat, loop = found, found["rythme"], found.get("boucle")
            text = "{}   {:.2f} s".format(name.replace("__", " : "), found["duree_s"])
            if loop:
                text += "   boucle, {} m/s au sol, raccord {} cm".format(loop["vitesse_au_sol_m_s"], loop["saut_debut_fin_cm"])
            elif beat:
                text += "   accélère {:.2f}, impact {:.2f}, fin {:.2f}   bassin {:.0f}°".format(beat["acceleration_s"], found["impact_s"], beat["fin_frappe_s"], found["bassin_rotation_deg"]["nette"])
            text += "   poignet {:.0f}° (pack {:.0f}°)".format(*found["poignet_deg"])
            text += "   épée flottante dans le pack : prise naturelle" if found.get("arme_du_pack_tenue") == 0 else "   lame à {:.0f}° au plus, {:.0f}° à l'impact".format(found["lame_ecart_deg"], found["lame_ecart_impact_deg"])
            pen.text((8, r * high + 4), text, fill=(235, 235, 235), font=font)
            for c, (when, strong, image) in enumerate(tiles):
                sheet.paste(Image.fromarray(image).resize(size, Image.LANCZOS), (c * size[0], r * high + 28))
                pen.text((c * size[0] + 6, r * high + 31), "{:.2f}{}".format(when, " main" if c == 6 else ""), fill=(255, 210, 90) if strong else (190, 190, 190), font=font)
    for quality in (86, 80, 72, 62, 50):
        sheet.save(path, quality=quality, optimize=True)
        if os.path.getsize(path) < 590_000:
            break
    with open(numbers, "w", encoding="utf-8", newline="\n") as handle:
        json.dump({"_doc": "controler_packs.py > lot, prise e. impact_s : vitesse maximale de la pointe ; poignet_deg : pire flexion du Fantassin, du pack ; bassin_rotation_deg : positif vers la gauche.",
                   "poing": report, "gestes": out}, handle, ensure_ascii=False, indent=1)
    for name, m in out.items():
        print(name, m["duree_s"], "imp", m["impact_s"], "poi", m["poignet_deg"], "+", m["flexion_en_plus_deg"], "lame", m["lame_ecart_deg"], "/", m["lame_ecart_impact_deg"], "sec", m["lame_secousse_deg"], "bas", m["bassin_rotation_deg"]["nette"],
              m.get("boucle", ""), {k: (v["images"], v.get("pire")) for k, v in m["defauts"].items()})


def check(pack):
    """Écart entre les os relus dans Unreal après « appliquer » et les os corrigés ici."""
    folder = os.path.join(pack.folder, "relu")
    for f in sorted(os.listdir(folder)):
        _, _, dst = pack.clip(f[:-5])
        back = load(os.path.join(folder, f))["os"]
        gap = {b: float(np.linalg.norm(np.array(k)[:, :3] - dst[b][:, :3], axis=1).max()) for b, k in back.items()}
        spin = {b: float(np.degrees(2 * np.arccos(np.clip(np.abs((np.array(k)[:, 3:] * dst[b][:, 3:]).sum(1)), 0, 1))).max()) for b, k in back.items()}
        print(f[:-5], "écart au plus {:.2f} cm, {:.2f} degrés".format(max(gap.values()), max(spin.values())))


def blades(folder, path):
    """Direction de la lame (garde vers pointe) image par image autour de l'impact, pour orienter les traînées d'épée du jeu."""
    pack, out = Pack(folder), {}
    for name in ("kit__combo_1", "kit__combo_2", "kit__combo_3", "kit__charge_release", "kit__dash_attack", "kit__rising", "kit__spin"):
        info, dst = pack.baked(name)
        guard, tip = pack.blade(dst)
        rate, hit = info["images_par_s"], info["impact_s"]
        frame = lambda v: [round(float(k), 3) for k in (v[1], -v[0], v[2])]
        rows = []
        for i in range(max(int(np.ceil((hit - 0.1) * rate - 1e-6)), 0), min(int((hit + 0.15) * rate + 1e-6), len(tip) - 1) + 1):
            pace = np.gradient(tip, 1 / rate, axis=0)[i] / 100
            rows.append({"t": round(i / rate, 4), "depuis_impact": round(i / rate - hit, 4), "lame": frame(unit((tip - guard)[i][None])[0]),
                         "garde_cm": frame(guard[i]), "pointe_cm": frame(tip[i]), "vitesse_pointe_m_s": frame(pace)})
        out[name] = {"impact_s": hit, "images": rows}
    with open(path, "w", encoding="utf-8", newline="\n") as handle:
        json.dump({"_doc": "Repère du héros, modèle à l'échelle 1 : [avant, droite, haut], origine au sol sous le héros. lame : vecteur unitaire de la garde vers la pointe. "
                           "Le geste ne commence pas avant t = 0. Vrille : le tour que le jeu ajoute au modèle (animation.json > spin) n'est pas compris.", "gestes": out}, handle, ensure_ascii=False, indent=1)


def main():
    folder, action, rest = sys.argv[1], sys.argv[2], sys.argv[3:]
    from monstres import SOLES, Monster
    pack = (Monster if os.path.basename(os.path.normpath(folder)) in SOLES else Pack)(folder)
    if action == "corriger":
        os.makedirs(os.path.join(folder, "corrige"), exist_ok=True)
        for name in pack.names(rest):
            with open(os.path.join(folder, "corrige", name + ".json"), "w", encoding="utf-8") as handle:
                json.dump(pack.fix(name, os.environ.get("BS_PRISE", "e")), handle)
    elif action == "lot":
        batch(folder, rest[0], rest[1], rest[2:])
    elif action == "cuire":
        bake(folder, rest[0], rest[1])
    elif action == "lames":
        blades(folder, rest[0])
    elif action == "verifier_cuits":
        for entry in sorted(os.listdir(os.path.join(folder, "cuit"))):
            want, got = pack.world(*[{b: np.array(k) for b, k in load(os.path.join(folder, "cuit", entry))["os_locaux"].items()}] * 2), {b: np.array(k) for b, k in load(os.path.join(folder, "relu_cuit", entry))["os"].items()}
            worst = max(np.linalg.norm(want[b][:, :3] - got[b][:, :3], axis=1).max() for b in got)
            print("{:20} écart au plus {:.3f} cm, {} images".format(entry[:-5], worst, len(next(iter(got.values())))))
    elif action in ("film", "film_cuit"):
        if rest[1].startswith("suite"):
            film(folder, rest[0], rest[1:], True, count=42, step=1 / 30)
        else:
            film(folder, rest[0], rest[1:], action == "film_cuit")
    elif action == "verifier":
        check(pack)
    elif action == "comparer":
        side_by_side(pack, rest[0], rest[1], rest[2])
    elif action == "mesurer":
        result = {name: pack.measure(name) for name in pack.names()}
        with open(rest[0], "w", encoding="utf-8", newline="\n") as handle:
            json.dump({"_doc": "Chiffres de controler_packs.py > mesurer. impact_s : vitesse maximale de la pointe ; poignet_deg : pire angle du Fantassin, du pack ; racine_m : x, y (avant), z.", "gestes": result}, handle, ensure_ascii=False, indent=1)
        for name, m in result.items():
            print(name, m["duree_s"], m["impact_s"], m["poignet_deg"], {k: v["images"] for k, v in m["defauts"].items()})
    elif action == "apercu":
        preview(pack, rest[0], rest[1:])


if __name__ == "__main__":
    main()
