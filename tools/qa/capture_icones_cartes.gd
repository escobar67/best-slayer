extends SceneTree
## Audit AAA 2026-12-09 constat 21 : offre du Fantassin avec trois objets de trois pièces du kit (compétence, ultime,
## attaque), pour vérifier que leurs icônes diffèrent. Depuis la caméra de jeu, dans l'arène.
## VK_ICD_FILENAMES=/opt/lavapipe/lvp_icd.json xvfb-run -a -s "-screen 0 1920x1080x24" <godot> --path . \
##   --rendering-driver vulkan --resolution 1920x1080 --audio-driver Dummy -s res://tools/qa/capture_icones_cartes.gd -- <suffixe>
## Fichier : production/qa/evidence/icones-cartes-2026-12-09/offre-fantassin-<suffixe>.png

const OUT := "res://production/qa/evidence/icones-cartes-2026-12-09/"
const ARENA := "res://src/levels/arena/arena.tscn"
const ItemDB := preload("res://src/gameplay/progression/item_database.gd")
const OFFER := ["boomerang_jumeau", "storm_rust_legendaire", "sword_reach_mult_rare"]


func _initialize() -> void:
	_run.call_deferred()


func _wait(n: int) -> void:
	for i in n:
		await process_frame


func _item(id: String) -> Dictionary:
	for item: Dictionary in ItemDB.data()["items"]:
		if item["id"] == id:
			return item
	return {}


func _run() -> void:
	var args := OS.get_cmdline_user_args()
	var tag := args[0] if args.size() > 0 else "apres"
	root.get_node("MatchSettings").set("hero", "fantassin")
	change_scene_to_file(ARENA)
	await _wait(60)
	var player := get_first_node_in_group("player")
	player.set("_hurt_left", 9999.0)
	var ui: Node = current_scene.get_node("LevelUpUI")
	player.emit_signal("leveled_up", 2)
	var model: RefCounted = ui.get("model")
	model.call("set_items", int(model.get("current")["id"]), OFFER.map(func(id: String) -> Dictionary: return _item(id)))
	ui.call("_show_cards")
	ui.set("_opened_ms", -100000)
	await _wait(30)
	await RenderingServer.frame_post_draw
	var img := root.get_viewport().get_texture().get_image()
	var path := OUT + "offre-fantassin-%s.png" % tag
	print("SHOT ", path, " ", img.save_png(ProjectSettings.globalize_path(path)))
	quit()
