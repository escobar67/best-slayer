extends SceneTree
## Preuve du constat 2 (audit AAA 2026-12-09) : pendant un arrêt sur image, la pose du héros et de la cible reste figée.
## Lancer (Vulkan logiciel, ≈ 5 min par mode) : VK_ICD_FILENAMES=/opt/lavapipe/lvp_icd.json xvfb-run -a <godot> --path . --rendering-driver vulkan --resolution 1280x720 -s res://tools/qa/capture_hitstop.gd -- <dossier> on|off
## Arg 1 : dossier de sortie ; arg 2 : "on" (correctif) ou "off" (animations non figées, comportement d'avant).
const InputFrame := preload("res://src/gameplay/player/input_frame.gd")
const HitstopModel := preload("res://src/core/feedback/hitstop_model.gd")
var _out := ""
var _mode := "on"
var _player: Node3D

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
	img.save_jpg(_out + "/hitstop-%s-%s.jpg" % [_mode, name], 0.92)
	return img

func _run() -> void:
	root.get_node("MatchSettings").set("mutators", "off")
	root.get_node("MatchSettings").set("hero", "fantassin")
	change_scene_to_file("res://src/levels/arena/arena.tscn")
	await _wait(12)
	var arena := current_scene
	arena.get_node("WaveManager").set_physics_process(false)
	_player = get_first_node_in_group("player") as Node3D
	var cam := _player.get("camera") as Camera3D
	var fwd := -cam.global_basis.z
	fwd.y = 0.0
	fwd = fwd.normalized()
	var e := (load("res://src/gameplay/enemies/tank.tscn") as PackedScene).instantiate() as Node3D
	e.set("health_multiplier", 50.0)
	arena.add_child(e)
	e.global_position = _player.global_position + fwd * 2.2
	await _wait(20)
	var fb: Node = root.get_node("Feedback")
	fb.set("_hitstop", HitstopModel.new(100000))
	var c2: Dictionary = (fb.get("cfg") as Dictionary).duplicate(true)
	var fc: Dictionary = (c2.get("hitstop_freeze", {}) as Dictionary).duplicate(true)
	fc["animations"] = _mode == "on"
	c2["hitstop_freeze"] = fc
	fb.set("cfg", c2)
	_player.call("submit_frame", InputFrame.make(0, Vector2.ZERO, float(_player.get("pivot").rotation.y), InputFrame.ATTACK))
	await _wait(4)
	fb.call("hitstop", 120000, [_player.get("body"), e.get("body") if "body" in e else e])
	var anims: Array = _player.find_children("*", "AnimationPlayer", true, false)
	var ap := anims[0] as AnimationPlayer if anims.size() > 0 else null
	var t_a := ap.current_animation_position if ap != null else -1.0
	var a := await _shot("a-debut-du-gel")
	await _wait(4)
	print("HITSTOP_ANIM mode=", _mode, " clip=", ap.current_animation if ap else "", " t_a=", t_a, " t_b=", ap.current_animation_position if ap else -1.0, " frozen=", fb.call("is_frozen"))
	var b := await _shot("b-6-images-plus-tard")
	var diff := 0
	var w := a.get_width()
	var h := a.get_height()
	for y in range(h / 4, h * 3 / 4, 2):
		for x in range(w / 4, w * 3 / 4, 2):
			var ca := a.get_pixel(x, y)
			var cb := b.get_pixel(x, y)
			if absf(ca.r - cb.r) + absf(ca.g - cb.g) + absf(ca.b - cb.b) > 0.12:
				diff += 1
	print("HITSTOP_DIFF mode=", _mode, " pixels_changes=", diff)
	quit()
