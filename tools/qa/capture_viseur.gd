extends SceneTree
## Viseur fixe type AAA (2026-12-02) depuis la caméra de jeu : 1) viseur au repos ; 2) viseur sur un ennemi (coins) ;
## 3) attaque à l'horizontale (viseur écarté, coup vers l'ennemi) ; 4) caméra levée de 25° : le coup part vers le haut.
## Linux : xvfb-run -a -s "-screen 0 1280x720x24" <godot> --path . --rendering-driver opengl3 --resolution 1280x720 \
##   --fixed-fps 30 -s res://tools/qa/capture_viseur.gd -- <héros> [cour|radome]
## Sortie : production/qa/evidence/viseur-fixe-2026-12-02/<héros>-<n°>-<moment>.jpg

const OUT := "res://production/qa/evidence/viseur-fixe-2026-12-02/"
const GameData := preload("res://src/core/game_data.gd")
const MapCatalog := preload("res://src/core/map_catalog.gd")
const InputFrame := preload("res://src/gameplay/player/input_frame.gd")
const SCENES := {
	"faucheur": "res://src/gameplay/enemies/enemy.tscn",
	"tank": "res://src/gameplay/enemies/tank.tscn",
}

var _hero := "severe"
var _map := "cour"
var _player: Node3D
var _n := 0


func _initialize() -> void:
	var args := OS.get_cmdline_user_args()
	if args.size() > 0:
		_hero = args[0]
	if args.size() > 1:
		_map = args[1]
	_run.call_deferred()


func _frames(n: int) -> void:
	for i in n:
		await process_frame


func _shot(name: String) -> void:
	await process_frame
	_n += 1
	var img := root.get_viewport().get_texture().get_image()
	img.resize(1280, 720, Image.INTERPOLATE_LANCZOS)
	var file := "%s-%02d-%s.jpg" % [_hero, _n, name]
	var cursor := current_scene.find_children("AimCursor", "Control", true, false)
	print("SHOT ", file, " ", img.save_jpg(ProjectSettings.globalize_path(OUT + file), 0.85), " tangage=",
		snappedf(rad_to_deg(float(_player.get("aim_pitch"))), 0.1), " cible=",
		cursor[0].call("on_target") if not cursor.is_empty() else "?")


## Appui sur « attaque » dans la vraie file d'entrées du héros, avec la visée du viseur.
func _attack() -> void:
	var f: RefCounted = InputFrame.make(0, Vector2.ZERO, float(_player.get("pivot").rotation.y), InputFrame.ATTACK)
	_player.call("submit_frame", _player.call("_aimed", f))
	await process_frame
	var idle: RefCounted = InputFrame.make(0, Vector2.ZERO, float(_player.get("pivot").rotation.y), 0)
	_player.call("submit_frame", _player.call("_aimed", idle))


func _run() -> void:
	DirAccess.make_dir_recursive_absolute(ProjectSettings.globalize_path(OUT))
	var settings := root.get_node("MatchSettings")
	settings.set("mutators", "off")
	settings.set("hero", _hero)
	settings.set("map", _map)
	(root.get_node("Settings").get("gameplay") as Dictionary)["aim_cursor"] = true
	change_scene_to_file(MapCatalog.scene(GameData.get_domain("arena_maps"), _map))
	await _frames(12)
	var arena := current_scene
	arena.get_node("WaveManager").set_physics_process(false)
	_player = get_first_node_in_group("player") as Node3D
	var cam := _player.get("camera") as Camera3D
	cam.make_current()
	await _frames(10)
	await _shot("repos")
	# Un Tank dans l'axe du viseur, à 7 m
	var fwd := -cam.global_basis.z
	fwd.y = 0.0
	fwd = fwd.normalized()
	var tank := (load(SCENES["tank"]) as PackedScene).instantiate() as Node3D
	tank.set("health_multiplier", 60.0)
	arena.add_child(tank)
	var from := cam.global_position
	var ahead := from + fwd * 9.0
	tank.global_position = Vector3(ahead.x, _player.global_position.y, ahead.z)
	await _frames(4)
	tank.set_physics_process(false)
	await _frames(12)
	await _shot("sur-ennemi")
	await _attack()
	await _frames(6)
	await _shot("attaque-horizontale")
	await _frames(30)
	# Caméra levée : on vise le ciel, le coup part vers le haut
	(_player.get("spring_arm") as Node3D).rotation.x = deg_to_rad(25.0)
	await _frames(8)
	await _attack()
	await _frames(5)
	await _shot("attaque-vers-le-haut")
	await _frames(4)
	await _shot("attaque-vers-le-haut-b")
	quit()
