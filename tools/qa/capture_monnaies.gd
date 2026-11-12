extends SceneTree
## Captures « Monnaies & matériaux » depuis la caméra de jeu (preuves des stories 003 et 004).
## Linux : xvfb-run -a -s "-screen 0 1920x1080x24" <godot> --path . --rendering-driver opengl3 --resolution 1920x1080 -s res://tools/qa/capture_monnaies.gd
## Fichiers : production/qa/evidence/monnaies-butin-au-sol-<date>.png, monnaies-fiche-tab-<date>.png

const OUT := "res://production/qa/evidence/"
const DATE := "2026-11-12"
const LOOT_PICKUP := "res://src/gameplay/economy/loot_pickup.gd"   # chargé à l'exécution : dépend de l'autoload Audio

var player: Node3D
var wm: Node
var server: Node


func _initialize() -> void:
	_run.call_deferred()


func _wait(n: int) -> void:
	for i in n:
		await process_frame


func _shot(name: String) -> void:
	await _wait(4)
	var img := root.get_viewport().get_texture().get_image()
	print("SHOT ", name, " ", img.save_png(ProjectSettings.globalize_path(OUT + name)), " ", img.get_size())


func _run() -> void:
	change_scene_to_file("res://src/levels/arena/arena.tscn")
	await _wait(2)
	wm = current_scene.get_node("WaveManager")
	server = wm.get("server")
	player = get_first_node_in_group("player") as Node3D
	player.set("_hurt_left", 9999.0)
	await _wait(100)
	wm.call("_start_next_wave")
	await _wait(50)
	player.set("_hurt_left", 9999.0)
	# Portefeuille crédité par le serveur, puis butin encore au sol hors du rayon de ramassage
	server.call("grant", 1, {"gold": 86, "ferrite": 2, "ash": 2, "sap": 1, "bones": 1})
	var p := player.global_position
	var spots := [Vector3(-5, 0, -4), Vector3(-1.5, 0, -7), Vector3(-9, 0, -8), Vector3(1.5, 0, -4.5), Vector3(-6, 0, 0.5)]
	var loots := [{"gold": 13, "ferrite": 1, "ash": 1}, {"gold": 2}, {"gold": 14, "ferrite": 1, "sap": 1},
		{"gold": 60, "ferrite": 2, "bones": 1, "rift_dust": 1}, {"gold": 3}]
	for i in spots.size():
		load(LOOT_PICKUP).call("spawn", wm, p + spots[i], loots[i], server)
	await _wait(6)
	server.call("grant", 1, {"rift_dust": 1})   # gain rare : le compteur pulse
	await _shot("monnaies-butin-au-sol-%s.png" % DATE)
	Input.action_press("sheet")
	await _wait(6)
	await _shot("monnaies-fiche-tab-%s.png" % DATE)
	Input.action_release("sheet")
	quit()
