extends SceneTree
## Contremaître plus imposant (audit AAA point 14, 2026-12-11), vu par la caméra de jeu : mode Entraînement, héros
## invincible qui regarde le boss, Contremaître invoqué (porte de forge comprise) ; captures du combat (recul de
## caméra), du Bélier (préparation, charge, crash) et, en phase 2, de la Chute de la presse ; puis une planche.
## Une attaque absente des données (ancienne version) est sautée : le même script sert à l'avant/après.
## Linux (Vulkan logiciel) :
##   VK_ICD_FILENAMES=/opt/lavapipe/lvp_icd.json xvfb-run -a -s "-screen 0 1600x900x24" <godot> --path . \
##     --rendering-driver vulkan --resolution 1600x900 -s res://tools/qa/capture_boss_imposant.gd -- <carte> [suffixe]
## Windows : "<Godot_v4.7.2-stable_win64_console.exe>" --path . -s res://tools/qa/capture_boss_imposant.gd -- fonderie

const MapCatalog := preload("res://src/core/map_catalog.gd")
const GameData := preload("res://src/core/game_data.gd")
const BossFocus := preload("res://src/gameplay/camera/boss_focus.gd")
const OUT := "res://production/qa/evidence/boss-imposant-2026-12-11/"
const CHOOSE := 1
const WINDUP := 2
const ACTIVE := 3

var _map := "fonderie"
var _suffix := "apres"
var _shots: Array[String] = []
var _player: Node3D
var _boss: Node3D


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
	for i in 60:
		await process_frame
	var waves := current_scene.get_node("WaveManager")
	_player = get_first_node_in_group("player") as Node3D
	_player.set("hub_mode", true)
	waves.call("practice_spawn_boss", "contremaitre")
	_boss = waves.get("boss")
	Engine.max_physics_steps_per_frame = 1
	# Entrée (porte de forge) : on attend qu'il se batte, puis que la caméra ait reculé
	await _until(func() -> bool: return int(_boss.get("state")) != 0, 900)
	await _frames(150)
	await _shot("0-combat")
	var attacks: Dictionary = (_boss.get("boss") as Dictionary).get("attacks", {})
	if attacks.has("ram"):
		await _force("ram")
		await _frames(int(float((attacks["ram"] as Dictionary).get("windup", 1.0)) * 60.0 * 0.7))
		await _shot("1-belier-prepa")
		await _until(func() -> bool: return int(_boss.get("state")) == ACTIVE, 120)
		await _frames(25)
		await _shot("2-belier-charge")
		await _until(func() -> bool: return int(_boss.get("state")) != ACTIVE, 300)
		await _frames(6)
		await _shot("3-belier-crash")
		await _frames(80)
	if attacks.has("leap"):
		_boss.set("phase", 2)
		await _force("leap")
		await _frames(int(float((attacks["leap"] as Dictionary).get("windup", 0.9)) * 60.0 * 0.8))
		await _shot("4-chute-prepa")
		await _until(func() -> bool: return int(_boss.get("state")) == ACTIVE, 120)
		await _frames(int(float((attacks["leap"] as Dictionary).get("air_time", 1.0)) * 30.0))
		await _shot("5-chute-en-l-air")
		await _until(func() -> bool: return int(_boss.get("state")) != ACTIVE, 200)
		await _frames(4)
		await _shot("6-chute-impact")
	else:
		await _force("pilon")
		await _frames(40)
		await _shot("4-pilon")
	_sheet()
	quit()


## Attend la fin de l'attaque en cours, puis lance `id` (préparation comprise, comme la machine à états).
func _force(id: String) -> void:
	await _until(func() -> bool: return int(_boss.get("state")) not in [WINDUP, ACTIVE], 400)
	_boss.call("_cleanup_effects")
	_boss.call("_begin_attack", id)
	print("FORCE ", id)


func _until(cond: Callable, max_frames: int) -> void:
	for i in max_frames:
		if cond.call():
			return
		await _frames(1)


## Avance de `n` images ; la caméra du joueur suit le boss (le joueur le vise), le héros reste tourné vers lui.
func _frames(n: int) -> void:
	for i in n:
		await physics_frame
		if is_instance_valid(_boss) and is_instance_valid(_player):
			var pivot := _player.get("pivot") as Node3D
			var ang := BossFocus.look_angles(pivot.global_position, _boss.global_position + Vector3.UP * 3.0)
			if not is_nan(ang.x):
				pivot.rotation.y = ang.x - _player.global_rotation.y


func _shot(name: String) -> void:
	await RenderingServer.frame_post_draw
	DirAccess.make_dir_recursive_absolute(ProjectSettings.globalize_path(OUT))
	var file := "%s-%s-%s.jpg" % [_map, name, _suffix]
	var img := root.get_viewport().get_texture().get_image()
	img.convert(Image.FORMAT_RGB8)
	print("SHOT ", file, " ", img.save_jpg(ProjectSettings.globalize_path(OUT + file), 0.9), " state=",
			_boss.get("state"), " attack=", _boss.get("_attack"))
	_shots.append(OUT + file)


## Planche 4 × 2 des captures (vignettes 640 × 360).
func _sheet() -> void:
	var w := 640
	var h := 360
	var sheet := Image.create(w * 4, h * 2, false, Image.FORMAT_RGB8)
	for i in _shots.size():
		var img := Image.load_from_file(ProjectSettings.globalize_path(_shots[i]))
		img.resize(w, h)
		sheet.blit_rect(img, Rect2i(0, 0, w, h), Vector2i((i % 4) * w, (i / 4) * h))
	var file := "%s-planche-%s.jpg" % [_map, _suffix]
	print("SHEET ", file, " ", sheet.save_jpg(ProjectSettings.globalize_path(OUT + file), 0.88))
