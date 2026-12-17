extends SceneTree
## Captures du PROTOTYPE des portails tournants (2026-12-17) depuis la CAMÉRA DE JEU, carte cachée `proto_portails`.
## Le héros (invulnérable) reste au centre, la vague 1 se joue normalement ; une capture toutes les quelques secondes
## montre les portails qui s'allument, s'ouvrent et se referment ailleurs. Puis une vue de dessus (caméra libre).
## Graine fixe 20261217.
## xvfb-run -a -s "-screen 0 1600x900x24" <godot> --path . --rendering-driver opengl3 --resolution 1600x900 \
##   --audio-driver Dummy -s res://tools/qa/capture_portails_tournants.gd [-- tardive]
## Fichiers : production/qa/evidence/portails-tournants-<n>-2026-12-17.png ; journal des portails dans la console.

const OUT := "res://production/qa/evidence/"
const DATE := "2026-12-17"
const SEED := 20261217
const InputFrame := preload("res://src/gameplay/player/input_frame.gd")

var _player: CharacterBody3D
var _wm: Node


## Argument « tardive » : la partie démarre à la vague 20 (palier à 6-7 portails) ; fichiers suffixés « -v20 ».
var _late := false


func _initialize() -> void:
	_late = OS.get_cmdline_user_args().has("tardive")
	_run.call_deferred()


func _shot(label: String) -> void:
	for i in 2:
		await process_frame
	var img := root.get_viewport().get_texture().get_image()
	var path := OUT + "portails-tournants-%s%s-%s.png" % [label, "-v20" if _late else "", DATE]
	var rot: RefCounted = _wm.get("_rot")
	var ids: Array = rot.call("active_ids") if rot != null else []
	var states: Array = ids.map(func(i: int) -> String: return "%d:%s" % [i, ["lueur", "ouvert", "ferme"][int(rot.call("state_of", i))]])
	print("SHOT ", label, " err=", img.save_png(ProjectSettings.globalize_path(path)), " portails ", states,
		" vague ", rot.get("used_wave") if rot != null else [], " ennemis ", get_nodes_in_group("enemy").size(), " numéro ", _wm.get("current_wave"))


func _hold(seconds: float, yaw: float) -> void:
	for i in roundi(seconds * 60.0):
		_player.submit_frame(InputFrame.make(0, Vector2.ZERO, yaw, 0))
		await physics_frame


func _run() -> void:
	var settings := root.get_node("MatchSettings")
	settings.set("hero", "fantassin")
	settings.set("seed", SEED)
	change_scene_to_file("res://src/levels/proto_portails/proto_portails_arena.tscn")
	for i in 40:
		await process_frame
	_player = get_first_node_in_group("player") as CharacterBody3D
	_player.set("_hurt_left", 9999.0)
	_player.set("_hurt_ticks", 1000000)
	_player.global_position = Vector3(0, 0.2, 6)
	_wm = current_scene.get_node("WaveManager")
	(_player.get("spring_arm") as Node3D).rotation.x = deg_to_rad(-22.0)
	await _hold(5.6, 0.0)
	if _late:
		# vague 1 terminée d'office, puis la vague 20 part tout de suite
		for e in get_nodes_in_group("enemy"):
			e.queue_free()
		_wm.call("_end_wave")
		_wm.set("current_wave", 19)
		_wm.call("_start_next_wave")
		await _hold(1.1, 0.0)   # préparation (5 s) puis début de vague : les premiers portails s'allument
	await _shot("1-lueur")
	await _hold(1.2, 0.0)
	await _shot("2-sorties")
	for n in 3:
		await _hold(4.0, PI * 0.5 * float(n + 1))
		await _shot("%d-rotation" % (n + 3))
	var hud := current_scene.get_node_or_null("HUD") as CanvasLayer
	if hud:
		hud.visible = false
	var cam := Camera3D.new()
	root.add_child(cam)
	cam.fov = 60.0
	cam.global_position = Vector3(0, 62, 30)
	cam.look_at(Vector3.ZERO)
	cam.make_current()
	await _shot("6-dessus")
	quit(0)
