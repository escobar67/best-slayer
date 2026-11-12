extends SceneTree
## Captures du kit des héros depuis la caméra de jeu (preuves, epic Héros & compétences).
## Linux : xvfb-run -a -s "-screen 0 1920x1080x24" <godot> --path . --rendering-driver opengl3 --resolution 1920x1080 -s res://tools/qa/capture_heroes.gd -- <scénario>
## Scénarios : storm (Tempête de ferraille, 8 lames), wide_storm (avec l'objet « Tempête élargie », 12 lames).
## Fichiers : production/qa/evidence/heros-<scénario>-<date>.png

const OUT := "res://production/qa/evidence/"
const DATE := "2026-11-12"
const ItemDB := preload("res://src/gameplay/progression/item_database.gd")

var player: Node
var arena: Node


func _initialize() -> void:
	_run.call_deferred()


func _wait(n: int) -> void:
	for i in n:
		await process_frame


func _shot(name: String) -> void:
	var img := root.get_viewport().get_texture().get_image()
	var err := img.save_png(ProjectSettings.globalize_path(OUT + "heros-%s-%s.png" % [name, DATE]))
	print("SHOT ", name, " ", err, " ", img.get_size())


func _run() -> void:
	var scenario := "storm"
	var args := OS.get_cmdline_user_args()
	if args.size() > 0:
		scenario = args[0]
	change_scene_to_file("res://src/levels/arena/arena.tscn")
	await _wait(2)
	arena = current_scene
	arena.get_node("WaveManager").process_mode = Node.PROCESS_MODE_DISABLED
	player = get_first_node_in_group("player")
	await _wait(60)
	if scenario == "wide_storm":
		for item: Dictionary in ItemDB.data()["items"]:
			if item["id"] == "tempete_elargie":
				player.call("add_item", item)
	player.set("ult_charge", 100.0)
	player.call("_use_ultimate")
	# Préparation (0,3 s) puis lames à mi-course
	for i in 40:
		await physics_frame
	await _wait(2)
	_shot(scenario)
	quit()
