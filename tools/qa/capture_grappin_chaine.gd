extends SceneTree
## Grappin du Contremaître lancé avec la chaîne de son modèle (retour de Juan David, 2026-12-10). Boss invoqué depuis
## le panneau F1 du mode Entraînement, grappin forcé, vu par la caméra de jeu.
## Linux : xvfb-run -a -s "-screen 0 1600x900x24" <godot> --path . --rendering-driver opengl3 --resolution 1600x900 \
##   -s res://tools/qa/capture_grappin_chaine.gd
## Windows : "<Godot_v4.7.2-stable_win64_console.exe>" --path . -s res://tools/qa/capture_grappin_chaine.gd

const OUT := "res://production/qa/evidence/grappin-chaine-2026-12-10/"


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
	var boss_id := str(args[0]) if args.size() > 0 else "contremaitre"
	change_scene_to_file("res://src/ui/main_menu.tscn")
	await _wait(20)
	var button := root.find_child("PracticeButton", true, false) as Button
	print("PRACTICE_BUTTON ", button != null)
	button.pressed.emit()
	var t := 0
	while (current_scene == null or current_scene.get_node_or_null("WaveManager") == null) and t < 3000:
		await process_frame
		t += 1
	await _wait(60)
	var panel := current_scene.get_node_or_null("PracticePanel")
	print("PANEL ", panel != null, " PRACTICE ", current_scene.get_node("WaveManager").get("practice"))
	panel.call("toggle")
	await _wait(5)
	(panel.find_child("Invincible", true, false) as Button).pressed.emit()
	(panel.find_child("Summon_" + boss_id, true, false) as Button).pressed.emit()
	panel.call("toggle")
	var wm := current_scene.get_node("WaveManager")
	var boss: Node3D = wm.get("boss")
	print("BOSS ", boss_id, " ", is_instance_valid(boss), " wave ", wm.get("current_wave"))
	# Le héros se tourne vers le boss, caméra de jeu derrière lui
	var player := current_scene.get_node("Player") as Node3D
	var pivot := player.get("pivot") as Node3D
	for i in 120:
		if is_instance_valid(boss) and pivot != null:
			var to := boss.global_position - player.global_position
			pivot.rotation.y = atan2(-to.x, -to.z)
		await process_frame
	boss.call("_begin_attack", "hook")
	var g: Node = boss.find_child("GrappinChaine", true, false)
	print("GRAPPIN ", g != null)
	for k in 8:
		await _wait(4)
		print("STEP ", boss.get("_hook_step"), " links=", g.call("extra_links") if g else -1, " hand=", g.call("hand_world") if g else Vector3.ZERO)
		await _shot("grappin-%d.jpg" % k)
	quit()
