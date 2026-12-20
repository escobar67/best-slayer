extends SceneTree
## Portes réparties (retour de Juan David du 2026-12-20 : « un seul portail, tous les monstres du même ») depuis la
## caméra de jeu : 3 portes annoncées dès la vague 1, groupes qui sortent de chacune, puis une vue de dessus.
## Linux : export VK_ICD_FILENAMES=/opt/lavapipe/lvp_icd.json ; xvfb-run -a -s "-screen 0 1280x720x24" <godot> --path . \
##   --rendering-driver vulkan --resolution 1280x720 --fixed-fps 30 -s res://tools/qa/capture_portes_reparties.gd -- <cour|radome|fonderie>
## Sortie : production/qa/evidence/portes-partout-2026-12-20/<carte>-<n°>-<moment>.jpg

const MapCatalog := preload("res://src/core/map_catalog.gd")
const GameData := preload("res://src/core/game_data.gd")
const OUT := "res://production/qa/evidence/portes-partout-2026-12-20/"

var _map := "cour"


func _initialize() -> void:
	var args := OS.get_cmdline_user_args()
	if args.size() > 0:
		_map = args[0]
	_run.call_deferred()


func _frames(n: int) -> void:
	for i in n:
		await process_frame


func _shot(n: int, moment: String) -> void:
	await _frames(2)
	DirAccess.make_dir_recursive_absolute(ProjectSettings.globalize_path(OUT))
	var file := "%s-%02d-%s.jpg" % [_map, n, moment]
	var img := root.get_viewport().get_texture().get_image()
	print("SHOT ", file, " ", img.save_jpg(ProjectSettings.globalize_path(OUT + file), 0.85))


func _face(player: Node3D, target: Vector3) -> void:
	var pivot := player.get_node_or_null("CameraPivot") as Node3D
	if pivot != null:
		var d := target - player.global_position
		pivot.rotation.y = atan2(-d.x, -d.z)


func _gates() -> Array:
	return get_nodes_in_group(&"wave_gate").map(func(g: Node3D) -> Vector3: return g.global_position)


func _run() -> void:
	var s: Variant = root.get_node_or_null("Settings")
	if s != null and s.get("gameplay") is Dictionary:
		(s.get("gameplay") as Dictionary)["colorblind_mode"] = "none"
	var settings := root.get_node("MatchSettings")
	settings.set("map", _map)
	settings.set("hero", "fantassin")
	settings.set("mutators", "off")
	settings.set("mode", "complete")
	settings.set("seed", 20261220)
	change_scene_to_file(MapCatalog.scene(GameData.get_domain("arena_maps"), _map))
	await _frames(75)
	var player := get_first_node_in_group("player") as Node3D
	player.set("invulnerable", true)
	var gates := _gates()
	print("PORTES vague 1 : ", gates)
	await _shot(1, "annonce-camera-depart")
	await _frames(110)   # fin de la préparation, premiers groupes
	await _frames(150)   # 5 s de vague : un groupe par porte au moins
	player.set("_hurt_ticks", 0)
	await _shot(2, "vague1-camera-jeu")
	var n := 3
	for g: Vector3 in gates:
		_face(player, g)
		await _frames(12)
		await _shot(n, "vague1-face-porte-%d" % (n - 2))
		n += 1
	# vue de dessus : les ennemis encerclent le héros
	var top := Camera3D.new()
	current_scene.add_child(top)
	top.global_position = Vector3(0.0, 62.0, 0.1)
	top.look_at(Vector3.ZERO, Vector3.FORWARD)
	top.fov = 55.0
	top.make_current()
	await _frames(4)
	await _shot(n, "vague1-vue-dessus")
	# pauses suivantes : nouvelles portes annoncées, au bord ou à l'intérieur (2026-12-20)
	var wm := current_scene.get_node("WaveManager")
	for w in [2, 3, 4]:
		n += 1
		wm.call("_end_wave")
		await _frames(30)
		print("PORTES vague %d : %s" % [w, _gates()])
		await _shot(n, "pause-vague%d-vue-dessus" % w)
		wm.call("_start_next_wave")
		await _frames(30)
	n += 1
	top.clear_current(true)
	var gs := _gates()
	if not gs.is_empty():
		_face(player, gs[0])
	await _frames(30)
	await _shot(n, "vague4-camera-jeu")
	quit()
