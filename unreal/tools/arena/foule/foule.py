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

from empreinte import stamp

HERE = os.path.dirname(os.path.abspath(__file__))
REPO = os.path.normpath(os.path.join(HERE, "..", "..", "..", ".."))
RULES = json.load(open(os.path.join(HERE, "foule.json"), encoding="utf-8"))
HERO_GLB = os.path.expanduser("~/.cache/best-slayer/chr_fantassin_tripo_jeu.glb")
TROPHY = json.load(open(os.path.join(REPO, "unreal/BestSlayer/Data/trophees_elite.json"), encoding="utf-8"))

# vue : position du héros (x, z de Godot, m), lacet du regard (0 = nord, 90 = est)
VIEWS = {"centre": ((0, 9), 0), "coin_ne": ((5, -5), 45), "coin_se": ((5, 5), 135), "coin_so": ((-5, 5), 225), "coin_no": ((-5, -5), 315), "sud": ((0, -9), 180)}
PITCH = -10.0


def camera(hero, yaw, pitch=PITCH):
    """Caméra de jeu : champ 102° en largeur, pivot 1,6 m, recul 3,9 m, épaule 1,1 m."""
    a, p = math.radians(yaw), math.radians(pitch)
    fwd, right = Vector((math.cos(a), -math.sin(a), 0)), Vector((-math.sin(a), -math.cos(a), 0))
    look = fwd * math.cos(p) + Vector((0, 0, math.sin(p)))
    return Vector((-hero[1], -hero[0], 1.6)) + right * 1.1 - look * 3.9, look, right


def _bounds(meshes):
    low, high = 1e9, -1e9
    for me in meshes:
        z = np.empty(len(me.vertices) * 3, "f")
        me.vertices.foreach_get("co", z)
        low, high = min(low, z[2::3].min()), max(high, z[2::3].max())
    return low, high


def _trophy(kind):
    """Armes plantées dans le dos d'un Élite de ce type (trophees_elite.json), au repère de leur ancrage."""
    before = set(bpy.data.objects)
    bpy.ops.import_scene.gltf(filepath=os.path.join(REPO, "unreal/tools/props", os.path.basename(TROPHY["types"][kind].get("mesh", TROPHY["mesh"]))))
    got = [o for o in bpy.data.objects if o not in before]
    out = []
    for o in got:
        if o.type == "MESH":
            o.data.transform(o.matrix_world)
            out.append(o.data)
    for o in got:
        bpy.data.objects.remove(o)
    return out


def _import(path, clip, frame, bone="", rest_m=0.0):
    """Maillages du GLB figés sur une image d'un clip, au repère du modèle ; hauteur ramenée à 1. Rend aussi, pour un Élite, le
    repère porté par l'os `bone` : des mètres du jeu au repos vers ce même modèle ; rest_m : sa hauteur au repos dans le jeu."""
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
    if rig and not action:
        raise SystemExit("clip {} absent de {} ({})".format(clip, path, [a.name for a in mine]))
    dg = bpy.context.evaluated_depsgraph_get()
    skins = [o for o in got if o.type == "MESH" and not o.name.startswith("Icosphere")]

    def baked():
        out = []
        for o in skins:
            e = o.evaluated_get(dg)
            out.append(bpy.data.meshes.new_from_object(e))
            out[-1].transform(e.matrix_world)
        return out
    out, hold = baked(), None
    low, high = _bounds(out)
    if bone:
        joint = rig.pose.bones.get(bone) or rig.pose.bones[bone.replace("mixamorig:", "mixamorig_")]
        moved = rig.matrix_world @ joint.matrix @ joint.bone.matrix_local.inverted() @ rig.matrix_world.inverted()
        rig.data.pose_position = "REST"
        dg.update()
        rest = baked()
        foot, top = _bounds(rest)
        for me in rest:
            bpy.data.meshes.remove(me)
        hold = Matrix.Scale(1 / (high - low), 4) @ Matrix.Translation((0, 0, -low)) @ moved @ Matrix.Translation((0, 0, foot)) @ Matrix.Scale((top - foot) / rest_m, 4)
    for o in got:
        bpy.data.objects.remove(o)
    for me in out:
        me.transform(Matrix.Scale(1 / (high - low), 4) @ Matrix.Translation((0, 0, -low)))
    return out, hold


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
    # Élites : le premier de chaque type demandé, à distance de combat (6 à 14 m), là où le joueur doit les trier
    far = lambda q: math.hypot(q[1][0] - hero[0], q[1][1] - hero[1])
    for kind in RULES["elites"]:
        own = [i for i, q in enumerate(out) if q[0] == kind]
        if own:
            i = min(own, key=lambda i: abs(far(out[i]) - 9))
            out[i] = (kind + "+",) + out[i][1:]
    return hero, yaw, boss, out


class Crowd:
    """Figurants de la scène courante. `cast` : collection des seuls personnages, pour les lumières du canal 1."""

    def __init__(self, half, radius=None, boss="contremaitre"):
        self.half, self.radius, self.cache, self.live = half, radius, {}, []
        self.cast = bpy.data.collections.get("Figurants") or bpy.data.collections.new("Figurants")
        self.dark = bpy.data.collections.get("Figurants sombres") or bpy.data.collections.new("Figurants sombres")
        self.boss, self.grooves, self.who = RULES["boss"][boss], {}, {}

    def _put(self, z, key, path, clip, frame, height, at, face, index, elite=""):
        kind = key.rstrip("01+")
        if key not in self.cache:
            self.cache[key] = _import(path, clip, frame, TROPHY["types"][kind]["bone"] if elite else "", RULES["height_m"].get(kind, 0))
        x, y = -at[1], -at[0]
        T = Matrix.Translation((x, y, z)) @ Matrix.Rotation(math.radians(90 - face), 4, "Z") @ Matrix.Scale(height, 4)
        meshes, hold = self.cache[key]
        self.who[index] = kind + ("+" if elite else "")
        worn = [(me, T) for me in meshes]
        if elite:
            spot = TROPHY["types"][kind]
            pin = T @ hold @ Matrix.Translation(spot["at_m"]) @ Matrix.Rotation(-math.radians(spot["lean_deg"]), 4, "X") @ Matrix.Scale(spot["size"], 4)
            worn += [(me, pin) for me in self._armory(kind, elite)]
        for me, at_world in worn:
            o = bpy.data.objects.new("Fig_" + key, me)
            o.matrix_world, o.pass_index = at_world, index
            bpy.context.scene.collection.objects.link(o)
            self.cast.objects.link(o)
            if kind in SHARED["sombres"]["types"]:
                self.dark.objects.link(o)
            self.live.append(o)

    def _armory(self, kind, color):
        """Trophées dont les gouttières luisent de la couleur de l'affixe."""
        if (kind, color) not in self.grooves:
            self.grooves[kind, color] = _trophy(kind)
            for me in self.grooves[kind, color]:
                for m in me.materials:
                    if "lueur" in m.name:
                        n = m.node_tree.nodes["Principled BSDF"]
                        for l in list(n.inputs["Emission Color"].links):
                            m.node_tree.links.remove(l)
                        c = [int(color[k:k + 2], 16) / 255 for k in (1, 3, 5)]
                        n.inputs["Emission Color"].default_value = [v / 12.92 if v <= .04045 else ((v + .055) / 1.055) ** 2.4 for v in c] + [1]
                        n.inputs["Emission Strength"].default_value = TROPHY["glow"]
        return self.grooves[kind, color]

    def show(self, view, foes=True):
        for o in self.live:
            bpy.data.objects.remove(o)
        self.live, self.who = [], {}
        bpy.context.view_layer.update()
        hero, yaw, boss, others = places(view, self.half, self.radius)
        models = os.path.join(REPO, "assets", "models")
        if not os.path.exists(HERO_GLB):
            raise SystemExit("Fantassin du jeu absent : godot --headless --path . -s unreal/tools/export_fantassin_glb.gd -- " + HERO_GLB)
        plan = [("hero", HERO_GLB, "ual__Sword_Idle", 0, 1.86, hero, yaw, 1)]
        if foes:
            b = self.boss
            plan.append(("boss", os.path.join(models, "bosses", b["glb"]), b["clip"], .3, b["height_m"], boss, yaw + 165, 2))
            for i, (name, at, face, k, size) in enumerate(others):
                kind, elite = name.rstrip("+"), RULES["elites"][name[:-1]] if name.endswith("+") else ""
                clip, frame = (("move", .3), ("attack_windup", .7))[k]
                plan.append((name + str(k), model(kind), clip, frame, RULES["height_m"][kind] * size * (1.6 if elite else 1), at, face, 3 + i, elite))
        # le sol d'abord : pas de figurant debout sur un autre
        for z, p in [(ground(-p[5][1], -p[5][0]) + RULES["fly_m"].get(p[0].rstrip("01+"), 0), p) for p in plan]:
            self._put(z, *p)
        return hero, yaw


def model(kind):
    """GLB du jeu : importé dans le dépôt, fabriqué par nos outils, ou exporté de Godot dans le cache."""
    for path in (os.path.join(REPO, "unreal/tools/props/enm_{}_tripo_rig.glb"), os.path.join(REPO, "assets/models/enemies/enm_{}_tripo_rig.glb"), os.path.join(REPO, "unreal/tools/props/enm_{}.glb"), os.path.expanduser("~/.cache/best-slayer/enm_{}_jeu.glb")):
        if os.path.exists(path.format(kind)):
            return path.format(kind)
    raise SystemExit("{} absent : godot --headless --path . -s unreal/tools/export_enemy_shapes_glb.gd -- {} ~/.cache/best-slayer/enm_{}_jeu.glb".format(kind, kind, kind))


SHARED = json.load(open(os.path.join(REPO, "unreal/BestSlayer/Data/contour_personnages.json"), encoding="utf-8"))


def rim(map_id):
    """Réglage de la lumière des personnages d'une arène (Data/contour_personnages.json) ; vide si elle n'en a pas."""
    return {} if os.environ.get("BS_SANS_CONTOUR") else SHARED["arenes"].get(map_id, {})


def follow_lights(crowd, fwd, spec, linear):
    """Lumières de contour qui suivent la caméra (FBSCharacterRim) : personnages seuls, sans ombre. La dernière ne touche que les
    corps sombres. SetSpecularScale : une part de chaque contour n'a pas de reflet."""
    for o in [o for o in bpy.data.objects if o.name.startswith("Contour")]:
        bpy.data.objects.remove(o)
    if not spec:
        return
    flat = Vector((fwd[0], fwd[1], 0)).normalized()
    lamps = [(-1, side * spec["side_deg"], spec["pitch_deg"], spec["lux"] * k, spec["color"]) for side, k in ((1, 1), (-1, spec["second"]))]
    gloss = SHARED["reflet"]
    lamps = [(crowd.cast, *l[:3], l[3] * k, l[4], shine) for l in lamps for k, shine in ((gloss, True), (1 - gloss, False))]
    lamps.append((crowd.cast, 1, spec["front_side_deg"], spec["front_pitch_deg"], spec["front_lux"], spec["front_color"], True))
    gloss = SHARED["sombres"]["reflet"]
    lamps += [(crowd.dark, 1, spec["front_side_deg"], spec["front_pitch_deg"], spec.get("sombres_lux", 0) * k, spec["front_color"], shine) for k, shine in ((gloss, True), (1 - gloss, False))]
    for cast, way, side, pitch, lux, color, shine in lamps:
        if lux <= 0 or not cast.all_objects:   # une collection vide éclairerait tout
            continue
        li = bpy.data.lights.new("Contour", "SUN")
        li.energy, li.color, li.angle, li.use_shadow = lux, linear(color), .02, False
        o = bpy.data.objects.new("Contour", li)
        a, e = -math.radians(side), math.radians(pitch)   # lacet d'Unreal : sens des aiguilles d'une montre
        d = Vector((flat.x * math.cos(a) - flat.y * math.sin(a), flat.x * math.sin(a) + flat.y * math.cos(a), 0)) * (way * math.cos(e)) - Vector((0, 0, math.sin(e)))
        o.rotation_euler = d.to_track_quat("-Z", "Y").to_euler()
        o.light_linking.receiver_collection, o.visible_glossy = cast, shine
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


def measure(picture, index, albedo=None, who=None):
    """picture : H × W × 3 affichée (0 à 1) ; index : numéro de figurant par pixel ; albedo : couleur propre de la matière (linéaire),
    pour savoir si l'éclairage la couvre d'un reflet pâle ; who : type de chaque figurant."""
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
        if me.sum() < RULES["small_pixels"] * px * px:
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
        out["ennemis"].append({"id": k, "corps": round(float(ratio), 2), "lisere": round(float(line), 2), "contour": round(cut, 2), "clair": bool(bright), "ok": bool(ok),
                               "aire": int(me.sum() / px / px), "centre": [round((x.start + x.stop) / 2 / picture.shape[1], 3), round((y.start + y.stop) / 2 / picture.shape[0], 3)]})
        if albedo is not None:
            own = np.clip(albedo[y, x][me], 0, 1)
            own = _lab(np.where(own <= .0031308, own * 12.92, 1.055 * np.maximum(own, 1e-6) ** (1 / 2.4) - .055))[:, 0]
            now = lab[y, x][me][:, 0]
            # part du corps couverte d'un reflet pâle, bien plus clair que sa matière : du chrome, plus une couleur
            out["ennemis"][-1]["reflet"] = round(float(((now > RULES["glare_light"]) & (now > own + RULES["glare_over"])).mean()), 3)
        if who:
            out["ennemis"][-1]["type"] = who[k]   # « + » : Élite
    out["petits_vus"], out["deux_fois"] = len(out["ennemis"]), sum(e["clair"] for e in out["ennemis"])
    seen = [e for e in out["ennemis"] if e["aire"] >= RULES["min_pixels"]]
    out["vus"], out["detaches"] = len(seen), sum(e["ok"] for e in seen)
    out["corps_median"] = float(np.median([e["corps"] for e in seen])) if seen else 0
    out["reflet"] = float(np.mean([e.get("reflet", 0) for e in seen])) if seen else 0.0
    out["tenu"] = out["noir"] <= RULES["dark_share"] and out["detaches"] >= RULES["detached_share"] * out["vus"]
    return out


def backdrop(path, crowd, picture, position, index, eye, fwd, hero, yaw):
    """Fond d'une mêlée pour aaa-preview (BS_FOND) : image d'avant la courbe de tons, profondeur, sol libre, puis le héros et chaque
    ennemi. Repère d'Unreal en cm, y du côté droit. picture : H × W × 3 affichée ; position : H × W × 3 en mètres, repère de Blender."""
    h, w = picture.shape[:2]
    y = np.clip(picture, 0, .995).astype("f8") ** 2.2          # l'inverse exact de la courbe de vfx-preview/sheet.py
    a, b, c = 2.51 - 2.43 * y, .03 - .59 * y, -.14 * y
    scene = (-b + np.sqrt(b * b - 4 * a * c)) / (2 * a)
    depth = ((position - np.array(eye)) @ np.array(fwd)) * 100
    seen = np.abs(position).sum(-1) > 1e-6
    ground = seen & (np.rint(index) == 0) & (np.abs(position[..., 2]) < .25)
    flip = lambda v: (v[0] * 100, -v[1] * 100, v[2] * 100)
    turn = math.radians(yaw)
    foes = [(o.matrix_world.translation, o.pass_index) for o in crowd.live if o.pass_index > 1]
    spots = list({i: flip(at) for at, i in reversed(foes)}.items())
    with open(path, "wb") as f:
        np.array([w, h, len(spots)], "i4").tofile(f)
        np.array([*flip(eye), fwd[0], -fwd[1], fwd[2], -hero[1] * 100, hero[0] * 100, 0, math.cos(turn), math.sin(turn), 0], "f4").tofile(f)
        np.array([[*at, float(crowd.who[i].endswith("+"))] for i, at in spots], "f4").reshape(-1, 4).tofile(f)
        np.dstack([scene, np.where(seen, depth, 1e6), ground]).astype("f4").tofile(f)


def tell(name, m):
    return "{} : noirs {:.1%}, moyenne {:.3f}, brûlé {:.1%}, ennemis détachés {}/{}, deux fois plus clairs ou sombres {}/{} (corps/sol médian {:.2f}), reflets pâles {:.1%} {}".format(
        name, m["noir"], m["moyenne"], m["brule"], m["detaches"], m["vus"], m["deux_fois"], m["petits_vus"], m["corps_median"], m["reflet"], "OK" if m["tenu"] else "HORS RÈGLE")


def record(path, name, m):
    """Ajoute la mesure au relevé JSON du dossier, avec l'empreinte des réglages qui l'ont donnée (empreinte.py)."""
    m["reglages"] = stamp(name.split("_")[0])
    book = json.load(open(path, encoding="utf-8")) if os.path.exists(path) else {}
    book[name] = m
    with open(path, "w", encoding="utf-8") as f:
        json.dump(book, f, ensure_ascii=False, indent=1)
