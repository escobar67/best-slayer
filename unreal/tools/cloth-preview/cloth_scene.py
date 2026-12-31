"""Étoffes des héros vues sans Unreal : vrai modèle préparé, vrais clips, vraie simulation (FBSHeroCloth compilé ici).

Un scénario enchaîne des clips et des déplacements comme en jeu ; `play` rend, image par image, la pose de tous les os
étoffe comprise, `skin` la peau du modèle, `measure` les étirements et les traversées. render.py en fait des images.
Repère d'Unreal en mètres (X devant le héros au départ, Z en haut). Il faut numpy ; g++ pour la simulation.
"""
import json
import os
import struct
import subprocess
import sys
import tempfile
import zlib

import numpy as np

HERE = os.path.dirname(os.path.abspath(__file__))
TOOLS = os.path.dirname(HERE)
UNREAL = os.path.dirname(TOOLS)
sys.path.insert(0, TOOLS)
from glb_webp_to_png import read_glb  # noqa: E402

SPEC = os.path.join(UNREAL, "BestSlayer", "Data", "etoffes.json")
BODY = os.path.join(UNREAL, "BestSlayer", "Data", "animation.json")
TYPES = {5121: np.uint8, 5123: np.uint16, 5125: np.uint32, 5126: np.float32}
WIDTHS = {"SCALAR": 1, "VEC2": 2, "VEC3": 3, "VEC4": 4, "MAT4": 16}
# (durée s, clip, boucle, vitesse avant m/s, vitesse verticale au départ m/s, lacet °/s)
SCENES = {
    "fantassin": {
        "repos": [(3.0, "idle", True, 0, 0, 0)],
        "course": [(0.6, "idle", True, 0, 0, 0), (2.2, "run", True, 7, 0, 0)],
        "virage": [(0.3, "idle", True, 0, 0, 0), (1.0, "run", True, 7, 0, 0), (0.6, "run", True, 7, 0, 300), (0.6, "run", True, 7, 0, 0)],
        "arret": [(1.6, "run", True, 7, 0, 0), (1.4, "idle", True, 0, 0, 0)],
        "dash": [(0.6, "run", True, 7, 0, 0), (0.2, "kit__dash", False, 20, 0, 0), (0.9, "run", True, 7, 0, 0)],
        "saut": [(0.6, "idle", True, 0, 0, 0), (0.75, "kit__rising", False, 4, 7.2, 0), (0.8, "idle", True, 0, 0, 0)],
        "combo": [(0.5, "idle", True, 0, 0, 0), (0.42, "kit__combo_1", False, 1.5, 0, 0), (0.42, "kit__combo_2", False, 1.5, 0, 0),
                  (0.75, "kit__combo_3", False, 2.5, 0, 0), (0.6, "idle", True, 0, 0, 0)],
        "recul": [(0.5, "idle", True, 0, 0, 0), (1.6, "run", True, -4.5, 0, 0)],
        "choc": [(0.5, "idle", True, 0, 0, 0), (0.45, "kit__hit_front", False, -3, 0, 0), (0.7, "kit__hit_heavy", False, -7, 0, 0), (0.8, "idle", True, 0, 0, 0)],
        "ultime": [(0.4, "idle", True, 0, 0, 0), (1.6, "quaternius__ultimate", False, 0, 0, 0)],
        # Les poses que le jeu montre vraiment à l'arrêt, et les coups qui font tournoyer le buste
        "garde": [(4.0, "posture__idle", True, 0, 0, 0)],
        "epaule": [(1.0, "posture__idle", True, 0, 0, 0), (4.0, "posture__idle_epaule", True, 0, 0, 0)],
        "vrille": [(0.6, "run", True, 7, 0, 0), (0.8, "kit__spin", False, 2, 0, 0), (0.8, "posture__idle", True, 0, 0, 0)],
        "charge": [(0.4, "posture__idle", True, 0, 0, 0), (1.0, "kit__charge_hold", True, 0, 0, 0), (0.7, "kit__charge_release", False, 3, 0, 0), (0.5, "posture__idle", True, 0, 0, 0)],
    },
    "severe": {
        "repos": [(3.0, "banque__Spell_Simple_Idle_Loop", True, 0, 0, 0)],
        "course": [(0.6, "banque__Spell_Simple_Idle_Loop", True, 0, 0, 0), (2.2, "Float", True, 6.5, 0, 0)],
        "virage": [(1.0, "Float", True, 6.5, 0, 0), (0.6, "Float", True, 6.5, 0, 300), (0.6, "Float", True, 6.5, 0, 0)],
        "arret": [(1.6, "Float", True, 6.5, 0, 0), (1.4, "banque__Spell_Simple_Idle_Loop", True, 0, 0, 0)],
        "dash": [(0.6, "Float", True, 6.5, 0, 0), (0.2, "kit__dash", False, 20, 0, 0), (0.9, "Float", True, 6.5, 0, 0)],
        "saut": [(0.6, "banque__Spell_Simple_Idle_Loop", True, 0, 0, 0), (1.1, "Hover", True, 3, 5.4, 0), (0.8, "banque__Spell_Simple_Idle_Loop", True, 0, 0, 0)],
        "combo": [(0.4, "banque__Spell_Simple_Idle_Loop", True, 0, 0, 0), (0.45, "kit__combo_1", False, 1, 0, 0), (0.45, "kit__combo_2", False, 1, 0, 0),
                  (0.8, "kit__combo_3", False, 1, 0, 0), (0.6, "banque__Spell_Simple_Idle_Loop", True, 0, 0, 0)],
        "recul": [(0.5, "banque__Spell_Simple_Idle_Loop", True, 0, 0, 0), (1.6, "Float", True, -4.5, 0, 0)],
        "choc": [(0.5, "banque__Spell_Simple_Idle_Loop", True, 0, 0, 0), (0.45, "kit__hit_front", False, -3, 0, 0), (0.7, "kit__hit_heavy", False, -7, 0, 0), (0.8, "banque__Spell_Simple_Idle_Loop", True, 0, 0, 0)],
        "ultime": [(0.3, "banque__Spell_Simple_Idle_Loop", True, 0, 0, 0), (1.6, "kit__ultimate", False, 0, 0, 0)],
    },
    "demain_9": {
        "repos": [(3.0, "Idle_Loop", True, 0, 0, 0)],
        "course": [(0.6, "Idle_Loop", True, 0, 0, 0), (2.2, "Sprint_Loop", True, 8, 0, 0)],
        "virage": [(1.0, "Sprint_Loop", True, 8, 0, 0), (0.6, "Sprint_Loop", True, 8, 0, 300), (0.6, "Sprint_Loop", True, 8, 0, 0)],
        "arret": [(1.6, "Sprint_Loop", True, 8, 0, 0), (1.4, "Idle_Loop", True, 0, 0, 0)],
        "dash": [(0.6, "Sprint_Loop", True, 8, 0, 0), (0.2, "kit__dash", False, 22, 0, 0), (0.9, "Idle_Loop", True, 0, 0, 0)],
        "saut": [(0.6, "Idle_Loop", True, 0, 0, 0), (0.75, "Jump_Loop", True, 4, 7.2, 0), (0.8, "Idle_Loop", True, 0, 0, 0)],
        "combo": [(0.4, "Idle_Loop", True, 0, 0, 0), (0.36, "kit__combo_1", False, 2, 0, 0), (0.36, "kit__combo_2", False, 2, 0, 0),
                  (0.7, "kit__combo_3", False, 3, 0, 0), (0.6, "Idle_Loop", True, 0, 0, 0)],
        "recul": [(0.5, "Idle_Loop", True, 0, 0, 0), (1.6, "Sprint_Loop", True, -5, 0, 0)],
        "choc": [(0.5, "Idle_Loop", True, 0, 0, 0), (0.45, "kit__hit_front", False, -3, 0, 0), (0.7, "kit__hit_heavy", False, -7, 0, 0), (0.8, "Idle_Loop", True, 0, 0, 0)],
        "ultime": [(0.3, "Idle_Loop", True, 0, 0, 0), (0.6, "kit__ult_step", False, 6, 0, 0), (0.6, "Idle_Loop", True, 0, 0, 0)],
    },
}
STATURE = {"fantassin": 1.088, "severe": 1.0, "demain_9": 0.893}
GRAVITY = 16.0
FADE_S = 0.12


def rotation(q):
    x, y, z, w = (q[..., i] for i in range(4))
    return np.stack([np.stack([1 - 2 * (y * y + z * z), 2 * (x * y - z * w), 2 * (x * z + y * w)], -1),
                     np.stack([2 * (x * y + z * w), 1 - 2 * (x * x + z * z), 2 * (y * z - x * w)], -1),
                     np.stack([2 * (x * z - y * w), 2 * (y * z + x * w), 1 - 2 * (x * x + y * y)], -1)], -2)


def matrices(q, t, s):
    m = np.zeros((len(q), 4, 4))
    m[:, :3, :3] = rotation(q) * s[:, None, :]
    m[:, :3, 3] = t
    m[:, 3, 3] = 1
    return m


def to_quat(m):
    """Matrice de rotation 3×3 → quaternion x, y, z, w."""
    k = np.array([[m[0, 0] - m[1, 1] - m[2, 2], m[1, 0] + m[0, 1], m[2, 0] + m[0, 2], m[2, 1] - m[1, 2]],
                  [m[1, 0] + m[0, 1], m[1, 1] - m[0, 0] - m[2, 2], m[2, 1] + m[1, 2], m[0, 2] - m[2, 0]],
                  [m[2, 0] + m[0, 2], m[2, 1] + m[1, 2], m[2, 2] - m[0, 0] - m[1, 1], m[1, 0] - m[0, 1]],
                  [m[2, 1] - m[1, 2], m[0, 2] - m[2, 0], m[1, 0] - m[0, 1], np.trace(m)]]) / 3.0
    return np.linalg.eigh(k)[1][:, -1]


class Model:
    """GLB préparé : squelette, clips et maillages skinnés."""

    def __init__(self, path):
        self.gltf, self.bin = read_glb(path)
        g = self.gltf
        self.nodes = g["nodes"]
        up = {c: i for i, n in enumerate(self.nodes) for c in n.get("children", [])}
        order = g["skins"][0]["joints"]
        # Parents d'abord : les os d'étoffe suivent toujours leur parent, ceux du corps aussi
        self.joints = order
        self.names = [self.nodes[j]["name"] for j in order]
        self.parents = [order.index(up[j]) if up.get(j) in order else -1 for j in order]
        self.binds = self.read(g["skins"][0]["inverseBindMatrices"]).reshape(-1, 4, 4).transpose(0, 2, 1).astype(float)
        self.rest = tuple(np.array([self.nodes[j].get(k, d) for j in order], float) for k, d in
                          (("rotation", [0, 0, 0, 1]), ("translation", [0, 0, 0]), ("scale", [1, 1, 1])))
        self.top = np.eye(4)
        i = up.get(order[0])
        while i is not None:
            n = self.nodes[i]
            self.top = matrices(np.array([n.get("rotation", [0, 0, 0, 1])], float), np.array([n.get("translation", [0, 0, 0])], float),
                                np.array([n.get("scale", [1, 1, 1])], float))[0] @ self.top
            i = up.get(i)
        self.parts = []
        for n in self.nodes:
            if "mesh" in n:
                for p in g["meshes"][n["mesh"]]["primitives"]:
                    a = p["attributes"]
                    w = self.read(a["WEIGHTS_0"]).astype(float)
                    self.parts.append({"points": self.read(a["POSITION"]).astype(float), "normals": self.read(a["NORMAL"]).astype(float),
                                       "uv": self.read(a["TEXCOORD_0"]).astype(float), "joints": self.read(a["JOINTS_0"]).astype(int),
                                       "weights": w / w.sum(1, keepdims=True), "material": g["materials"][p["material"]],
                                       "triangles": self.read(p["indices"]).reshape(-1, 3).astype(int), "node": n.get("name", "")})
        self.tracks = {}

    def read(self, index):
        a = self.gltf["accessors"][index]
        v = self.gltf["bufferViews"][a["bufferView"]]
        n, t = WIDTHS[a["type"]], np.dtype(TYPES[a["componentType"]])
        start, size = v.get("byteOffset", 0) + a.get("byteOffset", 0), t.itemsize * n
        step = v.get("byteStride", size)
        raw = np.frombuffer(self.bin, np.uint8, step * (a["count"] - 1) + size, start)
        rows = np.lib.stride_tricks.as_strided(raw, (a["count"], size), (step, 1)).copy().view(t)
        return rows.reshape(a["count"], n) if n > 1 else rows.reshape(-1)

    def image(self, info):
        if info is None:
            return None
        view = self.gltf["bufferViews"][self.gltf["images"][self.gltf["textures"][info["index"]]["source"]]["bufferView"]]
        return bytes(self.bin[view.get("byteOffset", 0):view.get("byteOffset", 0) + view["byteLength"]])

    def clip(self, name, t, loop):
        """(rotations, positions, échelles) locales au temps t."""
        if name not in self.tracks:
            a = next(x for x in self.gltf["animations"] if x["name"] == name)
            rows = []
            for c in a["channels"]:
                if c["target"].get("node") in self.joints:
                    s = a["samplers"][c["sampler"]]
                    out = self.read(s["output"]).astype(float)
                    times = self.read(s["input"]).astype(float)
                    if s.get("interpolation") == "CUBICSPLINE":
                        out = out.reshape(len(times), 3, -1)[:, 1]
                    rows.append((self.joints.index(c["target"]["node"]), ("rotation", "translation", "scale").index(c["target"]["path"]), times, out))
            self.tracks[name] = (rows, max(r[2][-1] for r in rows))
        rows, length = self.tracks[name]
        t = t % length if loop else min(t, length)
        pose = [p.copy() for p in self.rest]
        for joint, kind, times, out in rows:
            k = int(np.clip(np.searchsorted(times, t, side="right") - 1, 0, len(times) - 1))
            n = min(k + 1, len(times) - 1)
            f = 0.0 if n == k else np.clip((t - times[k]) / (times[n] - times[k]), 0, 1)
            b = out[n] if kind or out[k] @ out[n] >= 0 else -out[n]
            v = out[k] * (1 - f) + b * f
            pose[kind][joint] = v / np.linalg.norm(v) if kind == 0 else v
        return pose

    def globals(self, pose):
        local = matrices(*pose)
        out = np.zeros_like(local)
        for i, p in enumerate(self.parents):
            out[i] = (out[p] if p >= 0 else self.top) @ local[i]
        return out

    def skin(self, pose, part):
        """(points, normales) du maillage, repère glTF."""
        a = self.globals(pose) @ self.binds
        m = np.einsum("vk,vkij->vij", part["weights"], a[part["joints"]])
        p = np.einsum("vij,vj->vi", m[:, :3, :3], part["points"]) + m[:, :3, 3]
        n = np.einsum("vij,vj->vi", m[:, :3, :3], part["normals"])
        return p, n / (np.linalg.norm(n, axis=1, keepdims=True) + 1e-12)


def mix(a, b, f):
    """Fondu de deux poses."""
    q = b[0] * np.where((a[0] * b[0]).sum(1, keepdims=True) < 0, -1, 1)
    q = a[0] * (1 - f) + q * f
    return [q / np.linalg.norm(q, axis=1, keepdims=True), a[1] * (1 - f) + b[1] * f, a[2] * (1 - f) + b[2] * f]


def track(model, hero, scene, rate):
    """Images d'un scénario : (dt, coup qui claque, position, lacet, pose fondue, (rang du clip, nom, pose du clip seul))."""
    whips = json.load(open(SPEC, encoding="utf-8"))["heroes"][hero].get("whip_clips", [])
    out, place, yaw, lift, before = [], np.zeros(3), 0.0, 0.0, None
    for rank, (length, clip, loop, speed, jump, turn) in enumerate(SCENES[hero][scene]):
        lift = jump or 0.0
        last = None
        for f in range(int(round(length * rate))):
            t = f / rate
            pose = model.clip(clip, t, loop)
            last = plain = pose
            if before is not None and t < FADE_S:
                pose = mix(before, pose, t / FADE_S)
            yaw += np.radians(turn) / rate
            place = place + np.array([np.cos(yaw), np.sin(yaw), 0.0]) * speed / rate
            if jump or place[2] > 0:
                lift -= GRAVITY / rate
                place[2] = max(place[2] + lift / rate, 0.0)
            out.append((1.0 / rate, clip in whips, place.copy(), yaw, pose, (rank + 1, clip, plain)))
        before = last
    return out


def build():
    """Compile la simulation du jeu (mise en cache par date)."""
    source = os.path.join(UNREAL, "BestSlayer", "Source", "BestSlayer")
    files = [os.path.join(HERE, "sim.cpp")] + [os.path.join(source, "Private", *p) for p in (
        ("Hero", "Control", "BSHeroCloth.cpp"), ("Hero", "Control", "BSHeroCape.cpp"), ("Hero", "Control", "BSHeroPoseMath.cpp"), ("Hero", "Common", "BSFlatJson.cpp"),
        ("Animation", "BSBodyPose.cpp"), ("Animation", "BSBodyGait.cpp"), ("Animation", "BSBodyMood.cpp"), ("Animation", "BSGestureTrack.cpp"))]
    out = os.path.join(tempfile.gettempdir(), "bs-cloth-sim-{:08x}".format(zlib.crc32(HERE.encode())))   # un par copie du dépôt
    headers = [os.path.join(source, "Public", *p) for p in (("Hero", "Control", "BSHeroCloth.h"), ("Animation", "BSBodyPose.h"), ("Animation", "BSBodyGait.h"))]
    if not os.path.exists(out) or os.path.getmtime(out) < max(os.path.getmtime(f) for f in files + headers):
        subprocess.run(["g++", "-std=c++20", "-O2", "-DBS_CLOUD_TESTS", "-I" + os.path.join(TOOLS, "cloud-tests", "shim"),
                        "-I" + os.path.join(source, "Public"), *files, "-o", out], check=True)
    return out


def flatten(prefix, value, rows):
    if isinstance(value, dict):
        for k, v in value.items():
            if not k.startswith("_"):
                flatten(prefix + "." + k if prefix else k, v, rows)
    elif isinstance(value, list):
        for i, v in enumerate(value):
            flatten(prefix + "." + str(i), v, rows)
    elif isinstance(value, str):
        rows += [prefix, "t", value]
    else:
        rows += [prefix, "n", str(float(value))]


def simulate(model, hero, frames, arena="default", spec=None, alive=True, body=True):
    """Poses étoffe comprise (alive faux : étoffe figée, comme avant), pénétration la plus profonde (mm) et coût moyen (µs par image).
    body : le corps vivant du jeu (FBSBodyPose) passe avant l'étoffe, comme en jeu ; sinon clips seuls et fondu simple."""
    scale = STATURE[hero]
    rows, moves = [], []
    flatten("", {"body_motion": json.load(open(BODY, encoding="utf-8"))["body_motion"]}, moves)
    flatten("", spec or json.load(open(SPEC, encoding="utf-8")), rows)
    swap = [0, 2, 1]

    def bones(pose):
        q, t, s = pose
        q, t, s = q.copy(), t.copy(), s.copy()
        root = self_root(model, q[0], t[0], s[0])
        q[0], t[0], s[0] = root
        a = np.empty((len(q), 8))
        a[:, 0:3] = -q[:, swap]
        a[:, 3] = q[:, 3]
        a[:, 4:7] = t[:, swap]
        a[0, 4:7] *= 100.0
        a[:, 7] = s[:, 0]
        a[0, 7] *= 100.0
        return a.tobytes()

    with tempfile.TemporaryDirectory() as folder:
        paths = [os.path.join(folder, n) for n in ("flat.txt", "bones.txt", "in.bin", "out.bin", "body.txt", "clips.txt", "gait.bin")]
        open(paths[0], "w", encoding="utf-8").write("\n".join(rows) + "\n")
        open(paths[1], "w").write("\n".join("{} {}".format(n, p) for n, p in zip(model.names, model.parents)))
        open(paths[4], "w", encoding="utf-8").write("\n".join(moves) + "\n")
        open(paths[5], "w", encoding="utf-8").write("\n".join("{} {}".format(*f[5][:2]) for f in frames) + "\n")
        gait = json.load(open(BODY, encoding="utf-8"))["body_motion"]["profiles"].get(hero, {}).get("gait_clip", "")
        with open(paths[6], "wb") as f:   # cycle d'allure à 30 images/s, bouts compris
            if gait:
                model.clip(gait, 0.0, True)
                length = model.tracks[gait][1]
                count = int(round(length * 30)) + 1
                f.write(struct.pack("<2d", count, length))
                for k in range(count):
                    f.write(bones(model.clip(gait, length * k / (count - 1), False)))
        with open(paths[2], "wb") as f:
            f.write(bones(model.rest))
            f.write(struct.pack("<2d", len(frames), 100.0 / scale))
            for dt, whip, place, yaw, pose, clip in frames:
                turn = yaw - np.pi / 2
                f.write(struct.pack("<11d", dt, float(whip), float(place[2] <= 0.0), 0, 0, np.sin(turn / 2), np.cos(turn / 2), *place, 0.01 * scale))
                f.write(bones(clip[2] if body else pose))
        done = subprocess.run([build(), *paths[:4], hero, arena, "vivante" if alive else "figee", "0" if json.load(open(SPEC, encoding="utf-8"))["heroes"][hero].get("free_arm", True) else "1", *(paths[4:] if body else [])], check=True, capture_output=True, text=True).stdout.split()
        turns = np.fromfile(paths[3]).reshape(len(frames), -1, 7)
    out = []
    back = np.linalg.inv(model.top)
    for frame, q in zip(frames, turns):
        r, t, s = np.concatenate([-q[:, swap], q[:, 3:4]], 1), q[:, 4:][:, swap].copy(), (frame[5][2] if body else frame[4])[2].copy()
        # Le bassin a été donné à la simulation avec le nœud du modèle : il lui est repris
        m = back @ matrices(r[:1], t[:1] / 100.0, np.ones((1, 3)))[0]
        r[0], t[0] = to_quat(m[:3, :3] / np.linalg.norm(m[:3, 0])), m[:3, 3]
        out.append([r, t, s])
    return out, float(done[0]), float(done[1])


def self_root(model, q, t, s):
    m = model.top @ matrices(q[None], t[None], s[None])[0]
    size = np.linalg.norm(m[:3, 0])
    return to_quat(m[:3, :3] / size), m[:3, 3], np.full(3, size)


def cloth_bones(hero):
    from glb_cloth import expected_bones
    return set(expected_bones(json.load(open(SPEC, encoding="utf-8")), hero))


def to_scene(points, place, yaw, scale):
    """glTF → scène d'images (main droite, Z haut, héros vers +X au départ, Y inversé par rapport à Unreal)."""
    p = np.stack([points[:, 2], points[:, 0], points[:, 1]], 1) * scale   # devant, gauche, haut
    c, s = np.cos(-yaw), np.sin(-yaw)
    return np.stack([p[:, 0] * c - p[:, 1] * s, p[:, 0] * s + p[:, 1] * c, p[:, 2]], 1) + np.asarray(place) * [1, -1, 1]


def turn_only(normals, yaw):
    return to_scene(normals, (0, 0, 0), yaw, 1.0)


def measure(model, hero, poses):
    """Étirement des arêtes de tissu (99,9e centile et pire) et part des points de tissu
    entrés de plus d'un centimètre dans une jambe (pire image, %)."""
    part = max(model.parts, key=lambda p: len(p["points"]))
    cloth = np.array([n in cloth_bones(hero) for n in model.names])
    share = (part["weights"] * cloth[part["joints"]]).sum(1)
    tri = part["triangles"]
    edges = np.unique(np.sort(np.concatenate([tri[:, [0, 1]], tri[:, [1, 2]], tri[:, [2, 0]]]), 1), axis=0)
    edges = edges[share[edges].max(1) > 0.02]
    base = model.skin(model.rest, part)[0]
    rest = np.linalg.norm(base[edges[:, 0]] - base[edges[:, 1]], axis=1)
    keep = rest > 0.004
    edges, rest = edges[keep], rest[keep]
    legs = [(model.names.index("mixamorig_" + a), model.names.index("mixamorig_" + b)) for a, b in (
        ("LeftUpLeg", "LeftLeg"), ("RightUpLeg", "RightLeg"), ("LeftLeg", "LeftFoot"), ("RightLeg", "RightFoot"))]
    free = share > 0.9

    def inside(p, at):
        hit = np.zeros(len(p), bool)
        for a, b in legs:
            ab = at[b] - at[a]
            t = np.clip((p - at[a]) @ ab / (ab @ ab), 0, 1)
            d = np.linalg.norm(p - at[a] - t[:, None] * ab, axis=1)
            hit |= d < 0.05
        return hit
    at_rest = inside(base[free], model.globals(model.rest)[:, :3, 3])  # tissu coupé au ras de la cuisse
    stretch, worst, deep = [], 0.0, 0.0
    for pose in poses:
        p = model.skin(pose, part)[0]
        ratio = np.linalg.norm(p[edges[:, 0]] - p[edges[:, 1]], axis=1) / rest
        stretch.append(np.quantile(ratio, 0.999))
        worst = max(worst, float(ratio.max()))
        deep = max(deep, 100.0 * float((inside(p[free], model.globals(pose)[:, :3, 3]) & ~at_rest).mean()))
    return max(stretch), worst, deep
