extends SceneTree
## Audit AAA 2026-12-09 constat 21 (suite) : chaque objet à effet spécial a son propre emblème. Trois offres depuis la
## caméra de jeu, dans l'arène : (1) « Lame du Carnage » à côté d'un objet de stats de la même famille, (2) les trois
## objets de l'ultime du Fantassin, (3) trois légendaires de famille.
## VK_ICD_FILENAMES=/opt/lavapipe/lvp_icd.json xvfb-run -a -s "-screen 0 1920x1080x24" <godot> --path . \
##   --rendering-driver vulkan --resolution 1920x1080 --audio-driver Dummy -s res://tools/qa/capture_icones_objets.gd -- <suffixe> <offre 1-3>
## Fichier : production/qa/evidence/icones-objets-2026-12-10/offre-<n>-<suffixe>.png (converties en JPEG pour le dépôt)

const OUT := "res://production/qa/evidence/icones-objets-2026-12-10/"
const ARENA := "res://src/levels/arena/arena.tscn"
const ItemDB := preload("res://src/gameplay/progression/item_database.gd")
const OFFERS := [
	["puissance_legendaire", "puissance_rare", "finisher_explosif"],
	["tempete_elargie", "storm_rust_legendaire", "storm_undertow"],
	["cadence_legendaire", "armure_legendaire", "recharge_legendaire"],
]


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
	var n := clampi(int(args[1]) if args.size() > 1 else 1, 1, OFFERS.size())
	DirAccess.make_dir_recursive_absolute(ProjectSettings.globalize_path(OUT))
	root.get_node("MatchSettings").set("hero", "fantassin")
	change_scene_to_file(ARENA)
	await _wait(60)
	var player := get_first_node_in_group("player")
	player.set("_hurt_left", 9999.0)
	var ui: Node = current_scene.get_node("LevelUpUI")
	player.emit_signal("leveled_up", 2)
	var model: RefCounted = ui.get("model")
	var offer: Array = OFFERS[n - 1]
	model.call("set_items", int(model.get("current")["id"]), offer.map(func(id: String) -> Dictionary: return _item(id)))
	ui.call("_show_cards")
	ui.set("_opened_ms", -100000)
	await _wait(30)
	await RenderingServer.frame_post_draw
	var img := root.get_viewport().get_texture().get_image()
	var path := OUT + "offre-%d-%s.png" % [n, tag]
	print("SHOT ", path, " ", img.save_png(ProjectSettings.globalize_path(path)))
	quit()
