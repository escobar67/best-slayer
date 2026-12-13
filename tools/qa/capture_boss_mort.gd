extends SceneTree
## Mort des boss (2026-12-10, retour de Juan David : « une vraie animation de mort, pas un truc blanc ») : boss invoqué
## depuis le panneau F1 du mode Entraînement, tué d'un coup, puis 10 captures depuis la caméra de jeu pendant le clip
## `death` et la dépouille (clip joué et temps écrits dans la console).
## Linux : xvfb-run -a -s "-screen 0 1280x720x24" <godot> --path . --rendering-driver opengl3 --resolution 1280x720 \
##   -s res://tools/qa/capture_boss_mort.gd -- [boss] [long] [cote]
## Windows : "<Godot_v4.7.2-stable_win64_console.exe>" --path . -s res://tools/qa/capture_boss_mort.gd -- [boss]

const OUT := "res://production/qa/evidence/boss-mort-2026-12-10/"
## Instants des captures après le coup fatal (s, temps de jeu).
const TIMES := [0.0, 0.25, 0.5, 0.8, 1.1, 1.5, 2.0, 2.6, 3.4, 4.5]
## Variante « long » (2e argument) : la fin, jusqu'à l'évaporation (`<boss>-long-<k>.jpg`).
const TIMES_LONG := [0.0, 0.8, 1.4, 1.8, 2.4, 3.2, 4.5, 7.0, 10.0, 15.5]


func _initialize() -> void:
	_run.call_deferred()


func _wait(n: int) -> void:
	for i in n:
		await process_frame


func _shot(name: String) -> void:
	await process_frame
	var img := root.get_viewport().get_texture().get_image()
	img.convert(Image.FORMAT_RGB8)
	DirAccess.make_dir_recursive_absolute(ProjectSettings.globalize_path(OUT))
	var err := img.save_jpg(ProjectSettings.globalize_path(OUT + name), 0.9)
	print("SHOT ", name, " ", err, " ", img.get_size())


func _run() -> void:
	var args := OS.get_cmdline_user_args()
	var boss_id := str(args[0]) if args.size() > 0 else "astrarique"
	var long := args.size() > 1 and str(args[1]) == "long"
	var times: Array = TIMES_LONG if long else TIMES
	var tag := boss_id + ("-long" if long else "")
	change_scene_to_file("res://src/ui/main_menu.tscn")
	await _wait(20)
	(root.find_child("PracticeButton", true, false) as Button).pressed.emit()
	var t := 0
	while (current_scene == null or current_scene.get_node_or_null("WaveManager") == null) and t < 3000:
		await process_frame
		t += 1
	await _wait(60)
	var panel := current_scene.get_node("PracticePanel")
	panel.call("toggle")
	await _wait(5)
	(panel.find_child("Invincible", true, false) as Button).pressed.emit()
	(panel.find_child("Summon_" + boss_id, true, false) as Button).pressed.emit()
	panel.call("toggle")
	var wm := current_scene.get_node("WaveManager")
	var boss: Node3D = wm.get("boss")
	var player := current_scene.get_node("Player") as Node3D
	# Arrivée jouée, boss en combat, héros tourné vers lui
	for i in 420:
		_face(player, boss)
		await process_frame
	var model := boss.find_child("Model", true, false) as Node3D
	# Héros reculé à 9 m du boss : la chute entière tient dans le cadre (un boss qui tombe vers la caméra la boucherait)
	var away := player.global_position - boss.global_position
	away.y = 0.0
	away = away.normalized() if away.length() > 0.1 else Vector3.BACK
	if args.size() > 2 and str(args[2]) == "cote":   # 3e argument : vue de côté (chute vue de profil)
		away = away.rotated(Vector3.UP, PI / 2.0)
	player.global_position = boss.global_position + away * 9.0 + Vector3(0.0, player.global_position.y - boss.global_position.y, 0.0)
	for i in 20:
		_face(player, boss)
		await process_frame
	await _shot("%s-avant.jpg" % boss_id)
	boss.call("_die", true)
	var clock := 0.0
	for k in times.size():
		var still := 0
		while clock < float(times[k]) and still < 600:
			await process_frame
			var d := player.get_process_delta_time()   # temps de jeu (gel d'image compris), pas l'horloge murale
			clock += d
			still = still + 1 if d <= 0.0 else 0
		if still >= 600:
			print("TEMPS FIGÉ à t=", snappedf(clock, 0.01), " pause=", paused, " boss=", is_instance_valid(boss),
					" modèle=", is_instance_valid(model))
		var ap := model.find_child("AnimationPlayer", true, false) as AnimationPlayer if is_instance_valid(model) else null
		print("CLIP ", k, " t=", snappedf(clock, 0.01), " ", ap.current_animation if ap else "-", " ",
				snappedf(ap.current_animation_position, 0.01) if ap and ap.is_playing() else -1.0)
		_print_chain(model)
		await _shot("%s-%d.jpg" % [tag, k])
	quit()


## Chaîne du Contremaître : hauteur (m, monde) de chaque os de chaîne, pour vérifier qu'elle repose sur le sol.
func _print_chain(model_ref: Variant) -> void:
	if not is_instance_valid(model_ref):
		print("CHAIN modèle libéré (évaporé)")
		return
	var model := model_ref as Node3D
	var sk := model.find_child("Skeleton3D", true, false) as Skeleton3D
	if sk == null or sk.find_bone("crochet") < 0:
		return
	var ys := []
	for n in ["chaine_1", "chaine_2", "chaine_3", "chaine_4", "crochet"]:
		var b := sk.find_bone(n)
		if b >= 0:
			ys.append(snappedf((sk.global_transform * sk.get_bone_global_pose(b)).origin.y, 0.01))
	var rope := sk.get_node_or_null("ChaineAuSol")
	if rope != null:
		ys.clear()
		for p: Vector3 in rope.call("joint_positions"):
			ys.append(snappedf(p.y, 0.01))
	print("CHAIN y ", ys, " (corde au sol : ", rope != null, ")")


func _face(player: Node3D, boss: Node3D) -> void:
	if not is_instance_valid(boss):
		return
	var to := boss.global_position - player.global_position
	var pivot := player.get("pivot") as Node3D
	if pivot != null:
		pivot.rotation.y = atan2(-to.x, -to.z)
