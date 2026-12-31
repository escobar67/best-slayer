extends SceneTree
## Soigneur (2026-12-16) vu depuis la caméra de jeu à la Fonderie, au milieu des autres ennemis :
##   1. silhouettes : Faucheur, Tireur, Tank, Pétard, Fissureur et deux Soigneurs en retrait derrière eux ;
##   2. préparation : lanterne allumée, colonne de lumière, filaments vers les alliés blessés ;
##   3. impulsion : filaments au plus fort, lueurs nacrées qui montent sur les corps soignés.
## L'IA est figée (les phases sont posées à la main) : rien ne bouge hors de la mise en scène. ~10 min en OpenGL logiciel.
##   xvfb-run -a -s "-screen 0 1600x900x24" godot --path . --rendering-driver opengl3 --resolution 1600x900 --fixed-fps 60 \
##     --audio-driver Dummy -s res://tools/qa/capture_soigneur.gd -- <suffixe>
## Fichiers : production/qa/evidence/soigneur-2026-12-31/<plan>-<suffixe>.jpg

const MapCatalog := preload("res://src/core/map_catalog.gd")
const GameData := preload("res://src/core/game_data.gd")
const P := preload("res://src/gameplay/enemies/enemy_phases.gd").Phase
const OUT := "res://production/qa/evidence/soigneur-2026-12-31/"
const HEALER := "res://src/gameplay/enemies/soigneur.tscn"
## Foule : scène, distance devant le héros (m), décalage latéral (m).
const CROWD := [
	["res://src/gameplay/enemies/enemy.tscn", 5.0, -3.6],
	["res://src/gameplay/enemies/enemy_ranged.tscn", 8.5, -5.0],
	["res://src/gameplay/enemies/tank.tscn", 6.0, 3.8],
	["res://src/gameplay/enemies/petard.tscn", 4.2, 1.4],
	["res://src/gameplay/enemies/fissureur.tscn", 7.0, 0.2],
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


func _shot(name: String) -> void:
	RenderingServer.render_loop_enabled = true   # rendu seulement aux vues : à garder avec --fixed-fps 60
	await _wait(3)
	var img := root.get_viewport().get_texture().get_image()
	img.convert(Image.FORMAT_RGB8)
	var file := "%s-%s.jpg" % [name, _suffix]
	print("SHOT ", file, " ", img.save_jpg(ProjectSettings.globalize_path(OUT + file), 0.88))
	RenderingServer.render_loop_enabled = false


func _spawn(arena: Node, path: String, at: Vector3, face_to: Vector3) -> Node3D:
	var e := (load(path) as PackedScene).instantiate() as Node3D
	e.set("health_multiplier", 50.0)
	arena.add_child(e)
	e.global_position = at
	await _wait(2)
	e.set_physics_process(false)   # IA figée ; l'affichage (_process : marque, lave) et l'animateur tournent
	var to := face_to - at
	(e.get_node("Body") as Node3D).rotation.y = atan2(-to.x, -to.z)
	return e


func _run() -> void:
	RenderingServer.render_loop_enabled = false
	DirAccess.make_dir_recursive_absolute(ProjectSettings.globalize_path(OUT))
	var prefs := root.get_node_or_null("Settings")
	if prefs != null:
		(prefs.get("gameplay") as Dictionary)["colorblind_mode"] = "none"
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
	var h := hero.global_position
	var crowd: Array[Node3D] = []
	for spec: Array in CROWD:
		var c := await _spawn(arena, spec[0], h + fwd * float(spec[1]) + side * float(spec[2]), h)
		c.set("health", float(c.get("max_health")) * 0.45)   # alliés blessés : le Soigneur a de quoi faire
		c.get("health_bar").call("set_ratio", 0.45)
		crowd.append(c)
	var healers: Array[Node3D] = []
	for slot: Array in [[10.5, -1.6], [11.5, 3.0]]:
		healers.append(await _spawn(arena, HEALER, h + fwd * float(slot[0]) + side * float(slot[1]), h))
	await create_timer(1.0).timeout
	await _shot("1-silhouettes")
	# Préparation du premier : il vise les trois alliés les plus proches de lui
	var s := healers[0]
	s.call("set_phase", P.MOVE)   # avant de poser les cibles : l'entrée en déplacement les efface
	s.set("heal_targets", [crowd[4], crowd[1], crowd[0]])
	s.set("windup_time", 1.2)
	s.call("set_phase", P.WINDUP)
	s.call("set_glow", 1.6)
	await create_timer(0.8).timeout
	print("FILAMENTS ", (s.get("_filaments") as Array).size())
	await _shot("2-preparation")
	RenderingServer.render_loop_enabled = true   # la vapeur n'avance que sur des images rendues
	s.call("set_phase", P.ACTIVE)
	await _wait(3)
	await _shot("3-impulsion")
	RenderingServer.render_loop_enabled = true
	await _wait(12)
	await _shot("3b-vapeur")
	quit()
