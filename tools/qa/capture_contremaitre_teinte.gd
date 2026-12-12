extends SceneTree
## Teinte du Contremaître dans le décor (retour de Juan David du 2026-12-12 : « un peu blanchâtre ») : même mise en
## place que capture_porte_forge.gd, mais seulement 3 vues (sortie, cri, combat), le reste de l'entrée en accéléré
## (≈ 4 min au lieu de 12). Planche 3 × 1.
## Linux (Vulkan logiciel) :
##   VK_ICD_FILENAMES=/opt/lavapipe/lvp_icd.json xvfb-run -a -s "-screen 0 1600x900x24" <godot> --path . \
##     --rendering-driver vulkan --resolution 1600x900 -s res://tools/qa/capture_contremaitre_teinte.gd -- <carte> [suffixe]
## Windows : "<Godot_v4.7.2-stable_win64_console.exe>" --path . -s res://tools/qa/capture_porte_forge.gd -- fonderie

const MapCatalog := preload("res://src/core/map_catalog.gd")
const GameData := preload("res://src/core/game_data.gd")
const BossFocus := preload("res://src/gameplay/camera/boss_focus.gd")
const OUT := "res://production/qa/evidence/contremaitre-teinte-2026-12-12/"
## Instants (s depuis l'apparition) et noms des captures
const PLAN := [[4.6, "1-marche"], [5.45, "2-cri"], [7.6, "3-combat"]]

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
	waves.call("practice_spawn_boss", "contremaitre")
	var boss: Node3D = waves.get("boss")
	var pivot := player.get("pivot") as Node3D
	pivot.rotation.y = BossFocus.look_angles(pivot.global_position, boss.global_position).x + PI   # dos à la porte
	var plan := PLAN.duplicate(true)
	var dt := 1.0 / float(Engine.physics_ticks_per_second)
	var elapsed := 0.0
	while not plan.is_empty():
		# accéléré loin des vues (plusieurs pas de physique par image), une image = un pas près d'une vue
		Engine.max_physics_steps_per_frame = 1 if float(plan[0][0]) - elapsed < 0.3 else 8
		Engine.time_scale = 1.0 if float(plan[0][0]) - elapsed < 0.3 else 6.0
		await physics_frame
		elapsed += dt * Engine.time_scale
		if elapsed >= float(plan[0][0]):
			var step: String = plan.pop_front()[1]
			print("PORTE ", step, " t=", snappedf(elapsed, 0.01), " state=", boss.get("state"))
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


## Planche 3 × 1 des captures (vignettes 800 × 450).
func _sheet() -> void:
	var w := 800
	var h := 450
	var sheet := Image.create(w * 3, h, false, Image.FORMAT_RGB8)
	for i in _shots.size():
		var img := Image.load_from_file(ProjectSettings.globalize_path(_shots[i]))
		img.resize(w, h)
		sheet.blit_rect(img, Rect2i(0, 0, w, h), Vector2i(i * w, 0))
	var file := "%s-planche-%s.jpg" % [_map, _suffix]
	print("SHEET ", file, " ", sheet.save_jpg(ProjectSettings.globalize_path(OUT + file), 0.88))
