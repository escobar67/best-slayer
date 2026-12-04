extends SceneTree
## Matériaux des ennemis et boss depuis la caméra de jeu (audit 2026-12-04, point 44) : Tank à la Fonderie, Tank dans
## la Cour de nuit, Contremaître au Radôme. L'ennemi est posé devant le héros (invulnérable), figé de trois quarts ;
## une vue entière réduite et un gros plan par cas. Sert à comparer avant / après les réglages `materials`.
##   xvfb-run -a -s "-screen 0 1280x720x24" godot --path . --rendering-driver opengl3 --resolution 1280x720 \
##     --audio-driver Dummy -s res://tools/qa/capture_materiaux_ennemis.gd -- <suffixe>
## Fichiers : production/qa/evidence/materiaux-ennemis-2026-12-04/<cas>-<vue>-<suffixe>.jpg

const MapCatalog := preload("res://src/core/map_catalog.gd")
const GameData := preload("res://src/core/game_data.gd")
const OUT := "res://production/qa/evidence/materiaux-ennemis-2026-12-04/"
## Cas : nom, carte, scène de l'ennemi, distance devant le héros (m).
const CASES := [
	["tank-fonderie", "fonderie", "res://src/gameplay/enemies/tank.tscn", 5.0],
	["tank-cour-nuit", "cour", "res://src/gameplay/enemies/tank.tscn", 5.0],
	["contremaitre-radome", "radome", "res://src/gameplay/bosses/contremaitre.tscn", 13.0],
]
var _suffix := "apres"


func _initialize() -> void:
	var args := OS.get_cmdline_user_args()
	if args.size() > 0:
		_suffix = args[0]
	_run.call_deferred()


func _wait(n: int) -> void:
	for i in n:
		await process_frame


func _run() -> void:
	DirAccess.make_dir_recursive_absolute(ProjectSettings.globalize_path(OUT))
	var settings := root.get_node("MatchSettings")
	settings.set("hero", "fantassin")
	settings.set("mutators", "off")
	for c: Array in CASES:
		settings.set("map", c[1])
		change_scene_to_file(MapCatalog.scene(GameData.get_domain("arena_maps"), c[1]))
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
		var fwd := -cam.global_basis.z
		fwd.y = 0.0
		fwd = fwd.normalized()
		var e := (load(c[2]) as PackedScene).instantiate() as Node3D
		e.set("health_multiplier", 50.0)
		arena.add_child(e)
		e.global_position = hero.global_position + fwd * float(c[3]) + fwd.cross(Vector3.UP) * 1.2
		await _wait(3)
		e.set_physics_process(false)
		var near := float(c[3]) < 8.0
		# Un boss sort de terre (arrivée, ~3 s) : on attend qu'il soit debout
		await create_timer(0.8 if near else 5.0).timeout
		var to := hero.global_position - e.global_position
		(e.get_node("Body") as Node3D).rotation.y = atan2(-to.x, -to.z) + 0.5   # trois quarts face
		await _wait(4)
		var img := root.get_viewport().get_texture().get_image()
		img.convert(Image.FORMAT_RGB8)
		var p := cam.unproject_position(e.global_position + Vector3.UP * (1.2 if near else 3.0))
		var h := int(img.get_height() * 0.55)
		var r := Rect2i(int(p.x) - h / 2, int(p.y) - h / 2, h, h).intersection(Rect2i(Vector2i.ZERO, img.get_size()))
		var crop := img.get_region(r)
		var full := img.duplicate() as Image
		full.resize(img.get_width() / 2, img.get_height() / 2, Image.INTERPOLATE_BILINEAR)
		for pair: Array in [["vue", full], ["gros-plan", crop]]:
			var file := "%s-%s-%s.jpg" % [c[0], pair[0], _suffix]
			print("SHOT ", file, " ", (pair[1] as Image).save_jpg(ProjectSettings.globalize_path(OUT + file), 0.85))
		e.queue_free()
		await _wait(2)
	quit()
