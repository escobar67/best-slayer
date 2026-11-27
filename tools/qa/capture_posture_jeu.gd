extends SceneTree
## Posture de repos du Fantassin EN JEU, caméra de jeu (2026-11-27) : arène, quelques ennemis figés au loin, le héros
## immobile ; images successives de l'idle puis de chaque variante d'attente (forcée par `play_rest_variant`).
## « avant » rejoue l'ancien idle du GLB pour comparer.
## xvfb-run -a -s "-screen 0 1280x720x24" <godot> --path . --rendering-driver opengl3 --resolution 1280x720 \
##   --audio-driver Dummy -s res://tools/qa/capture_posture_jeu.gd -- <dossier absolu> [avant]
## Fichiers : <dossier>/jeu-<clip>-<n>.jpg

const InputFrame := preload("res://src/gameplay/player/input_frame.gd")
const SHOTS := {"idle": [0.0, 0.8, 1.6, 2.4], "idle_pointe": [0.5, 1.2, 2.0, 2.8, 3.3], "idle_canne": [0.5, 1.3, 2.4, 3.6],
	"idle_nuque": [0.7, 1.05, 1.3, 2.0], "idle_moulinet": [0.5, 0.9, 1.3, 1.7, 2.4], "idle_lancer": [0.7, 1.0, 1.25, 1.55, 1.8, 2.5]}

var _out := "/tmp"
var _before := false
var _player: Node3D


func _initialize() -> void:
	var args := OS.get_cmdline_user_args()
	_out = args[0] if args.size() > 0 else "/tmp"
	_before = args.size() > 1 and args[1] == "avant"
	_run.call_deferred()


func _wait(n: int) -> void:
	for i in n:
		await process_frame


func _hold(seconds: float) -> void:
	var end := Time.get_ticks_msec() + int(seconds * 1000.0)
	while Time.get_ticks_msec() < end:
		_player.call("submit_frame", InputFrame.make(0, Vector2.ZERO, float(_player.get("pivot").rotation.y), 0))
		await physics_frame


func _shot(name: String) -> void:
	await _wait(1)
	var img := root.get_viewport().get_texture().get_image()
	img.save_jpg(_out.path_join(name + ".jpg"), 0.88)


func _run() -> void:
	root.get_node("MatchSettings").set("mutators", "off")
	root.get_node("MatchSettings").set("hero", "fantassin")
	change_scene_to_file("res://src/levels/arena/arena.tscn")
	await _wait(12)
	current_scene.get_node("WaveManager").set_physics_process(false)
	_player = get_first_node_in_group("player") as Node3D
	var animator := _player.get_node("HeroAnimator")
	if _before:
		animator.set("idle_clip", "idle")
		animator.set("_rest_cfg", {})
	animator.set("_wait", INF)
	await _hold(1.0)
	var t0 := Time.get_ticks_msec()
	for t: float in SHOTS.idle:
		await _hold(maxf(0.0, t - (Time.get_ticks_msec() - t0) / 1000.0))
		await _shot("jeu-idle-%.1f%s" % [t, "-avant" if _before else ""])
	if _before:
		quit()
		return
	for clip: String in SHOTS:
		if clip == "idle":
			continue
		await _hold(0.6)
		animator.call("play_rest_variant", clip)
		var ap: AnimationPlayer = animator.get("player")
		for t: float in SHOTS[clip]:
			# Le rendu logiciel est lent : on attend la position du clip, pas l'horloge
			while ap.current_animation == "posture/" + clip and ap.current_animation_position < t:
				_player.call("submit_frame", InputFrame.make(0, Vector2.ZERO, float(_player.get("pivot").rotation.y), 0))
				await physics_frame
			await _shot("jeu-%s-%.2f" % [clip, t])
		await _hold(2.5)
	quit()
