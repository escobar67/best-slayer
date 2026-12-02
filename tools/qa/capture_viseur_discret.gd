extends SceneTree
## Viseur discret (retour de Juan David du 2026-12-02 : « beaucoup trop épais et pas assez discret », « l'effet de visé
## uniquement si un ennemi est à portée ») depuis la caméra de jeu, avec plusieurs ennemis : 1) groupe de Faucheurs
## hors de portée dans l'axe (viseur neutre) ; 2) Faucheur à portée dans l'axe (petits coins) ; 3) attaque (écart).
## Linux : xvfb-run -a -s "-screen 0 1920x1080x24" <godot> --path . --rendering-driver opengl3 --resolution 1920x1080 \
##   --fixed-fps 30 -s res://tools/qa/capture_viseur_discret.gd -- <héros> [cour|radome]
## Sortie : production/qa/evidence/viseur-discret-2026-12-02/<héros>-<n°>-<moment>.jpg (+ gros plan du centre)

const OUT := "res://production/qa/evidence/viseur-discret-2026-12-02/"
const GameData := preload("res://src/core/game_data.gd")
const MapCatalog := preload("res://src/core/map_catalog.gd")
const InputFrame := preload("res://src/gameplay/player/input_frame.gd")
const ENEMY := "res://src/gameplay/enemies/enemy.tscn"

var _hero := "fantassin"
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
	var file := "%s-%02d-%s" % [_hero, _n, name]
	img.save_jpg(ProjectSettings.globalize_path(OUT + file + ".jpg"), 0.9)
	var s := img.get_size()
	var crop := img.get_region(Rect2i(s.x / 2 - 160, s.y / 2 - 90, 320, 180))
	crop.resize(960, 540, Image.INTERPOLATE_NEAREST)
	crop.save_jpg(ProjectSettings.globalize_path(OUT + file + "-zoom.jpg"), 0.9)
	var cursor := current_scene.find_children("AimCursor", "Control", true, false)
	print("SHOT ", file, " cible=", cursor[0].call("on_target") if not cursor.is_empty() else "?")


func _attack() -> void:
	var f: RefCounted = InputFrame.make(0, Vector2.ZERO, float(_player.get("pivot").rotation.y), InputFrame.ATTACK)
	_player.call("submit_frame", _player.call("_aimed", f))
	await process_frame
	var idle: RefCounted = InputFrame.make(0, Vector2.ZERO, float(_player.get("pivot").rotation.y), 0)
	_player.call("submit_frame", _player.call("_aimed", idle))


func _enemy(arena: Node, pos: Vector3) -> Node3D:
	var e := (load(ENEMY) as PackedScene).instantiate() as Node3D
	e.set("health_multiplier", 60.0)
	arena.add_child(e)
	e.global_position = pos
	return e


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
	var fwd := -cam.global_basis.z
	fwd.y = 0.0
	fwd = fwd.normalized()
	var right := fwd.cross(Vector3.UP)
	var side := (cam.global_position - _player.global_position).dot(right)
	var axis := _player.global_position + right * side
	var reach := float((_player.call("aim_preview") as Dictionary)["reach"])
	# Caméra un peu relevée (comme sur la capture de Juan David) : le centre de l'écran tombe sur le groupe lointain
	var dist := (axis + fwd * 12.0 - cam.global_position).length()
	(_player.get("spring_arm") as Node3D).rotation.x += asin(cam.global_basis.z.y) - atan((cam.global_position.y - _player.global_position.y - 1.0) / dist)
	await _frames(8)
	# Groupe de Faucheurs loin dans l'axe du viseur (hors de portée)
	var group: Array[Node3D] = []
	for p: Vector2 in [Vector2(0, 11), Vector2(-1.2, 12), Vector2(1.1, 12.5), Vector2(-0.4, 13.5), Vector2(2.5, 10)]:
		group.append(_enemy(arena, axis + right * p.x + fwd * p.y))
	await _frames(4)
	for e in group:
		e.set_physics_process(false)
	await _frames(12)
	await _shot("groupe-hors-portee")
	# Un Faucheur à portée dans l'axe
	var near := _enemy(arena, axis + fwd * (reach * 0.8))
	await _frames(3)
	near.set_physics_process(false)
	await _frames(12)
	await _shot("ennemi-a-portee")
	await _attack()
	await _frames(3)
	await _shot("attaque")
	quit()
