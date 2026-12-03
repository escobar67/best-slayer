extends SceneTree
## Captures de la Faille Instable (GDD Événements aléatoires, R2, F3) depuis la caméra de jeu : portail violet et son
## invite, coffres jaillis à l'ouverture avec le danger annoncé, coffres en flottaison quelques secondes plus tard.
## Linux : xvfb-run -a -s "-screen 0 1280x720x24" <godot> --path . --rendering-driver opengl3 --resolution 1280x720 -s res://tools/qa/capture_faille_instable.gd
## Windows : "<Godot_v4.7.2-stable_win64_console.exe>" --path . -s res://tools/qa/capture_faille_instable.gd

const OUT := "res://production/qa/evidence/faille-instable-2026-12-03/"
const ARENA := "res://src/levels/arena/arena.tscn"


func _initialize() -> void:
	_run.call_deferred()


func _wait(n: int) -> void:
	for i in n:
		await process_frame


func _wait_s(seconds: float) -> void:
	var end := Time.get_ticks_msec() + int(seconds * 1000.0)
	while Time.get_ticks_msec() < end:
		await process_frame


func _shot(name: String) -> void:
	await _wait(3)
	var img := root.get_viewport().get_texture().get_image()
	img.convert(Image.FORMAT_RGB8)
	print("SHOT ", name, " ", img.save_jpg(ProjectSettings.globalize_path(OUT + name), 0.9), " ", img.get_size())


func _run() -> void:
	root.get_node("MatchSettings").set("mutators", "off")
	change_scene_to_file(ARENA)
	await _wait(10)
	var wm := current_scene.get_node("WaveManager")
	wm.set_physics_process(false)
	var player := get_first_node_in_group("player") as Node3D
	player.set("_hurt_left", 9999.0)
	var director: Node = wm.get("events")
	var p := player.global_position
	director.set("event_wave", 10)
	director.call("start_event", "faille_instable")
	var portal := current_scene.get_node("EventBreach") as Node3D
	portal.position = Vector3(p.x + 1.0, 0.0, p.z - 9.0)
	await _wait_s(3.0)
	await _shot("1-portail-de-loin.jpg")
	player.global_position = Vector3(p.x + 1.0, p.y, p.z - 7.4)
	await _wait_s(1.0)
	await _shot("2-invite-au-contact.jpg")
	player.global_position = Vector3(p.x, p.y, p.z)
	director.call("open_breach", player)
	await _wait_s(0.4)
	await _shot("3-ouverture-coffres-et-danger.jpg")
	await _wait_s(2.0)
	await _shot("4-coffres.jpg")
	print("FIN")
	quit()
