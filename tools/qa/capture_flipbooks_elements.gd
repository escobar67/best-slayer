extends SceneTree
## Preuve de la suite du constat 16 (audit AAA 2026-12-09) : les planches éclair, anneau électrique, flamme et vortex de
## la Faille branchées en jeu, depuis la caméra de jeu, avant (`element_effects`, `zone_effects` et `loops` retirés) et
## après : coups du héros de foudre, de feu et de Faille (vrai chemin Combat.hit → Feedback), explosion de l'affixe
## Instable, flaque de l'affixe Incendiaire, portail de la Faille.
## Lancer :
##   xvfb-run -a -s "-screen 0 1920x1080x24" <godot> --path . --rendering-driver opengl3 --resolution 1280x720 \
##     --fixed-fps 60 -s res://tools/qa/capture_flipbooks_elements.gd -- <dossier> avant|apres
const Combat := preload("res://src/gameplay/combat/combat.gd")
const FxFlipbooks := preload("res://src/vfx/aaa/fx_flipbooks.gd")
const GameData := preload("res://src/core/game_data.gd")

var _out := ""
var _mode := "apres"
var _player: Node3D
var _arena: Node
var _fwd := Vector3.FORWARD
## Première capture jouée (1 à 6) : `-- <dossier> apres 4` reprend aux zones (rendu logiciel lent)
var _from := 1


func _initialize() -> void:
	var a := OS.get_cmdline_user_args()
	_out = a[0]
	_mode = a[1]
	_from = int(a[2]) if a.size() > 2 else 1
	_run.call_deferred()


func _wait(n: int) -> void:
	for i in n:
		await process_frame


func _shot(name: String) -> void:
	await _wait(1)
	var img := root.get_viewport().get_texture().get_image()
	img.convert(Image.FORMAT_RGB8)
	img.save_jpg(_out + "/%s-%s.jpg" % [name, _mode], 0.9)
	print("SHOT ", name, " ", _mode)


func _enemy(scene: String, dist: float, side := 0.0) -> Node3D:
	var e := (load(scene) as PackedScene).instantiate() as Node3D
	e.set("health_multiplier", 500.0)
	_arena.add_child(e)
	e.global_position = _player.global_position + _fwd * dist + _fwd.cross(Vector3.UP) * side
	e.set_physics_process(false)
	return e


func _hazard(at: Vector3, values: Dictionary) -> void:
	var hz := (load("res://src/gameplay/enemies/hazard.gd") as GDScript).new() as Node3D
	for k: String in values:
		hz.set(k, values[k])
	_arena.add_child(hz)
	hz.global_position = Vector3(at.x, 0.05, at.z)


func _run() -> void:
	root.get_node("MatchSettings").set("mutators", "off")
	root.get_node("MatchSettings").set("hero", "fantassin")
	if _mode == "avant":
		var c: Dictionary = GameData.get_domain("feedback").get("flipbooks", {}).duplicate(true)
		for k in ["element_effects", "zone_effects", "loops"]:
			c.erase(k)
		FxFlipbooks.override_cfg = c
	change_scene_to_file("res://src/levels/arena/arena.tscn")
	await _wait(14)
	_arena = current_scene
	_arena.get_node("WaveManager").set_physics_process(false)
	_player = get_first_node_in_group("player") as Node3D
	var cam := _player.get("camera") as Camera3D
	_fwd = -cam.global_basis.z
	_fwd.y = 0.0
	_fwd = _fwd.normalized()
	if _from <= 3:
		var tank := _enemy("res://src/gameplay/enemies/tank.tscn", 3.0)
		await _wait(30)
		# 1-3. Coups du héros typés (même chemin qu'en partie : Combat.hit → Feedback._impact)
		var n := 1
		for t: String in ["foudre", "feu", "faille"]:
			Combat.hit(tank, 4.0, _player.global_position, 0.0, _player.call("_hero_opts", {"type": t, "tag": "essai"}))
			await _wait(5)
			await _shot("%d-coup-%s" % [n, t])
			await _wait(70)
			n += 1
		tank.queue_free()
		await _wait(10)
	var right := _fwd.cross(Vector3.UP)
	var at := _player.global_position + _fwd * 5.0
	if _from <= 4:
		# 4. Explosion de l'affixe Instable (mêmes réglages que enemy_base.gd, sans dégâts)
		_hazard(at, {"radius": 3.5, "warn_time": 0.8, "burst_damage": 0.001, "burst_knockback": 0.0,
			"damage_type": "foudre", "color": Color(0.35, 0.7, 1.0)})
		await _wait(52)
		await _shot("4-zone-foudre")
		await _wait(60)
	if _from <= 5:
		# 5. Flaques de l'affixe Incendiaire
		_hazard(at - right * 1.5, {"radius": 1.5, "warn_time": 0.3, "duration": 4.0, "dps": 0.0,
			"damage_type": "feu", "color": Color(1.0, 0.5, 0.1)})
		_hazard(at + right * 1.8, {"radius": 1.5, "warn_time": 0.3, "duration": 4.0, "dps": 0.0,
			"damage_type": "feu", "color": Color(1.0, 0.5, 0.1)})
		await _wait(70)
		await _shot("5-flaque-feu")
		await _wait(200)
	# 6. Portail de la Faille (voile posé par RiftDirector.portal_visual)
	var portal: Node3D = (load("res://src/gameplay/events/rift_director.gd") as GDScript).call("portal_visual",
		Color(str((GameData.get_domain("arena_waves").get("rift", {}) as Dictionary).get("color", "#a45cff"))))
	_arena.add_child(portal)
	portal.global_position = _player.global_position + _fwd * 7.0
	await _wait(60)
	await _shot("6-portail-faille")
	quit()
