extends SceneTree
## Retours de Juan David (2026-12-10) : onde de choc en vague de pierre, puis mort sans voile blanc (coup reçu juste
## avant). Boss invoqué depuis le panneau F1 du mode Entraînement, vu par la caméra de jeu.
## Linux : xvfb-run -a -s "-screen 0 1600x900x24" <godot> --path . --rendering-driver opengl3 --resolution 1600x900 \
##   -s res://tools/qa/capture_onde_mort_boss.gd -- [boss]
## Windows : "<Godot_v4.7.2-stable_win64_console.exe>" --path . -s res://tools/qa/capture_onde_mort_boss.gd -- [boss]

const OUT := "res://production/qa/evidence/boss-retours-2026-12-10/"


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
	var boss_id := str(args[0]) if args.size() > 0 else "grand_recycleur"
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
	# Onde de choc sans dégâts, ralentie (8 s : le rendu sous xvfb est lent, la physique rattrape) et prise trois fois
	boss.call("spawn_shockwave", 2.5, 14.0, 8.0, 1.2, 0.0, 0.6, 0.0, Color(1.0, 0.54, 0.12))
	print("SPAWNED ", (boss.get("_waves") as Array).size(), " ", boss.get_script().resource_path)
	for k in 3:
		await _wait(6)
		var waves: Array = boss.get("_waves")
		for w: Dictionary in waves:
			var n := w["node"] as MeshInstance3D
			print("WAVE t=", w["t"], " visible=", n.visible, " pos=", n.global_position, " r=", (n.material_override as ShaderMaterial).get_shader_parameter("radius"))
		await _shot("%s-onde-%d.jpg" % [boss_id, k])
	await _wait(60)
	# Coup reçu (pic blanc du flash) puis mort dans la foulée : la dépouille doit garder ses couleurs
	boss.call("_flash", true)
	await _wait(2)
	boss.call("_die")
	for k in 3:
		await _wait(35)
		await _shot("%s-mort-%d.jpg" % [boss_id, k])
	quit()
