extends SceneTree
## Fantassin en jeu depuis la CAMÉRA DE JEU (intégration du modèle v22, 2026-11-27) : arène, groupe d'ennemis avec
## leur IA, le héros court, dashe, frappe et lance l'ultime ; une image par moment, pour comparer avant / après.
## xvfb-run -a -s "-screen 0 1600x900x24" <godot> --path . --rendering-driver opengl3 --resolution 1600x900 \
##   --audio-driver Dummy -s res://tools/qa/capture_fantassin_v22.gd -- <suffixe>
## Fichiers : production/qa/evidence/fantassin-v22-jeu-<moment>-<suffixe>.png

const OUT := "res://production/qa/evidence/"
const InputFrame := preload("res://src/gameplay/player/input_frame.gd")
const SCENES := {
	"faucheur": "res://src/gameplay/enemies/enemy.tscn",
	"tireur": "res://src/gameplay/enemies/enemy_ranged.tscn",
	"tank": "res://src/gameplay/enemies/tank.tscn",
	"petard": "res://src/gameplay/enemies/petard.tscn",
}
## [type, avant (m), côté (m)]
const GROUP := [["faucheur", 5.0, -1.5], ["faucheur", 5.5, 1.2], ["faucheur", 7.0, 0.0], ["tireur", 10.0, -4.0],
	["tank", 8.5, 3.0], ["petard", 6.5, -3.0]]

var _suffix := "apres"
var _player: Node3D
var _move := Vector2.ZERO


func _initialize() -> void:
	var args := OS.get_cmdline_user_args()
	if args.size() > 0:
		_suffix = args[0]
	_run.call_deferred()


func _wait(n: int) -> void:
	for i in n:
		await process_frame


## Pendant `seconds`, le héros reçoit à chaque image physique la direction `_move` (et `buttons` à la première).
func _hold(seconds: float, buttons := 0, every := false) -> void:
	var end := Time.get_ticks_msec() + int(seconds * 1000.0)
	var first := true
	while Time.get_ticks_msec() < end:
		_player.call("submit_frame", InputFrame.make(0, _move, float(_player.get("pivot").rotation.y),
			buttons if first or every else 0))
		first = false
		await physics_frame


func _shot(name: String) -> void:
	await _wait(1)
	var img := root.get_viewport().get_texture().get_image()
	var file := "fantassin-v22-jeu-%s-%s.png" % [name, _suffix]
	print("SHOT ", file, " ", img.save_png(ProjectSettings.globalize_path(OUT + file)))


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
	var right := fwd.cross(Vector3.UP).normalized()
	await _hold(1.0)
	await _shot("1-repos")
	# Ultime d'abord, arène vide : un coup reçu pendant la mêlée l'aurait refusé (étourdissement)
	_player.set("ult_charge", 100000.0)
	print("jauge pleine : ", _player.get("_ult").call("is_full"))
	await _hold(0.05, InputFrame.ULTIMATE)
	await _hold(0.2)
	await _shot("6-ultime-armer")
	await _hold(0.3)
	await _shot("7-ultime")
	await _hold(1.2)
	for entry: Array in GROUP:
		var e := (load(SCENES[str(entry[0])]) as PackedScene).instantiate() as Node3D
		e.set("health_multiplier", 3.0)
		arena.add_child(e)
		e.global_position = _player.global_position + fwd * float(entry[1]) + right * float(entry[2])
	_move = Vector2(0.6, -1.0).normalized()   # course en diagonale vers l'avant
	await _hold(0.7)
	await _shot("2-course")
	await _hold(0.05, InputFrame.DASH)
	await _hold(0.08)
	await _shot("3-dash")
	_move = Vector2.ZERO
	await _hold(0.4)
	await _hold(0.16, InputFrame.ATTACK)
	await _shot("4-attaque-1")
	await _hold(0.14, InputFrame.ATTACK)
	await _hold(0.1, InputFrame.ATTACK)
	await _hold(0.22)
	await _shot("5-attaque-3")
	await _hold(1.0)
	await _shot("8-apres")
	# Estoc plongeant (poses fabriquées par pose_builder.gd : lame +Y du nœud Epee pointée vers le sol)
	await _hold(0.05, InputFrame.JUMP)
	await _hold(0.3)
	await _hold(0.12, InputFrame.ATTACK)
	await _shot("9-plongeon")
	await _hold(0.45)
	await _shot("10-plante")
	quit()
