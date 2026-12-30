extends SceneTree
## Fantassin EN JEU, caméra de jeu (2026-11-27, cape vivante + idle animé) : arène, groupe d'ennemis avec leur IA ;
## le héros court, s'arrête, dashe, enchaîne les attaques, puis reste au repos (idle et variantes forcées). Une image
## par moment ; la cape est simulée comme en jeu.
## xvfb-run -a -s "-screen 0 1280x720x24" <godot> --path . --rendering-driver opengl3 --resolution 1280x720 \
##   --audio-driver Dummy -s res://tools/qa/capture_cape_jeu.gd -- <dossier absolu>
## Fichiers : <dossier>/jeu-<nn>-<moment>.jpg

const InputFrame := preload("res://src/gameplay/player/input_frame.gd")
const SCENES := {
	"faucheur": "res://src/gameplay/enemies/enemy.tscn",
	"tireur": "res://src/gameplay/enemies/enemy_ranged.tscn",
	"tank": "res://src/gameplay/enemies/tank.tscn",
	"petard": "res://src/gameplay/enemies/petard.tscn",
}
## [type, avant (m), côté (m)]
const GROUP := [["faucheur", 7.0, -2.0], ["faucheur", 8.0, 2.0], ["tireur", 11.0, -4.0], ["tank", 10.0, 3.5],
	["petard", 8.5, -3.5]]
const VARIANTS := {"idle_epaule": [1.0, 1.8, 2.6], "idle_danse": [0.4, 0.55, 1.3], "idle_poignet": [0.8, 1.4, 2.1],
	"idle_lancer": [1.0, 1.25]}

var _out := "/tmp"
var _player: Node3D
var _move := Vector2.ZERO
var _n := 0


func _initialize() -> void:
	var args := OS.get_cmdline_user_args()
	_out = args[0] if args.size() > 0 else "/tmp"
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
	# Rendu coupé entre les vues (rendu logiciel très lent), quelques images avant la prise.
	RenderingServer.render_loop_enabled = true
	await _wait(3)
	var img := root.get_viewport().get_texture().get_image()
	img.save_jpg(_out.path_join("jeu-%02d-%s.jpg" % [_n, name]), 0.88)
	_n += 1
	RenderingServer.render_loop_enabled = false


func _run() -> void:
	RenderingServer.render_loop_enabled = false
	root.get_node("MatchSettings").set("mutators", "off")
	root.get_node("MatchSettings").set("hero", "fantassin")
	change_scene_to_file("res://src/levels/arena/arena.tscn")
	await _wait(12)
	var arena := current_scene
	arena.get_node("WaveManager").set_physics_process(false)
	_player = get_first_node_in_group("player") as Node3D
	var animator := _player.get_node("HeroAnimator")
	animator.set("_wait", INF)
	var cam := _player.get("camera") as Camera3D
	var fwd := -cam.global_basis.z
	fwd.y = 0.0
	fwd = fwd.normalized()
	var right := fwd.cross(Vector3.UP).normalized()
	print("cape vivante : ", _player.find_child("CapeVivante", true, false) != null)
	await _hold(3.0)   # arrivée sur l'arène : commandes bloquées pendant la séquence d'entrée
	var spawned: Array[Node] = []
	for entry: Array in GROUP:
		var e := (load(SCENES[str(entry[0])]) as PackedScene).instantiate() as Node3D
		e.set("health_multiplier", 3.0)
		arena.add_child(e)
		e.global_position = _player.global_position + fwd * float(entry[1]) + right * float(entry[2])
		spawned.append(e)
	await _hold(0.5)
	await _shot("repos")
	_move = Vector2(-1.0, 0.0)   # course vers la gauche (comme la capture de Juan David)
	await _hold(0.5)
	await _shot("course-gauche")
	await _hold(0.4)
	await _shot("course-gauche-2")
	_move = Vector2(0.5, -1.0).normalized()
	await _hold(0.6)
	await _shot("course-avant")
	_move = Vector2.ZERO
	await _hold(0.12)
	await _shot("arret-0.1s")
	await _hold(0.35)
	await _shot("arret-0.5s")
	_move = Vector2(1.0, 0.0)
	await _hold(0.25)
	await _hold(0.05, InputFrame.DASH)
	await _hold(0.08)
	await _shot("dash")
	_move = Vector2.ZERO
	await _hold(0.3)
	await _shot("apres-dash")
	await _hold(0.16, InputFrame.ATTACK)
	await _shot("attaque-1")
	await _hold(0.14, InputFrame.ATTACK)
	await _hold(0.1, InputFrame.ATTACK)
	await _hold(0.22)
	await _shot("attaque-3")
	# Repos : ennemis figés pour que l'idle et les variantes se jouent sans coup reçu
	for e in spawned:
		if is_instance_valid(e):
			e.queue_free()
	await _hold(1.5)
	var ap: AnimationPlayer = animator.get("player")
	for t: float in [0.4, 1.2, 2.0]:
		while ap.current_animation == "posture/idle" and fmod(ap.current_animation_position, 3.2) < t - 0.05:
			_player.call("submit_frame", InputFrame.make(0, Vector2.ZERO, float(_player.get("pivot").rotation.y), 0))
			await physics_frame
		await _shot("idle-%.1f" % t)
	for clip: String in VARIANTS:
		animator.call("play_rest_variant", clip)
		for t: float in VARIANTS[clip]:
			while ap.current_animation == "posture/" + clip and ap.current_animation_position < t:
				_player.call("submit_frame", InputFrame.make(0, Vector2.ZERO, float(_player.get("pivot").rotation.y), 0))
				await physics_frame
			await _shot("%s-%.2f" % [clip, t])
		await _hold(1.0)
	print("CAPTURES ", _n)
	quit()
