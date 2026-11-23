extends SceneTree
## Captures du HUD de combat dans les deux styles d'interface (maquette du 2026-11-23), depuis la caméra de jeu,
## en plein combat : groupe mixte d'ennemis devant le héros, vagues actives, combo puis compétence.
## Linux : xvfb-run -a -s "-screen 0 1920x1080x24" <godot> --path . --rendering-driver opengl3 --audio-driver Dummy \
##   --resolution 1920x1080 -s res://tools/qa/capture_hud_style.gd -- <celeste|classique> [héros] [dossier]
## Fichiers : hud-style-<style>-<héros>-<n>-2026-11-23.png dans production/qa/evidence/ (ou le dossier donné).

const DATE := "2026-11-23"
const InputFrame := preload("res://src/gameplay/player/input_frame.gd")
const UiTheme := preload("res://src/ui/ui_theme.gd")
const SCENES := {
	"faucheur": "res://src/gameplay/enemies/enemy.tscn",
	"tireur": "res://src/gameplay/enemies/enemy_ranged.tscn",
	"tank": "res://src/gameplay/enemies/tank.tscn",
	"petard": "res://src/gameplay/enemies/petard.tscn",
}
## [type, avant (m), côté (m)]
const GROUP := [["faucheur", 4.0, -1.5], ["faucheur", 4.5, 1.2], ["faucheur", 6.0, 0.0], ["tireur", 9.0, -4.0],
	["tank", 7.5, 3.0], ["petard", 5.5, -3.0], ["petard", 6.5, 3.5]]

var _style := "celeste"
var _hero := "fantassin"
var _out := "res://production/qa/evidence/"
var _player: Node3D


func _initialize() -> void:
	var args := OS.get_cmdline_user_args()
	if args.size() > 0:
		_style = args[0]
	if args.size() > 1:
		_hero = args[1]
	if args.size() > 2:
		_out = args[2].trim_suffix("/") + "/"
	_run.call_deferred()


func _wait(n: int) -> void:
	for i in n:
		await process_frame


func _wait_s(seconds: float) -> void:
	await create_timer(seconds).timeout


func _shot(n: String) -> void:
	await _wait(2)
	var img := root.get_viewport().get_texture().get_image()
	var file := "hud-style-%s-%s-%s-%s.png" % [_style, _hero, n, DATE]
	var path := _out + file
	if path.begins_with("res://"):
		path = ProjectSettings.globalize_path(path)
	print("SHOT ", file, " ", img.save_png(path))


func _press(buttons: int) -> void:
	_player.call("submit_frame", InputFrame.make(0, Vector2.ZERO, float(_player.get("pivot").rotation.y), buttons))


func _run() -> void:
	var settings := root.get_node("Settings")
	settings.get("gameplay")["ui_style"] = _style
	UiTheme.set_style(_style)
	root.get_node("MatchSettings").set("mutators", "off")
	root.get_node("MatchSettings").set("hero", _hero)
	change_scene_to_file("res://src/levels/arena/arena.tscn")
	await _wait(12)
	var arena := current_scene
	_player = get_first_node_in_group("player") as Node3D
	_player.set("_hurt_ticks", 0)
	var cam := _player.get("camera") as Camera3D
	var fwd := -cam.global_basis.z
	fwd.y = 0.0
	fwd = fwd.normalized()
	var right := fwd.cross(Vector3.UP).normalized()
	for entry: Array in GROUP:
		var e := (load(SCENES[str(entry[0])]) as PackedScene).instantiate() as Node3D
		e.set("health_multiplier", 1.5)
		arena.add_child(e)
		e.global_position = _player.global_position + fwd * float(entry[1]) + right * float(entry[2])
	await _wait_s(1.5)
	for k in 4:
		_press(InputFrame.ATTACK)
		await _wait_s(0.15)
	await _shot("1-combo")
	_press(InputFrame.SKILL)
	for k in 6:
		_press(InputFrame.ATTACK)
		await _wait_s(0.15)
	await _wait_s(0.6)
	await _shot("2-melee")
	quit()
