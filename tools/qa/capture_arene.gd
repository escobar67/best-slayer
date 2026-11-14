extends SceneTree
## Captures de l'arène depuis la CAMÉRA DE JEU (chantier « vraie arène », 2026-11-14).
##   depart     : héros au point d'apparition, regard vers le nord (astrolabe)
##   astrolabe  : héros au sud de l'arène, toute la cour et l'astrolabe dans le champ
##   estrade    : héros monté sur une estrade (ou la plateforme de l'ancienne arène)
##   vague      : une vague de 24 ennemis autour du héros
##   large      : vue large en plongée de toute l'arène (caméra libre)
## Graine fixe (20261114) : même arène à chaque capture.
## xvfb-run -a -s "-screen 0 1920x1080x24" <godot> --path . --rendering-driver opengl3 --resolution 1920x1080 \
##   --audio-driver Dummy -s res://tools/qa/capture_arene.gd -- <avant|apres>
## Fichiers : production/qa/evidence/arene-<vue>-<étiquette>-2026-11-14.png

const OUT := "res://production/qa/evidence/"
const DATE := "2026-11-14"
const SEED := 20261114
const InputFrame := preload("res://src/gameplay/player/input_frame.gd")

var _tag := "apres"
var _only := ""
var _player: CharacterBody3D


func _initialize() -> void:
	var args := OS.get_cmdline_user_args()
	if args.size() > 0:
		_tag = str(args[0])
	if args.size() > 1:
		_only = str(args[1])
	_run.call_deferred()


func _wait(n: int) -> void:
	for i in n:
		await process_frame


func _shot(label: String) -> void:
	await _wait(3)
	var img := root.get_viewport().get_texture().get_image()
	var path := OUT + "arene-%s-%s-%s.png" % [label, _tag, DATE]
	print("SHOT ", label, " ", img.get_size(), " err=", img.save_png(ProjectSettings.globalize_path(path)),
		" appels de dessin ", Performance.get_monitor(Performance.RENDER_TOTAL_DRAW_CALLS_IN_FRAME),
		" fps ", Engine.get_frames_per_second())


## Place le héros, oriente la caméra (lacet, tangage en degrés) et laisse la physique le poser au sol.
func _place(pos: Vector3, yaw: float, pitch_deg := -15.0, frames := 40) -> void:
	_player.global_position = pos
	_player.velocity = Vector3.ZERO
	var arm := _player.get("spring_arm") as Node3D
	arm.rotation.x = deg_to_rad(pitch_deg)
	for i in frames:
		_player.submit_frame(InputFrame.make(0, Vector2.ZERO, yaw, 0))
		await physics_frame


func _dais_top() -> Vector3:
	var terrain := current_scene.get_node_or_null("Terrain")
	if terrain != null and terrain.has_method("dais_tops"):
		var tops: Array = terrain.call("dais_tops")
		if not tops.is_empty():
			return tops[0]
	return Vector3(6, 0.7, -6)   # plateforme Block1 de l'ancienne arène


func _wanted(label: String) -> bool:
	return _only == "" or _only == label


func _run() -> void:
	var settings := root.get_node("MatchSettings")
	settings.set("hero", "fantassin")
	settings.set("seed", SEED)
	change_scene_to_file("res://src/levels/arena/arena.tscn")
	await _wait(40)
	_player = get_first_node_in_group("player") as CharacterBody3D
	_player.set("_hurt_left", 9999.0)
	_player.set("_hurt_ticks", 100000)
	var wm: Node = current_scene.get_node("WaveManager")
	wm.call("_enter", wm.Phase.BREAK)
	wm.set_physics_process(false)
	var hud := current_scene.get_node_or_null("HUD") as CanvasLayer
	for n in ["HUD/Banner", "HUD/Subtitle"]:
		var l := current_scene.get_node_or_null(n) as CanvasItem
		if l:
			l.modulate.a = 0.0   # bandeau « Vague 1 » masqué : il cache le décor
	if _wanted("depart"):
		await _place(Vector3(0, 0.2, 0), 0.0, -12.0, 120)   # le modèle du héros se charge pendant les premières images
		await _shot("depart")
	if _wanted("astrolabe"):
		await _place(Vector3(0, 0.2, 22), 0.0, -4.0)
		await _shot("astrolabe")
	if _wanted("estrade"):
		var top := _dais_top()
		var from := Vector3(top.x, 0, top.z)
		var yaw := atan2(-from.x, -from.z) + PI    # dos au centre de l'arène : on regarde vers le bord
		await _place(top + Vector3.UP * 0.3, yaw, -18.0, 60)
		print("ESTRADE héros posé à ", _player.global_position, " sommet visé ", top)
		await _shot("estrade")
	if _wanted("vague"):
		await _place(Vector3(0, 0.2, 4), 0.0, -16.0, 10)
		wm.set("current_wave", 5)
		for i in 24:
			var a := float(i) / 24.0 * TAU
			var r := 6.0 + float(i % 4) * 2.5
			wm.call("_spawn_enemy", {"type": ["faucheur", "tireur", "tank", "petard"][i % 4], "elite": i == 5, "affix": ""},
				Vector3(cos(a) * r, 0.0, 4.0 + sin(a) * r))
		for i in 45:
			_player.submit_frame(InputFrame.make(0, Vector2.ZERO, 0.0, 0))
			await physics_frame
		await _shot("vague")
		for e in get_nodes_in_group("enemy"):
			e.queue_free()
	if _wanted("large"):
		if hud:
			hud.visible = false
		var cam := Camera3D.new()
		root.add_child(cam)
		cam.fov = 70.0
		cam.global_position = Vector3(-26, 48, 52)
		cam.look_at(Vector3(0, 0, -6))
		cam.current = true
		await _shot("large")
		cam.global_position = Vector3(0, 8, 34)
		cam.look_at(Vector3(0, 9, -40))
		await _shot("fond")
	quit()
