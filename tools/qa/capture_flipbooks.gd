extends SceneTree
## Preuve du constat 16 (audit AAA 2026-12-09) : les six effets les plus vus (coup, finisher, mort d'ennemi, dash, orbe
## ennemie, explosion) depuis la caméra de jeu, avant (planches animées coupées : `flipbooks > enabled = false`) et
## après ; puis le gel des particules pendant un arrêt sur image (deux images à 8 images d'écart, mêmes pixels).
## Lancer (Vulkan logiciel) :
##   VK_ICD_FILENAMES=/opt/lavapipe/lvp_icd.json xvfb-run -a -s "-screen 0 1920x1080x24" <godot> --path . \
##     --rendering-driver vulkan --resolution 1280x720 --fixed-fps 60 -s res://tools/qa/capture_flipbooks.gd -- <dossier> avant|apres
## `--fixed-fps 60` : le temps du jeu avance d'1/60 s par image même si le rendu logiciel est lent (images comparables).
const InputFrame := preload("res://src/gameplay/player/input_frame.gd")
const HitImpact := preload("res://src/vfx/hit_impact.gd")
const FxFlipbooks := preload("res://src/vfx/aaa/fx_flipbooks.gd")
const Fx := preload("res://src/core/fx.gd")
const HitstopModel := preload("res://src/core/feedback/hitstop_model.gd")
const GameData := preload("res://src/core/game_data.gd")

var _out := ""
var _mode := "apres"
var _player: Node3D
var _arena: Node
var _fwd := Vector3.FORWARD


func _initialize() -> void:
	var a := OS.get_cmdline_user_args()
	_out = a[0]
	_mode = a[1]
	_run.call_deferred()


func _wait(n: int) -> void:
	for i in n:
		await process_frame


func _shot(name: String) -> Image:
	await _wait(1)
	var img := root.get_viewport().get_texture().get_image()
	img.convert(Image.FORMAT_RGB8)
	img.save_jpg(_out + "/%s-%s.jpg" % [name, _mode], 0.9)
	print("SHOT ", name, " ", _mode)
	return img


func _enemy(scene: String, dist: float, side := 0.0) -> Node3D:
	var e := (load(scene) as PackedScene).instantiate() as Node3D
	e.set("health_multiplier", 50.0)
	_arena.add_child(e)
	var right := _fwd.cross(Vector3.UP)
	e.global_position = _player.global_position + _fwd * dist + right * side
	e.set_physics_process(false)
	return e


func _run() -> void:
	root.get_node("MatchSettings").set("mutators", "off")
	root.get_node("MatchSettings").set("hero", "fantassin")
	if _mode == "avant":
		var c: Dictionary = GameData.get_domain("feedback").get("flipbooks", {}).duplicate(true)
		c["enabled"] = false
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
	var fb: Node = root.get_node("Feedback")
	var impact: Dictionary = (fb.get("cfg") as Dictionary).get("impact", {})
	var hero_col := Color(str((impact.get("hero_colors", {}) as Dictionary).get("fantassin", "#40F2D9")))
	var tank := _enemy("res://src/gameplay/enemies/tank.tscn", 3.0)
	await _wait(30)
	var at := tank.global_position + Vector3.UP * 1.1 - _fwd * 0.5

	# 1. Coup de combo
	HitImpact.spawn(_arena, at, _fwd, hero_col, HitImpact.LIGHT, impact, 2, 1.0, "", false)
	await _wait(3)
	await _shot("1-coup")
	await _wait(60)
	# 2. Finisher
	HitImpact.spawn(_arena, at, _fwd, hero_col, HitImpact.HEAVY, impact, 2, 1.0, "finisher", false)
	await _wait(4)
	await _shot("2-finisher")
	await _wait(70)
	# 3. Mort d'ennemi (corps à la couleur du Faucheur)
	var victim := _enemy("res://src/gameplay/enemies/enemy.tscn", 3.2, 1.2)
	await _wait(20)
	fb.call("_on_killed", victim, _player)
	victim.call("_die", true)
	await _wait(9)
	await _shot("3-mort")
	await _wait(80)
	# 4. Dash du héros (vers la droite de l'écran : on voit le héros et sa traînée)
	var right := _fwd.cross(Vector3.UP)
	var yaw := float(_player.get("pivot").rotation.y)
	_player.call("submit_frame", InputFrame.make(0, Vector2(1, 0), yaw, InputFrame.DASH))
	for i in 3:
		_player.call("submit_frame", InputFrame.make(i + 1, Vector2(1, 0), yaw, 0))
		await _wait(1)
	await _wait(4)
	await _shot("4-dash")
	await _wait(60)
	# 5. Orbe ennemie qui arrive vers le héros, en travers de l'écran
	var orb := (load("res://src/gameplay/enemies/projectile.gd") as GDScript).new() as Node3D   # load() : le script lit l'autoload Feedback
	orb.set("direction", -right)
	orb.set("speed", 6.0)
	orb.set("lifetime", 3.0)
	_arena.add_child(orb)
	orb.global_position = _player.global_position + _fwd * 2.5 + right * 2.0 + Vector3.UP * 1.0
	await _wait(18)
	await _shot("5-orbe")
	orb.queue_free()
	await _wait(30)
	# 6. Explosion de Pétard (mêmes appels que petard.gd > _explode)
	var boom := _player.global_position + _fwd * 5.0 + Vector3.UP * 0.1
	Fx.ring(_arena, boom, 3.0, Color(1.0, 0.55, 0.12, 0.95))
	Fx.explosion(_arena, boom, 3.0)
	await _wait(10)
	await _shot("6-explosion")
	if _mode == "apres":
		await _wait(90)
		# 7. Gel : explosion lancée, arrêt sur image 6 images plus tard, deux captures à 8 images d'écart
		Fx.explosion(_arena, boom, 3.0)
		await _wait(6)
		fb.set("_hitstop", HitstopModel.new(100000))
		fb.call("hitstop", 120000, [_player.get("body"), tank.get("body") if "body" in tank else tank])
		await _wait(2)
		var a := await _shot("7-gel-a")
		await _wait(8)
		var b := await _shot("7-gel-b")
		var diff := 0
		for y in range(0, a.get_height(), 2):
			for x in range(0, a.get_width(), 2):
				var ca := a.get_pixel(x, y)
				var cb := b.get_pixel(x, y)
				if absf(ca.r - cb.r) + absf(ca.g - cb.g) + absf(ca.b - cb.b) > 0.12:
					diff += 1
		print("FLIPBOOK_FREEZE pixels_changes=", diff, " frozen=", fb.call("is_frozen"))
	quit()
