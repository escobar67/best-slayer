extends SceneTree
## Captures du mode Entraînement (2026-12-10) : bouton de l'accueil, panneau F1, puis un boss invoqué depuis le panneau,
## vu par la caméra de jeu. Parcours réel : clic sur « Entraînement » au menu, écran de chargement, arène sans vagues.
## Linux : xvfb-run -a -s "-screen 0 1600x900x24" <godot> --path . --rendering-driver opengl3 --resolution 1600x900 \
##   -s res://tools/qa/capture_entrainement.gd -- [boss]
## Windows : "<Godot_v4.7.2-stable_win64_console.exe>" --path . -s res://tools/qa/capture_entrainement.gd -- [boss]

const OUT := "res://production/qa/evidence/entrainement-2026-12-10/"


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
	await _shot("1-accueil.jpg")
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
	await _shot("2-panneau.jpg")
	(panel.find_child("Invincible", true, false) as Button).pressed.emit()
	(panel.find_child("Summon_" + boss_id, true, false) as Button).pressed.emit()
	panel.call("toggle")
	var wm := current_scene.get_node("WaveManager")
	var boss: Node3D = wm.get("boss")
	print("BOSS ", boss_id, " ", is_instance_valid(boss), " wave ", wm.get("current_wave"))
	# Le héros se tourne vers le boss, caméra de jeu derrière lui
	var player := current_scene.get_node("Player") as Node3D
	for i in 240:
		if is_instance_valid(boss):
			var to := boss.global_position - player.global_position
			var pivot := player.get("pivot") as Node3D
			if pivot != null:
				pivot.rotation.y = atan2(-to.x, -to.z)
		await process_frame
	await _shot("3-boss-%s.jpg" % boss_id)
	print("ENEMIES ", get_nodes_in_group("enemy").size(), " BOSSES ", get_nodes_in_group("boss").size())
	quit()
