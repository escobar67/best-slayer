extends SceneTree
## Apparition A2 de l'Astrarique (très grande Faille, 2026-12-11), vue par la caméra de jeu : mode Entraînement dans
## l'arène voulue, héros invincible, caméra tournée à l'opposé, Astrarique invoquée ; une capture à chaque temps
## fort (endroit vide, fissure, ouverture, grande ouverte, sortie, pas, cri, carte-titre, fermeture, combat), puis une planche.
## Linux (Vulkan logiciel) :
##   VK_ICD_FILENAMES=/opt/lavapipe/lvp_icd.json xvfb-run -a -s "-screen 0 1600x900x24" <godot> --path . \
##     --rendering-driver vulkan --resolution 1600x900 -s res://tools/qa/capture_faille_geante.gd -- <carte> [suffixe]
## Windows : "<Godot_v4.7.2-stable_win64_console.exe>" --path . -s res://tools/qa/capture_faille_geante.gd -- cour

const MapCatalog := preload("res://src/core/map_catalog.gd")
const GameData := preload("res://src/core/game_data.gd")
const BossFocus := preload("res://src/gameplay/camera/boss_focus.gd")
const OUT := "res://production/qa/evidence/faille-geante-2026-12-11/"
## Instants (s depuis l'apparition) et noms des captures
const PLAN := [[0.1, "0-vide"], [0.4, "1-fissure"], [1.1, "2-ouverture"], [2.0, "3-ouverte"], [2.5, "4-sortie"],
	[3.0, "5-pas"], [3.6, "6-cri"], [3.9, "7-carte"], [4.4, "8-fermeture"], [6.0, "9-combat"]]

var _map := "cour"
var _suffix := "v1"
var _shots: Array[String] = []


func _initialize() -> void:
	var args := OS.get_cmdline_user_args()
	if args.size() > 0:
		_map = args[0]
	if args.size() > 1:
		_suffix = args[1]
	_run.call_deferred()


func _run() -> void:
	var settings := root.get_node_or_null("Settings")
	if settings != null:
		var video := settings.get("video") as Dictionary
		video["render_look"] = 1
		video["fx_quality"] = 2
		video["ssao"] = true
		video["glow"] = true
		# couleurs de l'art bible : la machine peut garder un mode daltonien d'un autre essai (rien n'est enregistré)
		(settings.get("gameplay") as Dictionary)["colorblind_mode"] = "none"
	var ms := root.get_node("MatchSettings")
	ms.set("map", _map)
	ms.set("hero", "fantassin")
	ms.set("mutators", "off")
	ms.set("practice", true)
	change_scene_to_file(MapCatalog.scene(GameData.get_domain("arena_maps"), _map))
	var t := 0
	while (current_scene == null or current_scene.get_node_or_null("WaveManager") == null) and t < 3000:
		await process_frame
		t += 1
	for i in 60:
		await process_frame
	var waves := current_scene.get_node("WaveManager")
	if not bool(waves.get("practice")):
		push_error("Entraînement indisponible")
		quit(1)
		return
	var player := get_first_node_in_group("player") as Node3D
	player.set("hub_mode", true)   # invulnérable, comme le bouton Invincible du panneau F1
	waves.call("practice_spawn_boss", "astrarique")
	var boss: Node3D = waves.get("boss")
	var pivot := player.get("pivot") as Node3D
	pivot.rotation.y = BossFocus.look_angles(pivot.global_position, boss.global_position).x + PI   # dos à la Faille
	var plan := PLAN.duplicate(true)
	var dt := 1.0 / float(Engine.physics_ticks_per_second)
	var elapsed := 0.0
	Engine.max_physics_steps_per_frame = 1
	while not plan.is_empty():
		await physics_frame
		elapsed += dt
		if elapsed >= float(plan[0][0]):
			var step: String = plan.pop_front()[1]
			print("FAILLE ", step, " t=", snappedf(elapsed, 0.01), " state=", boss.get("state"))
			await _shot(step)
	_sheet()
	quit()


func _shot(name: String) -> void:
	await RenderingServer.frame_post_draw
	DirAccess.make_dir_recursive_absolute(ProjectSettings.globalize_path(OUT))
	var file := "%s-%s-%s.jpg" % [_map, name, _suffix]
	var img := root.get_viewport().get_texture().get_image()
	img.convert(Image.FORMAT_RGB8)
	print("SHOT ", file, " ", img.save_jpg(ProjectSettings.globalize_path(OUT + file), 0.9))
	_shots.append(OUT + file)


## Planche 5 × 2 des captures (vignettes 640 × 360).
func _sheet() -> void:
	var w := 640
	var h := 360
	var sheet := Image.create(w * 5, h * 2, false, Image.FORMAT_RGB8)
	for i in _shots.size():
		var img := Image.load_from_file(ProjectSettings.globalize_path(_shots[i]))
		img.resize(w, h)
		sheet.blit_rect(img, Rect2i(0, 0, w, h), Vector2i((i % 5) * w, (i / 5) * h))
	var file := "%s-planche-%s.jpg" % [_map, _suffix]
	print("SHEET ", file, " ", sheet.save_jpg(ProjectSettings.globalize_path(OUT + file), 0.88))
