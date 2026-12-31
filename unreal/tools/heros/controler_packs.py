"""Corrige et contrôle, hors d'Unreal, les gestes passés sur le Fantassin par recibler_packs.py ; dessine un aperçu rapide.

Usage (Python 3, numpy, Pillow) :
  python controler_packs.py <Saved/reciblage> corriger            corrige/*.json : main droite, avant-bras, poing fermé
        BS_PRISE=a|b|c|d : a lame exacte au poignet ; b poignet du pack, lame décalée ; c poignet du pack, épée tournée dans le
        poing ; d comme c, avec WRIST_MAX degrés au plus pris par le poignet
  python controler_packs.py <Saved/reciblage> comparer <image.jpg> <chiffres.json> <pack__geste>   les quatre prises côte à côte
  python controler_packs.py <Saved/reciblage> mesurer <sortie.json>   durée, impact, racine, défauts par geste (après correction)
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
PRESENTATION = os.path.join(HERE, "..", "..", "BestSlayer", "Data", "presentation.json")
M = "mixamorig_"
HAND, FOREARM = M + "RightHand", M + "RightForeArm"
TWIST_SHARE = 0.5              # part de la torsion du poignet rendue à l'avant-bras (le Fantassin n'a pas d'os de torsion)
WRIST_MAX = 20.0               # prise d : flexion ajoutée au poignet, degrés
HANDLE_BACK, HANDLE_RADIUS, FINGER_RADIUS = 13.5, 1.9, 0.75   # cm : milieu du poing derrière la garde ; fantassin_sans_cape.py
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
    def __init__(self, folder):
        self.folder = folder
        self.survey = load(os.path.join(folder, "releve.json"))
        weapon = load(PRESENTATION)["models"]["fantassin"]["weapon"]
        self.guard, self.tip = np.array(weapon["guard_m"]) * 100, np.array(weapon["tip_m"]) * 100
        ref = self.survey["fantassin"]["os"]
        self.ref = {k: np.array(v) for k, v in ref.items()}
        self.pivot = self.guard - unit(self.tip - self.guard) * HANDLE_BACK
        self.finger = turn(inv(self.ref[HAND][3:]), self.ref[HAND + "Middle1"][:3] - self.ref[HAND][:3])
        with open(GLB, "rb") as handle:
            data = handle.read()
        size = struct.unpack("<I", data[12:16])[0]
        self.gltf, self.bin = json.loads(data[20:20 + size]), data[28 + size:]
        nodes = self.gltf["nodes"]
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
                out[bone] = dst[bone]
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
        h = dst[HAND]
        points = np.stack([self.guard, self.tip])
        if sword is not None:
            points = turn(np.repeat(np.array(sword)[None], 2, 0), points - self.pivot) + self.pivot
        return h[:, :3] + turn(h[:, 3:], points[0]), h[:, :3] + turn(h[:, 3:], points[1])

    def sword(self, name):
        path = os.path.join(self.folder, "corrige", name + ".json")
        return load(path).get("epee") if os.path.exists(path) else None

    def fix(self, name, grip="a"):
        """Main droite. Départ : la main du pack, doigts sur doigts et paume sur paume (poignet naturel). L'écart qui reste
        entre les deux lames est pris par le poignet (a), laissé (b), pris par l'épée dans le poing (c) ou partagé (d).
        La moitié de la torsion du poignet passe dans l'avant-bras ; poing fermé sur la fusée (doigts de GARDE)."""
        data, src, dst = self.clip(name, corrected=False)
        base, top = self.source_blade(data["pack"], src)
        point = lambda b: src[b][:, :3]
        across = turn(inv(self.ref[HAND][3:]), self.ref[HAND + "Pinky1"][:3] - self.ref[HAND + "Index1"][:3])
        natural = basis(point("middle_01_r") - point("hand_r"), point("pinky_01_r") - point("index_01_r")) @ basis(self.finger[None], across[None])[0].T
        want, have = unit(top - base), natural @ unit(self.tip - self.guard)
        angle = np.arccos(np.clip((want * have).sum(1), -1, 1))
        axis = unit(np.cross(have, want))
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
        for bone, keys in load(os.path.join(self.folder, "garde.json"))["os"].items():
            if bone != HAND:
                local[bone] = np.repeat(np.array(keys[0])[None], len(hand), 0)
        return {"pack": data["pack"], "geste": data["geste"], "prise": grip, "epee": sword, "pivot_cm": self.pivot.round(3).tolist(),
                "os_locaux": {k: np.round(v, 6).tolist() for k, v in local.items()}}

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
        toe_rest, foot_rest = self.ref[M + "LeftToeBase"][2], self.ref[M + "LeftFoot"][2]
        low = np.min([np.minimum(at(s + "ToeBase")[:, 2] - toe_rest, at(s + "Foot")[:, 2] - foot_rest) for s in ("Left", "Right")], 0)
        fault("pied_sous_le_sol", low < -2.0, -low.min())
        slide = np.zeros(max(n - 1, 1))
        ground = np.zeros(max(n - 1, 1), bool)
        for s, e in (("Left", "l"), ("Right", "r")):
            if n < 2:
                break
            ref = np.array(self.survey[data["pack"]]["os"]["ball_" + e])
            toe = src["ball_" + e][:, :3]
            v = np.linalg.norm(np.diff(toe, axis=0), axis=1) / dt
            still = (v < 12) & (toe[1:, 2] < ref[2] + 3)
            mine = np.linalg.norm(np.diff(at(s + "ToeBase"), axis=0)[:, :2], axis=1) / dt
            slide = np.maximum(slide, np.where(still, mine, 0))
            ground |= still
        fault("pied_glisse_a_l_appui", slide > 25, slide.max())
        jumps = np.zeros(n, bool)
        for mine, theirs in (("RightHand", "hand_r"), ("LeftHand", "hand_l"), ("RightForeArm", "lowerarm_r"), ("LeftForeArm", "lowerarm_l"), ("Head", "head"), ("LeftFoot", "foot_l"), ("RightFoot", "foot_r")):
            if n > 2:
                a, b = (np.linalg.norm(np.diff(x, 2, axis=0), axis=1) for x in (at(mine), src[theirs][:, :3]))
                jumps[1:-1] |= (a > 5) & (a > 2.2 * b)
        for bone in (M + "RightHand", M + "RightForeArm", M + "RightArm", M + "LeftHand", M + "LeftForeArm"):
            if n > 1:
                q = dst[bone][:, 3:]
                step = np.degrees(2 * np.arccos(np.clip(np.abs((q[1:] * q[:-1]).sum(1)), 0, 1)))
                jumps[1:] |= step > 75
        fault("saut_entre_deux_images", jumps)
        root = src["root"][:, :3]
        hips = at("Hips")
        return {"duree_s": length, "images": n, "impact_s": round(float((np.argmax(speed) + 0.5) * dt), 3), "rythme": rhythm(unit(tip - guard), speed, dt), "pointe_max_m_s": round(float(speed.max()) / 100, 1),
                "lame_ecart_deg": round(float(off.max()), 2), "poignet_deg": [round(float(bend.max()), 0), round(float(packs.max()), 0)],
                "racine_m": [round(float(v) / 100, 2) for v in (root[-1] - root[0])], "bassin_m": [round(float(v) / 100, 2) for v in (hips[-1] - hips[0])],
                "defauts": faults}

    # --- aperçu ------------------------------------------------------------------------------------------------
    def accessor(self, i):
        a = self.gltf["accessors"][i]
        view = self.gltf["bufferViews"][a["bufferView"]]
        width = {"SCALAR": 1, "VEC2": 2, "VEC3": 3, "VEC4": 4, "MAT4": 16}[a["type"]]
        kind = {5126: "f4", 5123: "u2", 5121: "u1", 5125: "u4"}[a["componentType"]]
        start = view.get("byteOffset", 0) + a.get("byteOffset", 0)
        return np.frombuffer(self.bin, kind, width * a["count"], start).reshape(-1, width)

    def meshes(self):
        from PIL import Image
        skin = self.gltf["skins"][0]
        names = [self.gltf["nodes"][q]["name"] for q in skin["joints"]]
        ibm = self.accessor(skin["inverseBindMatrices"]).reshape(-1, 4, 4).transpose(0, 2, 1).astype(float)
        for mesh in self.gltf["meshes"]:
            for part in mesh["primitives"]:
                at = part["attributes"]
                p = self.accessor(at["POSITION"]).astype(float)
                pbr = self.gltf["materials"][part["material"]]["pbrMetallicRoughness"]
                source = self.gltf["images"][self.gltf["textures"][pbr["baseColorTexture"]["index"]]["source"]]
                view = self.gltf["bufferViews"][source["bufferView"]]
                image = Image.open(io.BytesIO(self.bin[view.get("byteOffset", 0):view.get("byteOffset", 0) + view["byteLength"]])).convert("RGB").resize((1024, 1024))
                yield {"sword": mesh["name"] == "Epee", "p": np.c_[p, np.ones(len(p))], "joints": self.accessor(at["JOINTS_0"]).astype(int), "weights": self.accessor(at["WEIGHTS_0"]).astype(float),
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


def draw(parts, dst, frame, eye, look, fov, size, sword=None, pivot=None):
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
        count = np.clip(np.ceil(area * 4) + 1, 1, 400).astype(int)
        ids = np.repeat(np.arange(len(tri)), count)
        rng = np.random.default_rng(1)
        a, b = rng.random(len(ids)), rng.random(len(ids))
        flip = a + b > 1
        a[flip], b[flip] = 1 - a[flip], 1 - b[flip]
        c = 1 - a - b
        bary = np.stack([c, a, b], 1)
        p2, pz = (px[ids] * bary[:, :, None]).sum(1), (z[ids] * bary).sum(1)
        uv = (part["uv"][part["faces"]][ids] * bary[:, :, None]).sum(1) % 1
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


def main():
    folder, action, rest = sys.argv[1], sys.argv[2], sys.argv[3:]
    pack = Pack(folder)
    if action == "corriger":
        os.makedirs(os.path.join(folder, "corrige"), exist_ok=True)
        for name in pack.names(rest):
            with open(os.path.join(folder, "corrige", name + ".json"), "w", encoding="utf-8") as handle:
                json.dump(pack.fix(name, os.environ.get("BS_PRISE", "a")), handle)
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
