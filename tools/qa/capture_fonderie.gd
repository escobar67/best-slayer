extends SceneTree
## La Fonderie jouable (2026-12-03) depuis la caméra de jeu : début de partie, héros en mouvement pendant une vague,
## dash, puis vue large (caméra reculée) à comparer au moodboard `moodboard/arene-industrielle.png`.
## Lignes « PERF » : appels de dessin, objets, primitives. « ENEMIES » : ennemis vivants, et combien sont hors du muret.
##   xvfb-run -a -s "-screen 0 1600x900x24" godot --path . --rendering-driver opengl3 --resolution 1600x900 \
##     --fixed-fps 30 --audio-driver Dummy -s res://tools/qa/capture_fonderie.gd -- <suffixe> [png] [rapide] [out=<dossier>]
## Options : `png` enregistre en PNG (sans perte) ; `rapide` ne prend que le début de partie et la vue large (le rendu
## logiciel de xvfb est lent) ; `out=res://production/qa/evidence/<dossier>/` change le dossier de sortie ;
## `bord` (avec `rapide`) ajoute une vue de la caméra de jeu près du muret nord (sol humide et flaques de la bordure) ;
## `carte=<id>` prend une autre carte d'`arena_maps.json` (ex. `carte=radome`, 2026-12-07 : avant / après d'ambiance).

const MapCatalog := preload("res://src/core/map_catalog.gd")
const GameData := preload("res://src/core/game_data.gd")
const OUT := "res://production/qa/evidence/fonderie-jouable-2026-12-03/"
var _suffix := "v1"
var _out := OUT
var _png := false
var _quick := false
var _map := "fonderie"
var _edge := false


func _initialize() -> void:
	var args := OS.get_cmdline_user_args()
	if args.size() > 0:
		_suffix = args[0]
	for a: String in args.slice(1):
		if a == "png":
			_png = true
		elif a == "rapide":
			_quick = true
		elif a.begins_with("out="):
			_out = a.substr(4)
		elif a == "bord":
			_edge = true
		elif a.begins_with("carte="):
			_map = a.substr(6)
	_run.call_deferred()


func _shot(name: String) -> void:
	for i in 2:
		await process_frame
	DirAccess.make_dir_recursive_absolute(ProjectSettings.globalize_path(_out))
	var file := "%s-%s-%s.%s" % [_map, name, _suffix, "png" if _png else "jpg"]
	var img := root.get_viewport().get_texture().get_image()
	var path := ProjectSettings.globalize_path(_out + file)
	print("SHOT ", file, " ", img.save_png(path) if _png else img.save_jpg(path, 0.88))
	print("PERF %s draw=%d objets=%d prims=%d" % [name, Performance.get_monitor(Performance.RENDER_TOTAL_DRAW_CALLS_IN_FRAME),
		Performance.get_monitor(Performance.RENDER_TOTAL_OBJECTS_IN_FRAME),
		Performance.get_monitor(Performance.RENDER_TOTAL_PRIMITIVES_IN_FRAME)])
	var out := 0
	var enemies := get_nodes_in_group("enemy")
	for e: Node in enemies:
		var p := (e as Node3D).global_position
		if maxf(absf(p.x), absf(p.z)) > 24.0:
			out += 1
	print("ENEMIES %s vivants=%d hors_muret=%d" % [name, enemies.size(), out])


## Maintient une action d'entrée pendant `frames` images.
func _hold(action: StringName, frames: int) -> void:
	Input.action_press(action)
	for i in frames:
		await process_frame
	Input.action_release(action)


func _run() -> void:
	# Le settings.cfg de la VM est en mode daltonien : forcé à « none » pour la capture, sans l'enregistrer
	var player_settings := root.get_node_or_null("Settings")
	if player_settings != null:
		(player_settings.get("gameplay") as Dictionary)["colorblind_mode"] = "none"
	var settings := root.get_node("MatchSettings")
	settings.set("map", _map)
	settings.set("hero", "fantassin")
	settings.set("mutators", "off")
	settings.set("mode", "tranche")
	change_scene_to_file(MapCatalog.scene(GameData.get_domain("arena_maps"), _map))
	for i in 90:
		await process_frame
	var player := get_first_node_in_group("player") as Node3D
	player.set("hub_mode", true)   # invulnérable : on regarde l'arène, pas l'équilibrage
	await _shot("1-debut")
	if _quick:
		await _wide_shot(player)
		if _edge:
			await _edge_shot(player)
		quit()
		return
	# Attendre la vague, puis courir vers le nord-ouest (entre le socle et le muret) et dasher
	for i in 240:
		await process_frame
	await _hold(&"move_forward", 45)
	await _shot("2-vague-course")
	Input.action_press(&"move_left")
	Input.action_press(&"move_forward")
	for i in 8:
		await process_frame
	Input.action_press(&"dash")
	for i in 4:
		await process_frame
	Input.action_release(&"dash")
	await _shot("3-dash")
	Input.action_release(&"move_left")
	Input.action_release(&"move_forward")
	for i in 150:
		await process_frame
	await _shot("4-vague-plus-tard")
	await _wide_shot(player)
	quit()


## Vue large : la caméra de jeu reculée et relevée.
func _wide_shot(player: Node3D) -> void:
	var arm := player.get("spring_arm") as SpringArm3D
	if arm != null:
		arm.spring_length = 16.0
		arm.rotation.x = deg_to_rad(-22.0)
	for i in 4:
		await process_frame
	await _shot("5-large")


## Vue de la bordure : le héros posé à 12 m au nord du centre, caméra de jeu normale tournée vers le muret nord.
func _edge_shot(player: Node3D) -> void:
	var arm := player.get("spring_arm") as SpringArm3D
	if arm != null:
		arm.spring_length = 9.0
		arm.rotation.x = deg_to_rad(-28.0)
	player.global_position = Vector3(4.0, 0.1, -12.0)
	for i in 6:
		await process_frame
	await _shot("6-bord")
