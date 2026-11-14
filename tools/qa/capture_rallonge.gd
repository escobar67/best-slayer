extends SceneTree
## Rallonge d'énergie de l'épée du Fantassin (2026-11-14) : épée au repos sans bonus, puis avec un bonus de portée de
## combo (sword_reach_mult), au repos et en plein coup, depuis la CAMÉRA DE JEU dans l'arène, plus un gros plan.
## xvfb-run -a -s "-screen 0 1920x1080x24" <godot> --path . --rendering-driver opengl3 --resolution 1920x1080 \
##   --audio-driver Dummy -s res://tools/qa/capture_rallonge.gd -- <étiquette> [bonus de portée, défaut 0.35]
## Fichier : production/qa/evidence/rallonge-<étiquette>-2026-11-14.png (images 960 × 540, deux colonnes)

const OUT := "res://production/qa/evidence/"
const InputFrame := preload("res://src/gameplay/player/input_frame.gd")
const A := InputFrame.ATTACK

var _player: CharacterBody3D
var _shots: Array[Image] = []


func _initialize() -> void:
	_run.call_deferred()


func _run() -> void:
	Engine.time_scale = 0.13   # rendu logiciel lent : les effets gardent le rythme de la simulation (capture_combos.gd)
	var args := Array(OS.get_cmdline_user_args())
	var tag: String = args[0] if args.size() > 0 else "apres"
	var bonus := float(args[1]) if args.size() > 1 else 0.35
	var settings := root.get_node("MatchSettings")
	settings.set("hero", "fantassin")
	settings.set("seed", 20261114)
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
	await _ticks(110)
	await _shot()                                    # épée sans bonus
	_player.call("add_item", {"id": "qa_rallonge", "stats": {"sword_reach_mult": bonus}})
	await _ticks(20)
	await _shot()                                    # rallonge au repos
	await _ticks(9, A)
	await _shot()                                    # rallonge en plein coup
	# gros plan de côté sur l'épée
	var sword := _player.get("_sword_mesh") as Node3D
	var cam := Camera3D.new()
	cam.fov = 30.0
	current_scene.add_child(cam)
	await _ticks(40)
	_player.set_physics_process(false)
	var mid := sword.global_position + sword.global_basis.y * 0.5
	cam.global_position = mid + _player.global_basis.x * -2.2 + Vector3.UP * 0.3
	cam.look_at(mid)
	cam.current = true
	await _shot()
	var sheet := Image.create(960 * 2, 540 * 2, false, Image.FORMAT_RGB8)
	for i in _shots.size():
		var img := _shots[i]
		img.convert(Image.FORMAT_RGB8)
		sheet.blit_rect(img, Rect2i(0, 0, 960, 540), Vector2i((i % 2) * 960, (i / 2) * 540))
	var path := OUT + "rallonge-%s-2026-11-14.png" % tag
	print("SHEET ", path, " err=", sheet.save_png(ProjectSettings.globalize_path(path)))
	quit()


func _ticks(n: int, buttons := 0) -> void:
	for i in n:
		_player.submit_frame(InputFrame.make(0, Vector2.ZERO, 0.0, buttons if i == 0 else 0, 0))
		await physics_frame


func _shot() -> void:
	_player.set_physics_process(false)
	await RenderingServer.frame_post_draw
	await RenderingServer.frame_post_draw
	var img := root.get_viewport().get_texture().get_image()
	img.resize(960, 540, Image.INTERPOLATE_LANCZOS)
	_shots.append(img)
	_player.set_physics_process(true)
