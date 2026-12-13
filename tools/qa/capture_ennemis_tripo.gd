extends SceneTree
## Ennemis Tripo riggés (2026-12-09, tools/blender/rig_ennemis_tripo.py) vus depuis la caméra de jeu à la Fonderie :
## Faucheur, Tank, Pétard et Tireur (2026-12-10) côte à côte devant le héros, figés sur un même instant de chaque clip (repos, marche,
## préparation, coup, coup reçu, mort). Environ 10 min en OpenGL logiciel. Pour revoir les anciens modèles : passer
## enemies.json > modeles_tripo > actif à false avant de lancer (suffixe libre, ex. « avant »).
##   xvfb-run -a -s "-screen 0 1600x900x24" godot --path . --rendering-driver opengl3 --resolution 1600x900 \
##     --audio-driver Dummy -s res://tools/qa/capture_ennemis_tripo.gd -- <suffixe>
## Fichiers : production/qa/evidence/ennemis-tripo-2026-12-09/<clip>-<suffixe>.jpg

const MapCatalog := preload("res://src/core/map_catalog.gd")
const GameData := preload("res://src/core/game_data.gd")
const OUT := "res://production/qa/evidence/ennemis-tripo-2026-12-09/"
## Ennemis : scène, décalage latéral (m) depuis l'axe de la caméra.
const ENEMIES := [
	["res://src/gameplay/enemies/enemy.tscn", -3.6],
	["res://src/gameplay/enemies/tank.tscn", -1.2],
	["res://src/gameplay/enemies/petard.tscn", 1.2],
	["res://src/gameplay/enemies/enemy_ranged.tscn", 3.6],
]
## Clips : nom, instant (fraction de la durée).
const SHOTS := [["idle", 0.5], ["move", 0.25], ["attack_windup", 1.0], ["attack", 0.3], ["hit", 0.3], ["death", 1.0]]
const DISTANCE := 6.5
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
	var fwd := -cam.global_basis.z
	fwd.y = 0.0
	fwd = fwd.normalized()
	var side := fwd.cross(Vector3.UP)
	var players: Array[AnimationPlayer] = []
	for spec: Array in ENEMIES:
		var e := (load(spec[0]) as PackedScene).instantiate() as Node3D
		e.set("health_multiplier", 50.0)
		arena.add_child(e)
		e.global_position = hero.global_position + fwd * DISTANCE + side * float(spec[1])
		await _wait(3)
		e.set_physics_process(false)
		e.set_process(false)
		var to := hero.global_position - e.global_position
		(e.get_node("Body") as Node3D).rotation.y = atan2(-to.x, -to.z) + 0.5   # trois quarts face
		var holder := e.find_child("Model", true, false)
		if holder != null:
			holder.set_process(false)
			holder.set_physics_process(false)
		players.append(e.find_child("AnimationPlayer", true, false) as AnimationPlayer)
	await create_timer(0.8).timeout
	for shot: Array in SHOTS:
		for p: AnimationPlayer in players:
			if p == null or not p.has_animation(shot[0]):
				continue
			p.play(shot[0], 0.0)
			p.seek(p.get_animation(shot[0]).length * float(shot[1]), true)
			p.pause()
		await _wait(4)
		var img := root.get_viewport().get_texture().get_image()
		img.convert(Image.FORMAT_RGB8)
		var file := "%s-%s.jpg" % [shot[0], _suffix]
		print("SHOT ", file, " ", img.save_jpg(ProjectSettings.globalize_path(OUT + file), 0.85))
	quit()
