#!/usr/bin/env python3
"""Course lourde de Brèche (V15) : Data/gaits/course_lourde.json.

    python3 unreal/tools/body-motion/make_heavy_run.py <fantassin.txt> <breche.txt> <sortie.json>

Entrées : poses de glb_poses.py. Source : « ual__Jog_Fwd_Loop » (Universal Animation Library de Quaternius, CC0, déjà dans le
modèle du Fantassin). Chaque os reprend l'écart au repos de la source, dans le repère du modèle ; puis la retouche : buste
en avant, épaules qui roulent au-dessus du pied d'appui, avant-bras tenus devant sous le poids des remparts, tête rentrée.
Les pieds ne comptent que pour leur forme : la cadence et la foulée viennent de la vitesse réelle (BSBodyGait). NumPy requis.
"""
import json
import sys

import numpy as np

COUNT = 24
INWARD = 9.0   # degrés
CLIP = "ual__Jog_Fwd_Loop"
RIGHT, UP, FWD = np.array([-1.0, 0, 0]), np.array([0, 0, 1.0]), np.array([0, 1.0, 0])


def load(path):
    lines = iter(open(path, encoding="utf-8"))
    n = int(next(lines).split()[1])
    names, parents, rest = [], [], []
    for _ in range(n):
        a = next(lines).split()
        names.append(a[0]); parents.append(int(a[1])); rest.append([float(x) for x in a[2:9]])
    clips = {}
    for line in lines:
        _, name, length, frames = line.split()
        clips[name] = (float(length), np.array([[float(x) for x in next(lines).split()] for _ in range(int(frames))]).reshape(int(frames), n, 7))
    return names, parents, np.array(rest), clips


def mul(a, b):
    ax, ay, az, aw = a; bx, by, bz, bw = b
    return np.array([aw*bx+ax*bw+ay*bz-az*by, aw*by-ax*bz+ay*bw+az*bx, aw*bz+ax*by-ay*bx+az*bw, aw*bw-ax*bx-ay*by-az*bz])


def inv(q):
    return np.array([-q[0], -q[1], -q[2], q[3]])


def rot(axis, deg):
    h = np.radians(deg) / 2
    return np.append(np.asarray(axis, float) * np.sin(h), np.cos(h))


def world(parents, local):
    out = []
    for i, p in enumerate(parents):
        out.append(local[i] if p < 0 else mul(out[p], local[i]))
    return out


def places(parents, rows):
    turns, out = world(parents, rows[:, 3:]), []
    for i, p in enumerate(parents):
        q = turns[p] if p >= 0 else None
        v = rows[i, :3]
        out.append(v if p < 0 else out[p] + v + 2 * np.cross(q[:3], np.cross(q[:3], v) + q[3] * v))
    return out


def arc(a, b):
    a, b = a / np.linalg.norm(a), b / np.linalg.norm(b)
    q = np.append(np.cross(a, b), 1 + a @ b)
    return q / np.linalg.norm(q)


def calm_arms(frames, dn, dp, dr, key, part, pull):
    """Les remparts pèsent : chaque bras garde sa pose moyenne du cycle pour la part `part`, et les coudes
    tombent (`pull`) au lieu de remonter à l'épaule en fin de balancier."""
    for side in ("Left", "Right"):
        arm, chest = key[side + "Arm"], key["Spine2"]
        held = [mul(inv(g[chest]), g[arm]) for g in frames]
        held = [q if q @ held[0] >= 0 else -q for q in held]
        mean = sum(held[:-1]); mean = mean / np.linalg.norm(mean)
        fore = dr[key[side + "ForeArm"], :3] / np.linalg.norm(dr[key[side + "ForeArm"], :3])
        for g, q in zip(frames, held):
            calm = q * (1 - part) + mean * part
            calm = mul(g[chest], calm / np.linalg.norm(calm))
            way = fore + 2 * np.cross(calm[:3], np.cross(calm[:3], fore) + calm[3] * fore)
            turn = mul(mul(arc(way, way * [0.3, 1, 1] - UP * pull), calm), inv(g[arm]))
            for j in g:
                b = j
                while b >= 0 and b != arm:
                    b = dp[b]
                if b == arm:
                    g[j] = mul(turn, g[j])


def main(src_path, dst_path, out_path):
    sn, sp, sr, sc = load(src_path)
    dn, dp, dr, _ = load(dst_path)
    length, clip = sc[CLIP]
    s_rest, d_rest = world(sp, sr[:, 3:]), world(dp, dr[:, 3:])
    pairs = {i: sn.index(name) for i, name in enumerate(dn) if name in sn and not any(f in name for f in ("Index", "Middle", "Pinky", "Ring", "Thumb", "_End"))}
    # Les deux repos diffèrent (bras plus ou moins écartés) : chaque os est d'abord amené dans la direction de la source
    align = {}
    s_at, d_at = places(sp, sr), places(dp, dr)
    for i, s in pairs.items():
        kids = [j for j in pairs if dp[j] == i]
        straight = len(kids) == 1
        align[i] = arc(d_at[kids[0]] - d_at[i], s_at[pairs[kids[0]]] - s_at[s]) if straight and "Spine" not in dn[i] else None
    for i in pairs:
        if align[i] is None:
            up = dp[i]
            align[i] = align[up] if "Hand" in dn[i] and align.get(up) is not None else np.array([0, 0, 0, 1.0])
    hips_s, hips_d = sn.index("mixamorig_Hips"), dn.index("mixamorig_Hips")
    ratio = dr[hips_d, 2] / sr[hips_s, 2]
    mean = clip[:-1, hips_s, :3].mean(axis=0)
    key = {name.replace("mixamorig_", ""): i for i, name in enumerate(dn)}
    goals, poses = [], []
    for f in range(COUNT + 1):
        at = (f % COUNT) / COUNT * (len(clip) - 1)
        a, t = int(at), at - int(at)
        pose = clip[a] * (1 - t) + clip[min(a + 1, len(clip) - 1)] * t
        sign = np.sign((clip[a][:, 3:] * clip[min(a + 1, len(clip) - 1)][:, 3:]).sum(axis=1))
        pose[:, 3:] = clip[a][:, 3:] * (1 - t) + clip[min(a + 1, len(clip) - 1)][:, 3:] * t * sign[:, None]
        pose[:, 3:] /= np.linalg.norm(pose[:, 3:], axis=1)[:, None]
        g = world(sp, pose[:, 3:])
        goal = {i: mul(mul(mul(g[s], inv(s_rest[s])), align[i]), d_rest[i]) for i, s in pairs.items()}
        # Appui : +1 quand le pied droit porte, −1 quand c'est le gauche (hauteur des pieds de la source)
        phase = 2 * np.pi * (f % COUNT) / COUNT
        load_side = foot_side(sn, sp, sr, pose)
        def add(name, q, hold=()):
            i = key[name]
            for j in goal:
                b = j
                while b >= 0 and b != i:
                    b = dp[b]
                if b == i and dn[j].replace("mixamorig_", "") not in hold:
                    goal[j] = mul(q, goal[j])
        add("Spine", rot(np.cross(UP, FWD), 7))
        add("Spine1", rot(np.cross(UP, FWD), 5))
        add("Spine2", rot(np.cross(UP, RIGHT), 5.0 * load_side))          # l'épaule tombe du côté qui porte
        add("Neck", rot(np.cross(UP, FWD), -9))                          # le regard reste à l'horizontale
        for side, s in (("Left", -1.0), ("Right", 1.0)):
            add(side + "ForeArm", rot(np.cross(UP, FWD), -10 - 4 * np.sin(phase + (0 if s > 0 else np.pi))))
        goals.append(goal)
        poses.append(pose)
    calm_arms(goals, dn, dp, dr, key, 0.45, 0.75)
    for goal in goals:                                                   # avant-bras entre les remparts, qui flottent à 48 cm de l'axe
        for side, s in (("Left", -1.0), ("Right", 1.0)):
            turn = rot(UP, -INWARD * s)
            for j in goal:
                b = j
                while b >= 0 and b != key[side + "ForeArm"]:
                    b = dp[b]
                if b >= 0:
                    goal[j] = mul(turn, goal[j])
    frames = []
    for goal, pose in zip(goals, poses):
        row = []
        done = list(world(dp, dr[:, 3:]))
        for i in range(len(dn)):
            parent = done[dp[i]] if dp[i] >= 0 else np.array([0, 0, 0, 1.0])
            if i in goal:
                done[i] = goal[i]
            else:
                done[i] = mul(parent, dr[i, 3:])
            if i in goal:
                q = mul(inv(parent), done[i]); q = q / np.linalg.norm(q)
                pos = dr[i, :3].copy()
                if i == hips_d:
                    pos = dr[i, :3] + (pose[hips_s, :3] - mean) * ratio * [0.7, 0.4, 1.0]
                    pos[2] = pose[hips_s, 2] * ratio - 3.0               # genoux chargés
                row += [round(float(x), 4) for x in pos] + [round(float(x), 5) for x in q]
        frames.append(row)
    data = {"_doc": "Course lourde de Brèche, fabriquée par unreal/tools/body-motion/make_heavy_run.py depuis « Jog_Fwd_Loop » (Universal Animation Library, Quaternius, CC0). Une ligne par image : x y z qx qy qz qw de chaque os, repère du maillage importé (cm).",
            "length_s": round(length, 4), "bones": [dn[i] for i in sorted(pairs)], "frames": frames}
    with open(out_path, "w", encoding="utf-8") as out:
        out.write("{\n" + ",\n".join('\t"%s": %s' % (k, json.dumps(v, ensure_ascii=False)) for k, v in data.items() if k != "frames"))
        out.write(',\n\t"frames": [\n' + ",\n".join("\t\t" + json.dumps(r) for r in frames) + "\n\t]\n}\n")


def foot_side(names, parents, rest, pose):
    def height(bone):
        i = names.index(bone)
        chain = []
        while i >= 0:
            chain.append(i); i = parents[i]
        p, q = np.zeros(3), np.array([0, 0, 0, 1.0])
        for i in reversed(chain):
            v = pose[i, :3]
            p = p + v + 2 * np.cross(q[:3], np.cross(q[:3], v) + q[3] * v)
            q = mul(q, pose[i, 3:])
        return p[2]
    left, right = height("mixamorig_LeftToeBase"), height("mixamorig_RightToeBase")
    return float(np.clip((left - right) / 25.0, -1, 1))


if __name__ == "__main__":
    main(*sys.argv[1:4])
