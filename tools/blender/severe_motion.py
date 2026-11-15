"""Poses et animations de Sévère (lévitation, sorts, réactions), en angles « monde » faciles à écrire, et leur
application directe au GLB du jeu.

Extrait de `build_severe.py` le 2026-11-15 pour pouvoir **refaire ses animations sans reconstruire le modèle** (la
tête, les épines, la texture repeinte et le visage recalé restent intacts) :
    python3 tools/blender/severe_motion.py --apply [glb]      # défaut : assets/models/characters/chr_severe_rig.glb
    python3 tools/blender/severe_motion.py --check [glb]      # compare les clips calculés à ceux du GLB
`build_severe.py` lit aussi ses clips ici (reconstruction complète).

Une pose = {os: (rx, ry, rz) en degrés, axes monde Blender} ; "Hips_loc" = décalage du bassin en mètres (x, y, z).
Rappels : rx > 0 penche vers l'arrière (le haut part en +Y) ; pour le bras gauche, ry > 0 l'abaisse et rz < 0
l'amène vers l'avant ; le bras droit est miroir (signes opposés), d'où la fonction `arms`. Tous les os de Sévère sont
verticaux au repos, sans rotation de repos : dans le GLB, la rotation d'un os est exactement cette rotation monde,
passée des axes Blender (Z en haut) aux axes glTF (Y en haut).
"""
import math
import sys

import numpy as np

FPS = 30

SHOULDER_SHARE = 0.22  # part de l'abaissement (ou de l'élévation) du bras prise par l'épaule


def _arm(sign, down, forward, elbow, twist, turn=0.0):
    """Un bras : l'épaule prend SHOULDER_SHARE de `down`, le bras le reste (angles monde, miroir pour la droite).
    `turn` (2026-11-15) tourne la paume autour de l'axe de l'avant-bras (négatif : paume vers le haut pour le bras
    droit levé) ; la rotation est partagée entre le coude et le poignet, faute d'os de torsion, pour ne pas pincer
    la peau à un seul endroit."""
    shoulder = down * SHOULDER_SHARE
    side = "Left" if sign > 0 else "Right"
    return {
        side + "Shoulder": (0, sign * shoulder, 0),
        side + "Arm": (twist, sign * (down - shoulder), -sign * forward),
        side + "ForeArm": (turn * 0.5, 0, -sign * elbow),
        side + "Hand": (turn * 0.5, 0, 0),
    }


def arms(down=76.0, forward=14.0, elbow=24.0, twist=0.0, left=None, right=None):
    """Bras : `down` degrés sous l'horizontale (90 = le long du corps), `forward` vers l'avant, coude plié vers
    l'avant. `left` / `right` = (down, forward, elbow[, twist[, turn]]) pour un seul bras."""
    pose = _arm(1.0, down, forward, elbow, twist)
    pose.update(_arm(-1.0, down, forward, elbow, twist))
    for sign, one in ((1.0, left), (-1.0, right)):
        if one:
            pose.update(_arm(sign, one[0], one[1], one[2], one[3] if len(one) > 3 else 0, one[4] if len(one) > 4 else 0))
    return pose


## Sens du tangage des os du corps (2026-11-14) : vu de profil en jeu, `robe` < 0 portait les jambes VERS L'AVANT
## (genoux qui semblaient pliés à l'envers en déplacement) et `lean` / `spine` < 0 renversaient le buste vers
## l'arrière pendant le dash, à l'opposé des intentions écrites ici. On inverse le tangage des os du buste, de la
## tête et de la robe pour que les valeurs gardent leur sens documenté (les bras ne sont pas concernés).
PITCH = -1.0


def pose(spine=0.0, head=0.0, robe=0.0, robe_tip=None, lift=0.0, lean=0.0, yaw=0.0, back=0.0, **arm_args):
    """Pose complète. `spine` < 0 = buste penché en avant ; `robe` < 0 = robe (et jambes) qui traînent vers
    l'arrière ; `lean` < 0 = tout le corps incliné vers l'avant."""
    out = arms(**arm_args)
    tip = robe * 1.3 if robe_tip is None else robe_tip
    out.update({
        "Hips": (PITCH * lean, 0, yaw), "Spine": (PITCH * spine * 0.5, 0, 0), "Spine2": (PITCH * spine * 0.5, 0, 0),
        "Neck": (PITCH * head * 0.4, 0, 0), "Head": (PITCH * head * 0.6, 0, 0),
        "Robe1": (PITCH * robe, 0, 0), "Robe2": (PITCH * tip, 0, 0),
        "Hips_loc": (0, back, lift),
    })
    return out


# Repos (2026-11-15, demande de Juan David : « pas naturelle à se tenir en A », « l'allure d'une monarque, elle lève
# une main et l'autre non ») : port de tête altier, buste droit un peu cambré, la main droite levée devant elle
# comme si elle tenait une braise, la gauche basse le long de la robe, légèrement en arrière. Avant (2026-11-14) : les
# deux bras relâchés, symétriques (REST_ARMS), d'où l'air de pose en A.
# 2e version du même jour (« il y a un pb avec les bras ») : l'avant-bras remontait vers l'épaule (coude 102°) et la
# paume regardait en avant, poignet cassé. Maintenant coude contre la taille, avant-bras à l'horizontale vers l'avant
# (coude 84°, cherché par cinématique directe : tools/blender/severe_motion.py n'écrit que les angles), paume tournée
# vers le ciel. Valeurs vérifiées depuis la caméra du hub (production/qa/evidence/heros-face-*-2026-11-15.png).
REST_ARMS = dict(down=76, forward=14, elbow=24)
RAISED = (90, 34, 84, -15, -90)  # bras droit : coude à la taille, avant-bras horizontal, paume vers le haut
LOWERED = (88, -14, 12)      # bras gauche le long de la robe, un peu en arrière, à peine fléchi
MONARCH = dict(spine=3, head=6, left=LOWERED, right=RAISED)
IDLE = pose(**MONARCH)
# lévitation : la main levée s'ouvre un peu, l'autre s'écarte vers le bas, portée par l'air
AIR = pose(spine=4, head=5, robe=3, robe_tip=-4, left=(80, -12, 18), right=(86, 36, 80, -15, -90))
REST_L = (74, 12, 26)   # bras qui ne lance pas : reste bas pendant les attaques
CLIPS = {
    # boucles
    "Idle_Loop": (2.6, True, [
        (0.0, IDLE),
        # respiration : le buste monte à peine, la main levée suit, la robe ondule
        (0.5, pose(spine=3.8, head=6.6, robe=1.5, lift=0.035, left=(87, -16, 14), right=(88, 36, 88, -15, -90))),
        (1.0, IDLE)]),
    # déplacement : elle glisse sans se presser, buste droit à peine penché, menton haut ; la main levée reste devant
    # elle, l'autre traîne en arrière avec la robe
    "Float_Loop": (1.4, True, [
        (0.0, pose(spine=-3, head=6, robe=-12, lift=0.0, left=(86, -28, 12), right=(88, 30, 82, -15, -90))),
        (0.5, pose(spine=-4, head=6, robe=-15, robe_tip=-24, lift=0.03, left=(85, -32, 14), right=(86, 32, 86, -15, -90))),
        (1.0, pose(spine=-3, head=6, robe=-12, lift=0.0, left=(86, -28, 12), right=(88, 30, 82, -15, -90)))]),
    "Hover_Loop": (1.8, True, [
        (0.0, AIR),
        (0.5, pose(spine=5, head=4, robe=-3, robe_tip=5, lift=0.03, left=(77, -8, 22), right=(84, 38, 84, -15, -90))),
        (1.0, AIR)]),
    # élévation (remplace le saut) : les bras s'ouvrent un peu vers le bas, le buste se cambre
    "Rise": (0.45, False, [
        (0.0, pose(spine=-4, head=-4, robe=2, lift=-0.05, down=74, forward=16, elbow=28)),
        (0.45, pose(spine=7, head=8, robe=-6, robe_tip=-12, lift=0.05, down=56, forward=-10, elbow=14)),
        (1.0, AIR)]),
    # attaque aérienne : bras levés (armement), puis rabattus vers le sol, buste penché
    "Air_Cast": (0.60, False, [
        (0.0, AIR),
        (0.30, pose(spine=10, head=10, robe=-5, lift=0.06, down=-55, forward=12, elbow=24)),
        (0.48, pose(spine=-16, head=-12, robe=8, robe_tip=12, lift=-0.04, down=62, forward=58, elbow=10)),
        (0.75, pose(spine=-13, head=-10, robe=5, robe_tip=9, lift=-0.02, down=66, forward=48, elbow=14)),
        (1.0, AIR)]),
    # atterrissage doux : la robe se pose et gonfle, les bras freinent
    "Land": (0.50, False, [
        (0.0, pose(spine=3, head=-4, robe=5, robe_tip=10, lift=0.0, down=60, forward=8, elbow=18)),
        (0.35, pose(spine=-4, head=-6, robe=-4, robe_tip=-9, lift=-0.05, down=66, forward=18, elbow=28)),
        (1.0, IDLE)]),
    # combo : croissant gauche, croissant droit, séparation (le bras qui lance balaie à l'horizontale)
    "Cast_Left": (0.40, False, [
        (0.0, pose(yaw=12, spine=2, left=(40, -28, 44), right=REST_L)),
        (0.40, pose(yaw=-14, spine=-5, head=-3, robe=-5, left=(10, 80, 6), right=(72, -10, 24))),
        (0.70, pose(yaw=-10, spine=-4, robe=-3, left=(24, 70, 12), right=(73, -6, 24))),
        (1.0, IDLE)]),
    "Cast_Right": (0.40, False, [
        (0.0, pose(yaw=-12, spine=2, right=(40, -28, 44), left=REST_L)),
        (0.40, pose(yaw=14, spine=-5, head=-3, robe=-5, right=(10, 80, 6), left=(72, -10, 24))),
        (0.70, pose(yaw=10, spine=-4, robe=-3, right=(24, 70, 12), left=(73, -6, 24))),
        (1.0, IDLE)]),
    "Cast_Split": (0.60, False, [
        # armement : avant-bras croisés devant le buste, sans traverser la robe
        (0.0, pose(spine=-7, head=-5, down=44, forward=62, elbow=44)),
        (0.30, pose(spine=-9, head=-7, robe=4, down=40, forward=68, elbow=50)),
        (0.50, pose(spine=8, head=6, robe=-8, lift=0.05, down=8, forward=-6, elbow=8)),
        (0.78, pose(spine=6, head=5, robe=-5, lift=0.03, down=20, forward=-4, elbow=12)),
        (1.0, IDLE)]),
    # dash : elle file, buste incliné vers l'avant (sans se coucher), bras et robe en arrière
    "Dash": (0.30, False, [
        (0.0, pose(lean=-6, spine=-8, head=7, robe=-8, down=70, forward=-12, elbow=14)),
        (0.35, pose(lean=-13, spine=-11, head=13, robe=-14, robe_tip=-20, down=74, forward=-34, elbow=10)),
        (0.80, pose(lean=-11, spine=-9, head=11, robe=-12, robe_tip=-17, down=73, forward=-28, elbow=12)),
        (1.0, pose(spine=-1, head=3, robe=4, robe_tip=8, left=LOWERED, right=RAISED))]),
    # sceau de braise : une main se lève, l'autre désigne le sol devant elle
    "Seal": (0.50, False, [
        (0.0, IDLE),
        (0.30, pose(spine=4, head=-4, left=(-40, 22, 34), right=(70, 18, 30))),
        (0.55, pose(spine=-9, head=-9, robe=-4, left=(58, 56, 8), right=(74, -10, 18))),
        (0.80, pose(spine=-7, head=-7, left=(60, 50, 12), right=(74, -6, 20))),
        (1.0, IDLE)]),
    # couronne ardente : montée des bras pendant la charge, puis projection vers l'avant
    "Charge": (1.0, False, [
        (0.0, IDLE),
        (0.35, pose(spine=4, head=3, robe=-3, lift=0.03, down=40, forward=16, elbow=34)),
        (1.0, pose(spine=10, head=7, robe=-8, robe_tip=-14, lift=0.09, down=-44, forward=16, elbow=34))]),
    "Crown": (0.72, False, [
        (0.0, pose(spine=10, head=7, robe=-8, lift=0.09, down=-44, forward=16, elbow=34)),
        (0.22, pose(spine=-14, head=-7, robe=9, robe_tip=16, lift=0.02, back=0.05, down=14, forward=80, elbow=4)),
        (0.70, pose(spine=-11, head=-5, robe=6, robe_tip=11, lift=0.02, down=20, forward=74, elbow=8)),
        (1.0, IDLE)]),
    # réactions
    "Hit_Chest": (0.26, False, [
        (0.0, IDLE),
        (0.30, pose(spine=11, head=-9, robe=-8, back=0.06, down=58, forward=30, elbow=40)),
        (1.0, IDLE)]),
    "Death01": (0.85, False, [
        (0.0, IDLE),
        (0.30, pose(spine=12, head=14, robe=-6, lift=0.08, down=50, forward=-6, elbow=14)),
        (1.0, pose(lean=-30, spine=-40, head=-26, robe=26, robe_tip=34, lift=-0.62, down=80, forward=22, elbow=30))]),
}



# --- échantillonnage et écriture dans le GLB ---------------------------------------------------------------------
# Blender (Z en haut) -> glTF (Y en haut) : (x, y, z) -> (x, z, -y)
_TO_GLTF = np.array([[1.0, 0, 0], [0, 0, 1.0], [0, -1.0, 0]])


def _rot(axis, degrees):
    c, s = math.cos(math.radians(degrees)), math.sin(math.radians(degrees))
    if axis == 0:
        return np.array([[1, 0, 0], [0, c, -s], [0, s, c]])
    if axis == 1:
        return np.array([[c, 0, s], [0, 1, 0], [-s, 0, c]])
    return np.array([[c, -s, 0], [s, c, 0], [0, 0, 1]])


def gltf_quat(rx, ry, rz):
    """Rotation d'os du GLB (x, y, z, w) pour des angles monde Blender en degrés (Euler XYZ : Rz · Ry · Rx)."""
    m = _TO_GLTF @ (_rot(2, rz) @ _rot(1, ry) @ _rot(0, rx)) @ _TO_GLTF.T
    w = math.sqrt(max(0.0, 1.0 + m[0, 0] + m[1, 1] + m[2, 2])) / 2.0
    if w > 1e-6:
        q = np.array([(m[2, 1] - m[1, 2]) / (4 * w), (m[0, 2] - m[2, 0]) / (4 * w), (m[1, 0] - m[0, 1]) / (4 * w), w])
    else:   # demi-tour : axe tiré de la diagonale
        x = math.sqrt(max(0.0, (1 + m[0, 0] - m[1, 1] - m[2, 2]))) / 2
        y = math.sqrt(max(0.0, (1 - m[0, 0] + m[1, 1] - m[2, 2]))) / 2
        z = math.sqrt(max(0.0, (1 - m[0, 0] - m[1, 1] + m[2, 2]))) / 2
        q = np.array([x, math.copysign(y, m[0, 1] + m[1, 0]), math.copysign(z, m[0, 2] + m[2, 0]), 0.0])
    return q / np.linalg.norm(q)


def _smooth(times, values, at):
    """Courbe douce par composante entre les clés (tangentes de Catmull-Rom bornées : pas de dépassement aux
    extrêmes, comme les poignées « auto clamped » de Blender)."""
    times, values = np.asarray(times, float), np.asarray(values, float)
    out = np.empty((len(at), values.shape[1]))
    slopes = np.zeros_like(values)
    for i in range(len(times)):
        if 0 < i < len(times) - 1:
            prev = (values[i] - values[i - 1]) / (times[i] - times[i - 1])
            nxt = (values[i + 1] - values[i]) / (times[i + 1] - times[i])
            s = (values[i + 1] - values[i - 1]) / (times[i + 1] - times[i - 1])
            s[np.sign(prev) != np.sign(nxt)] = 0.0   # extrême local : tangente plate
            slopes[i] = s
    for k, t in enumerate(at):
        i = int(np.clip(np.searchsorted(times, t, side="right") - 1, 0, len(times) - 2))
        h = times[i + 1] - times[i]
        u = 0.0 if h <= 0 else (t - times[i]) / h
        h00, h10 = 2 * u ** 3 - 3 * u ** 2 + 1, u ** 3 - 2 * u ** 2 + u
        h01, h11 = -2 * u ** 3 + 3 * u ** 2, u ** 3 - u ** 2
        out[k] = h00 * values[i] + h10 * h * slopes[i] + h01 * values[i + 1] + h11 * h * slopes[i + 1]
    return out


def sample(duration, keys):
    """Clip échantillonné à chaque image : (temps, {os: quaternions (n, 4)}, décalages du bassin (n, 3) glTF)."""
    frames = max(2, round(duration * FPS))
    key_frames = [round(t * frames) for t, _ in keys]
    at = np.arange(frames + 1, dtype=float)
    bones = sorted({b for _, k in keys for b in k if b != "Hips_loc"})
    rotations = {}
    for bone in bones:
        quats, last = [], None
        for _, key in keys:
            q = gltf_quat(*key[bone]) if bone in key else (last if last is not None else np.array([0, 0, 0, 1.0]))
            if last is not None and np.dot(last, q) < 0:
                q = -q
            quats.append(q)
            last = q
        curve = _smooth(key_frames, quats, at)
        rotations[bone] = curve / np.linalg.norm(curve, axis=1, keepdims=True)
    offsets = [np.array(k.get("Hips_loc", (0, 0, 0)), float) for _, k in keys]
    # Blender monde (x, recul, hauteur) -> glTF (x, hauteur, -recul)
    offsets = [np.array([o[0], o[2], -o[1]]) for o in offsets]
    hips = _smooth(key_frames, offsets, at)
    return at / FPS, rotations, hips


def _read(glb, accessor):
    a = glb.json["accessors"][accessor]
    count = {"SCALAR": 1, "VEC3": 3, "VEC4": 4}[a["type"]]
    return np.frombuffer(glb.views[a["bufferView"]], np.float32, a["count"] * count,
                         a.get("byteOffset", 0)).reshape(a["count"], count)


def _channels(glb, animation):
    names = [n.get("name") for n in glb.json["nodes"]]
    for channel in animation["channels"]:
        yield names[channel["target"]["node"]], channel["target"]["path"], animation["samplers"][channel["sampler"]]


def apply(path, check_only=False):
    """Remplace les rotations et le mouvement du bassin de chaque clip de CLIPS dans le GLB (même nom d'animation)."""
    sys.path.insert(0, __import__("os").path.dirname(__import__("os").path.abspath(__file__)))
    from glb_edit import Glb
    glb = Glb.load(path)
    rest_hips = np.array(glb.node("Hips").get("translation", [0, 0, 0]), float)
    worst = 0.0
    for animation in glb.json["animations"]:
        if animation["name"] not in CLIPS:
            continue
        duration, _loop, keys = CLIPS[animation["name"]]
        times, rotations, hips = sample(duration, keys)
        time_accessor = None
        for bone, path_kind, sampler in _channels(glb, animation):
            if path_kind == "rotation" and bone in rotations:
                values = rotations[bone]
            elif path_kind == "translation" and bone == "Hips":
                values = rest_hips + hips
            else:
                continue
            if check_only:
                old = _read(glb, sampler["output"])
                if len(old) == len(values):
                    diff = np.abs(old - values.astype(np.float32))
                    if path_kind == "rotation":
                        diff = np.minimum(diff, np.abs(old + values.astype(np.float32)))
                    worst = max(worst, float(diff.max()))
                    if diff.max() > 0.05:
                        print("ÉCART", animation["name"], bone, path_kind, round(float(diff.max()), 3))
                continue
            if time_accessor is None:
                time_accessor = glb._add_accessor(times.astype(np.float32).reshape(-1, 1), with_bounds=True)
            sampler["input"] = time_accessor
            sampler["output"] = glb._add_accessor(values.astype(np.float32))
            sampler["interpolation"] = "LINEAR"
    if check_only:
        print("écart maximal avec le GLB : %.4f" % worst)
        return worst
    glb.save(path)
    print("ÉCRIT", path)
    return 0.0


if __name__ == "__main__":
    target = next((a for a in sys.argv[1:] if a.endswith(".glb")), "assets/models/characters/chr_severe_rig.glb")
    apply(target, check_only="--check" in sys.argv)
