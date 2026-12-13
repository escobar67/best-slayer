extends SceneTree
## Caméra verrouillée sur le boss pendant son apparition (2026-12-10) : héros dos au point d'apparition, boss invoqué
## par le panneau F1 du mode Entraînement, vu par la caméra de jeu. Le joueur « tire » la souris dans l'autre sens à
## chaque image : pendant l'entrée le geste est ignoré et la caméra se tourne vers le boss ; après, il reprend la main.
## Linux : xvfb-run -a -s "-screen 0 1600x900x24" <godot> --path . --rendering-driver opengl3 --resolution 1600x900 \
##   -s res://tools/qa/capture_boss_focus.gd [-- <boss_id>]
## Windows : "<Godot_v4.7.2-stable_win64_console.exe>" --path . -s res://tools/qa/capture_boss_focus.gd

const OUT := "res://production/qa/evidence/camera-boss-apparition-2026-12-10/"
const BossFocus := preload("res://src/gameplay/camera/boss_focus.gd")


func _initialize() -> void:
	_run.call_deferred()


func _shot(name: String) -> void:
	await process_frame
	var img := root.get_viewport().get_texture().get_image()
	img.convert(Image.FORMAT_RGB8)
	DirAccess.make_dir_recursive_absolute(ProjectSettings.globalize_path(OUT))
	var err := img.save_jpg(ProjectSettings.globalize_path(OUT + name), 0.9)
	print("SHOT ", name, " ", err, " ", img.get_size())


func _run() -> void:
	var args := OS.get_cmdline_user_args()
	var boss_id := args[0] if args.size() > 0 else "contremaitre"
	change_scene_to_file("res://src/ui/main_menu.tscn")
	for i in 20:
		await process_frame
	(root.find_child("PracticeButton", true, false) as Button).pressed.emit()
	var t := 0
	while (current_scene == null or current_scene.get_node_or_null("WaveManager") == null) and t < 3000:
		await process_frame
		t += 1
	for i in 60:
		await process_frame
	var panel := current_scene.get_node("PracticePanel")
	panel.call("toggle")
	await process_frame
	(panel.find_child("Invincible", true, false) as Button).pressed.emit()
	(panel.find_child("Summon_" + boss_id, true, false) as Button).pressed.emit()
	panel.call("toggle")
	var boss: Node3D = current_scene.get_node("WaveManager").get("boss")
	var player := current_scene.get_node("Player") as Node3D
	var pivot := player.get("pivot") as Node3D
	pivot.rotation.y = BossFocus.look_angles(pivot.global_position, boss.global_position).x + PI   # dos au boss
	var rig: Node = player.get("_cam_rig")
	await _shot(boss_id + "-0-apparition.jpg")
	# Instants des captures, en s de l'entrée (le rendu sous xvfb est lent : on suit l'horloge du jeu)
	var plan := [[0.5, "1-verrou"], [1.5, "2-sur-le-boss"], [2.6, "3-impact"]]
	var f := 0
	var start := player.get_physics_process_delta_time()
	var elapsed := 0.0
	Engine.max_physics_steps_per_frame = 1
	while bool(rig.call("focus_locked")) or f < 30:
		player.call("_rotate_camera", 0.02, 0.0)   # le joueur tire à gauche : ignoré pendant l'entrée
		await physics_frame
		elapsed += start
		f += 1
		if not plan.is_empty() and elapsed >= float(plan[0][0]):
			var step: String = plan.pop_front()[1]
			print("LOCK ", step, " locked=", rig.call("focus_locked"), " state=", boss.get("state"))
			await _shot(boss_id + "-" + step + ".jpg")
		if f > 2000:
			break
	print("FREE after frames=", f, " state=", boss.get("state"))
	for i in 40:
		player.call("_rotate_camera", 0.02, 0.0)   # caméra rendue : le geste tourne la vue
		await process_frame
	await _shot(boss_id + "-4-controle-rendu.jpg")
	quit()
