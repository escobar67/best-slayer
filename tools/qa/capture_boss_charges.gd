extends SceneTree
## Boss qui s'enfoncent dans le sol pendant leurs charges (Juan David, 2026-12-12) : boss invoqué depuis le panneau F1
## du mode Entraînement, vu par la caméra de jeu ; une capture au début de chaque préparation d'attaque (là où le
## corps plongeait sous le sol), pour les `count` premières attaques.
## Linux : xvfb-run -a -s "-screen 0 1600x900x24" <godot> --path . --rendering-driver opengl3 --resolution 1600x900 \
##   -s res://tools/qa/capture_boss_charges.gd -- <boss> <suffixe> [count]
## Windows : "<Godot_v4.7.2-stable_win64_console.exe>" --path . -s res://tools/qa/capture_boss_charges.gd -- <boss> <suffixe>

const OUT := "res://production/qa/evidence/boss-sol-2026-12-12/"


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
	var suffix := str(args[1]) if args.size() > 1 else "apres"
	var count := int(args[2]) if args.size() > 2 else 4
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
	(panel.find_child("Summon_" + boss_id, true, false) as Button).pressed.emit()
	panel.call("toggle")
	var boss: Node3D = current_scene.get_node("WaveManager").get("boss")
	var player := current_scene.get_node("Player") as Node3D
	var windup: int = boss.State.WINDUP
	var shots := 0
	var last_attack := ""
	var last_state := -1
	t = 0
	while shots < count and t < 4000 and is_instance_valid(boss):
		var to := boss.global_position - player.global_position
		var pivot := player.get("pivot") as Node3D
		if pivot != null:
			pivot.rotation.y = atan2(-to.x, -to.z)
		var state := int(boss.get("state"))
		if state == windup and (last_state != windup or str(boss.get("_attack")) != last_attack):
			last_attack = str(boss.get("_attack"))
			Engine.time_scale = 0.03   # rendu logiciel lent : on fige presque le temps pour saisir le début du clip
			await _wait(3)   # tout début de la préparation : la pose fautive était là
			var ap := boss.find_child("AnimationPlayer", true, false) as AnimationPlayer
			print("CLIP ", ap.current_animation if ap else "-", " t ", ap.current_animation_position if ap else 0.0)
			await _shot("%s-%s-%d-%s.jpg" % [boss_id, suffix, shots, last_attack])
			Engine.time_scale = 1.0
			shots += 1
		last_state = state
		await process_frame
		t += 1
	quit()
