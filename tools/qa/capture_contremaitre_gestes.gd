extends SceneTree
## Course du Bélier et lancer du crochet du Contremaître (retour de Juan David, 2026-12-12 : « il court comme un
## Golmon », « un vrai lancer »). Boss invoqué depuis le panneau F1 du mode Entraînement, vu par la caméra de jeu.
## Arguments : -- [suffixe] (préfixe des images, « apres » par défaut).
## Linux : xvfb-run -a -s "-screen 0 1600x900x24" <godot> --path . --rendering-driver vulkan --resolution 1600x900 \
##   -s res://tools/qa/capture_contremaitre_gestes.gd -- [suffixe]
## Windows : "<Godot_v4.7.2-stable_win64_console.exe>" --path . -s res://tools/qa/capture_contremaitre_gestes.gd -- [suffixe]

const OUT := "res://production/qa/evidence/contremaitre-2026-12-12/"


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
	print("SHOT ", name, " ", err)


func _run() -> void:
	var args := OS.get_cmdline_user_args()
	var suff := args[0] if args.size() > 0 else "apres"
	change_scene_to_file("res://src/ui/main_menu.tscn")
	await _wait(20)
	(root.find_child("PracticeButton", true, false) as Button).pressed.emit()
	var t := 0
	while (current_scene == null or current_scene.get_node_or_null("WaveManager") == null) and t < 3000:
		await process_frame
		t += 1
	await _wait(60)
	var panel := current_scene.get_node_or_null("PracticePanel")
	panel.call("toggle")
	await _wait(5)
	(panel.find_child("Invincible", true, false) as Button).pressed.emit()
	(panel.find_child("Summon_contremaitre", true, false) as Button).pressed.emit()
	panel.call("toggle")
	var boss: Node3D = current_scene.get_node("WaveManager").get("boss")
	var player := current_scene.get_node("Player") as Node3D
	var pivot := player.get("pivot") as Node3D
	for i in 140:
		if is_instance_valid(boss) and pivot != null:
			var to := boss.global_position - player.global_position
			pivot.rotation.y = atan2(-to.x, -to.z)
		await process_frame
	await _shot("%s-marche.jpg" % suff)
	# Ralenti : sous xvfb une image dure plusieurs pas de physique, les poses passeraient entre deux captures
	Engine.max_physics_steps_per_frame = 1
	for attack: String in ["hook", "ram"]:
		# Recul du héros à 12 m, face au boss : le geste entier tient dans le cadre (crochet 5-15 m, Bélier ≥ 7 m)
		var away := player.global_position - boss.global_position
		away.y = 0.0
		player.global_position = boss.global_position + away.normalized() * 12.0
		for i in 30:
			var to2 := boss.global_position - player.global_position
			pivot.rotation.y = atan2(-to2.x, -to2.z)
			await process_frame
		boss.set("phase", 2)
		boss.call("_begin_attack", attack)
		for k in (12 if attack == "hook" else 22):
			await _wait(3)
			var g: Node = boss.find_child("GrappinChaine", true, false)
			print(attack, " st=", boss.get("state"), " atk=", boss.get("_attack"), " step=", boss.get("_hook_step"), " thrown=", g.call("is_thrown") if g else null, " coulee=", is_instance_valid(boss.get("_coulee")), " clip=", boss.get("anim_clip"))
			await _shot("%s-%s-%d.jpg" % [suff, attack, k])
		await _wait(240)
	quit()
