extends SceneTree
## Texte de prise d'objet vu depuis la caméra de jeu, au contact des ennemis (audit du 2026-11-30, priorité 2 :
## « Puissance brute » masquait Demain-9 et les ennemis). Vraie partie au Radôme, héros mené vers la vague, puis prise
## d'un objet commun et d'un épique ; images à 0,15 s, 0,6 s et 1,2 s après chaque prise.
## Linux : xvfb-run -a -s "-screen 0 1280x720x24" <godot> --path . --rendering-driver opengl3 --resolution 1280x720 \
##   --fixed-fps 60 --audio-driver Dummy -s res://tools/qa/capture_texte_objet.gd -- [suffixe] [héros, défaut demain_9]
## Sortie : production/qa/evidence/texte-objet-2026-12-02/<suffixe>-<n°>.jpg

const InputFrame := preload("res://src/gameplay/player/input_frame.gd")
const DIR := "res://production/qa/evidence/texte-objet-2026-12-02/"
const ITEMS := ["lame_aiguisee", "puissance_epique"]

var _player: CharacterBody3D
var _suffix := "apres"
var _n := 0


func _initialize() -> void:
	_run.call_deferred()


func _run() -> void:
	var args := OS.get_cmdline_user_args()
	_suffix = str(args[0]) if args.size() > 0 else "apres"
	var hero := str(args[1]) if args.size() > 1 else "demain_9"
	DirAccess.make_dir_recursive_absolute(ProjectSettings.globalize_path(DIR))
	var settings := root.get_node("MatchSettings")
	settings.set("hero", hero)
	settings.set("map", "radome")
	settings.set("seed", 4242)
	settings.set("mode", "complete")
	var maps: Dictionary = (load("res://src/core/game_data.gd") as GDScript).get_domain("arena_maps")
	change_scene_to_file(str((load("res://src/core/map_catalog.gd") as GDScript).scene(maps, "radome")))
	for i in 60:
		await process_frame
	_player = get_first_node_in_group("player") as CharacterBody3D
	# vague lancée tout de suite ; le héros est posé à 3 m du premier ennemi, face à lui (le trajet coûtait trop
	# d'images en rendu logiciel)
	var waves := current_scene.find_child("WaveManager", true, false)
	waves.call("_start_next_wave")
	var target: Node3D = null
	for i in 600:
		_unpause()
		await physics_frame
		target = _nearest_enemy()
		if target != null and get_nodes_in_group("enemy").size() >= 3:
			break
	if target != null:
		var away := (_player.global_position - target.global_position)
		away.y = 0.0
		away = away.normalized() if away.length() > 0.1 else Vector3.BACK
		_player.global_position = target.global_position + away * 3.0
		var to := target.global_position - _player.global_position
		for i in 20:
			_unpause()
			_player.call("submit_frame", InputFrame.make(i, Vector2.ZERO, atan2(-to.x, -to.z), 0, 0))
			await physics_frame
	var db := load("res://src/gameplay/progression/item_database.gd") as GDScript
	for id: String in ITEMS:
		for it: Dictionary in db.data().get("items", []):
			if str(it.get("id", "")) == id:
				_player.call("add_item", it)
		for wait: float in [0.15, 0.45, 0.6]:
			await create_timer(wait).timeout
			await _shot()
		await create_timer(1.2).timeout
	quit()


func _shot() -> void:
	_n += 1
	var img := root.get_viewport().get_texture().get_image()
	var file := "%s-%02d.jpg" % [_suffix, _n]
	print("SHOT ", file, " ", img.save_jpg(ProjectSettings.globalize_path(DIR + file), 0.85))


func _unpause() -> void:
	if paused:
		var ui := current_scene.get_node_or_null("LevelUpUI")
		if ui and bool(ui.get("_open")):
			ui.set("_opened_ms", -100000)
			ui.call("_pick", 0)
		paused = false
	if _player and _player.get("max_health") != null:
		_player.set("health", float(_player.get("max_health")))


func _nearest_enemy() -> Node3D:
	var best: Node3D = null
	var best_d := INF
	for e: Node in get_nodes_in_group("enemy"):
		var n := e as Node3D
		if n == null or not is_instance_valid(n) or bool(n.get("is_dead")):
			continue
		var d := n.global_position.distance_squared_to(_player.global_position)
		if d < best_d:
			best_d = d
			best = n
	return best
