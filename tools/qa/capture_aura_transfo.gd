extends SceneTree
## Aura des transformations refaite (2026-12-14, Juan David : « les pixels des persos améliorés, il faut des vrais
## effets ») : héros à La Fonderie avec 1 puis 3 transformations, vue de la caméra de jeu, Forward+.
##   export VK_ICD_FILENAMES=/opt/lavapipe/lvp_icd.json
##   xvfb-run -a -s "-screen 0 1600x900x24" godot --path . --rendering-driver vulkan --resolution 1600x900 \
##     --audio-driver Dummy -s res://tools/qa/capture_aura_transfo.gd -- <suffixe>
## Fichiers : production/qa/evidence/da-globale-2026-12-14/aura-transfo-<n>-<suffixe>.jpg

const MapCatalog := preload("res://src/core/map_catalog.gd")
const GameData := preload("res://src/core/game_data.gd")
const Rng := preload("res://src/core/rng.gd")
const OUT := "res://production/qa/evidence/da-globale-2026-12-14/"
const COLORS := [Color("#9B5CFF"), Color("#FF8A1F"), Color("#4FA8FF")]
var _suffix := "apres"


func _initialize() -> void:
	var args := OS.get_cmdline_user_args()
	if args.size() > 0:
		_suffix = args[0]
	_run.call_deferred()


func _wait(n: int) -> void:
	for i in n:
		await process_frame


func _shot(name: String, hero: Node3D, cam: Camera3D) -> void:
	await _wait(2)
	var img := root.get_viewport().get_texture().get_image()
	img.convert(Image.FORMAT_RGB8)
	var c := cam.unproject_position(hero.global_position + Vector3.UP * 0.9)
	var r := Rect2i(int(c.x) - 420, int(c.y) - 260, 840, 520).intersection(Rect2i(Vector2i.ZERO, img.get_size()))
	var file := "aura-transfo-%s-%s.jpg" % [name, _suffix]
	print("SHOT ", file, " ", img.get_region(r).save_jpg(ProjectSettings.globalize_path(OUT + file), 0.9))


func _run() -> void:
	DirAccess.make_dir_recursive_absolute(ProjectSettings.globalize_path(OUT))
	var opts := root.get_node_or_null("Settings")
	if opts != null and opts.get("gameplay") is Dictionary:
		(opts.get("gameplay") as Dictionary)["colorblind_mode"] = "none"
	Rng.begin_match(7)
	var settings := root.get_node("MatchSettings")
	settings.set("hero", "fantassin")
	settings.set("mutators", "off")
	settings.set("map", "fonderie")
	change_scene_to_file(MapCatalog.scene(GameData.get_domain("arena_maps"), "fonderie"))
	await _wait(60)
	var arena := current_scene
	var waves := arena.find_child("WaveManager", true, false)
	if waves != null:
		waves.set_physics_process(false)
		waves.set_process(false)
	for e: Node in get_nodes_in_group("enemy"):
		e.queue_free()
	var hero := get_first_node_in_group("player") as Node3D
	hero.set("hub_mode", true)
	var cam := hero.get("camera") as Camera3D
	var aura := (load("res://src/vfx/transformation_aura.gd") as GDScript).new() as Node3D
	hero.add_child(aura)
	aura.call("add_transformation", COLORS[0])
	await create_timer(2.5).timeout
	await _shot("1", hero, cam)
	aura.call("add_transformation", COLORS[1])
	aura.call("add_transformation", COLORS[2])
	await create_timer(0.15).timeout
	await _shot("3-eclat", hero, cam)
	await create_timer(2.5).timeout
	await _shot("3", hero, cam)
	quit()
