extends SceneTree
## Mort d'un boss en jeu (retour de Juan David, 2026-12-10) : chute lourde, fracas, poussière, gerbe dorée, la dépouille
## reste au sol. Boss invoqué depuis le panneau F1 du mode Entraînement, vu par la caméra de jeu.
## Linux : xvfb-run -a -s "-screen 0 1600x900x24" <godot> --path . --rendering-driver opengl3 --resolution 1600x900 \
##   -s res://tools/qa/capture_mort_boss_jeu.gd -- [boss] [dossier d'evidence] [suffixe]
## L'entrée du boss est passée en accéléré ; il meurt une fois en combat.
## Windows : "<Godot_v4.7.2-stable_win64_console.exe>" --path . -s res://tools/qa/capture_mort_boss_jeu.gd -- [boss]

var OUT := "res://production/qa/evidence/morts-boss-2026-12-10/"
var _suffix := "jeu"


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
	if args.size() > 1:
		OUT = "res://production/qa/evidence/%s/" % args[1]
	if args.size() > 2:
		_suffix = args[2]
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
	# Entrée en accéléré jusqu'au combat
	var waited := 0
	Engine.time_scale = 6.0
	Engine.max_physics_steps_per_frame = 8
	while is_instance_valid(boss) and int(boss.get("state")) == 0 and waited < 600:
		await physics_frame
		waited += 1
	Engine.time_scale = 1.0
	Engine.max_physics_steps_per_frame = 1
	var model: Node = boss.find_child("*", true, false)
	for n: Node in boss.find_children("*", "Node3D", true, false):
		if n.get_script() != null and str(n.get_script().resource_path).ends_with("boss_model.gd"):
			model = n
	boss.call("_die")
	for k in 14:
		await _wait(14)
		if is_instance_valid(model):
			var ap := model.get("player") as AnimationPlayer
			print("MODEL clip=", model.get("current"), " ap=", ap.current_animation if ap else "", " pos=", ap.current_animation_position if ap else -1.0, " parent=", model.get_parent().name)
		await _shot("%s-%s-%d.jpg" % [boss_id, _suffix, k])
	quit()
