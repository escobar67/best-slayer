extends SceneTree
## Fissureur (2026-12-11) vu depuis la caméra de jeu à la Fonderie, au milieu des autres ennemis :
##   1. silhouettes : Faucheur, Tireur, Tank, Pétard et trois Fissureurs (basalte, cendre, obsidienne) côte à côte ;
##   2. plongée : il s'enfonce dans le sol ; 3. zone annoncée : sous terre, couloir orange là où il va frapper ;
##   4. éruption : la fissure s'ouvre, la suivante s'annonce ; 5. sortie : il jaillit du sol, les fissures brûlent.
## L'IA est figée (les phases sont posées à la main) : rien ne bouge hors de la mise en scène. ~10 min en OpenGL logiciel.
##   xvfb-run -a -s "-screen 0 1600x900x24" godot --path . --rendering-driver opengl3 --resolution 1600x900 \
##     --audio-driver Dummy -s res://tools/qa/capture_fissureur.gd -- <suffixe>
## Fichiers : production/qa/evidence/fissureur-2026-12-11/<plan>-<suffixe>.jpg

const MapCatalog := preload("res://src/core/map_catalog.gd")
const GameData := preload("res://src/core/game_data.gd")
const P := preload("res://src/gameplay/enemies/enemy_phases.gd").Phase
const OUT := "res://production/qa/evidence/fissureur-2026-12-11/"
const FISS := "res://src/gameplay/enemies/fissureur.tscn"
## Foule : scène, distance devant le héros (m), décalage latéral (m).
const CROWD := [
	["res://src/gameplay/enemies/enemy.tscn", 5.0, -4.2],
	["res://src/gameplay/enemies/enemy_ranged.tscn", 9.5, -5.5],
	["res://src/gameplay/enemies/tank.tscn", 6.5, 4.6],
	["res://src/gameplay/enemies/petard.tscn", 4.2, 2.6],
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
	await _wait(3)
	var img := root.get_viewport().get_texture().get_image()
	img.convert(Image.FORMAT_RGB8)
	var file := "%s-%s.jpg" % [name, _suffix]
	print("SHOT ", file, " ", img.save_jpg(ProjectSettings.globalize_path(OUT + file), 0.88))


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
	DirAccess.make_dir_recursive_absolute(ProjectSettings.globalize_path(OUT))
	# Couleurs de base de l'art bible : la VM garde parfois un mode daltonien (tritanopie : feu rose). Rien n'est enregistré.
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
	for spec: Array in CROWD:
		await _spawn(arena, spec[0], h + fwd * float(spec[1]) + side * float(spec[2]), h)
	# Trois Fissureurs : l'instance fixe la variante de matière (hachage), on en crée jusqu'à en voir trois différentes
	var fiss: Array[Node3D] = []
	var seen := {}
	var slots := [[7.5, -1.2], [11.0, 2.2], [12.0, -3.8]]
	var tries := 0
	while fiss.size() < 3 and tries < 30:
		tries += 1
		var slot: Array = slots[fiss.size()]
		var e := await _spawn(arena, FISS, h + fwd * float(slot[0]) + side * float(slot[1]), h)
		var look := str(e.get_meta(&"look", "basalte"))
		if seen.has(look):
			e.queue_free()
			continue
		seen[look] = true
		fiss.append(e)
	print("VARIANTES ", seen.keys())
	await create_timer(1.0).timeout
	await _shot("1-silhouettes")
	# Plongée du plus proche, rapproché du héros pour que ses zones tombent sur lui
	var f := fiss[0]
	f.global_position = h + fwd * 3.2 + side * 0.4
	f.call("set_phase", P.MOVE)
	f.set("burrow_time", 1.0)
	f.call("set_phase", P.WINDUP)
	f.call("set_glow", 3.0)   # posé par l'IA pendant la plongée (figée ici)
	await create_timer(0.3).timeout
	await _shot("2-plongee")
	f.call("set_phase", P.ACTIVE)
	await create_timer(0.5).timeout
	await _shot("3-zone-annoncee")
	# IA figée : on le déplace sous terre (sinon ses trois zones s'empilent au même endroit, ce qui n'arrive pas en
	# partie) ; la 2e zone s'annonce à côté de la 1re qui s'ouvre
	f.global_position += side * 2.4
	await create_timer(0.4).timeout
	await _shot("4-eruption")
	await create_timer(0.2).timeout
	await _shot("4b-annonce-fin")
	f.global_position -= side * 4.8
	f.call("set_phase", P.RECOVER)
	await create_timer(0.3).timeout
	await _shot("5-sortie")
	quit()
