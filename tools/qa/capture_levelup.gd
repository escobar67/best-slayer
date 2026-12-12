extends SceneTree
## Captures de l'écran d'amélioration depuis la caméra de jeu (preuves UI, epic Écran d'amélioration).
## Linux : xvfb-run -a -s "-screen 0 1920x1080x24" <godot> --path . --rendering-driver opengl3 --resolution 1920x1080 -s res://tools/qa/capture_levelup.gd -- <scénario>
## Windows : "<Godot_v4.7.2-stable_win64_console.exe>" --path . --resolution 1920x1080 -s res://tools/qa/capture_levelup.gd -- <scénario>
## Scénarios : offer (défaut : vraie montée de niveau), rarities (Unique + légendaire + épique, et la même en niveaux
## de gris), queue (deux montées de niveau : « (1/2) »), selected (2e carte sélectionnée à la manette, comparaison).
## Fichiers : production/qa/evidence/levelup-<scénario>-<date du jour>.png ; `out=res://<dossier>/` pour écrire ailleurs.
## La date est celle du jour (avant le 2026-12-12 elle était figée : un nouveau passage écrasait la preuve suivie du
## 2026-12-03).

var OUT := "res://production/qa/evidence/"
var DATE := Time.get_date_string_from_system()
const ItemDB := preload("res://src/gameplay/progression/item_database.gd")

var player: Node
var arena: Node
var ui: Node


func _initialize() -> void:
	_run.call_deferred()


func _wait(n: int) -> void:
	for i in n:
		await process_frame


func _shot(name: String, grayscale := false) -> void:
	await _wait(30)
	var img := root.get_viewport().get_texture().get_image()
	var err := img.save_png(ProjectSettings.globalize_path(OUT + name))
	print("SHOT ", name, " ", err, " ", img.get_size())
	if grayscale:
		img.convert(Image.FORMAT_L8)
		var gray := name.replace(".png", "-gris.png")
		print("SHOT ", gray, " ", img.save_png(ProjectSettings.globalize_path(OUT + gray)))


func _run() -> void:
	var scenario := "offer"
	var args := OS.get_cmdline_user_args()
	for a: String in args:
		if a.begins_with("out="):
			OUT = a.trim_prefix("out=").trim_suffix("/") + "/"
			DirAccess.make_dir_recursive_absolute(ProjectSettings.globalize_path(OUT))
		elif scenario == "offer":
			scenario = a
	change_scene_to_file("res://src/levels/arena/arena.tscn")
	await _wait(2)
	arena = current_scene
	ui = arena.get_node("LevelUpUI")
	player = get_first_node_in_group("player")
	player.set("_hurt_left", 9999.0)
	await _wait(90)
	await call("_scenario_" + scenario)
	quit()


func _unlock() -> void:
	ui.set("_opened_ms", -100000)


func _scenario_offer() -> void:
	player.call("add_xp", int(player.call("xp_needed")))
	_unlock()
	await _shot("levelup-offer-%s.png" % DATE)


func _scenario_queue() -> void:
	player.emit_signal("leveled_up", 2)
	player.emit_signal("leveled_up", 3)
	_unlock()
	await _shot("levelup-queue-%s.png" % DATE)


func _scenario_selected() -> void:
	player.emit_signal("leveled_up", 2)
	_unlock()
	await _wait(5)
	var ev := InputEventAction.new()
	ev.action = "ui_right"
	ev.pressed = true
	ui.call("_input", ev)
	await _shot("levelup-selected-%s.png" % DATE)


## Offre de démonstration : un Unique tiré par le générateur, un légendaire et un épique du catalogue.
func _scenario_rarities() -> void:
	player.emit_signal("leveled_up", 2)
	var hero_id := str(player.get("hero_id"))
	var by_rarity := {}
	for item: Dictionary in ItemDB.items_for_hero(ItemDB.data(), hero_id):
		by_rarity[str(item["rarity"])] = item
	var items := [by_rarity.get("epique", {}), ItemDB.generate_unique("uniques:1", hero_id), by_rarity.get("legendaire", {})]
	var model: RefCounted = ui.get("model")
	model.call("set_items", int(model.get("current")["id"]), items)
	ui.call("_show_cards")
	_unlock()
	await _shot("levelup-rarities-%s.png" % DATE, true)
