"""Une horde posée dans les aperçus d'arène : 30 vrais ennemis, un boss et le héros, vus par la caméra de jeu, puis la mesure
de l'image (audit V8). Partagé par fonderie/preview.py et cour/preview_hlsl.py. Toujours les mêmes places pour une même vue.

Règles mesurées, seuils dans foule.json :
  noir     part des pixels dont la luminance affichée est sous 0,1 ;
  détaché  un ennemi est détaché s'il est deux fois plus clair (ou, au soleil, deux fois plus sombre) que le décor juste
           derrière lui, si son liseré, le quart le plus clair de son bord, l'est trois fois plus, ou si 40 % de son contour
           s'écarte franchement du décor qui le touche (écart CIELAB, clarté comprise ; 2 à 3 est le plus petit écart visible).
           « deux_fois » compte à part ceux qui tiennent la seule règle de clarté.
"""
import json
import math
import os
import random

import bpy
import numpy as np
from mathutils import Matrix, Vector

HERE = os.path.dirname(os.path.abspath(__file__))
REPO = os.path.normpath(os.path.join(HERE, "..", "..", "..", ".."))
RULES = json.load(open(os.path.join(HERE, "foule.json"), encoding="utf-8"))
HERO_GLB = os.path.expanduser("~/.cache/best-slayer/chr_fantassin_tripo_jeu.glb")

# vue : position du héros (x, z de Godot, m), lacet du regard (0 = nord, 90 = est)
VIEWS = {"centre": ((0, 9), 0), "coin_ne": ((5, -5), 45), "coin_se": ((5, 5), 135), "coin_so": ((-5, 5), 225), "coin_no": ((-5, -5), 315)}
PITCH = -10.0


def camera(hero, yaw, pitch=PITCH):
    """Caméra de jeu : champ 102° en largeur, pivot 1,6 m, recul 3,9 m, épaule 1,1 m."""
    a, p = math.radians(yaw), math.radians(pitch)
    fwd, right = Vector((math.cos(a), -math.sin(a), 0)), Vector((-math.sin(a), -math.cos(a), 0))
    look = fwd * math.cos(p) + Vector((0, 0, math.sin(p)))
    return Vector((-hero[1], -hero[0], 1.6)) + right * 1.1 - look * 3.9, look, right


def _import(path, clip, frame):
    """Maillages du GLB figés sur une image d'un clip, au repère du modèle ; hauteur ramenée à 1."""
    before, actions = set(bpy.data.objects), set(bpy.data.actions)
    bpy.ops.import_scene.gltf(filepath=path)
    got = [o for o in bpy.data.objects if o not in before]
    rig = next((o for o in got if o.type == "ARMATURE"), None)
    mine = [a for a in bpy.data.actions if a not in actions]
    action = next((a for a in mine if a.name.startswith(clip)), None)
    if rig and action:
        data = rig.animation_data_create()
        for track in list(data.nla_tracks):
            data.nla_tracks.remove(track)
        data.action = action
        if len(action.slots):
            data.action_slot = action.slots[0]
        a, b = action.frame_range
        bpy.context.scene.frame_set(int(a + (b - a) * frame))
    elif rig:
        raise SystemExit("clip {} absent de {} ({})".format(clip, path, [a.name for a in mine]))
    dg = bpy.context.evaluated_depsgraph_get()
    out, low, high = [], 1e9, -1e9
    for o in got:
        if o.type != "MESH" or o.name.startswith("Icosphere"):
            continue
        e = o.evaluated_get(dg)
        me = bpy.data.meshes.new_from_object(e)
        me.transform(e.matrix_world)
        z = np.empty(len(me.vertices) * 3, "f")
        me.vertices.foreach_get("co", z)
        low, high = min(low, z[2::3].min()), max(high, z[2::3].max())
        out.append(me)
    for o in got:
        bpy.data.objects.remove(o)
    for me in out:
        me.transform(Matrix.Scale(1 / (high - low), 4) @ Matrix.Translation((0, 0, -low)))
    return out


def ground(x, y):
    """Hauteur du sol sous un point : dalles, marches et socles bas."""
    hit, at, *_ = bpy.context.scene.ray_cast(bpy.context.evaluated_depsgraph_get(), Vector((x, y, 2.2)), Vector((0, 0, -1)), distance=3.5)
    return at.z if hit else 0.0


def places(view, half, radius=None):
    """30 places devant la caméra, sans se toucher, dans l'arène ; la première est celle du boss."""
    hero, yaw = VIEWS[view]
    rng = random.Random("foule " + view)
    a = math.radians(yaw)
    f, r = (math.sin(a), -math.cos(a)), (math.cos(a), math.sin(a))
    inside = lambda x, z, m: math.hypot(x, z) < radius - m if radius else max(abs(x), abs(z)) < half - m
    out = []
    kinds = [k for k, n in RULES["composition"].items() for _ in range(n)]
    rng.shuffle(kinds)
    boss = (hero[0] + f[0] * 14 - r[0] * 6, hero[1] + f[1] * 14 - r[1] * 6)
    kept = [(boss, 3.0), (hero, 2.2)]
    for kind in kinds:
        for _ in range(4000):
            d, s = 3.5 + 20 * rng.random() ** 1.3, rng.uniform(-1.05, 1.05)
            s *= d + 1.5
            at = (hero[0] + f[0] * d + r[0] * s, hero[1] + f[1] * d + r[1] * s)
            if inside(*at, 1.2) and all(math.hypot(at[0] - q[0], at[1] - q[1]) > m + .75 for q, m in kept):
                kept.append((at, .75))
                out.append((kind, at, yaw + 180 + rng.uniform(-35, 35), rng.randrange(2), rng.uniform(.95, 1.07)))
                break
    return hero, yaw, boss, out


class Crowd:
    """Figurants de la scène courante. `cast` : collection des seuls personnages, pour les lumières du canal 1."""

    def __init__(self, half, radius=None, boss="contremaitre"):
        self.half, self.radius, self.cache, self.live = half, radius, {}, []
        self.cast = bpy.data.collections.get("Figurants") or bpy.data.collections.new("Figurants")
        self.boss = RULES["boss"][boss]

    def _put(self, z, key, path, clip, frame, height, at, face, index):
        if key not in self.cache:
            self.cache[key] = _import(path, clip, frame)
        x, y = -at[1], -at[0]
        T = Matrix.Translation((x, y, z)) @ Matrix.Rotation(math.radians(90 - face), 4, "Z") @ Matrix.Scale(height, 4)
        for me in self.cache[key]:
            o = bpy.data.objects.new("Fig_" + key, me)
            o.matrix_world, o.pass_index = T, index
            bpy.context.scene.collection.objects.link(o)
            self.cast.objects.link(o)
            self.live.append(o)

    def show(self, view, foes=True):
        for o in self.live:
            bpy.data.objects.remove(o)
        self.live = []
        bpy.context.view_layer.update()
        hero, yaw, boss, others = places(view, self.half, self.radius)
        models = os.path.join(REPO, "assets", "models")
        if not os.path.exists(HERO_GLB):
            raise SystemExit("Fantassin du jeu absent : godot --headless --path . -s unreal/tools/export_fantassin_glb.gd -- " + HERO_GLB)
        plan = [("hero", HERO_GLB, "ual__Sword_Idle", 0, 1.86, hero, yaw, 1)]
        if foes:
            b = self.boss
            plan.append(("boss", os.path.join(models, "bosses", b["glb"]), b["clip"], .3, b["height_m"], boss, yaw + 165, 2))
            for i, (kind, at, face, k, size) in enumerate(others):
                clip, frame = (("move", .3), ("attack_windup", .7))[k]
                plan.append((kind + str(k), os.path.join(models, "enemies", "enm_{}_tripo_rig.glb".format(kind)), clip, frame, RULES["height_m"][kind] * size, at, face, 3 + i))
        for z, p in [(ground(-p[5][1], -p[5][0]), p) for p in plan]:   # le sol d'abord : pas de figurant debout sur un autre
            self._put(z, *p)
        return hero, yaw


def rim(map_id):
    """Réglage de la lumière des personnages d'une arène (Data/contour_personnages.json) ; vide si elle n'en a pas."""
    path = os.path.join(REPO, "unreal/BestSlayer/Data/contour_personnages.json")
    if os.environ.get("BS_SANS_CONTOUR") or not os.path.exists(path):
        return {}
    return json.load(open(path, encoding="utf-8"))["arenes"].get(map_id, {})


def follow_lights(cast, fwd, spec, linear):
    """Lumières de contour qui suivent la caméra (FBSCharacterRim) : personnages seuls, sans ombre."""
    for o in [o for o in bpy.data.objects if o.name.startswith("Contour")]:
        bpy.data.objects.remove(o)
    if not spec:
        return
    flat = Vector((fwd[0], fwd[1], 0)).normalized()
    lamps = [(-1, side * spec["side_deg"], spec["pitch_deg"], spec["lux"] * k, spec["color"]) for side, k in ((1, 1), (-1, spec["second"]))]
    lamps.append((1, spec["front_side_deg"], spec["front_pitch_deg"], spec["front_lux"], spec["front_color"]))
    for way, side, pitch, lux, color in lamps:
        if lux <= 0:
            continue
        li = bpy.data.lights.new("Contour", "SUN")
        li.energy, li.color, li.angle, li.use_shadow = lux, linear(color), .02, False
        o = bpy.data.objects.new("Contour", li)
        a, e = -math.radians(side), math.radians(pitch)   # lacet d'Unreal : sens des aiguilles d'une montre
        d = Vector((flat.x * math.cos(a) - flat.y * math.sin(a), flat.x * math.sin(a) + flat.y * math.cos(a), 0)) * (way * math.cos(e)) - Vector((0, 0, math.sin(e)))
        o.rotation_euler = d.to_track_quat("-Z", "Y").to_euler()
        o.light_linking.receiver_collection = cast
        bpy.context.scene.collection.objects.link(o)


def fixed_lights(cast, star, fill_lux, key_lux, linear):
    """Contre-lumière et appoint fixes des personnages (BSArenaStage::SpawnCharacterFill). star : sens de la lumière de l'astre."""
    common = json.load(open(os.path.join(REPO, "unreal/BestSlayer/Data/presentation.json"), encoding="utf-8"))["character_fill"]
    flat, e = Vector((star[0], star[1], 0)).normalized(), math.radians(common["pitch_deg"])
    for way, lux in ((-1, fill_lux if fill_lux >= 0 else common["lux"]), (1, key_lux)):
        li = bpy.data.lights.new("Personnages", "SUN")
        li.energy, li.color, li.angle, li.use_shadow = max(lux, 0), linear(common["color"]), .01, False
        o = bpy.data.objects.new("Personnages", li)
        o.rotation_euler = (flat * way * math.cos(e) + Vector((0, 0, math.sin(e)))).to_track_quat("-Z", "Y").to_euler()
        o.light_linking.receiver_collection = cast
        bpy.context.scene.collection.objects.link(o)


def _lab(picture):
    linear = np.where(picture <= .04045, picture / 12.92, ((picture + .055) / 1.055) ** 2.4)
    xyz = linear @ np.array([[.4124, .2126, .0193], [.3576, .7152, .1192], [.1805, .0722, .9505]]) / (.9505, 1, 1.089)
    f = np.where(xyz > .008856, np.cbrt(xyz), 7.787 * xyz + 16 / 116)
    return np.stack([116 * f[..., 1] - 16, 500 * (f[..., 0] - f[..., 1]), 200 * (f[..., 1] - f[..., 2])], -1)


def measure(picture, index):
    """picture : H × W × 3 affichée (0 à 1) ; index : numéro de figurant par pixel."""
    from scipy.ndimage import binary_dilation, binary_erosion, find_objects, gaussian_filter
    w = np.array([.2126, .7152, .0722])
    shown = picture @ w
    light = np.where(picture <= .04045, picture / 12.92, ((picture + .055) / 1.055) ** 2.4) @ w
    index = np.rint(index).astype(int)
    lab = _lab(picture)
    out = {"noir": float((shown < RULES["dark_below"]).mean()), "moyenne": float(shown.mean()), "brule": float((shown > .97).mean()), "ennemis": []}
    boxes = find_objects(np.maximum(index, 0), max_label=max(int(index.max()), 0))
    px = picture.shape[1] / 960
    for k, box in enumerate(boxes, 1):
        if k < 2 or box is None:
            continue
        grow = int(6 * px) + 2
        y, x = (slice(max(b.start - grow, 0), b.stop + grow) for b in box)
        me, L = index[y, x] == k, light[y, x]
        if me.sum() < RULES["min_pixels"] * px * px:
            continue   # trop loin ou trop caché pour compter
        behind = binary_dilation(me, iterations=max(int(5 * px), 2)) & (index[y, x] == 0)
        if behind.sum() < 12:
            continue
        rim = me & ~binary_erosion(me, iterations=max(int(2 * px), 1))
        back, body, edge = L[behind].mean() + 1e-4, L[me].mean() + 1e-4, np.sort(L[rim])[-max(rim.sum() // 4, 1):].mean() + 1e-4
        ratio, line = body / back, edge / back
        # chaque pixel du contour contre la couleur du décor à cet endroit ; un bord caché par un autre personnage ne compte pas
        mask = (index[y, x] == 0).astype(float)
        weight = gaussian_filter(mask, 4 * px)
        local = np.stack([gaussian_filter(lab[y, x][..., c] * mask, 4 * px) for c in range(3)], -1) / np.maximum(weight, 1e-6)[..., None]
        band = me & ~binary_erosion(me, iterations=max(round(4 * px), 1)) & (weight > .12)
        cut = float((np.linalg.norm(lab[y, x] - local, axis=-1)[band] >= RULES["color_gap"]).mean()) if band.any() else 0.0
        bright = ratio >= RULES["body_ratio"] or ratio <= 1 / RULES["body_ratio"]
        ok = bright or line >= RULES["edge_ratio"] or cut >= RULES["color_share"]
        out["ennemis"].append({"id": k, "corps": round(float(ratio), 2), "lisere": round(float(line), 2), "contour": round(cut, 2), "clair": bool(bright), "ok": bool(ok)})
    seen = out["ennemis"]
    out["vus"], out["detaches"] = len(seen), sum(e["ok"] for e in seen)
    out["deux_fois"] = sum(e["clair"] for e in seen)
    out["corps_median"] = float(np.median([e["corps"] for e in seen])) if seen else 0
    out["tenu"] = out["noir"] <= RULES["dark_share"] and out["detaches"] >= RULES["detached_share"] * out["vus"]
    return out


def tell(name, m):
    return "{} : noirs {:.1%}, moyenne {:.3f}, brûlé {:.1%}, ennemis détachés {}/{} (corps/sol médian {:.2f}) {}".format(
        name, m["noir"], m["moyenne"], m["brule"], m["detaches"], m["vus"], m["corps_median"], "OK" if m["tenu"] else "HORS RÈGLE")


def record(path, name, m):
    """Ajoute la mesure au relevé JSON du dossier."""
    book = json.load(open(path, encoding="utf-8")) if os.path.exists(path) else {}
    book[name] = m
    with open(path, "w", encoding="utf-8") as f:
        json.dump(book, f, ensure_ascii=False, indent=1)
