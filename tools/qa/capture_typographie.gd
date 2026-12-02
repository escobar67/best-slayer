extends SceneTree
## Captures de la typographie (tâche de nuit du 2026-11-15, mission 1) : chaque écran listé, à la résolution de l'écran.
## Écrans : accueil, sélection des héros, augments (offre), forge, pause, options, fin (victoire et défaite),
## HUD (combat, boss), noms longs et accents (carte d'augment au nom le plus long).
## Linux : xvfb-run -a -s "-screen 0 1920x1080x24" <godot> --path . --rendering-driver opengl3 --resolution 1920x1080 \
##   --audio-driver Dummy -s res://tools/qa/capture_typographie.gd -- <étiquette> [celeste|classique]
##   (ex. « avant », « apres » ; sans style : celui des réglages). Le HUD de combat porte des chiffres de dégâts :
##   ajouter --fixed-fps 30 pour qu'ils soient encore à l'écran au moment de la capture. Troisième argument
##   « hud-seul » : s'arrête après la capture du HUD de combat (2 min au lieu de 15 en rendu logiciel).
## Fichiers : production/qa/evidence/typo-<écran>-<étiquette>-<largeur>x<hauteur>.png

const OUT := "res://production/qa/evidence/"
const UiTheme := preload("res://src/ui/ui_theme.gd")
const ItemDB := preload("res://src/gameplay/progression/item_database.gd")
## Noms d'objets les plus longs du catalogue (23 lettres) et un Unique généré : retours à la ligne des cartes.
const LONG_NAMES := ["cape_dernier_souffle", "coeur_reacteur_maudit"]

var _tag := "apres"
var _style := ""
var _hud_only := false
var _player: Node
var _started := false


func _initialize() -> void:
	var args := OS.get_cmdline_user_args()
	if not args.is_empty():
		_tag = args[0]
	if args.size() > 1 and args[1] in UiTheme.STYLES:
		_style = args[1]
	_hud_only = "hud-seul" in args
	_run.call_deferred()


func _wait(n: int) -> void:
	for i in n:
		await process_frame
		if i % 20 == 19:
			print("  … image ", i + 1, "/", n, " à ", Time.get_ticks_msec() / 1000, " s")


func _shot(label: String) -> void:
	await _wait(4)
	var img := root.get_viewport().get_texture().get_image()
	var name := "typo-%s-%s-%dx%d.png" % [label, _tag, img.get_width(), img.get_height()]
	print("SHOT ", name, " ", img.save_png(ProjectSettings.globalize_path(OUT + name)))


func _arena(hero: String) -> void:
	root.get_node("MatchSettings").set("hero", hero)
	change_scene_to_file("res://src/levels/arena/arena.tscn")
	await _wait(40)
	_player = get_first_node_in_group("player")
	_player.set("_hurt_left", 9999.0)


func _run() -> void:
	if _started:
		return
	_started = true
	if _style != "":
		UiTheme.set_style(_style)
	# 3D rendue à mi-résolution (llvmpipe : ~2,5 s par image en plein écran) ; l'interface reste à la taille de l'écran.
	root.scaling_3d_scale = 0.5
	var ps: Node = root.get_node("ProfileService")
	ps.set("dir", "user://capture_typo")
	DirAccess.make_dir_recursive_absolute(ProjectSettings.globalize_path("user://capture_typo"))
	ps.call("load_profile")
	ps.call("save_suspend", {"data_version": 1, "content_hash": "x", "wave": 7, "elapsed": 754.0, "seed": 5,
		"hero": "fantassin", "mode": "complete"})
	# Accueil, puis sélection des héros (écran de lancement)
	change_scene_to_file("res://src/ui/main_menu.tscn")
	await _wait(25)
	await _shot("accueil")
	current_scene.call("_open_launch")
	await _wait(20)
	await _shot("heros")
	ps.call("take_suspend", -1, "")
	ps.call("release_lock")
	# HUD en combat (vague en cours), puis barre de boss et son nom
	await _arena("fantassin")
	var wm: Node = current_scene.get_node("WaveManager")
	await _wait(60)
	# Chiffres de dégâts (police des chiffres 3D) devant la caméra, chacun sur sa propre cible (deux chiffres sur la
	# même cible fusionnent) : normal, feu, critique, gros total. Avec --fixed-fps 30, les 3 images d'attente font
	# 0,1 s de jeu : les chiffres sont encore à l'écran.
	var fb: Node = root.get_node_or_null("Feedback")
	var cam := root.get_viewport().get_camera_3d()
	var amounts := [[48.0, "physique", false], [125.0, "feu", false], [312.0, "physique", true], [1874.0, "foudre", true]]
	if fb != null and cam != null:
		var fwd := -cam.global_transform.basis.z
		var right := cam.global_transform.basis.x
		for i in amounts.size():
			var dummy := Node3D.new()
			current_scene.add_child(dummy)
			dummy.global_position = cam.global_position + fwd * 7.0 + right * ((i - 1.5) * 2.2) + Vector3.UP * (0.4 * (i % 2))
			fb.call("number", dummy, dummy.global_position, amounts[i][0], amounts[i][1], amounts[i][2], amounts[i][0])
	await _wait(3)
	await _shot("hud")
	if _hud_only:
		quit()
		return
	wm.set("_boss_is_final", false)
	wm.call("_spawn_boss", "contremaitre", 1.0, 1.0, 1)
	var boss := wm.get("boss") as Node3D
	if boss != null:
		boss.global_position = (_player as Node3D).global_position + Vector3(0.0, 0.3, -9.0)
	await _wait(60)
	await _shot("hud-boss")
	# Offre d'augments
	await _arena("breche")
	current_scene.get_node("LevelUpUI").call("_on_leveled_up", 2)
	await _wait(25)
	await _shot("augments")
	var ui: Node = current_scene.get_node("LevelUpUI")
	var all_items: Array = ItemDB.data().get("items", [])
	var picks: Array = []
	for id: String in LONG_NAMES:
		for item: Dictionary in all_items:
			if str(item.get("id", "")) == id:
				picks.append(item)
	picks.append(ItemDB.generate_unique("uniques:7", "breche"))
	var model: RefCounted = ui.get("model")
	model.call("set_items", int(model.get("current")["id"]), picks)
	ui.call("_show_cards")
	await _wait(10)
	await _shot("augments-noms-longs")
	paused = false
	# Forge entre deux vagues
	await _arena("severe")
	wm = current_scene.get_node("WaveManager")
	wm.call("_enter", wm.Phase.BREAK)
	var server: Node = current_scene.get_node("MatchServer")
	var tracks: Array = server.call("forge_offer")["tracks"]
	server.call("restore", {"forge": {"gold": 1250, "ferrite": 40, "bones": 3,
		"tracks": {str(tracks[0]["id"]): 1}, "mutations": []}})
	await _wait(10)
	await _shot("forge-pause")
	var shop: Node = current_scene.get_node("HUD/ForgeShop")
	shop.call("open")
	await _wait(15)
	await _shot("forge")
	shop.call("_close")
	paused = false
	# Pause et options
	await _arena("demain_9")
	var pause: Node = current_scene.get_node("HUD/PauseMenu")
	pause.call("open")
	await _wait(10)
	await _shot("pause")
	pause.call("_show", pause.get("_options"))
	await _wait(10)
	await _shot("options")
	pause.call("close")
	paused = false
	# Fins de partie
	await _arena("fantassin")
	current_scene.get_node("HUD").call("_on_victory", 754.0, 312)
	await _wait(40)
	await _shot("fin-victoire")
	paused = false
	await _arena("breche")
	current_scene.get_node("HUD").call("_on_defeat", 9, 147)
	await _wait(40)
	await _shot("fin-defaite")
	for f in DirAccess.get_files_at("user://capture_typo"):
		DirAccess.remove_absolute(ProjectSettings.globalize_path("user://capture_typo/" + f))
	quit()
