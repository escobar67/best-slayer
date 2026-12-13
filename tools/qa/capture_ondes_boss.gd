extends SceneTree
## Ondes de choc des boss vues par la caméra de jeu (fil « Revoir les ondes de choc des boss, niveau AAA »,
## 2026-12-13) : mode Entraînement, héros invincible placé à `hero_dist_m` du boss qui le regarde, boss invoqué, puis
## chaque attaque à impact au sol forcée tour à tour. Captures : préparation, puis impact +2, +8, +18, +32 et +50
## images (60 i/s). Une attaque absente des données est sautée : le même script sert à l'avant/après.
## Linux (Vulkan logiciel) :
##   VK_ICD_FILENAMES=/opt/lavapipe/lvp_icd.json xvfb-run -a -s "-screen 0 1280x720x24" <godot> --path . \
##     --rendering-driver vulkan --resolution 1280x720 -s res://tools/qa/capture_ondes_boss.gd -- <boss> [suffixe] [carte]
## Windows : "<Godot_v4.7.2-stable_win64_console.exe>" --path . -s res://tools/qa/capture_ondes_boss.gd -- contremaitre

const MapCatalog := preload("res://src/core/map_catalog.gd")
const GameData := preload("res://src/core/game_data.gd")
const BossFocus := preload("res://src/gameplay/camera/boss_focus.gd")
const OUT := "res://production/qa/evidence/ondes-boss-2026-12-13/"
const WINDUP := 2
const ACTIVE := 3
## Attaques à impact au sol de chaque boss : [attaque, phase]
const PLAN := {
	"contremaitre": [["pilon", 1], ["ram", 1], ["leap", 2]],
	"grand_recycleur": [["claws", 1], ["press", 1], ["meltdown", 3]],
	"astrarique": [["dial", 1], ["alignment", 1]],
	"mere_crachat": [["mortar", 1], ["gulp", 1]],
}
const OFFSETS := [2, 8, 18, 32, 50]

var _boss_id := "contremaitre"
var _suffix := "avant"
var _map := "fonderie"
var _shots: Array[String] = []
var _player: Node3D
var _boss: Node3D


func _initialize() -> void:
	var args := OS.get_cmdline_user_args()
	if args.size() > 0:
		_boss_id = args[0]
	if args.size() > 1:
		_suffix = args[1]
	if args.size() > 2:
		_map = args[2]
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
	waves.call("practice_spawn_boss", _boss_id)
	_boss = waves.get("boss")
	Engine.max_physics_steps_per_frame = 1
	await _until(func() -> bool: return int(_boss.get("state")) != 0, 1200)
	await _frames(90)
	var attacks: Dictionary = (_boss.get("boss") as Dictionary).get("attacks", {})
	for step: Array in PLAN.get(_boss_id, []):
		var id := str(step[0])
		if not attacks.has(id):
			continue
		_boss.set("phase", int(step[1]))
		await _place_hero()
		await _force(id)
		var windup := float((attacks[id] as Dictionary).get("windup", 1.0))
		await _frames(int(windup * 60.0 * 0.75))
		await _shot("%s-0-prepa" % id)
		# Impact = première onde lancée, sinon la libération du coup
		var n0 := (_boss.get("_waves") as Array).size()
		await _until(func() -> bool: return (_boss.get("_waves") as Array).size() > n0 \
				or (id not in ["pilon", "ram", "leap", "claws", "meltdown"] and int(_boss.get("state")) == ACTIVE), 600)
		var done := 0
		for k in OFFSETS.size():
			await _frames(int(OFFSETS[k]) - done)
			done = int(OFFSETS[k])
			await _shot("%s-%d-impact+%d" % [id, k + 1, done])
		await _frames(60)
	_sheet()
	quit()


## Héros à `dist` m devant le boss (distance de jeu typique), tourné vers lui.
func _place_hero(dist := 9.0) -> void:
	var f: Vector3 = _boss.call("forward") if _boss.has_method("forward") else Vector3.FORWARD
	var at := _boss.global_position + f * dist
	_player.global_position = Vector3(at.x, _player.global_position.y, at.z)
	await _frames(2)


## Attend la fin de l'attaque en cours, puis lance `id` (préparation comprise, comme la machine à états).
func _force(id: String) -> void:
	await _until(func() -> bool: return int(_boss.get("state")) not in [WINDUP, ACTIVE], 600)
	_boss.call("_cleanup_effects")
	_boss.call("_begin_attack", id)
	print("FORCE ", id)


func _until(cond: Callable, max_frames: int) -> void:
	for i in max_frames:
		if cond.call():
			return
		if i % 60 == 59:
			print("…attente ", i + 1, " images, state=", _boss.get("state"), " attack=", _boss.get("_attack"))
		await _frames(1)


## Avance de `n` images ; la caméra du joueur suit le boss (le joueur le vise).
func _frames(n: int) -> void:
	for i in n:
		await physics_frame
		if is_instance_valid(_boss) and is_instance_valid(_player):
			var pivot := _player.get("pivot") as Node3D
			var ang := BossFocus.look_angles(pivot.global_position, _boss.global_position + Vector3.UP * 2.0)
			if not is_nan(ang.x):
				pivot.rotation.y = ang.x - _player.global_rotation.y


func _shot(name: String) -> void:
	await RenderingServer.frame_post_draw
	DirAccess.make_dir_recursive_absolute(ProjectSettings.globalize_path(OUT))
	var file := "%s-%s-%s.jpg" % [_boss_id, name, _suffix]
	var img := root.get_viewport().get_texture().get_image()
	img.convert(Image.FORMAT_RGB8)
	print("SHOT ", file, " ", img.save_jpg(ProjectSettings.globalize_path(OUT + file), 0.9), " state=",
			_boss.get("state"), " attack=", _boss.get("_attack"))
	_shots.append(OUT + file)


## Planche : une ligne par attaque (6 vignettes 480 × 270).
func _sheet() -> void:
	if _shots.is_empty():
		return
	var w := 480
	var h := 270
	var per := OFFSETS.size() + 1
	var rows := ceili(float(_shots.size()) / float(per))
	var sheet := Image.create(w * per, h * rows, false, Image.FORMAT_RGB8)
	for i in _shots.size():
		var img := Image.load_from_file(ProjectSettings.globalize_path(_shots[i]))
		img.resize(w, h)
		sheet.blit_rect(img, Rect2i(0, 0, w, h), Vector2i((i % per) * w, (i / per) * h))
	var file := "%s-planche-%s.jpg" % [_boss_id, _suffix]
	print("SHEET ", file, " ", sheet.save_jpg(ProjectSettings.globalize_path(OUT + file), 0.88))
