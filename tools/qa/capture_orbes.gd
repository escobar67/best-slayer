extends SceneTree
## Preuve du constat 12 (audit AAA 2026-12-09) : orbes des Tireurs vues depuis la caméra de jeu, de loin et de près.
## VK_ICD_FILENAMES=/opt/lavapipe/lvp_icd.json xvfb-run -a <godot> --path . --rendering-driver vulkan
##   --resolution 1280x720 -s res://tools/qa/capture_orbes.gd -- <dossier>          (≈ 5 min)
var Projectile: GDScript
var _out := ""

func _initialize() -> void:
	_out = OS.get_cmdline_user_args()[0]
	_run.call_deferred()

func _wait(n: int) -> void:
	for i in n:
		await process_frame

func _shot(name: String) -> void:
	await _wait(2)
	var img := root.get_viewport().get_texture().get_image()
	img.convert(Image.FORMAT_RGB8)
	img.save_jpg(_out + "/orbes-%s.jpg" % name, 0.9)
	print("SHOT ", name)

func _run() -> void:
	Projectile = load("res://src/gameplay/enemies/projectile.gd")
	root.get_node("MatchSettings").set("mutators", "off")
	root.get_node("MatchSettings").set("hero", "fantassin")
	change_scene_to_file("res://src/levels/arena/arena.tscn")
	await _wait(12)
	var arena := current_scene
	arena.get_node("WaveManager").set_physics_process(false)
	var player := get_first_node_in_group("player") as Node3D
	var cam := player.get("camera") as Camera3D
	var fwd := -cam.global_basis.z
	fwd.y = 0.0
	fwd = fwd.normalized()
	var right := fwd.cross(Vector3.UP).normalized()
	# Orbes posées (figées) à 1,2 m, 2,5 m, 5 m et 9 m de la caméra, à hauteur de tir
	var dists := [1.2, 2.5, 5.0, 9.0]
	var sides := [-0.6, 0.8, -1.5, 1.2]
	for i in dists.size():
		var p: Node3D = Projectile.new()
		arena.add_child(p)
		p.set_physics_process(false)
		p.global_position = cam.global_position + (-cam.global_basis.z) * float(dists[i]) + right * float(sides[i]) \
			+ Vector3.DOWN * 0.6
	await _wait(10)
	await _shot("1-figees-1m2-2m5-5m-9m")
	# Tireurs en action
	for k in 3:
		var e := (load("res://src/gameplay/enemies/enemy_ranged.tscn") as PackedScene).instantiate() as Node3D
		arena.add_child(e)
		e.global_position = player.global_position + fwd * 9.0 + right * (float(k) - 1.0) * 3.0
	var t := create_timer(4.0)
	while t.time_left > 0.0:
		await process_frame
	await _shot("2-tireurs")
	quit()
