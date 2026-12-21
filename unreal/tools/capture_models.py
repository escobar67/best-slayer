"""Planche de contrôle des 5 modèles importés, rendue par Unreal (Lumen, vraie carte graphique).

Lancer l'éditeur complet (pas le commandlet : il faut le rendu) :
  UnrealEditor.exe "<abs>/BestSlayer.uproject" -ExecutePythonScript="<abs>/unreal/tools/capture_models.py"
L'éditeur s'ouvre, monte une scène temporaire (sol mat sombre, soleil, ciel), y pose les modèles **à leur échelle de
jeu** (models.json > game_scale) en pose de repos, prend les captures puis se ferme. Sorties dans
BestSlayer/Saved/Captures/modeles/ :
- alignement.png : les 5 côte à côte, de face, à hauteur d'homme (échelle relative, pivots au sol) ;
- camera-jeu.png : Fantassin au centre, Faucheur / Tank / Pétard autour, vue de la caméra à l'épaule (hero_controller.json) ;
- boss.png : Fantassin face au Contremaître, même caméra reculée ;
- profil.png : les 5 de profil (sens de marche, pivot).
Rien n'est enregistré : la scène est jetée à la fermeture.
"""
import json
import math
import os

import unreal

TOOLS = os.path.dirname(os.path.abspath(__file__))
PROJECT = os.path.normpath(os.path.join(TOOLS, "..", "BestSlayer"))
DATA = os.path.normpath(os.path.join(TOOLS, "..", "..", "assets", "data"))
OUT = os.path.join(PROJECT, "Saved", "Captures", "modeles")
IDLE = {"fantassin": "ual__Sword_Idle", "contremaitre": "idle"}
WIDTH, HEIGHT = 1920, 1080
# Frames d'attente avant chaque capture (Lumen et streaming des textures doivent se poser) et entre deux captures.
WARMUP_FRAMES = 240
SHOT_FRAMES = 90

actors = []


def spawn(cls, location, rotation=unreal.Rotator(0, 0, 0)):
    actor = unreal.EditorLevelLibrary.spawn_actor_from_class(cls, location, rotation)
    actors.append(actor)
    return actor


def setup_stage():
    sun = spawn(unreal.DirectionalLight, unreal.Vector(0, 0, 1000), unreal.Rotator(roll=0, pitch=-40, yaw=-130))
    sun.light_component.set_editor_property("intensity", 6.0)
    sun.light_component.set_light_color(unreal.LinearColor(1.0, 0.9, 0.8, 1))
    sun.light_component.set_editor_property("atmosphere_sun_light", True)
    spawn(unreal.SkyAtmosphere, unreal.Vector(0, 0, 0))
    sky = spawn(unreal.SkyLight, unreal.Vector(0, 0, 500))
    sky.light_component.set_editor_property("real_time_capture", True)
    sky.light_component.set_editor_property("intensity", 0.6)
    spawn(unreal.ExponentialHeightFog, unreal.Vector(0, 0, 0))
    floor = spawn(unreal.StaticMeshActor, unreal.Vector(0, 0, -5))
    floor.static_mesh_component.set_static_mesh(unreal.load_asset("/Engine/BasicShapes/Cube"))
    floor.set_actor_scale3d(unreal.Vector(80, 80, 0.1))
    floor.static_mesh_component.set_material(0, unreal.load_asset("/Engine/BasicShapes/BasicShapeMaterial"))
    post = spawn(unreal.PostProcessVolume, unreal.Vector(0, 0, 0))
    post.set_editor_property("unbound", True)
    settings = post.get_editor_property("settings")
    settings.set_editor_property("override_auto_exposure_method", True)
    settings.set_editor_property("auto_exposure_method", unreal.AutoExposureMethod.AEM_MANUAL)
    settings.set_editor_property("override_auto_exposure_bias", True)
    settings.set_editor_property("auto_exposure_bias", 10.0)
    post.set_editor_property("settings", settings)


def game_scale(model):
    return float(model["game_scale"]["value_at_export"])


def place(model, location, yaw):
    folder, name = os.path.split(model["path"])
    root = "/Game/BestSlayer/Models/{}/{}".format(folder, name)
    meshes = [unreal.load_asset(str(p)) for p in unreal.EditorAssetLibrary.list_assets(root, recursive=True, include_folder=False)]
    mesh = next((m for m in meshes if isinstance(m, unreal.SkeletalMesh)), None)
    if mesh is None:
        unreal.log_warning("Best Slayer : pas de SkeletalMesh pour " + model["id"])
        return None
    actor = spawn(unreal.SkeletalMeshActor, location, unreal.Rotator(0, 0, yaw))
    comp = actor.skeletal_mesh_component
    comp.set_skeletal_mesh_asset(mesh) if hasattr(comp, "set_skeletal_mesh_asset") else comp.set_skeletal_mesh(mesh)
    actor.set_actor_scale3d(unreal.Vector(1, 1, 1) * game_scale(model))
    wanted = IDLE.get(model["id"], "idle")
    anim = next((m for m in meshes if isinstance(m, unreal.AnimSequence) and m.get_name().endswith(wanted)), None)
    if anim:
        comp.set_animation_mode(unreal.AnimationMode.ANIMATION_SINGLE_NODE)
        comp.override_animation_data(anim, True, True, 0.0, 1.0)
    return actor


def camera(location, target, fov=50.0):
    direction = target - location
    yaw = math.degrees(math.atan2(direction.y, direction.x))
    pitch = math.degrees(math.atan2(direction.z, math.hypot(direction.x, direction.y)))
    cam = spawn(unreal.CineCameraActor, location, unreal.Rotator(roll=0, pitch=pitch, yaw=yaw))
    cam.get_cine_camera_component().set_editor_property("current_focal_length", 36.0 / (2 * math.tan(math.radians(fov) / 2)))
    focus = cam.get_cine_camera_component().get_editor_property("focus_settings")
    focus.set_editor_property("focus_method", unreal.CameraFocusMethod.DISABLE)
    cam.get_cine_camera_component().set_editor_property("focus_settings", focus)
    return cam


def game_camera(hero, scale=1.0):
    """Œil et cible de la caméra à l'épaule du jeu (hero_controller.json > camera : distance, pivot_height,
    pitch_deg, shoulder_offset), héros regardant +X. `scale` recule la caméra (plan du boss)."""
    with open(os.path.join(DATA, "hero_controller.json"), encoding="utf-8") as f:
        cam = json.load(f)["camera"]
    dist = float(cam["distance"]) * 100.0 * scale
    pitch = math.radians(-float(cam["pitch_deg"]))
    pivot = hero + unreal.Vector(0, float(cam["shoulder_offset"]) * 100.0, float(cam["pivot_height"]) * 100.0)
    eye = pivot + unreal.Vector(-math.cos(pitch) * dist, 0, math.sin(pitch) * dist)
    return eye, pivot + unreal.Vector(100, 0, -math.tan(pitch) * 100)


def main():
    os.makedirs(OUT, exist_ok=True)
    level = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
    level.new_level("/Temp/BS_CaptureModeles")
    setup_stage()
    models = {m["id"]: m for m in json.load(open(os.path.join(TOOLS, "models.json"), encoding="utf-8"))["models"]}

    shots = []
    # 1. Alignement : yaw 0 pour tous (même orientation d'import) ; caméra de face en -X, puis de profil en -Y.
    #    Le sens d'import (avant glTF +Z → axe Unreal) se lit sur ces deux images.
    ys = {"petard": -500, "fantassin": -250, "faucheur": 0, "tank": 250, "contremaitre": 1300}
    for mid, y in ys.items():
        place(models[mid], unreal.Vector(0, y, 0), 0)
    center = unreal.Vector(0, 400, 420)
    shots.append(("alignement.png", camera(center + unreal.Vector(-3200, 0, 0), center, 45)))
    # Même rangée, mais alignée sur X (à 20 m), vue de côté : les modèles ne se masquent pas.
    for mid, y in ys.items():
        place(models[mid], unreal.Vector(y, -2000, 0), 0)
    shots.append(("profil.png", camera(unreal.Vector(400, -5200, 420), unreal.Vector(400, -2000, 420), 45)))

    # 2. Groupe vu de la caméra de jeu, à 40 m de l'alignement.
    base = unreal.Vector(4000, 0, 0)
    place(models["fantassin"], base, 0)
    for i, (mid, angle, r) in enumerate([("faucheur", 40, 280), ("tank", -35, 330), ("petard", 120, 240), ("faucheur", -110, 300)]):
        a = math.radians(angle)
        place(models[mid], base + unreal.Vector(math.cos(a) * r, math.sin(a) * r, 0), angle + 180)
    eye, target = game_camera(base)
    shots.append(("camera-jeu.png", camera(eye, target, 70)))

    # 3. Boss : le Contremaître à son échelle de jeu face au Fantassin.
    boss_base = unreal.Vector(8000, 0, 0)
    place(models["fantassin"], boss_base, 0)
    place(models["contremaitre"], boss_base + unreal.Vector(700, 0, 0), 180)
    eye, target = game_camera(boss_base, 1.6)
    shots.append(("boss.png", camera(eye, target + unreal.Vector(0, 0, 250), 70)))

    state = {"frame": 0, "index": 0}

    def tick(_delta):
        state["frame"] += 1
        if state["index"] < len(shots):
            wait = WARMUP_FRAMES if state["index"] == 0 else SHOT_FRAMES
            if state["frame"] >= wait:
                name, cam = shots[state["index"]]
                unreal.AutomationLibrary.take_high_res_screenshot(WIDTH, HEIGHT, os.path.join(OUT, name), cam)
                unreal.log("Best Slayer : capture " + name)
                state["index"] += 1
                state["frame"] = 0
        elif state["frame"] > SHOT_FRAMES:
            unreal.unregister_slate_post_tick_callback(handle)
            unreal.log("Best Slayer : captures écrites dans " + OUT)
            unreal.SystemLibrary.quit_editor()

    handle = unreal.register_slate_post_tick_callback(tick)


main()
