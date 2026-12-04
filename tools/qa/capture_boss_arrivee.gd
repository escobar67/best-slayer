extends SceneTree
## Captures de l'arrivée d'un boss depuis la caméra de jeu (2026-12-04) : grondement, sortie de terre, impact,
## carte-titre et barre qui se remplit. Les moments sont pris sur l'horloge de l'arrivée (rendu logiciel lent).
## Linux : xvfb-run -a -s "-screen 0 1600x900x24" <godot> --path . --rendering-driver opengl3 --resolution 1600x900 \
##   -s res://tools/qa/capture_boss_arrivee.gd -- [boss]
## Windows : "<Godot_v4.7.2-stable_win64_console.exe>" --path . -s res://tools/qa/capture_boss_arrivee.gd -- [boss]

const OUT := "res://production/qa/evidence/boss-arrivee-2026-12-04/"


func _initialize() -> void:
	_run.call_deferred()


func _wait(n: int) -> void:
	for i in n:
		await process_frame


func _shot(name: String) -> void:
	await process_frame
	var img := root.get_viewport().get_texture().get_image()
	img.convert(Image.FORMAT_RGB8)
	DirAccess.make_dir_recursive_absolute(ProjectSettings.globalize_path(OUT))
	var err := img.save_jpg(ProjectSettings.globalize_path(OUT + name), 0.9)
	print("SHOT ", name, " ", err, " ", img.get_size())


## Fige (ou relance) l'arrivée, les tweens du HUD de boss et les particules, le temps d'une photo.
func _freeze(arrival: Node, on: bool) -> void:
	arrival.set_process(not on)
	for n in root.find_children("*", "Control", true, false):
		if n.has_method("show_intro"):
			for key in ["_tween", "_bars_tween", "_reveal_tween"]:
				var t := n.get(key) as Tween
				if t != null and t.is_valid():
					t.set_speed_scale(0.0 if on else 1.0)
		if n.has_method("is_filling"):
			n.set_process(not on)
	for p in root.find_children("*", "GPUParticles3D", true, false):
		(p as GPUParticles3D).speed_scale = 0.0 if on else 1.0


func _at(arrival: Node, seconds: float, name: String) -> void:
	while float(arrival.get("t")) < seconds:
		await process_frame
	_freeze(arrival, true)
	await _wait(2)
	await _shot(name)
	_freeze(arrival, false)


func _run() -> void:
	var args := OS.get_cmdline_user_args()
	var id := str(args[0]) if args.size() > 0 else "contremaitre"
	change_scene_to_file("res://src/levels/arena/arena.tscn")
	await _wait(40)
	var wm := current_scene.get_node("WaveManager")
	var player := get_first_node_in_group("player") as Node3D
	for e in get_nodes_in_group("enemy"):
		if not e.is_in_group("boss"):
			e.queue_free()
	wm.set("_boss_is_final", id == "grand_recycleur")
	wm.call("_spawn_boss", id, 1.0, 1.0, 1)
	var boss := wm.get("boss") as Node3D
	boss.global_position = player.global_position + Vector3(0.0, 0.0, -11.0)
	await _wait(2)
	var model := boss.get_node("Body/Model")
	var arrival := model.get("arrival") as Node
	var intro := float((boss.get("boss") as Dictionary)["intro_time"])
	var reveal := float(arrival.call("reveal_time", intro, arrival.get("cfg")))
	await _at(arrival, reveal * 0.35, "%s-1-grondement.jpg" % id)
	await _at(arrival, reveal * 0.8, "%s-2-sortie-de-terre.jpg" % id)
	await _at(arrival, reveal + 0.06, "%s-3-impact.jpg" % id)
	await _at(arrival, reveal + 0.7, "%s-4-carte-et-barre.jpg" % id)
	while int(boss.get("state")) == 0:
		await process_frame
	await _wait(3)
	await _shot("%s-5-combat.jpg" % id)
	quit()
