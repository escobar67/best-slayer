extends SceneTree
## Audit du 2026-11-15 : parcours automatique du jeu pour relever les erreurs du moteur (« SCRIPT ERROR », « ERROR »)
## avant publication. Écran titre (lancement, chaque héros, options), hub (stations, mannequin), tutoriel, Cour des
## Astres Morts, puis une partie par héros : déplacement, attaques, compétence, dash, ultime, sauts ; écrans de
## montée de niveau choisis aussitôt, menu Échap ouvert puis refermé ; héros maintenu en vie pour aller loin.
## Les erreurs s'affichent dans la sortie du moteur ; `tools/qa/audit_erreurs.py` les regroupe.
## Linux : <godot> --headless --path . --fixed-fps 60 --audio-driver Dummy -s res://tools/qa/audit_parcours.gd
##   -- [secondes de partie par héros, défaut 90] [mode=complete|tranche] [héros…]

const InputFrame := preload("res://src/gameplay/player/input_frame.gd")
const MENU := "res://src/ui/main_menu.tscn"
const HUB := "res://src/levels/hub/hub.tscn"
const TUTORIAL := "res://src/levels/tutorial/tutorial.tscn"
const COURT := "res://src/levels/astres_morts/cour_des_astres_morts.tscn"
const ARENA := "res://src/levels/arena/arena.tscn"
const IDS := ["fantassin", "breche", "severe", "demain_9"]

var _player: CharacterBody3D


func _initialize() -> void:
	_run.call_deferred()


func _wait(n: int) -> void:
	for i in n:
		await process_frame


func _step(label: String) -> void:
	print("AUDIT étape : ", label)


func _open(scene: String) -> void:
	paused = false
	change_scene_to_file(scene)
	await _wait(20)
	_player = get_first_node_in_group("player") as CharacterBody3D


func _run() -> void:
	var args := OS.get_cmdline_user_args()
	var seconds := float(args[0]) if args.size() > 0 else 90.0
	var mode := "complete"
	var heroes: Array = []
	for arg: String in args.slice(1):
		if arg.begins_with("mode="):
			mode = arg.trim_prefix("mode=")
		else:
			heroes.append(arg)
	if heroes.is_empty():
		heroes = IDS
	_step("écran titre")
	await _open(MENU)
	var menu := current_scene
	menu.call("_open_launch")
	await _wait(5)
	for id: String in IDS:
		menu.call("_select_hero", id)
		await _wait(5)
	menu.call("_close_roster")
	await _wait(3)
	_step("hub")
	await _open(HUB)
	await _drive(8.0, true)
	for panel in ["arena_door", "wardrobe", "records", "options", "combos"]:
		current_scene.call("_on_station_used", panel)
		await _wait(5)
		current_scene.call("_on_cancel")
		await _wait(3)
	_step("tutoriel")
	await _open(TUTORIAL)
	await _drive(10.0, false)
	_step("cour des astres morts")
	await _open(COURT)
	await _drive(8.0, false)
	for id: String in heroes:
		_step("partie " + id)
		root.get_node("MatchSettings").set("hero", id)
		root.get_node("MatchSettings").set("seed", 4242)
		root.get_node("MatchSettings").set("mode", mode)
		await _open(ARENA)
		await _drive(seconds, false)
		var waves := current_scene.find_child("WaveManager", true, false)
		print("AUDIT ", id, " : vague ", waves.get("current_wave") if waves != null else "?", " · ennemis ",
				get_nodes_in_group("enemy").size())
		for e: Node in get_nodes_in_group("enemy"):
			var n := e as Node3D
			print("AUDIT   reste : %s (%s) pv %s / %s, mort %s, position %s, distance au héros %.1f m" % [n.name,
					n.scene_file_path.get_file(), n.get("health"), n.get("max_health"), n.get("is_dead"),
					n.global_position.round(), n.global_position.distance_to(_player.global_position) if _player else -1.0])
		_step("menu Échap " + id)
		_toggle_pause()
		await _wait(5)
		_toggle_pause()
		await _wait(5)
		if id == heroes[0]:
			await _suspend_and_resume()
		if id == heroes[-1]:
			await _lose_and_go_to_hub()
	_step("fin")
	paused = false
	change_scene_to_file(MENU)
	await _wait(10)
	print("AUDIT terminé")
	quit()


## Suspend la partie entre deux vagues (menu Échap > Suspendre et quitter), puis la reprend depuis l'écran titre.
func _suspend_and_resume() -> void:
	_step("suspension")
	var waves := current_scene.find_child("WaveManager", true, false)
	for i in 60 * 150:   # au plus 150 s de jeu pour atteindre un entracte
		if waves == null or bool(waves.call("can_suspend")):
			break
		_keep_alive()
		if _player != null and is_instance_valid(_player) and i % 9 == 0:
			_player.call("submit_frame", InputFrame.make(i, Vector2(cos(i * 0.02), sin(i * 0.02)), 0.0, InputFrame.ATTACK))
		await physics_frame
	if waves == null or not bool(waves.call("suspend")):
		print("AUDIT suspension impossible (pas d'entracte atteint)")
		return
	await _open(MENU)
	_step("reprise")
	current_scene.call("_resume")
	await _wait(20)
	_player = get_first_node_in_group("player") as CharacterBody3D
	await _drive(10.0, false)


## Laisse les ennemis venir à bout du héros (vies comprises), puis quitte l'écran de fin vers le hub.
func _lose_and_go_to_hub() -> void:
	_step("défaite")
	var hud := current_scene.find_child("HUD", true, false)
	for i in 60 * 240:
		if paused:
			var ui := current_scene.get_node_or_null("LevelUpUI")
			if ui and bool(ui.get("_open")):
				ui.set("_opened_ms", -100000)
				ui.call("_pick", 0)
		if hud != null and hud.get("end_screen") != null:
			break
		await physics_frame
	var screen: Node = hud.get("end_screen") if hud != null else null
	if screen == null:
		print("AUDIT pas d'écran de fin après 4 min")
		return
	_step("écran de fin")
	await _wait(60)
	screen.emit_signal("hub_requested")
	await _wait(30)
	print("AUDIT après la fin : ", current_scene.scene_file_path if current_scene else "?")


func _toggle_pause() -> void:
	var event := InputEventAction.new()
	event.action = "ui_cancel"
	event.pressed = true
	root.push_input(event)
	var release := InputEventAction.new()
	release.action = "ui_cancel"
	release.pressed = false
	root.push_input(release)


## Fait jouer le héros `seconds` secondes (images physiques à 60 Hz) : tourne en rond en attaquant, avec compétence,
## dash, saut et ultime à intervalles réguliers.
func _drive(seconds: float, hub: bool) -> void:
	var frames := int(seconds * 60.0)
	for i in frames:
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
		if i % 173 == 0:
			buttons |= InputFrame.JUMP
		if i % 211 == 0 and not hub:
			buttons |= InputFrame.ULTIMATE
		var angle := i * 0.02
		var move := Vector2(cos(angle), sin(angle))
		var pivot := _player.get("pivot") as Node3D
		var yaw := pivot.rotation.y if pivot != null else 0.0
		var target := _nearest_enemy()
		_watch_stuck(target, i)
		if target != null:
			# face à l'ennemi le plus proche (avant = -Z du pivot), s'en approche puis frappe sur place
			var to := target.global_position - _player.global_position
			yaw = atan2(-to.x, -to.z)
			move = Vector2(0, -1) if Vector2(to.x, to.z).length() > 1.4 else Vector2.ZERO
		if i % 1200 == 0 and not hub:
			var w := current_scene.find_child("WaveManager", true, false) if current_scene else null
			print("AUDIT suivi %ds : vague %s, ennemis %d, tués %s, pause %s, héros %s, cible %s" % [i / 60,
					w.get("current_wave") if w else "?", get_nodes_in_group("enemy").size(), w.get("kills") if w else "?",
					paused, _player.global_position.round(), target.global_position.round() if target else "aucune"])
		if _player.has_method("submit_frame"):
			_player.call("submit_frame", InputFrame.make(i, move, yaw, buttons, InputFrame.ATTACK if i % 200 < 30 else 0))
		await physics_frame


var _stuck_target: Node3D
var _stuck_since := 0
var _stuck_health: Variant


## Signale un ennemi que le héros frappe de près depuis 20 s sans lui faire perdre de vie (vague bloquée).
func _watch_stuck(target: Node3D, frame: int) -> void:
	if target == null or target != _stuck_target or target.get("health") != _stuck_health \
			or target.global_position.distance_to(_player.global_position) > 2.6:
		_stuck_target = target
		_stuck_since = frame
		_stuck_health = target.get("health") if target != null else null
		return
	if frame - _stuck_since == 1200:
		print("AUDIT ennemi intouchable : %s (%s) pv %s, position %s, héros %s" % [target.name,
				target.scene_file_path.get_file(), target.get("health"), target.global_position,
				_player.global_position])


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
	var pause_menu: Node = current_scene.find_child("PauseMenu", true, false) if current_scene != null else null
	if paused and pause_menu != null and bool(pause_menu.get("_open")):
		return   # menu Échap ouvert à dessein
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
	if _player and is_instance_valid(_player):
		# vie remise au maximum à chaque image (pas d'invulnérabilité forcée : `_hurt_ticks` bloquait les attaques)
		if _player.get("max_health") != null:
			_player.set("health", float(_player.get("max_health")))
