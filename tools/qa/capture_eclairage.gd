extends SceneTree
## Éclairage des arènes (audit AAA 2026-12-09, constat 6) : captures AVANT / APRÈS au même cadrage, depuis la caméra de
## jeu. Vue de départ (héros à son point d'apparition, caméra de jeu par défaut), puis vue « vague » : 8 ennemis figés à
## des positions fixes devant le héros (aucun tirage aléatoire, gestionnaire de vagues arrêté : même image à chaque
## passage ; marqueurs de porte masqués). Interface masquée (la vignette de l'arène reste), rendu peint, qualité haute, `colorblind_mode` forcé à
## « none » en mémoire seulement (rien n'est enregistré dans settings.cfg).
##   export VK_ICD_FILENAMES=/opt/lavapipe/lvp_icd.json
##   xvfb-run -a -s "-screen 0 1600x900x24" <godot> --path . --rendering-driver vulkan --resolution 1600x900 \
##     --audio-driver Dummy -s res://tools/qa/capture_eclairage.gd -- <carte> <suffixe> [out=<dossier res://>] [qualite=0|1|2]
## Fichiers : <dossier>/<carte>-depart-<suffixe>.jpg, <carte>-vague-<suffixe>.jpg (défaut : production/qa/evidence/).

const MapCatalog := preload("res://src/core/map_catalog.gd")
const GameData := preload("res://src/core/game_data.gd")
## Ennemis de la vue « vague » : scène et position relative au héros (x vers la droite, z vers la caméra)
const FOES := [
	["res://src/gameplay/enemies/enemy.tscn", Vector3(-2.5, 0, -5.0)],
	["res://src/gameplay/enemies/enemy.tscn", Vector3(1.5, 0, -6.0)],
	["res://src/gameplay/enemies/enemy.tscn", Vector3(3.5, 0, -4.0)],
	["res://src/gameplay/enemies/enemy_ranged.tscn", Vector3(-5.0, 0, -9.0)],
	["res://src/gameplay/enemies/enemy_ranged.tscn", Vector3(5.5, 0, -10.0)],
	["res://src/gameplay/enemies/tank.tscn", Vector3(0.0, 0, -9.5)],
	["res://src/gameplay/enemies/petard.tscn", Vector3(-1.0, 0, -3.5)],
	["res://src/gameplay/enemies/enemy.tscn", Vector3(-4.0, 0, -2.5)],
]

var _map := "fonderie"
var _suffix := "v1"
var _out := "res://production/qa/evidence/"
var _quality := 2


func _initialize() -> void:
	var args := OS.get_cmdline_user_args()
	if args.size() > 0:
		_map = args[0]
	if args.size() > 1:
		_suffix = args[1]
	for a: String in args.slice(2):
		if a.begins_with("out="):
			_out = a.substr(4)
		elif a.begins_with("qualite="):
			_quality = int(a.substr(8))
	_run.call_deferred()


func _run() -> void:
	var settings := root.get_node_or_null("Settings")
	if settings != null:
		# en mémoire seulement : pas de set_gameplay / set_video (ils enregistrent settings.cfg)
		(settings.get("gameplay") as Dictionary)["colorblind_mode"] = "none"
		var video := settings.get("video") as Dictionary
		video["render_look"] = 1
		video["fx_quality"] = _quality
		video["ssao"] = true
		video["glow"] = true
	var ms := root.get_node("MatchSettings")
	ms.set("map", _map)
	ms.set("hero", "fantassin")
	ms.set("mutators", "off")
	ms.set("mode", "tranche")
	change_scene_to_file(MapCatalog.scene(GameData.get_domain("arena_maps"), _map))
	for i in 20:
		await process_frame
	var waves := current_scene.get_node_or_null("WaveManager")
	if waves != null:
		waves.process_mode = Node.PROCESS_MODE_DISABLED
		(waves as Node3D).visible = false   # marqueurs de porte éventuels : même image avant / après
	for i in 70:
		await process_frame
	var player := get_first_node_in_group("player") as Node3D
	player.set("hub_mode", true)
	_hide_ui(current_scene)
	await _shot("depart")
	var cam := get_root().get_viewport().get_camera_3d()
	var f := -cam.global_basis.z
	f.y = 0.0
	f = f.normalized()
	var right := f.cross(Vector3.UP)
	for spec: Array in FOES:
		var e := (load(spec[0]) as PackedScene).instantiate() as Node3D
		current_scene.add_child(e)
		var o: Vector3 = spec[1]
		e.global_position = player.global_position + right * o.x - f * o.z
		e.look_at(player.global_position, Vector3.UP, true)
		e.set_physics_process(false)
	for i in 30:
		await process_frame
	for e: Node in get_nodes_in_group("enemy"):
		(e as Node).set_physics_process(false)
	_hide_ui(current_scene)
	await _shot("vague")
	quit()


## Masque l'interface (calques au-dessus de la 3D) ; la vignette de l'arène (calque négatif) reste.
func _hide_ui(scene: Node) -> void:
	for n: Node in root.find_children("*", "CanvasLayer", true, false):
		var cl := n as CanvasLayer
		if cl.layer >= 0:
			cl.visible = false


func _shot(name: String) -> void:
	for i in 4:
		await RenderingServer.frame_post_draw
	DirAccess.make_dir_recursive_absolute(ProjectSettings.globalize_path(_out))
	var file := "%s-%s-%s.jpg" % [_map, name, _suffix]
	var img := root.get_viewport().get_texture().get_image()
	print("SHOT ", file, " ", img.save_jpg(ProjectSettings.globalize_path(_out + file), 0.9))
	print("PERF %s draw=%d objets=%d prims=%d" % [name, Performance.get_monitor(Performance.RENDER_TOTAL_DRAW_CALLS_IN_FRAME),
		Performance.get_monitor(Performance.RENDER_TOTAL_OBJECTS_IN_FRAME),
		Performance.get_monitor(Performance.RENDER_TOTAL_PRIMITIVES_IN_FRAME)])
