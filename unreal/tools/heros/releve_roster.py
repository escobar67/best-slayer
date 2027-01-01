"""Relevé des gestes joués par le jeu pour Sévère, Demain-9 et Brèche.

Mesures, Python ordinaire (numpy) :
  python unreal/tools/heros/releve_roster.py mesures <SourceArt/characters> <sortie.json>
Images fixes, dans l'éditeur (fenêtre, scène temporaire jamais enregistrée) :
  BS_ROSTER_SORTIE=<dossier> UnrealEditor.exe <BestSlayer.uproject> -NoLiveCoding -ExecCmds="py <abs>/releve_roster.py"
Planches, Python ordinaire (Pillow) :
  python unreal/tools/heros/releve_roster.py planches <dossier> <mesures.json> <production/qa/evidence/animations-roster>
Les gestes et modèles sont ceux du projet : aucun pack n'est lu ici.
"""
import json
import os
import struct
import sys

HEROES = ("severe", "demain_9", "breche")
HERE = os.path.dirname(os.path.abspath(__file__))
DATA = os.path.normpath(os.path.join(HERE, "..", "..", "BestSlayer", "Data"))
STEPS = (0.0, 0.2, 0.4, 0.6, 0.8, 1.0)
SKIP = ("run_speed_ref_ms", "hold_from", "hold_s", "hover_from", "charge_pose")


def load(path):
    with open(path, encoding="utf-8") as handle:
        return json.load(handle)


def played(hero):
    """[(moment du jeu, geste)] : presentation.json > models > <héros> > hero_clips."""
    rows = []
    for moment, clip in load(os.path.join(DATA, "presentation.json"))["models"][hero]["hero_clips"].items():
        if moment in SKIP or moment.startswith("_"):
            continue
        rows += [("{} {}".format(moment, i + 1), c) for i, c in enumerate(clip)] if isinstance(clip, list) else [(moment, clip)] if clip else []
    return rows


def measure(folder, out):
    import numpy as np
    kinds = {5126: ("f4", 4), 5123: ("u2", 2), 5121: ("u1", 1), 5125: ("u4", 4)}
    width = {"SCALAR": 1, "VEC3": 3, "VEC4": 4, "MAT4": 16}

    def turn(q, v):
        u = q[..., :3]
        return v + 2 * np.cross(u, np.cross(u, v) + q[..., 3:] * v)

    def mul(a, b):
        return np.concatenate([a[..., 3:] * b[..., :3] + b[..., 3:] * a[..., :3] + np.cross(a[..., :3], b[..., :3]),
                               a[..., 3:] * b[..., 3:] - (a[..., :3] * b[..., :3]).sum(-1, keepdims=True)], -1)

    def angle(a, b):
        c = (a * b).sum(-1) / np.maximum(np.linalg.norm(a, axis=-1) * np.linalg.norm(b, axis=-1), 1e-9)
        return np.degrees(np.arccos(np.clip(c, -1, 1)))

    report = {}
    for hero in HEROES:
        with open(os.path.join(folder, "chr_{}_tripo_jeu.glb".format(hero)), "rb") as handle:
            raw = handle.read()
        size = struct.unpack("<I", raw[12:16])[0]
        gltf, blob = json.loads(raw[20:20 + size]), raw[28 + size:]
        notes = load(os.path.join(folder, "chr_{}_tripo_jeu.clips.json".format(hero)))["clips"]
        holds = load(os.path.join(DATA, "presentation.json"))["models"][hero]["hero_clips"].get("hold_s", {})

        def read(index):
            a = gltf["accessors"][index]
            view = gltf["bufferViews"][a["bufferView"]]
            kind, bytes_ = kinds[a["componentType"]]
            n = width[a["type"]]
            start = view.get("byteOffset", 0) + a.get("byteOffset", 0)
            step = view.get("byteStride", n * bytes_)
            got = np.ndarray((a["count"], n), "<" + kind, blob, start, (step, bytes_)).astype(float)
            return got / {5121: 255, 5123: 65535}.get(a["componentType"], 1) if a.get("normalized") else got

        nodes, parent = gltf["nodes"], {}
        for i, node in enumerate(nodes):
            for child in node.get("children", []):
                parent[child] = i
        order = []

        def visit(i):
            order.append(i)
            for child in nodes[i].get("children", []):
                visit(child)
        for i in range(len(nodes)):
            if i not in parent:
                visit(i)
        name = {node.get("name", ""): i for i, node in enumerate(nodes)}
        anims = {a["name"]: a for a in gltf["animations"]}

        def world(anim, times):
            moved = {}
            for channel in anim["channels"] if anim else []:
                s = anim["samplers"][channel["sampler"]]
                t, v = read(s["input"])[:, 0], read(s["output"])
                if s.get("interpolation") == "CUBICSPLINE":
                    v = v[1::3]
                k = np.clip(np.searchsorted(t, times, "right") - 1, 0, max(len(t) - 2, 0))
                j = np.minimum(k + 1, len(t) - 1)
                w = np.clip((times - t[k]) / np.maximum(t[j] - t[k], 1e-9), 0, 1)[:, None] * (s.get("interpolation") != "STEP")
                a, b = v[k], v[j]
                path = channel["target"]["path"]
                if path == "rotation":
                    b = np.where((a * b).sum(1, keepdims=True) < 0, -b, b)
                got = a * (1 - w) + b * w
                moved[channel["target"]["node"], path] = got / np.linalg.norm(got, axis=1, keepdims=True) if path == "rotation" else got
            pos, rot, sca = {}, {}, {}
            for i in order:
                node = nodes[i]
                p = moved.get((i, "translation"), np.broadcast_to(np.array(node.get("translation", [0, 0, 0.0])), (len(times), 3)))
                q = moved.get((i, "rotation"), np.broadcast_to(np.array(node.get("rotation", [0, 0, 0, 1.0])), (len(times), 4)))
                s = np.broadcast_to(np.array(node.get("scale", [1, 1, 1.0])), (len(times), 3))
                if i in parent:
                    u = parent[i]
                    p, q, s = pos[u] + turn(rot[u], p * sca[u]), mul(rot[u], q), sca[u] * s
                pos[i], rot[i], sca[i] = p, q, s
            return {n: pos[i] * 100 for n, i in name.items() if n.startswith("mixamorig_")}

        m = "mixamorig_"
        rest = world(None, np.zeros(1))
        ground = min(rest[m + s + "ToeBase"][0, 1] for s in ("Left", "Right"))
        idle = None
        rows, hero_bones = [], [n for n in name if n.startswith(m)]
        for moment, clip in played(hero):
            anim = anims.get(clip)
            if not anim:
                rows.append({"moment": moment, "geste": clip, "absent_du_glb": True})
                continue
            length = max(gltf["accessors"][s["input"]]["max"][0] for s in anim["samplers"])
            n = max(int(round(length * 60)), 1)
            p = world(anim, np.arange(n + 1) / 60)
            idle = idle or {k: v[:1] for k, v in p.items()}
            body = [m + b for b in ("Hips", "Spine2", "Head", "LeftHand", "RightHand", "LeftFoot", "RightFoot", "LeftForeArm", "RightForeArm")]
            rel = np.stack([p[b] for b in body], 1)
            speed = np.linalg.norm(np.diff(rel, axis=0), axis=2) * 60 if n > 1 else np.zeros((1, len(body)))
            jump = np.linalg.norm(np.diff(rel, 2, axis=0), axis=2) if n > 2 else np.zeros((1, len(body)))
            still = speed.max(1) < 12
            run = best = 0
            for one in still:
                run = run + 1 if one else 0
                best = max(best, run)
            joint = lambda a, b, c: 180 - angle(p[m + a] - p[m + b], p[m + c] - p[m + b])
            bend = {s: 180 - joint(s + "ForeArm", s + "Hand", s + "HandMiddle1") for s in ("Left", "Right")}
            meta = notes.get(clip, {})
            toes = np.stack([p[m + s + "ToeBase"] for s in ("Left", "Right")], 1)
            low = toes[..., 1] - ground
            slide = np.where((low[1:] < 3) & (low[:-1] < 3), np.linalg.norm(np.diff(toes[..., [0, 2]], axis=0), axis=2), 0).sum(0)
            rows.append({"moment": moment, "geste": clip, "duree_s": round(length, 3), "tenu_s": holds.get(moment), "boucle": meta.get("loop"),
                         "impact_s": round(meta["meta"]["impact"], 3) if meta.get("meta", {}).get("impact") else None,
                         "fige_max_s": round(best / 60, 2), "vitesse_main_max_ms": round(float(speed[:, 3:5].max()) / 100, 1),
                         "secousse_max_cm": round(float(jump.max()), 1), "secousse_os": body[int(jump.max(0).argmax())][len(m):],
                         "poignet_max_deg": {s: int(180 - bend[s].min()) for s in bend}, "coude_max_deg": {s: int(joint(s + "Arm", s + "ForeArm", s + "Hand").max()) for s in bend},
                         "genou_max_deg": {s: int(joint(s + "UpLeg", s + "Leg", s + "Foot").max()) for s in bend},
                         "orteil_bas_cm": round(float(low.min()), 1), "orteil_haut_min_cm": round(float(low.min(1).max()), 1), "glisse_pieds_cm": [int(x) for x in slide],
                         "bassin_course_cm": [int(x) for x in np.ptp(p[m + "Hips"], axis=0)],
                         "boucle_ecart_cm": round(float(np.linalg.norm(rel[0] - rel[-1], axis=1).max()), 1),
                         "fin_vers_attente_cm": round(float(max(np.linalg.norm(p[b][-1] - idle[b][0]) for b in body)), 0)})
        report[hero] = {"os_total": len(gltf["skins"][0]["joints"]), "os_mixamorig": len(hero_bones),
                        "os_de_tissu": sorted({n.rsplit("_", 1)[0] for n in (nodes[j]["name"] for j in gltf["skins"][0]["joints"]) if not n.startswith(m)}),
                        "stature_cm": round(float(rest[m + "HeadTop_End"][0, 1] - ground), 1), "gestes": rows}
    with open(out, "w", encoding="utf-8", newline="\n") as handle:
        json.dump(report, handle, ensure_ascii=False, indent=1)
    for hero, r in report.items():
        print("==", hero, {k: v for k, v in r.items() if k != "gestes"})
        for g in r["gestes"]:
            print("  ", " ".join("{}={}".format(k, v) for k, v in g.items()))


def sheets(folder, notes, target):
    from PIL import Image, ImageDraw, ImageFont
    font = ImageFont.truetype("arial.ttf", 17)
    data = load(notes)
    for hero in HEROES:
        rows = [g for g in data[hero]["gestes"] if os.path.exists(os.path.join(folder, "{}__{}__dos.png".format(hero, g["geste"])))]
        for part in range(0, len(rows), 8):
            some, cells = rows[part:part + 8], []
            for g in some:
                strip = []
                for view in ("dos", "face"):
                    with Image.open(os.path.join(folder, "{}__{}__{}.png".format(hero, g["geste"], view))) as shot:
                        # Six poses découpées puis rangées de gauche à droite dans l'ordre du temps, y compris de face
                        shot, line = shot.convert("RGB"), Image.new("RGB", (6 * 232, 340))
                        for k in range(6):
                            x = 750 + (k - 2.5) * 236 - 116
                            line.paste(shot.crop((int(x), 30, int(x) + 232, 370)), ((k if view == "dos" else 5 - k) * 232, 0))
                        strip.append(line.resize((1000, 1000 * 340 // 1392), Image.LANCZOS))
                cells.append(strip)
            h = cells[0][0].height
            sheet = Image.new("RGB", (2000, len(some) * (h + 22)), (20, 30, 34))
            draw = ImageDraw.Draw(sheet)
            for r, (g, strip) in enumerate(zip(some, cells)):
                draw.text((6, r * (h + 22) + 1), "{} : {}   {:.2f} s, images à 0, 20, 40, 60, 80 et 100 %   (de dos, puis de face)".format(g["moment"], g["geste"], g["duree_s"]), font=font, fill="white")
                for c, one in enumerate(strip):
                    sheet.paste(one, (c * 1000, r * (h + 22) + 22))
            path = os.path.join(target, "{}-{}.jpg".format(hero.replace("_", "-"), part // 8 + 1))
            for quality in range(84, 40, -6):
                sheet.save(path, quality=quality)
                if os.path.getsize(path) < 700000:
                    break
            print(path, os.path.getsize(path) // 1000, "Ko")


def shoot():
    import time

    import unreal
    with open(os.path.join(HERE, "..", "capture_models.py"), encoding="utf-8") as handle:
        head = handle.read().rpartition("\ntry:\n    main()")[0]
    kit = {"__file__": os.path.join(HERE, "..", "capture_models.py"), "__name__": "capture_models"}
    os.environ["BS_CAPTURE_SIZE"] = "1500x380"
    exec(compile(head, "capture_models.py", "exec"), kit)
    out = os.environ["BS_ROSTER_SORTIE"].replace("\\", "/")
    os.makedirs(out, exist_ok=True)
    level = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
    if not level.new_level("/Temp/BS_Roster_{}".format(int(time.time())), False):
        raise RuntimeError("scène de capture non créée")
    for actor in unreal.get_editor_subsystem(unreal.EditorActorSubsystem).get_all_level_actors():
        if not isinstance(actor, (unreal.WorldSettings, unreal.WorldDataLayers)):
            actor.destroy_actor()
    kit["setup_stage"]()
    # Éclairage neutre du relevé : ni ciel ni brume, une lumière par côté pour lire les poses sombres
    for actor in list(kit["actors"]):
        if isinstance(actor, (unreal.SkyAtmosphere, unreal.ExponentialHeightFog, unreal.SkyLight, unreal.DirectionalLight)):
            kit["actors"].remove(actor)
            actor.destroy_actor()
    for pitch, yaw, lux, shadow in ((-60, 35, 14.0, True), (-30, 0, 14.0, False), (-30, 180, 14.0, False), (-20, 90, 7.0, False), (-20, 270, 7.0, False)):
        light = kit["spawn"](unreal.DirectionalLight, unreal.Vector(0, 0, 1000), unreal.Rotator(roll=0, pitch=pitch, yaw=yaw)).light_component
        light.set_editor_property("intensity", lux)
        light.set_editor_property("cast_shadows", shadow)
    models = {m["id"]: m for m in load(os.path.join(HERE, "..", "models.json"))["models"]}
    jobs = [(hero, clip) for hero in HEROES for clip in dict.fromkeys(c for _, c in played(hero))]
    gap, state = 210.0, {"job": 0, "frame": 0, "hero": None, "since": 0.0, "team": [], "cams": []}
    world = unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem).get_editor_world()

    def prepare(hero, clip):
        fresh = state["hero"] != hero
        if fresh:
            for actor in state["team"]:
                kit["actors"].remove(actor)
                actor.destroy_actor()
            state["team"] = [kit["place"](models[hero], unreal.Vector(0, (i - 2.5) * gap, 0), 0) for i in range(len(STEPS))]
            state["hero"] = hero
        folder, name = os.path.split(models[hero]["path"])
        anim = unreal.load_asset("/Game/BestSlayer/Models/{}/{}/Animations/{}".format(folder, name, clip))
        if not anim:
            unreal.log_warning("BS roster : geste absent {} {}".format(hero, clip))
            return False
        for share, actor in zip(STEPS, state["team"]):
            comp = actor.skeletal_mesh_component
            comp.play_animation(anim, False)
            comp.set_position(min(share, 0.999) * anim.get_play_length(), False)
            comp.set_play_rate(0.0)
        state["since"] = time.time() + (45.0 if state["job"] == 0 else 8.0 if fresh else 0.0)
        return True

    def tick(_delta):
        try:
            if state["job"] >= len(jobs):
                unreal.unregister_slate_post_tick_callback(handle)
                unreal.log_warning("BS roster : images écrites")
                unreal.SystemLibrary.quit_editor()
                return
            hero, clip = jobs[state["job"]]
            if not state["cams"]:
                eye = lambda x, y: kit["camera"](unreal.Vector(x, y, 330), unreal.Vector(0, 0, 95), 44)
                state["cams"] = [("dos", eye(-1650, 0)), ("face", eye(1650, 0))]
            if state["frame"] == 0 and not prepare(hero, clip):
                state["job"] += 1
                return
            state["frame"] += 1
            if state["frame"] < 12 or time.time() < state["since"]:
                return
            for view, cam in state["cams"]:
                comp = cam.capture_component2d
                comp.capture_scene()
                unreal.RenderingLibrary.export_render_target(world, comp.get_editor_property("texture_target"), out, "{}__{}__{}.png".format(hero, clip, view))
            state["job"], state["frame"] = state["job"] + 1, 0
        except Exception:
            import traceback
            unreal.unregister_slate_post_tick_callback(handle)
            unreal.log_error("BS roster : ERREUR " + traceback.format_exc())
            unreal.SystemLibrary.quit_editor()

    handle = unreal.register_slate_post_tick_callback(tick)


if len(sys.argv) > 1 and sys.argv[1] == "mesures":
    measure(*sys.argv[2:4])
elif len(sys.argv) > 1 and sys.argv[1] == "planches":
    sheets(*sys.argv[2:5])
else:
    shoot()
