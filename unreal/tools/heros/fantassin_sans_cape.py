"""Fantassin d'Unreal : modèle Tripo SANS cape (31/12/2026) prêt pour l'import, avec les gestes, l'épée et les lames du jeu.

La cape n'est plus soudée au corps : elle se modélisera par-dessus. Ce script part de deux fichiers :
- le modèle brut de Juan David (1 m de haut, bras en croix, squelette Mixamo de 65 os, aucun geste) ;
- l'ancien Fantassin exporté puis redressé (export_fantassin_glb.gd, glb_rest_pose.py) : on ne lui prend QUE les gestes, l'épée et
  les lames. Rien de son corps ni de ses textures ne reste.
et écrit unreal/tools/props/chr_fantassin_tripo_jeu.glb + .clips.json, pris tels quels par prepare-models.ps1 (Godot ne sert plus).

Ce qui est refait :
- taille : HEIGHT_M, pieds à zéro ;
- os : ceux de Tripo sont vrillés au bras droit (jusqu'à 100°). Chaque os garde sa place mais reçoit l'orientation de l'os du jeu,
  redressée vers sa nouvelle direction : les gestes se lisent tels quels et tout ce qui s'accroche à la main (épée, traînée,
  aura, lampe) garde ses réglages ;
- gestes : orientations du jeu, puis jambes reposées sur les mêmes appuis (cuisses plus courtes de 8 cm) et main gauche tenue
  à la même distance de la droite quand elle tient l'épée ;
- prise : la fusée repose dans la paume et chaque phalange se ferme dessus ; lames du dos plaquées sur le dos nu ;
- textures : fond noir entre les morceaux d'UV rempli (sinon coutures sombres de loin), carte de lueur tirée des fissures turquoise.

Sources, dans les fichiers du projet (trop lourdes pour Git), dossier fantassin-sans-cape/ : Fantasin-brut.glb (sha256 f624396efe32843f…),
ancien-fantassin-redresse.glb, ancien-fantassin.clips.json. Voir le résultat : apercu.py.

Usage : python3 fantassin_sans_cape.py <brut.glb> <ancien_redresse.glb> <ancien.clips.json>     (numpy, Pillow)
"""
import io
import json
import os
import shutil
import struct
import sys

import numpy as np
from PIL import Image, ImageFilter

HERE = os.path.dirname(os.path.abspath(__file__))
TOOLS = os.path.dirname(HERE)
sys.path[:0] = [TOOLS, os.path.join(TOOLS, "cloth-preview")]
from cloth_scene import Model, matrices, to_quat  # noqa: E402
from glb_webp_to_png import CHUNK_BIN, CHUNK_JSON, GLB_MAGIC, pad4  # noqa: E402

OUT = os.path.join(TOOLS, "props", "chr_fantassin_tripo_jeu.glb")
HEIGHT_M = 1.712
MATERIAL = "FANTASSIN_CORPS"
EMISSIVE = 2.2
GRIP_NEAR, GRIP_FAR = 0.24, 0.42   # m entre les deux mains : en deçà la gauche tient l'épée, au-delà elle est libre
CM = "mixamorig_"
# Prise : repère de l'os de la main droite (Y vers les doigts, Z vers la paume). Tout déplacement de l'épée se reporte dans
# presentation.json > weapon et gestes.json > lame (axes d'Unreal : X, Z, Y).
SWORD_AXIS = np.array([0.645, 0.75, 0.149]) / np.linalg.norm([0.645, 0.75, 0.149])
SWORD_SHIFT = np.array([0.026, -0.006, 0.059])   # la fusée passait DANS le dos de la main : elle repose dans la paume
HANDLE = np.array([-0.021, 0.0977, -0.0163]) + SWORD_SHIFT - 0.014 * SWORD_AXIS   # milieu du poing : un peu vers le pommeau, l'index ne touche plus la garde
HANDLE_RADIUS, FINGER_RADIUS = 0.019, 0.0075
BLADES_GAP = 0.004                               # m entre les lames du dos et le dos nu
BLADES_TILT = np.radians(-8)                     # haut des lames écarté des cheveux, bas ramené vers les reins
ARM_SHADE = 0.66                                 # bras de cristal presque blanc : il prenait l'œil avant l'épée ; veines gardées
SHEEN = np.array([0.76, 0.63, 0.54])              # reflets blancs peints sur la peau du bras gauche, ramenés au ton de la peau
DEATH_DROP = (0.042, 0.62, 0.72)                 # mort : le corps finissait 6 cm au-dessus du sol (m, début et fin en part du geste)
# Os en plus, cuits dans chaque geste : (nom, parent, os dont il part, part du chemin vers l'os suivant)
EXTRA = (("bs_epauliere", "LeftShoulder", "LeftArm", None, 0.0), ("bs_pan_g", "LeftUpLeg", "LeftUpLeg", "LeftLeg", 0.42))


# --- Petites mathématiques -------------------------------------------------------------------------------------------
def unit(v):
    return v / (np.linalg.norm(v) + 1e-12)


def arc(a, b):
    """Rotation la plus courte qui amène a sur b."""
    a, b = unit(a), unit(b)
    v, c = np.cross(a, b), float(a @ b)
    if c < -0.9999:
        side = unit(np.cross(a, [1, 0, 0] if abs(a[0]) < 0.9 else [0, 1, 0]))
        return 2 * np.outer(side, side) - np.eye(3)
    k = np.array([[0, -v[2], v[1]], [v[2], 0, -v[0]], [-v[1], v[0], 0]])
    return np.eye(3) + k + k @ k / (1 + c)


def spin(axis, angle):
    a = unit(np.asarray(axis, float))
    k = np.array([[0, -a[2], a[1]], [a[2], 0, -a[0]], [-a[1], a[0], 0]])
    return np.eye(3) + np.sin(angle) * k + (1 - np.cos(angle)) * k @ k


def part_of(m, share, most=np.pi):
    """Part d'une rotation, bornée."""
    q = to_quat(m)
    q = q if q[3] >= 0 else -q
    size = np.linalg.norm(q[:3])
    return np.eye(3) if size < 1e-6 else spin(q[:3], min(2 * np.arctan2(size, q[3]) * share, most))


def rigid(m):
    """Matrice 4×4 sans échelle."""
    out = m.copy()
    out[:3, :3] /= np.linalg.norm(m[:3, :3], axis=0)
    return out


def bend(root, target, upper, lower, pole):
    """Genou ou coude : place du milieu et bout atteint."""
    line = target - root
    reach = np.clip(np.linalg.norm(line), abs(upper - lower) + 1e-3, (upper + lower) * 0.9995)
    way = unit(line)
    ahead = (upper ** 2 - lower ** 2 + reach ** 2) / (2 * reach)
    side = unit(pole - way * (pole @ way))
    return root + way * ahead + side * np.sqrt(max(upper ** 2 - ahead ** 2, 0.0)), root + way * reach


# --- Squelette et gestes ---------------------------------------------------------------------------------------------
class Rig:
    def __init__(self, raw, old):
        self.old = old
        names = [n.replace(":", "_") for n in raw.names]
        self.keep = [i for i, n in enumerate(old.names) if n in names]
        assert len(self.keep) == len(names), "les deux squelettes n'ont pas les mêmes os"
        self.names = [old.names[i] for i in self.keep]
        self.parents = [self.keep.index(old.parents[i]) if old.parents[i] >= 0 else -1 for i in self.keep]
        self.from_raw = [names.index(n) for n in self.names]
        self.at = {n[len(CM):]: k for k, n in enumerate(self.names)}
        body = raw.parts[0]["points"]
        self.scale = HEIGHT_M / (body[:, 1].max() - body[:, 1].min())
        self.floor = np.array([0.0, body[:, 1].min(), 0.0])
        self.was = np.array([rigid(m) for m in old.globals(old.rest)])[self.keep]
        tripo = raw.globals(raw.rest)[self.from_raw]
        self.rest = self.was.copy()
        for k in range(len(self.names)):
            self.rest[k, :3, 3] = (tripo[k, :3, 3] - self.floor) * self.scale
            self.rest[k, :3, :3] = arc(self.was[k, :3, 1], tripo[k, :3, 1]) @ self.was[k, :3, :3]
        self.count = len(self.names)
        for name, parent, start, end, part in EXTRA:
            here = self.rest[self.at[parent]].copy()
            here[:3, 3] = self.rest[self.at[start], :3, 3]
            if end:
                here[:3, 3] += (self.rest[self.at[end], :3, 3] - here[:3, 3]) * part
            self.at[name] = len(self.names)
            self.names.append(name)
            self.parents.append(self.at[parent])
            self.rest = np.concatenate([self.rest, here[None]])
        # Semelle plus épaisse ou plus fine que l'ancienne : la cheville monte d'autant, la botte reste posée au sol
        self.sole = {s: np.array([0, self.rest[self.at[s + "Foot"], 1, 3] - self.was[self.at[s + "Foot"], 1, 3], 0]) for s in ("Left", "Right")}
        self.grip = self.close_hand()

    def close_hand(self):
        """Poing fermé sur la fusée : chaque phalange se plie jusqu'au contact. Renvoie {os: rotation dans l'os de la main}."""
        hand = np.linalg.inv(self.rest[self.at["RightHand"]])
        far = HANDLE_RADIUS + FINGER_RADIUS

        def away(p):
            return np.linalg.norm(np.cross(np.atleast_2d(p) - HANDLE, SWORD_AXIS), axis=1)
        grip = {}
        for finger, limits in (("Index", (62, 100, 75)), ("Middle", (72, 100, 75)), ("Ring", (80, 100, 75)), ("Pinky", (85, 100, 75))):
            chain = [hand @ self.rest[self.at["RightHand{}{}".format(finger, i)]] for i in (1, 2, 3, 4)]
            hinge, turn, place = unit(np.array([1, 0, 0]) + 0.3 * SWORD_AXIS), np.eye(3), chain[0][:3, 3]
            for i, limit in enumerate(limits):
                bone = chain[i + 1][:3, 3] - chain[i][:3, 3]
                angle = 0
                while angle < limit:
                    end = spin(hinge, np.radians(angle + 1)) @ turn @ bone
                    if away(place + np.outer(np.linspace(0.35, 1, 8), end)).min() < far:
                        break
                    angle += 1
                turn = spin(hinge, np.radians(angle)) @ turn
                grip["RightHand{}{}".format(finger, i + 1)] = turn @ chain[i][:3, :3]
                place = place + turn @ bone
            grip["RightHand{}4".format(finger)] = turn @ chain[3][:3, :3]
        # Pouce : par-dessus la fusée, du côté opposé aux doigts
        chain = [hand @ self.rest[self.at["RightHandThumb{}".format(i)]] for i in (1, 2, 3, 4)]
        over = unit(np.array([0, 0, 1]) - SWORD_AXIS * SWORD_AXIS[2])
        goal = HANDLE + SWORD_AXIS * 0.012 + over * (far + 0.002) + np.cross(SWORD_AXIS, over) * 0.004
        turns, best = [np.eye(3)] * 3, None
        angles = np.zeros((3, 2))
        frames = [np.stack([unit(np.cross(chain[i + 1][:3, 3] - chain[i][:3, 3], v)) for v in (over, SWORD_AXIS)]) for i in range(3)]

        def thumb(a):
            turn, place, points, made = np.eye(3), chain[0][:3, 3], [], []
            for i in range(3):
                turn = turn @ spin(frames[i][0], a[i, 0]) @ spin(frames[i][1], a[i, 1])
                bone = turn @ (chain[i + 1][:3, 3] - chain[i][:3, 3])
                points.append(place + np.outer(np.linspace(0.2, 1, 6), bone))
                place = place + bone
                made.append(turn)
            bump = np.maximum(far - away(np.concatenate(points[1:])), 0)
            return np.sum((place - goal) ** 2) * 1e4 + np.sum(bump ** 2) * 3e4 + 0.6 * np.sum(a[:, 0] ** 2) + 1.2 * np.sum(a[:, 1] ** 2), made
        best, turns = thumb(angles)
        step = 0.3
        while step > 0.002:
            moved = False
            for i in range(3):
                for j in range(2):
                    for way in (step, -step):
                        trial = angles.copy()
                        trial[i, j] = np.clip(trial[i, j] + way, -1.1, 1.1)
                        cost, made = thumb(trial)
                        if cost < best - 1e-9:
                            best, turns, angles, moved = cost, made, trial, True
            step = step if moved else step / 2
        for i in range(4):
            grip["RightHandThumb{}".format(i + 1)] = turns[min(i, 2)] @ chain[i][:3, :3]
        return grip

    def local(self, world):
        """Globales → (rotations, positions) locales."""
        q, t = [], []
        for k, p in enumerate(self.parents):
            m = np.linalg.inv(world[p] if p >= 0 else self.old.top) @ world[k]
            q.append(to_quat(m[:3, :3]))
            t.append(m[:3, 3])
        return np.array(q), np.array(t)

    def follow(self, world, turn, first):
        """Replace les descendants de first d'après les orientations voulues (turn)."""
        for k in range(first, len(self.names)):
            p = self.parents[k]
            if p < 0:
                continue
            step = np.linalg.inv(self.rest[p]) @ self.rest[k]
            world[k, :3, 3] = (world[p] @ step)[:3, 3]
            world[k, :3, :3] = turn[k]

    def limb(self, world, turn, was, bones, target, front):
        """Deux os pliés pour atteindre target ; le pli reste du côté où le jeu le mettait."""
        a, b, c = (self.at[n] for n in bones)
        upper = np.linalg.norm(self.rest[b, :3, 3] - self.rest[a, :3, 3])
        lower = np.linalg.norm(self.rest[c, :3, 3] - self.rest[b, :3, 3])
        line = unit(was[c, :3, 3] - was[a, :3, 3])
        pole = was[b, :3, 3] - was[a, :3, 3]
        pole = pole - line * (pole @ line)
        if front:   # jambe tendue : le genou s'ouvre vers l'avant de la cuisse (axe X de l'os)
            pole = pole + was[a, :3, 0] * 0.02
        knee, end = bend(world[a, :3, 3], target, upper, lower, pole)
        turn[a] = arc(turn[a][:, 1], knee - world[a, :3, 3]) @ turn[a]
        turn[b] = arc(turn[b][:, 1], end - knee) @ turn[b]
        self.follow(world, turn, 0)
        return float(np.linalg.norm(target - end))

    def share(self, turn, k):
        """Rotation d'un os depuis le repos, dans le monde."""
        return turn[k] @ self.rest[k, :3, :3].T

    def accompany(self, world, turn):
        """Épaulière : moitié de la clavicule, un tiers du bras, et plus rien quand il monte (elle entrait dans le cou).
        Pan de tissu : l'ourlet retombe quand la cuisse se lève ; jamais vers la jambe."""
        chest, collar, arm = (self.at[n] for n in ("Spine2", "LeftShoulder", "LeftArm"))
        spine, clav = self.share(turn, chest), self.share(turn, collar)
        base = part_of(clav @ spine.T, 0.5) @ spine
        rest_way = unit(self.rest[self.at["LeftForeArm"], :3, 3] - self.rest[arm, :3, 3])
        way = unit(world[self.at["LeftForeArm"], :3, 3] - world[arm, :3, 3])
        height = float(way @ (spine @ np.array([0, 1.0, 0])))
        k = self.at["bs_epauliere"]
        turn[k] = part_of(arc(base @ rest_way, way), 0.35 * float(np.clip(1 - 2 * height, 0, 1)), np.radians(32)) @ base @ self.rest[k, :3, :3]
        world[k, :3, :3], world[k, :3, 3] = turn[k], world[arm, :3, 3]
        k, thigh = self.at["bs_pan_g"], self.at["LeftUpLeg"]
        down, leg = np.array([0, -1.0, 0]), unit(world[self.at["LeftLeg"], :3, 3] - world[thigh, :3, 3])
        front = self.share(turn, thigh) @ np.array([0, 0, 1.0])
        lifted = float(np.clip(-(front @ down) * 1.6, 0, 1))      # avant de la cuisse vers le ciel = cuisse levée
        turn[k] = part_of(arc(leg, down), 0.55 * lifted, np.radians(42)) @ self.share(turn, thigh) @ self.rest[k, :3, :3]
        world[k, :3, :3] = turn[k]

    def pose(self, pose):
        """Pose du jeu → pose du nouveau corps. Renvoie aussi l'appui manqué (m)."""
        was = np.array([rigid(m) for m in self.old.globals(pose)])[self.keep]
        was = np.concatenate([was, self.rest[self.count:]])
        turn = was[:, :3, :3].copy()
        for name, inside in self.grip.items():
            turn[self.at[name]] = turn[self.at["RightHand"]] @ inside
        world = was.copy()
        self.follow(world, turn, 0)
        miss = 0.0
        for side in ("Left", "Right"):
            miss = max(miss, self.limb(world, turn, was, [side + n for n in ("UpLeg", "Leg", "Foot")],
                                       was[self.at[side + "Foot"], :3, 3] + self.sole[side], True))
        left, right = self.at["LeftHand"], self.at["RightHand"]
        apart = was[left, :3, 3] - was[right, :3, 3]
        near = np.clip((GRIP_FAR - np.linalg.norm(apart)) / (GRIP_FAR - GRIP_NEAR), 0, 1)
        near = near * near * (3 - 2 * near)
        if near > 0:
            goal = world[left, :3, 3] * (1 - near) + (world[right, :3, 3] + apart) * near
            self.limb(world, turn, was, ["LeftArm", "LeftForeArm", "LeftHand"], goal, False)
        self.accompany(world, turn)
        return self.local(world) + (miss, world)


def dress(rig, points, triangles, joints, weights, colour, uv):
    """Rend l'épaulière et l'ourlet turquoise à leurs os : l'une se pliait avec le bras, l'autre gainait la cuisse."""
    weld = np.unique(np.round(points, 5), axis=0, return_inverse=True)[1].ravel()
    piece = np.arange(weld.max() + 1)
    while True:      # morceaux soudés : le plus petit numéro gagne de proche en proche
        low = piece[weld[triangles]].min(1)
        after = piece.copy()
        np.minimum.at(after, weld[triangles].ravel(), low.repeat(3))
        after = after[after]
        if (after == piece).all():
            break
        piece = after
    piece = piece[weld]
    full = np.zeros((len(points), len(rig.names)))
    np.add.at(full, (np.arange(len(points))[:, None], joints), weights)
    # Épaulière : le morceau entier qui coiffe l'épaule gauche
    top = rig.rest[rig.at["LeftArm"], :3, 3] + [0, 0.06, 0]
    for number in np.unique(piece):
        mine = piece == number
        size = np.ptp(points[mine], axis=0)
        if mine.sum() > 200 and size[0] < 0.45 and size.min() > 0.15 and np.linalg.norm(points[mine].mean(0) - top) < 0.12:
            print("épaulière :", int(mine.sum()), "points")
            full[mine] = 0
            full[mine, rig.at["bs_epauliere"]] = 1
    # Ourlet : tissu turquoise, vers le bas et vers l'arrière de la cuisse gauche, bord fondu
    size = colour.shape[0]
    at = np.clip((uv % 1.0 * size).astype(int), 0, size - 1)
    c = colour[at[:, 1], at[:, 0]]
    teal = ((np.minimum(c[:, 1], c[:, 2]) - c[:, 0]) > 0.04).astype(float)
    count = weld.max() + 1
    for _ in range(4):
        ring = np.bincount(weld, teal, count) / np.bincount(weld, minlength=count)
        near = ring[weld[triangles]].mean(1)
        teal = (np.bincount(weld[triangles].ravel(), near.repeat(3), count) / np.maximum(np.bincount(weld[triangles].ravel(), minlength=count), 1))[weld]
    hip, knee = rig.rest[rig.at["LeftUpLeg"], :3, 3], rig.rest[rig.at["LeftLeg"], :3, 3]
    along = ((points - hip) @ (knee - hip)) / ((knee - hip) @ (knee - hip))
    side = points - (hip + along[:, None] * (knee - hip))
    share = ramp(0.3, 0.7, teal) * ramp(0.4, 0.95, along) * ramp(0.03, -0.05, side[:, 2]) * full[:, [rig.at["LeftUpLeg"], rig.at["LeftLeg"]]].sum(1)
    print("ourlet :", int((share > 0.3).sum()), "points")
    full *= (1 - share)[:, None]
    full[:, rig.at["bs_pan_g"]] += share
    best = np.argsort(-full, 1)[:, :4]
    kept = np.take_along_axis(full, best, 1)
    return best, kept / kept.sum(1, keepdims=True)


def clearance(body, carried, cell=0.01):
    """Plus petit vide, vers l'avant, entre ce qui est porté dans le dos et le dos (m)."""
    back, front = {}, {}
    for store, points, pick in ((back, body, min), (front, carried, max)):
        for key, z in zip(map(tuple, np.floor(points[:, :2] / cell).astype(int)), points[:, 2]):
            store[key] = pick(store[key], z) if key in store else z
    return min(back[k] - front[k] for k in front if k in back)


# --- Textures --------------------------------------------------------------------------------------------------------
def coverage(uv, triangles, size):
    """Texels couverts par le maillage."""
    mask = np.zeros((size, size), bool)
    for tri in uv[triangles] * size:
        low, high = np.floor(tri.min(0)).astype(int), np.ceil(tri.max(0)).astype(int)
        low, high = np.clip(low, 0, size - 1), np.clip(high, 1, size)
        x, y = np.meshgrid(np.arange(low[0], high[0]) + 0.5, np.arange(low[1], high[1]) + 0.5)
        (ax, ay), (bx, by), (cx, cy) = tri
        area = (bx - ax) * (cy - ay) - (by - ay) * (cx - ax)
        if abs(area) < 1e-9 or not x.size:
            continue
        u = ((x - ax) * (cy - ay) - (y - ay) * (cx - ax)) / area
        v = ((bx - ax) * (y - ay) - (by - ay) * (x - ax)) / area
        mask[low[1]:high[1], low[0]:high[0]] |= (u >= -0.02) & (v >= -0.02) & (u + v <= 1.02)
    return mask


def bleed(image, mask):
    """Remplit le vide par la couleur des morceaux voisins, de proche en proche (pyramide)."""
    levels, colour, weight = [], image * mask[..., None], mask.astype(np.float32)
    while colour.shape[0] > 1:
        levels.append((colour, weight))
        c = colour[0::2, 0::2] + colour[1::2, 0::2] + colour[0::2, 1::2] + colour[1::2, 1::2]
        w = weight[0::2, 0::2] + weight[1::2, 0::2] + weight[0::2, 1::2] + weight[1::2, 1::2]
        colour, weight = c / np.maximum(w, 1e-6)[..., None] * (w > 0)[..., None], (w > 0).astype(np.float32)
    for c, w in reversed(levels):
        up = colour.repeat(2, 0).repeat(2, 1)
        colour = np.where(w[..., None] > 0, c, up)
    return colour


def ramp(low, high, x):
    t = np.clip((x - low) / (high - low), 0, 1)
    return t * t * (3 - 2 * t)


def glow(rgb):
    """Lueur : fissures turquoise vives. Le drap turquoise sombre, lui, ne brille presque pas."""
    r, g, b = rgb[..., 0], rgb[..., 1], rgb[..., 2]
    top = np.maximum(g, b)
    cyan = ramp(0.12, 0.34, np.minimum(g, b) - r) * ramp(0.25, 0.5, (top - r) / np.maximum(top, 1e-3))
    force = cyan * (0.05 + 0.95 * ramp(0.42, 0.8, top))
    hue = np.stack([r * 0.5, g, b], -1) / np.maximum(top, 1e-3)[..., None]
    return hue * force[..., None]


def jpeg(array, quality, size=None):
    image = Image.fromarray(np.uint8(np.clip(np.rint(array * 255), 0, 255)))
    if size:
        image = image.resize((size, size), Image.BOX)
    out = io.BytesIO()
    image.save(out, "JPEG", quality=quality, subsampling=0, optimize=True)
    return out.getvalue()


# --- Écriture --------------------------------------------------------------------------------------------------------
class Writer:
    def __init__(self):
        self.bin, self.views, self.accessors, self.images, self.textures = bytearray(), [], [], [], []

    def view(self, data):
        self.bin += b"\0" * (-len(self.bin) % 4)
        self.views.append({"buffer": 0, "byteOffset": len(self.bin), "byteLength": len(data)})
        self.bin += data
        return len(self.views) - 1

    def add(self, array, kind, bounds=False):
        code = {"f": 5126, "H": 5123, "I": 5125}[array.dtype.char if array.dtype.char != "L" else "I"]
        entry = {"bufferView": self.view(array.tobytes()), "componentType": code, "count": len(array), "type": kind}
        if bounds:
            flat = array.reshape(len(array), -1)
            entry["min"], entry["max"] = flat.min(0).tolist(), flat.max(0).tolist()
        self.accessors.append(entry)
        return len(self.accessors) - 1

    def image(self, name, data):
        mime = "image/png" if data[:4] == b"\x89PNG" else "image/jpeg"
        self.images.append({"name": name, "bufferView": self.view(data), "mimeType": mime})
        self.textures.append({"source": len(self.images) - 1, "sampler": 0})
        return {"index": len(self.textures) - 1}

    def primitive(self, points, normals, uv, joints, weights, triangles, material):
        return {"attributes": {"POSITION": self.add(points.astype("f"), "VEC3", True), "NORMAL": self.add(normals.astype("f"), "VEC3"),
                               "TEXCOORD_0": self.add(uv.astype("f"), "VEC2"), "JOINTS_0": self.add(joints.astype("H"), "VEC4"),
                               "WEIGHTS_0": self.add(weights.astype("f"), "VEC4")},
                "indices": self.add(triangles.astype("I").ravel(), "SCALAR"), "material": material}


def weapon_material(old, writer, source, name):
    """Matière d'une arme recopiée, textures en JPEG de qualité (les PNG d'export pèsent dix fois plus)."""
    made = json.loads(json.dumps(source))

    def take(info, label):
        data = Image.open(io.BytesIO(old.image(info))).convert("RGB")
        if label == "emission":      # contour en escalier de l'ancienne carte, visible de près
            data = data.filter(ImageFilter.GaussianBlur(data.width / 500))
        info.update(writer.image("{}_{}".format(name, label), jpeg(np.asarray(data) / 255.0, 90, 2048 if label == "basecolor" else 1024)))
    pbr = made["pbrMetallicRoughness"]
    for holder, key, label in ((pbr, "baseColorTexture", "basecolor"), (pbr, "metallicRoughnessTexture", "rm"),
                               (made, "normalTexture", "normal"), (made, "emissiveTexture", "emission")):
        if key in holder:
            take(holder[key], label)
    return made


def build(raw_path, old_path, clips_path):
    raw, old = Model(raw_path), Model(old_path)
    rig, out = Rig(raw, old), Writer()
    print("cheville relevée de", {k: round(float(v[1]) * 100, 1) for k, v in rig.sole.items()}, "cm")
    g = old.gltf
    up = {c: i for i, n in enumerate(g["nodes"]) for c in n.get("children", [])}
    body_node = next(i for i, n in enumerate(g["nodes"]) if n.get("skin") == 0 and "mesh" in n)

    # Nœuds : mêmes parents au-dessus du bassin et du corps que l'ancien export, qu'Unreal importe déjà bien
    nodes, index = [], {}

    def node(i):
        if i not in index:
            n = {k: v for k, v in g["nodes"][i].items() if k in ("name", "translation", "rotation", "scale", "matrix")}
            index[i] = len(nodes)
            nodes.append(n)
            if i in up:
                nodes[node(up[i])].setdefault("children", []).append(index[i])
        return index[i]
    joints = [node(old.joints[k]) for k in rig.keep]
    for k in range(rig.count, len(rig.names)):
        nodes.append({})
        joints.append(len(nodes) - 1)
        nodes[joints[rig.parents[k]]].setdefault("children", []).append(joints[k])
    q, t = rig.local(rig.rest)
    for k, j in enumerate(joints):
        nodes[j] = {"name": rig.names[k], "translation": t[k].tolist(), "rotation": q[k].tolist(),
                    **({"children": nodes[j]["children"]} if "children" in nodes[j] else {})}
    place = np.eye(4)
    i = body_node
    while i is not None:
        n = g["nodes"][i]
        place = matrices(np.array([n.get("rotation", [0, 0, 0, 1])], float), np.array([n.get("translation", [0, 0, 0])], float),
                         np.array([n.get("scale", [1, 1, 1])], float))[0] @ place
        i = up.get(i)
    to_node = np.linalg.inv(place)

    # Corps
    skin = raw.parts[0]
    order = np.empty(len(raw.names), int)
    order[rig.from_raw] = np.arange(rig.count)
    points = (skin["points"] - rig.floor) * rig.scale
    normals = skin["normals"]
    tri = skin["triangles"]
    area = np.linalg.norm(np.cross(points[tri[:, 1]] - points[tri[:, 0]], points[tri[:, 2]] - points[tri[:, 0]]), axis=1)
    tri = tri[area > 1e-10]
    colour_map = np.asarray(Image.open(io.BytesIO(raw.image(skin["material"]["pbrMetallicRoughness"]["baseColorTexture"]))).convert("RGB"), np.float32) / 255
    jw = dress(rig, points, tri, order[skin["joints"]], skin["weights"], colour_map, skin["uv"])

    source = skin["material"]
    pbr = source["pbrMetallicRoughness"]
    base = colour_map
    mask = coverage(skin["uv"] % 1.0, tri, base.shape[0])
    rm = np.asarray(Image.open(io.BytesIO(raw.image(pbr["metallicRoughnessTexture"]))).convert("RGB"), np.float32) / 255
    on_arm = (jw[1] * np.isin(jw[0], [rig.at["RightArm"], rig.at["RightForeArm"]])).sum(1)[tri].mean(1) > 0.5
    pale = coverage(skin["uv"] % 1.0, tri[on_arm], base.shape[0]) * ramp(0.35, 0.6, base.max(-1)) * (1 - ramp(0.08, 0.2, np.minimum(base[..., 1], base[..., 2]) - base[..., 0]))
    base = base * (1 - (1 - ARM_SHADE) * pale)[..., None]
    on_skin = (jw[1] * np.isin(jw[0], [rig.at["LeftArm"], rig.at["LeftForeArm"]])).sum(1)[tri].mean(1) > 0.5
    white = coverage(skin["uv"] % 1.0, tri[on_skin], base.shape[0]) * ramp(0.45, 0.75, base.max(-1)) * (1 - ramp(0.15, 0.4, np.ptp(base, axis=-1)))
    base = bleed(base * (1 - white[..., None] * (1 - SHEEN)), mask)
    materials = [{"name": MATERIAL, "doubleSided": True, "normalTexture": out.image("fantassin_normal", raw.image(source["normalTexture"])),
                  "pbrMetallicRoughness": {"baseColorTexture": out.image("fantassin_basecolor", jpeg(base, 90)),
                                           "metallicRoughnessTexture": out.image("fantassin_rm", jpeg(bleed(rm, mask), 90, 2048))},
                  "emissiveFactor": [1, 1, 1], "emissiveTexture": out.image("fantassin_emission", jpeg(glow(base), 90, 2048)),
                  "extensions": {"KHR_materials_emissive_strength": {"emissiveStrength": EMISSIVE}}}]

    def put(p, n, uv, j, w, faces, mat):
        return out.primitive(p @ to_node[:3, :3].T + to_node[:3, 3], n @ to_node[:3, :3].T, uv, j, w, faces, mat)
    meshes = [{"name": "Fantassin", "primitives": [put(points, normals, skin["uv"], *jw, tri, 0)]}]
    parts = [("Fantassin", 0)]
    # Armes : même place dans leur os
    for part in old.parts:
        if part["node"] not in ("Epee", "Lames"):
            continue
        k = rig.keep.index(int(part["joints"][0, 0]))
        p, n = old.skin(old.rest, part)
        move = rig.rest[k] @ np.linalg.inv(rig.was[k])
        if part["node"] == "Epee":
            move[:3, 3] += rig.rest[k, :3, :3] @ SWORD_SHIFT
        else:
            middle = np.eye(4)
            middle[:3, 3] = (p @ move[:3, :3].T + move[:3, 3]).mean(0)
            lean = np.eye(4)
            lean[:3, :3] = spin([1, 0, 0], BLADES_TILT)
            move = middle @ lean @ np.linalg.inv(middle) @ move
            move[2, 3] += clearance(points, p @ move[:3, :3].T + move[:3, 3]) - BLADES_GAP
        materials.append(weapon_material(old, out, part["material"], part["node"].lower()))
        weights = np.zeros((len(p), 4))
        weights[:, 0] = 1
        carried = np.zeros((len(p), 4), int)
        carried[:, 0] = k
        meshes.append({"name": part["node"], "primitives": [put(p @ move[:3, :3].T + move[:3, 3], n @ move[:3, :3].T, part["uv"], carried, weights,
                                                               part["triangles"], len(materials) - 1)]})
        parts.append((part["node"], len(meshes) - 1))
    frame = {k: v for k, v in g["nodes"][body_node].items() if k in ("translation", "rotation", "scale", "matrix")}
    roots = [index[i] for i in index if i not in up]
    for name, mesh in parts:
        nodes.append({"name": name, "mesh": mesh, "skin": 0, **frame})
        if body_node in up:
            nodes[node(up[body_node])].setdefault("children", []).append(len(nodes) - 1)
        else:
            roots.append(len(nodes) - 1)
    binds = np.array([np.linalg.inv(m) @ place for m in rig.rest])
    skin_entry = {"joints": joints, "inverseBindMatrices": out.add(binds.transpose(0, 2, 1).reshape(-1, 16).astype("f"), "MAT4"), "skeleton": joints[0]}

    # Gestes
    animations, worst = [], {}
    for a in g["animations"]:
        name = a["name"]
        old.clip(name, 0.0, False)
        times = max((r[2] for r in old.tracks[name][0]), key=len).astype(float)
        length = old.tracks[name][1]
        if times[-1] < length - 1e-4 or len(times) < 2:
            times = np.linspace(0, length, max(int(round(length * 30)), 1) + 1)
        turns, moves, miss = [], [], 0.0
        for moment in times:
            qs, ts, gap, _ = rig.pose(old.clip(name, moment, False))
            if turns:
                qs *= np.where((qs * turns[-1]).sum(1, keepdims=True) < 0, -1, 1)
            turns.append(qs)
            if name == "death":
                ts[0] = ts[0] - np.linalg.inv(old.top)[:3, 1] * DEATH_DROP[0] * ramp(DEATH_DROP[1], DEATH_DROP[2], moment / length)
            moves.append(ts[0])
            miss = max(miss, gap)
        worst[name] = miss
        clock = out.add(times.astype("f"), "SCALAR", True)
        turns = np.array(turns)
        samplers = [{"input": clock, "output": out.add(np.array(moves, "f"), "VEC3"), "interpolation": "LINEAR"}]
        channels = [{"sampler": 0, "target": {"node": joints[0], "path": "translation"}}]
        for k, j in enumerate(joints):
            samplers.append({"input": clock, "output": out.add(turns[:, k].astype("f"), "VEC4"), "interpolation": "LINEAR"})
            channels.append({"sampler": len(samplers) - 1, "target": {"node": j, "path": "rotation"}})
        animations.append({"name": name, "samplers": samplers, "channels": channels})
    for name, miss in sorted(worst.items(), key=lambda x: -x[1])[:8]:
        print("appui manqué {:26} {:.1f} cm".format(name, miss * 100))

    made = {"asset": {"version": "2.0", "generator": "Best Slayer, fantassin_sans_cape.py (corps Tripo)"}, "scene": 0,
            "scenes": [{"nodes": roots}], "nodes": nodes, "meshes": meshes, "skins": [skin_entry], "materials": materials,
            "samplers": [{"magFilter": 9729, "minFilter": 9987, "wrapS": 10497, "wrapT": 10497}], "images": out.images, "textures": out.textures,
            "animations": animations, "accessors": out.accessors, "bufferViews": out.views, "buffers": [{"byteLength": 0}],
            "extensionsUsed": ["KHR_materials_emissive_strength"]}
    out.bin += b"\0" * (-len(out.bin) % 4)
    made["buffers"][0]["byteLength"] = len(out.bin)
    js = pad4(json.dumps(made, separators=(",", ":"), ensure_ascii=False).encode("utf-8"), b" ")
    with open(OUT, "wb") as f:
        f.write(struct.pack("<III", GLB_MAGIC, 2, 12 + 8 + len(js) + 8 + len(out.bin)))
        f.write(struct.pack("<II", len(js), CHUNK_JSON) + js)
        f.write(struct.pack("<II", len(out.bin), CHUNK_BIN) + bytes(out.bin))
    shutil.copyfile(clips_path, OUT[:-4] + ".clips.json")
    print("{} : {:.1f} Mo, {} triangles, {} gestes".format(OUT, os.path.getsize(OUT) / 1e6, len(tri), len(animations)))


if __name__ == "__main__":
    build(*sys.argv[1:4])
