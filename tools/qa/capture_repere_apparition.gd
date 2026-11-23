extends SceneTree
## Repères d'apparition au sol (anneaux, code couleur du 2026-11-23) depuis la caméra de jeu : un repère de chaque
## couleur (corps à corps, tir, explosion, Élite) posé devant le héros, capturé en cours d'ouverture.
## Linux : xvfb-run -a -s "-screen 0 1600x900x24" <godot> --path . --rendering-driver opengl3 --resolution 1600x900 \
##   -s res://tools/qa/capture_repere_apparition.gd -- <suffixe>

var _suffix := "apres"


func _initialize() -> void:
	var args := OS.get_cmdline_user_args()
	if args.size() > 0:
		_suffix = args[0]
	_run.call_deferred()


func _frames(n: int) -> void:
	for i in n:
		await process_frame


func _run() -> void:
	root.get_node("MatchSettings").set("mutators", "off")
	change_scene_to_file("res://src/levels/arena/arena.tscn")
	await _frames(12)
	var waves := current_scene.get_node("WaveManager")
	waves.set_physics_process(false)
	var player := get_first_node_in_group("player") as Node3D
	var cam := player.get("camera") as Camera3D
	await _frames(20)
	var fwd := -cam.global_basis.z
	fwd.y = 0.0
	fwd = fwd.normalized()
	var right := fwd.cross(Vector3.UP).normalized()
	var p := player.global_position
	var spots := [["faucheur", false, 5.0, -2.5], ["tireur", false, 6.0, 1.5], ["petard", false, 9.0, -0.5],
		["faucheur", true, 10.0, 4.0]]
	for s: Array in spots:
		waves.call("_spawn_with_marker", {"type": s[0], "elite": s[1]}, p + fwd * float(s[2]) + right * float(s[3]))
	var max_hp := float(player.get("max_health")) if player.get("max_health") != null else 100.0
	player.set("health", max_hp * 0.45)
	player.emit_signal("health_changed", max_hp * 0.45, max_hp)
	await create_timer(0.45).timeout
	var img := root.get_viewport().get_texture().get_image()
	var file := "repere-apparition-%s-2026-11-23.jpg" % _suffix
	print("SHOT ", file, " ", img.save_jpg(ProjectSettings.globalize_path("res://production/qa/evidence/" + file), 0.85))
	quit()
