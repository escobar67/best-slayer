extends SceneTree
## Vague de Faille à 3 portes (2026-12-05) depuis la caméra de jeu : deux portes annoncées pendant la pause, la Faille
## est prise au début de la vague 12, une troisième porte s'ouvre ; toutes en violet. Une vue par porte.
## Linux : xvfb-run -a -s "-screen 0 1280x720x24" <godot> --path . --rendering-driver opengl3 --resolution 1280x720 \
##   --audio-driver Dummy --fixed-fps 30 -s res://tools/qa/capture_faille_portes.gd -- <cour|radome>
## Sortie : production/qa/evidence/faille-portes-2026-12-05/<carte>-<n°>-porte.jpg

const MapCatalog := preload("res://src/core/map_catalog.gd")
const GameData := preload("res://src/core/game_data.gd")
const OUT := "res://production/qa/evidence/faille-portes-2026-12-05/"
var _map := "cour"


func _initialize() -> void:
	var args := OS.get_cmdline_user_args()
	if args.size() > 0:
		_map = args[0]
	_run.call_deferred()


func _frames(n: int) -> void:
	for i in n:
		await process_frame


func _shot(n: int) -> void:
	await _frames(2)
	DirAccess.make_dir_recursive_absolute(ProjectSettings.globalize_path(OUT))
	var file := "%s-%02d-porte.jpg" % [_map, n]
	print("SHOT ", file, " ", root.get_viewport().get_texture().get_image().save_jpg(ProjectSettings.globalize_path(OUT + file), 0.85))


func _run() -> void:
	var settings := root.get_node("MatchSettings")
	settings.set("map", _map)
	settings.set("hero", "fantassin")
	settings.set("mutators", "off")
	settings.set("mode", "complete")
	settings.set("seed", 20261205)
	change_scene_to_file(MapCatalog.scene(GameData.get_domain("arena_maps"), _map))
	await _frames(75)
	var player := get_first_node_in_group("player") as Node3D
	var wm := current_scene.get_node("WaveManager")
	wm.call("_close_gates")
	var announced: Array[int] = [0, 2]
	wm.set("_next_gate_ids", announced)
	wm.call("_prepare_gates", false)
	wm.set("_rift_wave", true)
	wm.set("current_wave", 12)
	wm.call("_open_gates")
	await _frames(20)
	print("PORTES de Faille : ", wm.get("_gate_ids"))
	var pivot := player.get_node_or_null("CameraPivot") as Node3D
	var n := 1
	for g: Node3D in get_nodes_in_group(&"wave_gate"):
		var d := g.global_position - player.global_position
		if pivot != null:
			pivot.rotation.y = atan2(-d.x, -d.z)
		await _frames(10)
		await _shot(n)
		n += 1
	quit()
