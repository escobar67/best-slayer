extends SceneTree
## Héros du roster EN JEU, caméra de jeu (2026-12-07, refonte Tripo de Sévère, Demain-9 et Brèche) : arène La Cour,
## cinq ennemis (un de chaque silhouette) ; le héros court, s'arrête, dashe, enchaîne trois coups, lance sa compétence,
## puis reste au repos. Une image par moment.
## xvfb-run -a -s "-screen 0 1280x720x24" <godot> --path . --rendering-driver opengl3 --resolution 1280x720 \
##   --audio-driver Dummy -s res://tools/qa/capture_heros_tripo_jeu.gd -- <dossier absolu> <héros>
## Fichiers : <dossier>/<héros>-<nn>-<moment>.jpg

const InputFrame := preload("res://src/gameplay/player/input_frame.gd")
const Sol := preload("res://tools/qa/sol_maillage.gd")
const SCENES := {
	"faucheur": "res://src/gameplay/enemies/enemy.tscn",
	"tireur": "res://src/gameplay/enemies/enemy_ranged.tscn",
	"tank": "res://src/gameplay/enemies/tank.tscn",
	"petard": "res://src/gameplay/enemies/petard.tscn",
}
## [type, avant (m), côté (m)]
const GROUP := [["faucheur", 7.0, -2.0], ["faucheur", 8.0, 2.0], ["tireur", 11.0, -4.0], ["tank", 10.0, 3.5],
	["petard", 8.5, -3.5]]

var _out := "/tmp"
var _hero := "severe"
var _player: Node3D
var _move := Vector2.ZERO
var _n := 0


func _initialize() -> void:
	var args := OS.get_cmdline_user_args()
	_out = args[0] if args.size() > 0 else "/tmp"
	_hero = args[1] if args.size() > 1 else "severe"
	_run.call_deferred()


func _wait(n: int) -> void:
	for i in n:
		await process_frame


## Temps de JEU (images physiques à 60 i/s), pas l'horloge : le rendu logiciel est lent.
func _hold(seconds: float, buttons := 0) -> void:
	var first := true
	for f in maxi(1, roundi(seconds * 60.0)):
		_player.call("submit_frame", InputFrame.make(0, _move, float(_player.get("pivot").rotation.y),
			buttons if first else 0))
		first = false
		await physics_frame


func _shot(name: String) -> void:
	await _wait(1)
	var img := root.get_viewport().get_texture().get_image()
	img.save_jpg(_out.path_join("%s-%02d-%s.jpg" % [_hero, _n, name]), 0.88)
	var model := _player.get_node("Body/Model") as Node3D
	var sk := model.find_children("*", "Skeleton3D", true, false)[0] as Skeleton3D
	print("SOL %s : plus bas sommet %+.3f m au-dessus du sol du héros (au sol : %s)" % [name,
		Sol.lowest(sk, model) - _player.global_position.y, _player.call("is_on_floor")])
	_n += 1


func _run() -> void:
	root.get_node("MatchSettings").set("mutators", "off")
	root.get_node("MatchSettings").set("hero", _hero)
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
	await _hold(3.0)   # arrivée sur l'arène : commandes bloquées pendant la séquence d'entrée
	await _shot("arrivee-fin")
	var spawned: Array[Node] = []
	for entry: Array in GROUP:
		var e := (load(SCENES[str(entry[0])]) as PackedScene).instantiate() as Node3D
		e.set("health_multiplier", 3.0)
		arena.add_child(e)
		e.global_position = _player.global_position + fwd * float(entry[1]) + right * float(entry[2])
		spawned.append(e)
	await _hold(0.5)
	await _shot("repos")
	_move = Vector2(-1.0, 0.0)
	await _hold(0.6)
	await _shot("course-gauche")
	_move = Vector2(0.5, -1.0).normalized()
	await _hold(0.6)
	await _shot("course-avant")
	_move = Vector2.ZERO
	await _hold(0.4)
	await _shot("arret")
	_move = Vector2(1.0, 0.0)
	await _hold(0.25)
	await _hold(0.05, InputFrame.DASH)
	await _hold(0.08)
	await _shot("dash")
	_move = Vector2.ZERO
	await _hold(0.3)
	await _hold(0.12, InputFrame.ATTACK)
	await _shot("attaque-1")
	await _hold(0.2, InputFrame.ATTACK)
	await _shot("attaque-2")
	await _hold(0.2, InputFrame.ATTACK)
	await _hold(0.1)
	await _shot("attaque-3")
	await _hold(0.6)
	await _hold(0.15, InputFrame.SKILL)
	await _shot("competence")
	await _hold(0.8)
	await _hold(0.1, InputFrame.JUMP)
	await _hold(0.15)
	await _shot("saut")
	for e in spawned:
		if is_instance_valid(e):
			e.queue_free()
	await _hold(1.5)
	await _shot("repos-fin")
	print("CAPTURES ", _n)
	quit()
