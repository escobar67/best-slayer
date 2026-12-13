extends SceneTree
## Apparition R1 du Grand Recycleur (morceaux qui s'assemblent, 2026-12-11), vue par la caméra de jeu : mode
## Entraînement dans l'arène voulue, héros invincible ; vue des morceaux posés (aire de jeu et décor), puis le Recycleur
## invoqué : tremblement, envol, vol, emboîtement, vapeur, cri, carte-titre ; puis il est retiré et ses morceaux
## retombent ailleurs. Planche 4 × 3.
## Linux (Vulkan logiciel) :
##   VK_ICD_FILENAMES=/opt/lavapipe/lvp_icd.json xvfb-run -a -s "-screen 0 1600x900x24" <godot> --path . \
##     --rendering-driver vulkan --resolution 1600x900 -s res://tools/qa/capture_assemblage.gd -- <carte> [suffixe]
## Windows : "<Godot_v4.7.2-stable_win64_console.exe>" --path . -s res://tools/qa/capture_assemblage.gd -- fonderie

const MapCatalog := preload("res://src/core/map_catalog.gd")
const GameData := preload("res://src/core/game_data.gd")
const BossFocus := preload("res://src/gameplay/camera/boss_focus.gd")
const OUT := "res://production/qa/evidence/assemblage-recycleur-2026-12-12/"
## Instants (s depuis l'apparition) et noms des captures, calés sur le calendrier un à un (2026-12-12) : n morceaux.
## Chargé à l'exécution : le script d'arrivée nomme des autoloads absents au lancement de ce SceneTree.
static func plan_for(n: int, c: Dictionary) -> Array:
	var BAA: Script = load("res://src/vfx/boss_assemble_arrival.gd")
	return [[0.4, "03-tremble"],
		[BAA.land_time(n / 4, n, c) + 0.05, "04-quart"], [BAA.land_time(n / 2, n, c) + 0.05, "05-moitie"],
		[BAA.land_time(3 * n / 4, n, c) + 0.05, "06-trois-quarts"], [BAA.land_time(n - 1, n, c) + 0.05, "07-dernier"],
		[BAA.spin_start(n, c) + 0.3, "08-scies-lentes"], [BAA.spin_end(n, c) - 0.05, "09-scies-max"],
		[BAA.roar_time(n, c) + 0.05, "10-cri"], [BAA.reveal_time(n, c) + 0.3, "11-carte"]]


var _map := "fonderie"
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
	for i in 90:
		await process_frame
	var waves := current_scene.get_node("WaveManager")
	var player := get_first_node_in_group("player") as Node3D
	player.set("hub_mode", true)
	var pivot := player.get("pivot") as Node3D
	var scraps := get_first_node_in_group(&"recycler_scraps") as Node3D
	if scraps == null:
		push_error("pas de morceaux")
		quit(1)
		return
	var big: Array = scraps.get("big")
	var decor: Array = scraps.get("decor")
	for b: Node3D in big:
		print("GROS ", b.get_meta(&"recycler_scrap"), " ", b.global_position)
	for d: Node3D in decor:
		print("DECOR ", d.global_position)
	# vue des morceaux : un gros dans l'aire, puis le décor
	pivot.rotation.y = BossFocus.look_angles(pivot.global_position, (big[0] as Node3D).global_position).x
	await _settle(40)
	await _shot("01-morceau")
	if not decor.is_empty():
		pivot.rotation.y = BossFocus.look_angles(pivot.global_position, (decor[0] as Node3D).global_position).x
		await _settle(40)
		await _shot("02-decor")
	waves.call("practice_spawn_boss", "grand_recycleur")
	var boss: Node3D = waves.get("boss")
	var n: int = (scraps.call("all_pieces") as Array).size()
	var plan := plan_for(n, (GameData.get_domain("bosses")["grand_recycleur"] as Dictionary)["arrival"])
	print("MORCEAUX ", n)
	var dt := 1.0 / float(Engine.physics_ticks_per_second)
	var elapsed := 0.0
	Engine.max_physics_steps_per_frame = 1
	while not plan.is_empty():
		await physics_frame
		elapsed += dt
		if elapsed >= float(plan[0][0]):
			var step: String = plan.pop_front()[1]
			print("ASSEMBLAGE ", step, " t=", snappedf(elapsed, 0.01), " state=", boss.get("state"), " y=", snappedf(boss.global_position.y, 0.01))
			await _shot(step)
	await _settle(60)
	var at := boss.global_position
	waves.call("practice_clear_boss")
	pivot.rotation.y = BossFocus.look_angles(pivot.global_position, at).x
	await _settle(int(0.9 * Engine.physics_ticks_per_second))
	print("BOSS Y FIN INTRO ", snappedf(at.y, 0.01))
	await _shot("12-retombee")
	await _settle(int(1.6 * Engine.physics_ticks_per_second))
	for b: Node3D in big:
		print("APRES ", b.get_meta(&"recycler_scrap"), " ", b.global_position, " solide=", (b as StaticBody3D).collision_layer)
	_sheet()
	quit()


func _settle(frames: int) -> void:
	for i in frames:
		await physics_frame


func _shot(name: String) -> void:
	await RenderingServer.frame_post_draw
	DirAccess.make_dir_recursive_absolute(ProjectSettings.globalize_path(OUT))
	var file := "%s-%s-%s.jpg" % [_map, name, _suffix]
	var img := root.get_viewport().get_texture().get_image()
	img.convert(Image.FORMAT_RGB8)
	print("SHOT ", file, " ", img.save_jpg(ProjectSettings.globalize_path(OUT + file), 0.9))
	_shots.append(OUT + file)


## Planche 4 × 3 des captures (vignettes 640 × 360).
func _sheet() -> void:
	var w := 640
	var h := 360
	var sheet := Image.create(w * 4, h * 3, false, Image.FORMAT_RGB8)
	for i in mini(_shots.size(), 12):
		var img := Image.load_from_file(ProjectSettings.globalize_path(_shots[i]))
		img.resize(w, h)
		sheet.blit_rect(img, Rect2i(0, 0, w, h), Vector2i((i % 4) * w, (i / 4) * h))
	var file := "%s-planche-%s.jpg" % [_map, _suffix]
	print("SHEET ", file, " ", sheet.save_jpg(ProjectSettings.globalize_path(OUT + file), 0.88))
