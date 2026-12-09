extends SceneTree
## Audit AAA 2026-12-09 constat 22 : 5 images consécutives d'un dash au milieu d'un groupe (repris du script de
## l'audit, production/audits/2026-12-09-aaa/scripts/cap_combat.gd.txt). Le héros doit rester reconnaissable sur chacune.
## VK_ICD_FILENAMES=/opt/lavapipe/lvp_icd.json xvfb-run -a -s "-screen 0 1600x900x24" <godot> --path . \
##   --rendering-driver vulkan --resolution 1600x900 --audio-driver Dummy -s res://tools/qa/capture_dash_heros.gd -- <héros> <suffixe>
const OUT := "res://production/qa/evidence/dash-heros-2026-12-09/"
var _tag := "apres"
const InputFrame := preload("res://src/gameplay/player/input_frame.gd")
const SCENES := {
	"faucheur": "res://src/gameplay/enemies/enemy.tscn",
	"tireur": "res://src/gameplay/enemies/enemy_ranged.tscn",
	"tank": "res://src/gameplay/enemies/tank.tscn",
	"petard": "res://src/gameplay/enemies/petard.tscn",
}
const GROUP := [["faucheur", 4.0, -1.5], ["faucheur", 4.5, 1.2], ["faucheur", 6.0, 0.0], ["faucheur", 7.0, -2.5], ["tireur", 9.0, -4.0],
	["tireur", 10.0, 4.0], ["tank", 7.5, 3.0], ["petard", 5.5, -3.0], ["petard", 6.5, 3.5]]
var _hero := "fantassin"
var _player: Node3D
var _t0 := 0

func _initialize() -> void:
	var args := OS.get_cmdline_user_args()
	if args.size() > 0:
		_hero = args[0]
	if args.size() > 1:
		_tag = args[1]
	_t0 = Time.get_ticks_msec()
	_run.call_deferred()

func _wait(n: int) -> void:
	for i in n:
		await process_frame

func _wait_s(seconds: float) -> void:
	var timer := create_timer(seconds)
	while timer.time_left > 0.0:
		_dismiss_levelup()
		await process_frame

func _dismiss_levelup() -> void:
	var ui := current_scene.get_node_or_null("LevelUpUI") if current_scene != null else null
	if ui != null and bool(ui.get("_open")):
		ui.set("_opened_ms", -100000)
		ui.call("_pick", 0)
	if paused:
		paused = false

func _shot(name: String) -> void:
	await _wait(1)
	var img := root.get_viewport().get_texture().get_image()
	img.convert(Image.FORMAT_RGB8)
	var file := "dash-%s-%s-%s.jpg" % [_hero, name, _tag]
	print("SHOT ", file, " ", img.save_jpg(ProjectSettings.globalize_path(OUT + file), 0.9), " t=", (Time.get_ticks_msec() - _t0) / 1000.0, " fps=", Engine.get_frames_per_second())

func _spawn(arena: Node, type: String, pos: Vector3) -> Node3D:
	var e := (load(SCENES[type]) as PackedScene).instantiate() as Node3D
	e.set("health_multiplier", 3.0)
	arena.add_child(e)
	e.global_position = pos
	return e

func _press(buttons: int, move := Vector2.ZERO) -> void:
	_player.call("submit_frame", InputFrame.make(0, move, float(_player.get("pivot").rotation.y), buttons))

func _run() -> void:
	root.get_node("MatchSettings").set("mutators", "off")
	root.get_node("MatchSettings").set("hero", _hero)
	change_scene_to_file("res://src/levels/arena/arena.tscn")
	await _wait(12)
	var arena := current_scene
	var waves: Node = arena.get_node("WaveManager")
	waves.set_physics_process(false)
	_player = get_first_node_in_group("player") as Node3D
	var cam := _player.get("camera") as Camera3D
	var fwd := -cam.global_basis.z
	fwd.y = 0.0
	fwd = fwd.normalized()
	var right := fwd.cross(Vector3.UP).normalized()
	for entry: Array in GROUP:
		_spawn(arena, str(entry[0]), _player.global_position + fwd * float(entry[1]) + right * float(entry[2]))
	await _wait_s(1.0)
	await _wait_s(0.6)
	for k in 3:
		_press(InputFrame.ATTACK)
		await _wait_s(0.12)
	await _wait_s(0.2)
	_press(InputFrame.SKILL)
	await _wait_s(0.2)
	_player.connect("read_dodge", func() -> void: print("ESQUIVE LUE"))
	_press(InputFrame.DASH, Vector2(1, 0))
	for k in 5:
		await _wait(2)
		await _shot("%d" % k)
	print("HP ", _player.get("health"))
	quit()
