"""Planche de contrôle des 6 modèles importés, rendue par Unreal (Lumen, vraie carte graphique).

Lancer l'éditeur complet (pas le commandlet : il faut le rendu) :
  UnrealEditor.exe "<abs>/BestSlayer.uproject" -NoLiveCoding -ExecCmds="py <abs>/unreal/tools/capture_models.py"
(-NoLiveCoding : sans lui, le Live Coding de cet éditeur bloque la compilation du même module dans un autre clone.)
Machine partagée ou GPU fragile (plantage DXGI_ERROR_DEVICE_REMOVED au chargement, constaté le 21/12/2026 pendant
la compilation du path tracing) : ajouter, sans changer DefaultEngine.ini,
  -dpcvars=r.RayTracing=0,r.PathTracing=0,r.Lumen.HardwareRayTracing=0,r.DynamicGlobalIlluminationMethod=0,r.ReflectionMethod=0,r.Shadow.Virtual.Enable=0,r.Nanite=0
et la variable d'environnement BS_CAPTURE_SIZE=1280x720.
(pas -ExecutePythonScript : en 5.9 il ferme l'éditeur dès la fin du script, avant toute image rendue.)
L'éditeur s'ouvre, monte une scène temporaire (sol mat sombre, soleil, ciel), y pose les modèles **à leur échelle de
jeu** (models.json > game_scale) en pose de repos, prend les captures puis se ferme. Sorties dans
BestSlayer/Saved/Captures/modeles/ :
- alignement.png : les 5 côte à côte, de face, à hauteur d'homme (échelle relative, pivots au sol) ;
- camera-jeu.png : Fantassin au centre, Faucheur / Tank / Pétard autour, vue de la caméra à l'épaule (hero_controller.json) ;
- boss.png : Fantassin face au Contremaître, même caméra reculée ;
- profil.png : les 5 de profil (sens de marche, pivot) ;
- heros.png : les 4 héros à leur taille de jeu (Demain-9, Fantassin, Sévère, Brèche) ;
- boss-tous.png : le Fantassin et les 4 boss à leur taille de jeu ;
- heros-profil.png, boss-profil.png : les mêmes de profil (sens d'import : le Rig des .tscn est tourné de 180°).
Rien n'est enregistré : la scène est jetée à la fermeture.
Sens d'import : les GLB arrivent face avant vers +Y d'Unreal (yaw 0), les 5 dans le même sens (profil.png). Le code
de jeu doit tourner le maillage de -90° (MESH_YAW_OFFSET) pour qu'un acteur regardant +X (avant Unreal) montre sa face.
Chaque plan est monté seul (les modèles du plan précédent sont retirés), au centre d'un grand sol.
"""
import json
import math
import os
import shutil
import time

import unreal

TOOLS = os.path.dirname(os.path.abspath(__file__))
PROJECT = os.path.normpath(os.path.join(TOOLS, "..", "BestSlayer"))
DATA = os.path.normpath(os.path.join(TOOLS, "..", "..", "assets", "data"))
OUT = os.path.join(PROJECT, "Saved", "Captures", "modeles")
# Repos de chaque héros = profil exporté (export_roster_glb.gd > .clips.json > profile.idle).
IDLE = {"fantassin": "ual__Sword_Idle", "contremaitre": "idle", "severe": "banque__Spell_Simple_Idle_Loop",
        "demain_9": "Idle_Loop", "breche": "Idle_Shield_Loop"}
ENEMY_ORDER = ["petard", "tireur", "fantassin", "faucheur", "tank", "contremaitre"]
# Gamme voulue (heroes/<id>.json > stature > _doc) : Brèche 2,06 > Sévère 1,98 > Fantassin 1,86 > Demain-9 1,76 m.
HERO_ORDER = ["demain_9", "fantassin", "severe", "breche"]
BOSS_ORDER = ["fantassin", "mere_crachat", "astrarique", "grand_recycleur", "contremaitre"]
# Taille des captures ; BS_CAPTURE_SIZE=1280x720 pour une machine chargée (GPU partagé, rendu allégé).
WIDTH, HEIGHT = (int(v) for v in os.environ.get("BS_CAPTURE_SIZE", "1920x1080").split("x"))
# Attente avant chaque capture : images ET secondes (Lumen, streaming des textures, et surtout la compilation des
# shaders à la première, sinon le damier par défaut remplace les matériaux).
WARMUP_FRAMES = 90
FIRST_WAIT_S = 40.0
WAIT_S = 6.0
# Les GLB importés regardent +Y d'Unreal (yaw 0) : yaw de l'acteur = cap voulu (0 = +X) + MESH_YAW_OFFSET.
MESH_YAW_OFFSET = -90.0

actors = []


# Mise en scène de contrôle (présentation seule) : albédo du sol et force du contre-jour.
FLOOR_ALBEDO = 0.04
RIM_INTENSITY = 2.5


def spawn(cls, location, rotation=None):
    rotation = rotation or unreal.Rotator(roll=0, pitch=0, yaw=0)
    actor = unreal.get_editor_subsystem(unreal.EditorActorSubsystem).spawn_actor_from_class(cls, location, rotation)
    actors.append(actor)
    return actor


def setup_stage():
    sun = spawn(unreal.DirectionalLight, unreal.Vector(0, 0, 1000), unreal.Rotator(roll=0, pitch=-35, yaw=35))
    sun.light_component.set_editor_property("intensity", 6.0)
    sun.light_component.set_light_color(unreal.LinearColor(1.0, 0.9, 0.8, 1))
    sun.light_component.set_editor_property("atmosphere_sun_light", True)
    spawn(unreal.SkyAtmosphere, unreal.Vector(0, 0, 0))
    sky = spawn(unreal.SkyLight, unreal.Vector(0, 0, 500))
    sky.light_component.set_editor_property("real_time_capture", True)
    sky.light_component.set_editor_property("intensity", 1.0)
    spawn(unreal.ExponentialHeightFog, unreal.Vector(0, 0, 0))
    floor = spawn(unreal.StaticMeshActor, unreal.Vector(0, 0, -5))
    floor.static_mesh_component.set_static_mesh(unreal.load_asset("/Engine/BasicShapes/Cube"))
    floor.set_actor_scale3d(unreal.Vector(300, 300, 0.1))
    floor.static_mesh_component.set_material(0, unreal.load_asset("/Engine/BasicShapes/BasicShapeMaterial"))
    # Sol de la DA (art-bible : centre sombre, mat, désaturé) : un sol blanc écrase les silhouettes sombres et
    # fausse la lecture des matières. Gris anthracite à 4 % de réflectance, rugosité forte.
    floor_mid = floor.static_mesh_component.create_dynamic_material_instance(0)
    if floor_mid:
        floor_mid.set_vector_parameter_value("Color", unreal.LinearColor(FLOOR_ALBEDO, FLOOR_ALBEDO, FLOOR_ALBEDO * 1.05, 1))
    # Contre-jour froid derrière les modèles (vu de la caméra de jeu) : détache les silhouettes sombres du sol,
    # comme le liseré du rendu Godot. Le soleil reste la lumière principale.
    rim = spawn(unreal.DirectionalLight, unreal.Vector(0, 0, 1000), unreal.Rotator(roll=0, pitch=-20, yaw=200))
    rim.light_component.set_editor_property("intensity", RIM_INTENSITY)
    rim.light_component.set_light_color(unreal.LinearColor(0.75, 0.85, 1.0, 1))
    rim.light_component.set_editor_property("cast_shadows", False)
    post = spawn(unreal.PostProcessVolume, unreal.Vector(0, 0, 0))
    post.set_editor_property("unbound", True)
    settings = post.get_editor_property("settings")
    settings.set_editor_property("override_auto_exposure_method", True)
    settings.set_editor_property("auto_exposure_method", unreal.AutoExposureMethod.AEM_MANUAL)
    settings.set_editor_property("override_auto_exposure_bias", True)
    settings.set_editor_property("auto_exposure_bias", 9.0)
    post.set_editor_property("settings", settings)


def model_height_cm(model):
    """Hauteur en jeu (cm) : models.json > game_height_m."""
    return float(model.get("game_height_m", model["native_height_m"])) * 100.0


def game_scale(model):
    return float(model["game_scale"]["value_at_export"])


def place(model, location, heading):
    """Pose le modèle à `location`, regardant le cap `heading` (degrés, 0 = +X d'Unreal), en idle."""
    folder, name = os.path.split(model["path"])
    root = "/Game/BestSlayer/Models/{}/{}".format(folder, name)
    meshes = [unreal.load_asset(str(p)) for p in unreal.EditorAssetLibrary.list_assets(root, recursive=True, include_folder=False)]
    mesh = next((m for m in meshes if isinstance(m, unreal.SkeletalMesh)), None)
    if mesh is None:
        unreal.log_warning("Best Slayer : pas de SkeletalMesh pour " + model["id"])
        return None
    actor = spawn(unreal.SkeletalMeshActor, location, unreal.Rotator(roll=0, pitch=0, yaw=heading + MESH_YAW_OFFSET))
    comp = actor.skeletal_mesh_component
    comp.set_skeletal_mesh_asset(mesh) if hasattr(comp, "set_skeletal_mesh_asset") else comp.set_skeletal_mesh(mesh)
    actor.set_actor_scale3d(unreal.Vector(1, 1, 1) * game_scale(model))
    wanted = IDLE.get(model["id"], "idle")
    # Égalité exacte (Animations/<clip> posé par import_models.py) : « Idle_Loop » ne doit pas prendre « Crouch_Idle_Loop »
    anim = next((m for m in meshes if isinstance(m, unreal.AnimSequence) and m.get_name() == wanted), None) or \
        next((m for m in meshes if isinstance(m, unreal.AnimSequence) and m.get_name().endswith("_" + wanted)), None)
    comp.set_update_animation_in_editor(True)  # sans ça l'idle ne joue pas dans l'éditeur (pose de liaison)
    if anim:
        # override_animation_data seul laissait la pose de liaison (T-pose, épée sous les pieds) le 21/12 :
        # play_animation lance réellement l'idle en boucle (non revérifié par une capture à ce jour).
        comp.set_animation_mode(unreal.AnimationMode.ANIMATION_SINGLE_NODE)
        comp.override_animation_data(anim, True, True, 0.0, 1.0)
        comp.play_animation(anim, True)
    else:
        unreal.log_warning("Best Slayer : idle introuvable pour " + model["id"])
    return actor


def camera(location, target, fov=50.0):
    direction = target - location
    yaw = math.degrees(math.atan2(direction.y, direction.x))
    pitch = math.degrees(math.atan2(direction.z, math.hypot(direction.x, direction.y)))
    # SceneCapture2D et non une capture du viewport : take_high_res_screenshot n'écrit rien quand la fenêtre de
    # l'éditeur n'est pas dessinée (PC verrouillé, fenêtre en arrière-plan : constaté le 21/12/2026 à 18:59).
    cam = spawn(unreal.SceneCapture2D, location, unreal.Rotator(roll=0, pitch=pitch, yaw=yaw))
    comp = cam.capture_component2d
    comp.set_editor_property("fov_angle", fov)  # champ horizontal, en degrés
    comp.set_editor_property("capture_source", unreal.SceneCaptureSource.SCS_FINAL_COLOR_LDR)
    comp.set_editor_property("capture_every_frame", False)
    comp.set_editor_property("capture_on_movement", False)
    world = unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem).get_editor_world()
    comp.set_editor_property("texture_target", unreal.RenderingLibrary.create_render_target2d(
        world, WIDTH, HEIGHT, unreal.TextureRenderTargetFormat.RTF_RGBA8, unreal.LinearColor(0, 0, 0, 1)))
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
    # is_partitioned_world=False : sinon 5.9 part du modèle « Open World » (landscape à damier).
    # Nom unique : un /Temp/… déjà chargé fait échouer new_level (« already an asset at the destination »).
    if not level.new_level("/Temp/BS_CaptureModeles_{}".format(int(time.time())), False):
        raise RuntimeError("new_level a échoué : la scène de capture n'a pas été créée")
    subsystem = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
    for actor in subsystem.get_all_level_actors():
        if not isinstance(actor, (unreal.WorldSettings, unreal.WorldDataLayers)):
            actor.destroy_actor()
    setup_stage()
    models = {m["id"]: m for m in json.load(open(os.path.join(TOOLS, "models.json"), encoding="utf-8"))["models"]}

    def clear():
        """Retire les modèles et caméras du plan précédent (le décor reste)."""
        for actor in list(actors):
            if isinstance(actor, (unreal.SkeletalMeshActor, unreal.SceneCapture2D)):
                actor.destroy_actor()
                actors.remove(actor)

    bodies = json.load(open(os.path.join(PROJECT, "Data", "presentation.json"), encoding="utf-8"))["models"]

    def width(mid):
        """Place au sol : corps du jeu (presentation.json > body, forme exacte si connue) à l'échelle, + 60 cm."""
        body = bodies.get(mid, {}).get("body", {})
        shape = body.get("shape", {})
        size = max(shape.get("size", [0, 0, 0])[0::2]) if shape.get("type") == "box" else 2 * shape.get("radius", 0)
        size = max(size, 2 * body.get("radius", 0)) * 100.0
        return max(size, 120.0 * game_scale(models[mid])) + 60.0

    def lineup(heading, side, roster=None):
        """Les 5 en rang à leur échelle de jeu, cap `heading`. side=False : rang selon Y, caméra en -X (de face) ;
        side=True : rang selon X, caméra en -Y (de profil, cap 0 = vers +X = gauche de l'image)."""
        clear()
        order = [m for m in (roster or ENEMY_ORDER) if m in models]
        total = sum(width(m) for m in order)
        pos = -total / 2
        for mid in order:
            pos += width(mid) / 2
            place(models[mid], unreal.Vector(pos, 0, 0) if side else unreal.Vector(0, pos, 0), heading)
            pos += width(mid) / 2
        # Cadre : toute la rangée en largeur (champ 45°) ET le plus grand modèle en hauteur (champ vertical ~26° en
        # 16:9), avec 15 % de marge ; visée à mi-hauteur du plus grand pour voir les pieds de tous.
        tallest = max(model_height_cm(models[m]) for m in order)
        target = unreal.Vector(0, 0, tallest * 0.5)
        dist = 1.15 * max((total / 2) / math.tan(math.radians(22.5)), (tallest / 2) / math.tan(math.radians(13.0)))
        eye = target + (unreal.Vector(0, -dist, 0) if side else unreal.Vector(-dist, 0, 0))
        return camera(eye, target, 45)

    def group():
        clear()
        place(models["fantassin"], unreal.Vector(0, 0, 0), 0)
        for mid, angle, r in [("faucheur", 40, 280), ("tank", -35, 330), ("petard", 15, 420), ("tireur" if "tireur" in models else "faucheur", -10, 520)]:
            a = math.radians(angle)
            place(models[mid], unreal.Vector(math.cos(a) * r, math.sin(a) * r, 0), angle + 180)
        eye, target = game_camera(unreal.Vector(0, 0, 0))
        return camera(eye, target, 70)

    def boss():
        clear()
        place(models["fantassin"], unreal.Vector(0, 0, 0), 0)
        place(models["contremaitre"], unreal.Vector(900, 0, 0), 180)
        # Héros au premier plan ET boss entier : caméra reculée derrière le héros, visée entre les deux, à mi-hauteur
        # du boss (9,4 m en jeu). Non revérifié par une capture à ce jour.
        eye, _target = game_camera(unreal.Vector(0, 0, 0), 2.6)
        return camera(eye, unreal.Vector(450, 0, model_height_cm(models["contremaitre"]) * 0.4), 70)

    # 1. Alignement : tous face caméra. 2. Profil : tous cap +X ; un modèle tourné autrement trahit un sens d'import
    #    différent. 3. Groupe vu de la caméra de jeu (héros de dos). 4. Boss face au Fantassin.
    shots = [("alignement.png", lambda: lineup(180, False)), ("profil.png", lambda: lineup(0, True)),
             ("camera-jeu.png", group), ("boss.png", boss),
             ("heros.png", lambda: lineup(180, False, HERO_ORDER)), ("heros-profil.png", lambda: lineup(0, True, HERO_ORDER)),
             ("boss-tous.png", lambda: lineup(180, False, BOSS_ORDER)), ("boss-profil.png", lambda: lineup(0, True, BOSS_ORDER))]

    state = {"frame": 0, "index": 0, "since": time.time(), "pending": None}

    def finish(message):
        unreal.unregister_slate_post_tick_callback(handle)
        unreal.log_warning("Best Slayer : " + message)
        unreal.SystemLibrary.quit_editor()

    def tick(_delta):
        try:
            if state["index"] >= len(shots):
                finish("captures écrites dans " + OUT)
                return
            if state.get("camera_for") != state["index"]:
                state["camera"] = shots[state["index"]][1]()
                state.update(camera_for=state["index"], frame=0, since=time.time())
                return
            state["frame"] += 1
            wait_s = FIRST_WAIT_S if state["index"] == 0 else WAIT_S
            if state["frame"] >= WARMUP_FRAMES and time.time() - state["since"] >= wait_s:
                name, cam = shots[state["index"]][0], state["camera"]
                comp = cam.capture_component2d
                comp.capture_scene()
                world = unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem).get_editor_world()
                target = os.path.join(OUT, name)
                if os.path.exists(target):
                    os.remove(target)
                # Export PNG (cible 8 bits). Le canal alpha d'une SceneCapture vaut l'inverse de l'opacité :
                # flatten_alpha() le remet à 255 hors de l'éditeur (le Python d'Unreal n'a pas Pillow).
                unreal.RenderingLibrary.export_render_target(world, comp.get_editor_property("texture_target"), OUT, name)
                unreal.log_warning("Best Slayer : capture " + name)
                state.update(frame=0, since=time.time(), index=state["index"] + 1)
        except Exception:
            import traceback
            finish("ERREUR " + traceback.format_exc())

    # Sans ça, l'éditeur en arrière-plan (PC laissé seul) ralentit à quelques images/s.
    # (classe non exposée au Python en 5.9 : on tente, sans bloquer ; la SceneCapture2D ne dépend pas du viewport.)
    settings_class = getattr(unreal, "EditorPerformanceSettings", None)
    if settings_class:
        unreal.get_default_object(settings_class).set_editor_property("throttle_cpu_when_not_foreground", False)
    handle = unreal.register_slate_post_tick_callback(tick)


try:
    main()
except Exception:  # noqa: BLE001 — sans ça l'éditeur reste ouvert sur une erreur de mise en scène
    import traceback
    unreal.log_error("Best Slayer : ERREUR " + traceback.format_exc())
    unreal.SystemLibrary.quit_editor()
