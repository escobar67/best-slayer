extends SceneTree
## Combos avancés des héros (2026-11-14) vus depuis la CAMÉRA DE JEU, dans l'arène, face à trois Faucheurs immobiles.
## Entrées injectées tick par tick (clic, clic maintenu, saut), comme un joueur. Une planche par héros :
##   production/qa/evidence/combos-<héros>-<étiquette>-2026-11-14.png (images 960 × 540, deux colonnes).
## xvfb-run -a -s "-screen 0 1920x1080x24" <godot> --path . --rendering-driver opengl3 --resolution 1920x1080 \
##   --audio-driver Dummy -s res://tools/qa/capture_combos.gd -- <étiquette> [héros…]

const OUT := "res://production/qa/evidence/"
const DATE := "2026-11-14"
const SEED := 20261114
const InputFrame := preload("res://src/gameplay/player/input_frame.gd")
const A := InputFrame.ATTACK
const J := InputFrame.JUMP
const HEROES := ["fantassin", "breche", "severe", "demain_9"]

var _tag := "apres"
var _player: CharacterBody3D
var _shots: Array[Image] = []
var _labels: Array[String] = []


func _initialize() -> void:
	_run.call_deferred()


func _run() -> void:
	# Rendu logiciel lent (≈ 1 image/s) : le moteur fait au plus 8 ticks de physique par image mais les effets
	# (tweens) vieillissent du temps réel et disparaissent avant la prise. On ralentit le temps pour les remettre
	# au rythme de la simulation.
	Engine.time_scale = 0.13
	var args := Array(OS.get_cmdline_user_args())
	if not args.is_empty():
		_tag = str(args.pop_front())
	var heroes: Array = args if not args.is_empty() else HEROES
	for hero: String in heroes:
		await _load(hero)
		_shots.clear()
		_labels.clear()
		match hero:
			"fantassin": await _fantassin()
			"breche": await _breche()
			"severe": await _severe()
			"demain_9": await _demain()
		_sheet(hero)
	quit()


func _load(hero: String) -> void:
	var settings := root.get_node("MatchSettings")
	settings.set("hero", hero)
	settings.set("seed", SEED)
	change_scene_to_file("res://src/levels/arena/arena.tscn")
	for i in 40:
		await process_frame
	_player = get_first_node_in_group("player") as CharacterBody3D
	_player.set("hub_mode", true)
	var wm: Node = current_scene.get_node("WaveManager")
	wm.call("_enter", wm.Phase.BREAK)
	wm.set_physics_process(false)
	var hud := current_scene.get_node_or_null("HUD") as CanvasLayer
	if hud:
		hud.visible = false
	_player.global_position = Vector3(0, 0.2, 6)
	(_player.get("spring_arm") as Node3D).rotation.x = deg_to_rad(-16.0)
	for at: Vector3 in [Vector3(-3.2, 0.0, 2.6), Vector3(0.0, 0.0, 1.0), Vector3(3.2, 0.0, 2.6)]:
		wm.call("_spawn_enemy", {"type": "faucheur", "elite": false, "affix": ""}, at)
	await physics_frame
	# Cibles immobiles et increvables, posées en arc devant le héros
	var spots := [Vector3(-3.2, 0.0, 2.6), Vector3(0.0, 0.0, 1.0), Vector3(3.2, 0.0, 2.6)]
	var enemies := get_nodes_in_group("enemy")
	for i in enemies.size():
		var e := enemies[i] as Node3D
		e.set_physics_process(false)
		e.global_position = spots[i % spots.size()]
		e.set("health", 100000.0)
		e.set("max_health", 100000.0)
	await _ticks(110)   # le modèle du héros se charge pendant les premières images


## `n` ticks ; `buttons` appuyé au premier tick, `held` tenu à chaque tick.
func _ticks(n: int, buttons := 0, held := 0) -> void:
	for i in n:
		_player.submit_frame(InputFrame.make(0, Vector2.ZERO, 0.0, buttons if i == 0 else 0, held))
		await physics_frame


func _shot(label: String) -> void:
	# Le héros est figé le temps de la prise : sans entrée injectée, il lirait le clavier (clic relâché)
	_player.set_physics_process(false)
	await RenderingServer.frame_post_draw
	await RenderingServer.frame_post_draw
	var img := root.get_viewport().get_texture().get_image()
	img.resize(960, 540, Image.INTERPOLATE_LANCZOS)
	_shots.append(img)
	_labels.append(label)
	_player.set_physics_process(true)
	print("SHOT ", label)


func _reset_pos() -> void:
	await _ticks(30)
	_player.global_position = Vector3(0, 0.2, 6)
	_player.velocity = Vector3.ZERO
	await _ticks(20)


func _charge_cfg() -> Dictionary:
	return _player.get("hero")["combos"]["charge"]


func _fantassin() -> void:
	var c := _charge_cfg()
	await _ticks(1, A, A)
	await _ticks(int(c["hold_ticks"]) + 40, 0, A)
	await _shot("Estoc chargé : charge")
	await _ticks(4)
	await _shot("Estoc chargé : ruée")
	await _reset_pos()
	await _ticks(16, A)
	await _ticks(15, A)
	await _ticks(18)
	await _ticks(28, A)
	await _shot("Moulinet (clic, clic, pause, clic)")
	await _reset_pos()
	await _ticks(6, A)
	await _ticks(7, J)
	await _shot("Lame montante (clic puis saut)")


func _breche() -> void:
	var c := _charge_cfg()
	await _ticks(1, A, A)
	await _ticks(int(c["hold_ticks"]) + 50, 0, A)
	await _shot("Mur d'acier : charge")
	await _ticks(5)
	await _shot("Poussée des remparts")
	await _reset_pos()
	await _ticks(6, J)
	await _ticks(1, A)
	for i in 30:
		await _ticks(1)
		if not bool(_player.get("_plunging")):
			break
	await _ticks(3)
	await _shot("Chute du rempart : faille")
	await _reset_pos()
	await _ticks(6, A)
	await _ticks(10, J)
	await _shot("Bond du bélier (clic puis saut)")


func _severe() -> void:
	var c := _charge_cfg()
	await _ticks(1, A, A)
	await _ticks(int(c["hold_ticks"]) + 50, 0, A)
	await _shot("Éventail d'éclats : charge")
	await _ticks(7)
	await _shot("Éventail d'éclats")
	await _reset_pos()
	await _ticks(14, J)
	var cast: Dictionary = _player.get("hero")["levitation"]["air_cast"]
	await _ticks(int(cast["impact_tick"]) - 1, A)
	var kit: RefCounted = _player.get("_roster_kit")
	print("FRAPPE héros ", _player.global_position, " impact visé ", kit.get("_air_target"))
	await _ticks(4)
	await _shot("Frappe céleste (devant elle)")
	await _ticks(80)
	await _reset_pos()
	await _ticks(4, A)
	await _ticks(5, J)
	await _shot("Envol de braise (clic puis saut)")


func _demain() -> void:
	_player.global_position = Vector3(0, 0.2, 3.6)   # piqué lancé à portée du Faucheur du milieu
	await _ticks(10)
	await _ticks(10, J)
	await _ticks(4, A)
	await _shot("Piqué")
	var moves: RefCounted = _player.get("_moves")
	for i in 30:
		if int(moves.get("dive_bounces")) > 0:
			break
		await _ticks(1)
	await _ticks(8)
	await _shot("Piqué : rebond")
	await _reset_pos()
	var c := _charge_cfg()
	await _ticks(1, A, A)
	await _ticks(int(c["hold_ticks"]) + int(c["full_ticks"]) + 2, 0, A)
	await _shot("Élan : charge")
	await _ticks(4)
	await _shot("Élan : genou volant")
	await _ticks(int(c["echo_delay_ticks"]) + 2)
	await _shot("Élan : écho")
	await _reset_pos()
	var phases: Array = _player.get("hero")["attack"]["phases"]
	var swing := int(phases[0]) + int(phases[1]) + int(phases[2]) + 1
	await _ticks(swing, A)
	await _ticks(swing, A)
	await _ticks(16)
	var pause: Dictionary = _player.get("hero")["combos"]["pause_finisher"]
	await _ticks(int(pause["echo_delay_ticks"]) + 10, A)
	await _shot("Talon à retardement : écho")


func _sheet(hero: String) -> void:
	var cols := 2
	var rows := ceili(float(_shots.size()) / float(cols))
	var sheet := Image.create(960 * cols, 540 * rows, false, Image.FORMAT_RGB8)
	sheet.fill(Color(0.05, 0.05, 0.07))
	for i in _shots.size():
		var img := _shots[i]
		img.convert(Image.FORMAT_RGB8)
		sheet.blit_rect(img, Rect2i(0, 0, 960, 540), Vector2i((i % cols) * 960, (i / cols) * 540))
	var path := OUT + "combos-%s-%s-%s.png" % [hero, _tag, DATE]
	print("SHEET ", path, " ", _labels, " err=", sheet.save_png(ProjectSettings.globalize_path(path)))
