extends SceneTree
## Direction artistique (audit AAA 2026-12-09, constat 5) : les 4 héros depuis la caméra de jeu, dans une arène, pour la
## planche avant / après (liseré d'accent, matières harmonisées) et la mesure « le héros reste repérable ».
## Pour chaque héros et chaque pose (dos à la caméra, trois quarts : caméra tournée de ORBIT_DEG autour de lui), le jeu est mis en pause
## et l'image est rendue trois fois : B = normale (sans HUD), H = modèle du héros caché, M = modèle peint en magenta
## sans éclairage. La silhouette se déduit de M contre H ; `tools/qa/mesure_reperage_heros.py` mesure ensuite sur B le
## contraste du bord du héros contre le fond qui l'entoure. Observations seulement : ni seuil ni verdict ici.
##   VK_ICD_FILENAMES=/opt/lavapipe/lvp_icd.json xvfb-run -a -s "-screen 0 1280x720x24" <godot> --path . \
##     --rendering-driver vulkan --resolution 1280x720 --audio-driver Dummy \
##     -s res://tools/qa/capture_direction_heros.gd -- <suffixe> [arène] [héros…]
## Sortie : production/qa/evidence/direction-artistique-2026-12-09/<héros>-<pose>-<suffixe>.jpg (image B) ; masques
## PNG (B, H, M) dans <dossier>/masques/ (non suivis : à analyser puis jeter).

const InputFrame := preload("res://src/gameplay/player/input_frame.gd")
const OUT := "res://production/qa/evidence/direction-artistique-2026-12-09/"
const HEROES := ["fantassin", "breche", "severe", "demain_9"]
## Rotation de la caméra autour du héros pour la vue de trois quarts (degrés).
const ORBIT_DEG := 140.0

var _suffix := "avant"
var _map := "cour"
var _heroes: Array = HEROES
var _player: Node3D
var _move := Vector2.ZERO


func _initialize() -> void:
	var args := Array(OS.get_cmdline_user_args())
	if args.size() > 0:
		_suffix = str(args[0])
	if args.size() > 1:
		_map = str(args[1])
	if args.size() > 2:
		_heroes = args.slice(2)
	_run.call_deferred()


func _wait(n: int) -> void:
	for i in n:
		await process_frame


## Temps de JEU (images physiques à 60 i/s) : le rendu logiciel est lent.
func _hold(seconds: float) -> void:
	for f in maxi(1, roundi(seconds * 60.0)):
		_player.call("submit_frame", InputFrame.make(0, _move, float(_player.get("pivot").rotation.y), 0))
		await physics_frame


func _grab(path: String, jpg := false) -> void:
	await _wait(3)
	var img := root.get_viewport().get_texture().get_image()
	img.convert(Image.FORMAT_RGB8)
	if jpg:
		img.save_jpg(path, 0.9)
	else:
		img.save_png(path)


func _shoot(hero: String, pose: String) -> void:
	var out := ProjectSettings.globalize_path(OUT)
	var masks := out.path_join("masques")
	DirAccess.make_dir_recursive_absolute(masks)
	var base := "%s-%s-%s" % [hero, pose, _suffix]
	paused = true
	await _grab(out.path_join(base + ".jpg"), true)
	await _grab(masks.path_join(base + "-B.png"))
	var model := _player.get_node("Body/Model") as Node3D
	model.visible = false
	await _grab(masks.path_join(base + "-H.png"))
	model.visible = true
	var flat := StandardMaterial3D.new()
	flat.shading_mode = BaseMaterial3D.SHADING_MODE_UNSHADED
	flat.albedo_color = Color(1.0, 0.0, 1.0)
	var meshes := model.find_children("*", "MeshInstance3D", true, false)
	for mi: MeshInstance3D in meshes:
		mi.material_override = flat
	await _grab(masks.path_join(base + "-M.png"))
	for mi: MeshInstance3D in meshes:
		mi.material_override = null
	paused = false
	print("SHOT ", base)


func _hide_hud() -> void:
	for node in current_scene.find_children("*", "CanvasLayer", true, false):
		(node as CanvasLayer).visible = false


func _run() -> void:
	var settings := root.get_node("MatchSettings")
	settings.set("mutators", "off")
	settings.set("map", _map)
	for hero: String in _heroes:
		settings.set("hero", hero)
		change_scene_to_file("res://src/levels/arena/arena.tscn")
		await _wait(12)
		var arena := current_scene
		arena.get_node("WaveManager").set_physics_process(false)
		_player = get_first_node_in_group("player") as Node3D
		_move = Vector2.ZERO
		await _hold(3.0)   # séquence d'arrivée : commandes bloquées
		_hide_hud()
		await _hold(0.6)
		await _shoot(hero, "dos")
		# Trois quarts : la caméra tourne autour du héros immobile (tangage et distance du jeu inchangés)
		var pivot := _player.get("pivot") as Node3D
		pivot.rotation.y += deg_to_rad(ORBIT_DEG)
		await _hold(0.5)
		await _shoot(hero, "trois-quarts")
	quit()
