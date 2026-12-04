extends SceneTree
## Captures avant/après du menu illustré et des textes en jeu allégés (audit visuel du 2026-12-03, axes 3 et 8).
## Écrans : accueil, choix du héros (un héros choisi, un autre survolé au clavier), réglages de la partie, puis en jeu :
## texte de prise d'objet et nom d'un événement au-dessus de son autel.
## Linux : xvfb-run -a -s "-screen 0 1920x1080x24" <godot> --path . --rendering-driver opengl3 --resolution 1920x1080
##   --audio-driver Dummy -s res://tools/qa/capture_menu_illustre.gd -- <avant|apres> [menu|jeu]
## Fichiers : production/qa/evidence/menu-illustre-2026-12-03/<écran>-<étiquette>.png

const OUT := "res://production/qa/evidence/menu-illustre-2026-12-03/"
const MENU := "res://src/ui/main_menu.tscn"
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


func _shot(name: String, tag: String) -> void:
	await _wait(3)
	DirAccess.make_dir_recursive_absolute(ProjectSettings.globalize_path(OUT))
	var img := root.get_viewport().get_texture().get_image()
	var path := OUT + "%s-%s.png" % [name, tag]
	print("SHOT ", path, " ", img.save_png(ProjectSettings.globalize_path(path)))


func _run() -> void:
	var args := OS.get_cmdline_user_args()
	var tag := args[0] if args.size() > 0 else "capture"
	var what := args[1] if args.size() > 1 else "tout"
	if what != "jeu":
		await _menu(tag)
	if what != "menu":
		await _game(tag)
	quit()


func _menu(tag: String) -> void:
	change_scene_to_file(MENU)
	await _wait(40)
	await _shot("1-accueil", tag)
	var menu := current_scene
	menu.call("_open_launch")
	await _wait(10)
	menu.call("_select_hero", "fantassin")
	await _wait(50)
	# un autre héros a le focus clavier (survol) : il ne doit pas avoir l'air choisi
	var cards: Array = (menu.get("_roster_choices") as Node).get_children()
	(cards[2] as Control).grab_focus()
	await _wait(30)
	await _shot("2-choix-heros", tag)
	menu.call("_enter_settings")
	await _wait_s(1.2)
	await _wait(20)
	await _shot("3-reglages", tag)
	# carte de jour, image claire : le nom et la description restent lisibles sur le fondu
	menu.call("_set_map", "radome")
	await _wait(20)
	await _shot("3b-reglages-radome", tag)


func _game(tag: String) -> void:
	root.get_node("MatchSettings").set("mutators", "off")
	change_scene_to_file(ARENA)
	await _wait(20)
	current_scene.get_node("WaveManager").set_physics_process(false)
	var player := get_first_node_in_group("player") as Node3D
	player.set("_hurt_left", 9999.0)
	await _wait_s(1.0)
	var director: Node = current_scene.get_node("WaveManager").get("events")
	director.call("start_event", "autel_pacte")
	(director.call("altar") as Node3D).position = player.global_position + Vector3(3.0, 0.0, -8.0)
	var hud := current_scene.get_node("HUD")
	for n in ["banner", "subtitle"]:
		var c = hud.get(n)
		if c is CanvasItem:
			(c as CanvasItem).visible = false
	var ItemPickupFx := load("res://src/vfx/item_pickup_fx.gd")
	var ItemDB := load("res://src/gameplay/progression/item_database.gd")
	var item := {"name": "Puissance brute", "description": "+10 % de dégâts.", "rarity": "rare"}
	ItemPickupFx.call("play", player.get_parent(), player, item, ItemDB.call("data"), 0)
	await _wait_s(0.35)
	await _shot("4-jeu-prise-objet", tag)
