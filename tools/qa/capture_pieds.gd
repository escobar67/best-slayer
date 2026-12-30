extends SceneTree
## Pieds d'un héros EN JEU, caméra latérale basse (2026-12-30) : arrêt de course puis premier coup, une vue toutes les
## `PAS` images, pour juger l'appui et la jambe qui frappe image par image.
## xvfb-run -a -s "-screen 0 1280x720x24" <godot> --path . --rendering-driver opengl3 --resolution 640x480 --fixed-fps 60 \
##   --audio-driver Dummy -s res://tools/qa/capture_pieds.gd -- <dossier absolu> <héros> <arret|coup>

const InputFrame := preload("res://src/gameplay/player/input_frame.gd")
const PAS := 3

var _player: Node3D
var _move := Vector2.ZERO


func _initialize() -> void:
	_run.call_deferred()


func _hold(ticks: int, buttons := 0) -> void:
	for f in ticks:
		_player.call("submit_frame", InputFrame.make(0, _move, float(_player.get("pivot").rotation.y), buttons if f == 0 else 0))
		await physics_frame


func _run() -> void:
	var args := OS.get_cmdline_user_args()
	DirAccess.make_dir_recursive_absolute(args[0])
	RenderingServer.render_loop_enabled = false   # rendu seulement aux vues : à garder avec --fixed-fps
	root.get_node("MatchSettings").set("hero", args[1])
	root.get_node("MatchSettings").set("mutators", "off")
	change_scene_to_file("res://src/levels/arena/arena_jour.tscn")
	for i in 12:
		await process_frame
	current_scene.get_node("WaveManager").set_physics_process(false)
	_player = get_first_node_in_group("player") as Node3D
	await _hold(120)
	for ui: CanvasLayer in root.find_children("*", "CanvasLayer", true, false):
		ui.visible = false
	var pivot := _player.get("pivot") as Node3D
	var side := pivot.global_basis.x
	var cam := Camera3D.new()
	current_scene.add_child(cam)
	cam.fov = 45.0
	cam.make_current()
	if args[2] == "arret":
		_move = Vector2(0, -1)
		await _hold(60)
		_move = Vector2.ZERO
		await _hold(6)
	var spot := _player.global_position - pivot.global_basis.z * 0.3
	cam.look_at_from_position(spot + side * 4.2 + Vector3.UP * 0.9, spot + Vector3.UP * 0.85, Vector3.UP)
	for k in 8:
		await _hold(PAS if k > 0 else 1, InputFrame.ATTACK if k == 0 and args[2] == "coup" else 0)
		RenderingServer.render_loop_enabled = true
		await process_frame
		await process_frame
		root.get_viewport().get_texture().get_image().save_jpg(args[0].path_join("%s-%s-%d.jpg" % [args[1], args[2], k]), 0.9)
		RenderingServer.render_loop_enabled = false
	print("CAPTURES OK")
	quit()
