extends SceneTree
## Ressenti du combat, EN JEU, caméra de jeu (2026-12-30) : combo (lame qui monte, traces au sol), ultime (énergie
## aspirée), course. Vues prises aux instants utiles, rendu coupé entre elles.
## xvfb-run -a -s "-screen 0 1280x720x24" <godot> --path . --rendering-driver opengl3 --resolution 1280x720 --fixed-fps 60 \
##   --audio-driver Dummy -s res://tools/qa/capture_ressenti.gd -- <dossier absolu> [héros] [carte.tscn] [combo,ultime,course]
## Fichiers : <dossier>/<héros>-<moment>.jpg

const InputFrame := preload("res://src/gameplay/player/input_frame.gd")

var _out := "/tmp"
var _hero := "fantassin"
var _player: Node3D
var _move := Vector2.ZERO


func _initialize() -> void:
	_run.call_deferred()


func _hold(seconds: float, buttons := 0) -> void:
	for f in maxi(1, roundi(seconds * 60.0)):
		_player.call("submit_frame", InputFrame.make(0, _move, float(_player.get("pivot").rotation.y), buttons if f == 0 else 0))
		await physics_frame


func _shot(name: String) -> void:
	RenderingServer.render_loop_enabled = true
	await process_frame
	await process_frame
	root.get_viewport().get_texture().get_image().save_jpg(_out.path_join("%s-%s.jpg" % [_hero, name]), 0.9)
	print("vue ", name, " à ", Time.get_ticks_msec() / 1000, " s")
	RenderingServer.render_loop_enabled = false


func _run() -> void:
	var args := OS.get_cmdline_user_args()
	_out = args[0]
	_hero = args[1] if args.size() > 1 else "fantassin"
	var map := args[2] if args.size() > 2 else "res://src/levels/fonderie/fonderie_arena.tscn"
	var parts := (args[3] if args.size() > 3 else "combo,ultime,course").split(",")
	DirAccess.make_dir_recursive_absolute(_out)
	RenderingServer.render_loop_enabled = false
	(root.get_node("Settings").get("video") as Dictionary)["colorblind_mode"] = "none"
	root.get_node("MatchSettings").set("mutators", "off")
	root.get_node("MatchSettings").set("hero", _hero)
	change_scene_to_file(map)
	for i in 12:
		await process_frame
	current_scene.get_node("WaveManager").set_physics_process(false)
	_player = get_first_node_in_group("player") as Node3D
	await _hold(3.2)
	if "combo" in parts:
		var said := {}
		_player.connect("attacked", func(step: int) -> void: said[step] = true)
		current_scene.child_entered_tree.connect(func(n: Node) -> void:
			if n is Node3D and n.get_script() == null and said.size() > 0:
				var last := 0
				for k: Variant in said:
					if k is int:
						last = maxi(last, k)
				said["arc%d" % last] = true)
		for step in 3:
			for _i in 90:
				if said.has(step):
					break
				await _hold(0.02, InputFrame.ATTACK)
			# Au premier tick actif (l'entaille part), pas au début de l'élan
			for _i in 30:   # borné : un héros sans arc (projectile) ne crée aucun nœud à guetter
				if said.has("arc%d" % step):
					break
				await _hold(0.017)
			await _hold(0.05)
			await _shot("combo-%d-a" % (step + 1))
			await _hold(0.07)
			await _shot("combo-%d-b" % (step + 1))
		await _hold(0.35)
		await _shot("combo-apres-0.4s")
		await _hold(1.6)
		await _shot("traces-2s")
		var cam := Camera3D.new()   # vue rapprochée de la trace (contrôle de matière, pas la vue du joueur)
		current_scene.add_child(cam)
		var ahead: Vector3 = _player.get("_attack_dir")
		cam.look_at_from_position(_player.global_position + ahead * 0.2 + Vector3.UP * 2.6, _player.global_position + ahead * 2.6, Vector3.UP)
		cam.make_current()
		await _shot("traces-pres")
		cam.queue_free()
		(_player.get("camera") as Camera3D).make_current()
	if "ultime" in parts:
		await _hold(0.6)
		_player.get("_ult").call("add", 100000.0) if _player.get("_ult").has_method("add") else null
		_player.set("ult_charge", _player.call("ult_max"))
		await _hold(0.017, InputFrame.ULTIMATE)
		for k in 5:
			await _hold(0.05 if _hero == "fantassin" else 0.1)
			await _shot("ultime-%d" % k)
		await _hold(0.2)
		await _shot("ultime-frappe")
		await _hold(1.5)
		await _shot("ultime-apres")
	if "course" in parts:
		_move = Vector2(1.0, 0.0)
		await _hold(0.7)
		for k in 4:
			await _hold(0.06)
			await _shot("course-%d" % k)
	print("traces vivantes : ", load("res://src/vfx/ground_scars.gd").alive(_player.get_parent()), " ; parent : ", _player.get_parent().name)
	print("CAPTURES OK")
	quit()
