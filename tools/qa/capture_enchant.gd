extends SceneTree
## Captures de la section « Enchantements » de l'écran du Forgeron (GDD Artisanat d'objets, R3), depuis le jeu,
## pendant une pause entre deux vagues, avec le Fantassin.
## Scènes : « choix » (objet épique sélectionné, 3 propositions, sève en poche), « enchante » (après l'achat, objet
## marqué « Enchanté »), « sans-seve » (propositions grisées avec le manque exact), « vide » (aucun objet).
## Linux :
##   xvfb-run -a -s "-screen 0 1920x1080x24" <godot> --path . --rendering-driver opengl3 --resolution 1920x1080 \
##     --audio-driver Dummy -s res://tools/qa/capture_enchant.gd
## Fichiers : production/qa/evidence/enchantement-2026-12-03/<scène>-<largeur>x<hauteur>.png

const OUT := "res://production/qa/evidence/enchantement-2026-12-03/"
const ARENA := "res://src/levels/arena/arena.tscn"
const ItemDB := preload("res://src/gameplay/progression/item_database.gd")


func _initialize() -> void:
	_run.call_deferred()


func _wait(n: int) -> void:
	for i in n:
		await process_frame


func _shot(name: String) -> void:
	await _wait(3)
	var img := root.get_viewport().get_texture().get_image()
	var file := "%s-%dx%d.png" % [name, img.get_width(), img.get_height()]
	print("SHOT ", file, " ", img.save_png(ProjectSettings.globalize_path(OUT + file)))


func _item(id: String) -> Dictionary:
	for item: Dictionary in ItemDB.data()["items"]:
		if str(item["id"]) == id:
			return item.duplicate(true)
	return {}


func _run() -> void:
	DirAccess.make_dir_recursive_absolute(ProjectSettings.globalize_path(OUT))
	await _scene("vide", [], 0)
	await _scene("sans-seve", ["bottes_legeres", "puissance_epique"], 0)
	await _scene("choix", ["bottes_legeres", "armure_rare", "puissance_epique"], 2)
	quit()


func _scene(shot: String, items: Array, sap: int) -> void:
	root.get_node("MatchSettings").set("hero", "fantassin")
	change_scene_to_file(ARENA)
	await _wait(45)
	var player := get_first_node_in_group("player") as CharacterBody3D
	player.set("_hurt_left", 9999.0)
	var director: Node = current_scene.get_node("WaveManager")
	director.call("_enter", director.Phase.BREAK)
	var server: Node = current_scene.get_node("MatchServer")
	server.call("restore", {"forge": {"gold": 260, "ferrite": 4, "bones": 0, "tracks": {"rallonge": 1}}})
	for id: String in items:
		player.call("add_item", _item(id))
	if sap > 0:
		server.call("grant", 1, {"sap": sap})
	var shop: Node = current_scene.get_node("HUD/ForgeShop")
	shop.call("open")
	(shop.get("_tab_items") as Button).emit_signal("pressed")
	if shot == "choix":
		shop.set("_enchant_index", 2)   # l'objet épique : effets les plus forts (F3)
		shop.call("_refresh")
	await _wait(20)
	await _shot(shot)
	if shot == "choix":
		(shop.get("_enchant_buttons") as Array)[1].emit_signal("pressed")
		await _wait(10)
		await _shot("enchante")
	shop.call("_close")
	await _wait(5)
