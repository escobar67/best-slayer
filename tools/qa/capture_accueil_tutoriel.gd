extends SceneTree
## Captures de la mission 2 (tâche de nuit du 2026-11-15) : accueil, tutoriel, menu Échap, forge, HUD.
## Sans tutoriel (version d'avant), les écrans du tutoriel sont sautés.
## Linux : xvfb-run -a -s "-screen 0 1920x1080x24" <godot> --path . --rendering-driver opengl3 --resolution 1920x1080 \
##   --audio-driver Dummy -s res://tools/qa/capture_accueil_tutoriel.gd -- <étiquette>   (ex. « avant », « apres »)
## Fichiers : production/qa/evidence/m2-<écran>-<étiquette>-<largeur>x<hauteur>.png

const OUT := "res://production/qa/evidence/"
const TUTORIAL := "res://src/levels/tutorial/tutorial.tscn"

var _tag := "apres"
var _started := false


func _initialize() -> void:
	var args := OS.get_cmdline_user_args()
	if not args.is_empty():
		_tag = args[0]
	_run.call_deferred()


func _wait(n: int) -> void:
	for i in n:
		await process_frame


func _shot(label: String) -> void:
	await _wait(4)
	var img := root.get_viewport().get_texture().get_image()
	var name := "m2-%s-%s-%dx%d.png" % [label, _tag, img.get_width(), img.get_height()]
	print("SHOT ", name, " ", img.save_png(ProjectSettings.globalize_path(OUT + name)))


func _run() -> void:
	if _started:
		return
	_started = true
	root.scaling_3d_scale = 0.5   # llvmpipe : 3D à mi-résolution, interface à la taille de l'écran
	var ps: Node = root.get_node("ProfileService")
	ps.set("dir", "user://capture_m2")
	DirAccess.make_dir_recursive_absolute(ProjectSettings.globalize_path("user://capture_m2"))
	ps.call("load_profile")
	# Accueil sans partie suspendue, puis avec
	change_scene_to_file("res://src/ui/main_menu.tscn")
	await _wait(20)
	await _shot("accueil")
	ps.call("save_suspend", {"data_version": 1, "content_hash": "x", "wave": 7, "elapsed": 754.0, "seed": 5,
		"hero": "fantassin", "mode": "complete"})
	change_scene_to_file("res://src/ui/main_menu.tscn")
	await _wait(20)
	await _shot("accueil-reprendre")
	ps.call("take_suspend", -1, "")
	ps.call("release_lock")
	if ResourceLoader.exists(TUTORIAL):
		root.get_node("MatchSettings").set("hero", "fantassin")
		change_scene_to_file(TUTORIAL)
		await _wait(40)
		await _shot("tutoriel")
		var tuto := current_scene
		var p: Node = tuto.get("player")
		p.emit_signal("jumped")
		p.emit_signal("dashed", Vector3.FORWARD)
		tuto.call("_record", "move", 5.0)
		var packet: RefCounted = load("res://src/gameplay/combat/damage_packet.gd").new()
		packet.source = p
		(tuto.get("dummies") as Array)[0].emit_signal("struck", packet)
		await _wait(10)
		await _shot("tutoriel-checklist")
		tuto.call("_on_station_used", "forge")
		await _wait(10)
		await _shot("tutoriel-forge")
		tuto.call("_close_panel")
		tuto.call("_on_station_used", "wardrobe")
		await _wait(10)
		await _shot("tutoriel-vestiaire")
		tuto.call("_close_panel")
		var pause: Node = tuto.get("pause_menu")
		pause.call("open")
		await _wait(10)
		await _shot("tutoriel-menu-echap")
		(pause.get("_home_button") as Button).pressed.emit()
		await _wait(10)
		await _shot("tutoriel-retour-accueil")
		pause.call("close")
		paused = false
		root.get_node("MatchSettings").set("hero", "severe")
		change_scene_to_file(TUTORIAL)
		await _wait(30)
		await _shot("tutoriel-severe")
	# Hub d'avant (pour comparer) : Échap y renvoyait directement au titre
	change_scene_to_file("res://src/levels/hub/hub.tscn")
	await _wait(30)
	await _shot("hub")
	# Partie : forge entre deux vagues, puis menu Échap de partie
	root.get_node("MatchSettings").set("hero", "severe")
	change_scene_to_file("res://src/levels/arena/arena.tscn")
	await _wait(40)
	var arena := current_scene
	(get_first_node_in_group("player")).set("_hurt_left", 9999.0)
	var wm: Node = arena.get_node("WaveManager")
	wm.call("_enter", wm.Phase.BREAK)
	await _wait(40)
	await _shot("forge-entre-vagues")
	arena.get_node("HUD/ForgeShop").call("open")
	await _wait(15)
	await _shot("forge-ecran")
	arena.get_node("HUD/ForgeShop").call("_close")
	paused = false
	wm.set("current_wave", 1)
	wm.call("_enter", wm.Phase.WAVE)
	await _wait(30)
	await _shot("hud-vague")
	var pm: Node = arena.get_node("HUD/PauseMenu")
	pm.call("open")
	await _wait(10)
	await _shot("partie-menu-echap")
	for f in DirAccess.get_files_at("user://capture_m2"):
		DirAccess.remove_absolute(ProjectSettings.globalize_path("user://capture_m2/" + f))
	quit()
