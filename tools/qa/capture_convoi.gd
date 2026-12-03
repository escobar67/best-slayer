extends SceneTree
## Captures du Convoi Écrasé (GDD Événements aléatoires, section Convoi Écrasé) depuis la caméra de jeu : convoi vu de
## loin avec son bandeau, invite au contact, escorte en cours, embuscade après le pillage.
## Linux : xvfb-run -a -s "-screen 0 1280x720x24" <godot> --path . --rendering-driver vulkan --resolution 1280x720 -s res://tools/qa/capture_convoi.gd
## Windows : "<Godot_v4.7.2-stable_win64_console.exe>" --path . -s res://tools/qa/capture_convoi.gd

const OUT := "res://production/qa/evidence/convoi-ecrase-2026-12-03/"
const ARENA := "res://src/levels/arena/arena.tscn"


func _initialize() -> void:
	_run.call_deferred()


func _wait(n: int) -> void:
	for i in n:
		await process_frame


func _shot(name: String) -> void:
	await _wait(3)
	var img := root.get_viewport().get_texture().get_image()
	img.convert(Image.FORMAT_RGB8)
	print("SHOT ", name, " ", img.save_jpg(ProjectSettings.globalize_path(OUT + name), 0.9), " ", img.get_size())


func _wait_s(seconds: float) -> void:
	var end := Time.get_ticks_msec() + int(seconds * 1000.0)
	while Time.get_ticks_msec() < end:
		await process_frame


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
	director.set("_wave", 9)
	director.call("start_event", "convoi_ecrase")
	var convoy := current_scene.get_node("EventConvoy") as Node3D
	convoy.position = Vector3(p.x + 1.5, 0.0, p.z - 8.0)
	director.set("_convoy_from", convoy.position)
	director.set("_convoy_to", convoy.position + Vector3(-14.0, 0.0, 0.0))
	await _wait_s(1.0)
	await _shot("1-convoi-de-loin.jpg")
	player.global_position = Vector3(p.x + 1.0, p.y, p.z - 6.6)
	await _wait_s(1.0)
	await _shot("2-invite-au-contact.jpg")
	await _wait_s(4.0)
	await _shot("3-escorte-en-cours.jpg")
	director.call("request_loot", player)
	await _wait_s(0.35)
	await _shot("4-embuscade-annoncee.jpg")
	print("FIN")
	quit()
