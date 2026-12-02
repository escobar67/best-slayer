extends SceneTree
## Contrôle du 2026-12-02 (PR #155, priorité 1 de l'audit du 2026-11-30) : vraie partie de Brèche lancée au Radôme par
## l'écran de chargement (comme depuis le menu), arrivée comprise, puis combat piloté (attaques, compétence, dash,
## ultime) pour relever les erreurs moteur des effets (`add_child()` refusé, `!is_inside_tree()`).
## Linux : <godot> --headless --path . --fixed-fps 60 --audio-driver Dummy -s res://tools/qa/audit_breche_fx.gd
##   -- [secondes de combat, défaut 40] [héros, défaut breche] [carte, défaut radome] [captures]
## Avec « captures » (sous xvfb-run, `--rendering-driver opengl3`) : images de l'arrivée dès que l'écran de chargement
## s'efface, puis du combat, dans production/qa/evidence/<héros>-effets-2026-12-02/ ; le combat est alors réduit.
## Les erreurs sortent dans la sortie du moteur ; la ligne « AUDIT-FX terminé » marque la fin du parcours.

const InputFrame := preload("res://src/gameplay/player/input_frame.gd")
## Chargés à l'exécution : leurs dépendances lisent des autochargements absents à la compilation d'un script `-s`.
var LoadingScreen: GDScript
var MapCatalog: GDScript

var _player: CharacterBody3D
var _shots := false
var _dir := ""
var _shot_n := 0


func _initialize() -> void:
	_run.call_deferred()


func _run() -> void:
	LoadingScreen = load("res://src/ui/loading_screen.gd")
	MapCatalog = load("res://src/core/map_catalog.gd")
	var args := OS.get_cmdline_user_args()
	var seconds := float(args[0]) if args.size() > 0 else 40.0
	var hero := str(args[1]) if args.size() > 1 else "breche"
	var map := str(args[2]) if args.size() > 2 else "radome"
	_shots = args.size() > 3 and str(args[3]) == "captures"
	_dir = "res://production/qa/evidence/%s-effets-2026-12-02/" % hero
	if _shots:
		DirAccess.make_dir_recursive_absolute(ProjectSettings.globalize_path(_dir))
	var settings := root.get_node("MatchSettings")
	settings.set("hero", hero)
	settings.set("map", map)
	settings.set("seed", 4242)
	settings.set("mode", "complete")
	settings.set("intro", true)   # arrivée des héros, comme depuis le menu (`main_menu.gd`)
	var data: GDScript = load("res://src/core/game_data.gd")
	var scene_path := str(MapCatalog.scene(data.get_domain("arena_maps"), map))
	print("AUDIT-FX lancement ", hero, " sur ", map, " (", scene_path, ")")
	LoadingScreen.launch(self, scene_path, LoadingScreen.solo_info())
	for i in 600:
		await process_frame
		_player = get_first_node_in_group("player") as CharacterBody3D
		if _player != null and LoadingScreen.get("current") == null:
			break
	print("AUDIT-FX arène prête, héros ", _player != null)
	# arrivée jouée en entier sans commande
	for i in 240:
		if _shots and i % 8 == 0 and i <= 96:
			await _shot("arrivee")
		await physics_frame
	print("AUDIT-FX arrivée finie, combat")
	await _drive(seconds)
	print("AUDIT-FX terminé")
	quit()


func _drive(seconds: float) -> void:
	for i in int(seconds * 60.0):
		_keep_alive()
		if _player == null or not is_instance_valid(_player):
			_player = get_first_node_in_group("player") as CharacterBody3D
			await physics_frame
			continue
		var buttons := 0
		if i % 9 == 0:
			buttons |= InputFrame.ATTACK
		if i % 97 == 0:
			buttons |= InputFrame.SKILL
		if i % 131 == 0:
			buttons |= InputFrame.DASH
		if i % 211 == 0:
			buttons |= InputFrame.ULTIMATE
		var move := Vector2.ZERO
		var pivot := _player.get("pivot") as Node3D
		var yaw := pivot.rotation.y if pivot != null else 0.0
		var target := _nearest_enemy()
		if target != null:
			var to := target.global_position - _player.global_position
			yaw = atan2(-to.x, -to.z)
			move = Vector2(0, -1) if Vector2(to.x, to.z).length() > 1.4 else Vector2.ZERO
		if _shots and i % 45 == 20:
			await _shot("combat")
		if _player.has_method("submit_frame"):
			_player.call("submit_frame", InputFrame.make(i, move, yaw, buttons, InputFrame.ATTACK if i % 200 < 30 else 0))
		await physics_frame


func _shot(moment: String) -> void:
	_shot_n += 1
	var img := root.get_viewport().get_texture().get_image()
	var file := "%02d-%s.jpg" % [_shot_n, moment]
	print("AUDIT-FX image ", file, " ", img.save_jpg(ProjectSettings.globalize_path(_dir + file), 0.85))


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


func _keep_alive() -> void:
	if paused:
		var ui := current_scene.get_node_or_null("LevelUpUI") if current_scene != null else null
		if ui and bool(ui.get("_open")):
			ui.set("_opened_ms", -100000)
			ui.call("_pick", 0)
		if paused:
			var srv := current_scene.get_node_or_null("MatchServer") if current_scene != null else null
			if srv:
				srv.call("set_paused", false)
			paused = false
	if _player and is_instance_valid(_player) and _player.get("max_health") != null:
		_player.set("health", float(_player.get("max_health")))
