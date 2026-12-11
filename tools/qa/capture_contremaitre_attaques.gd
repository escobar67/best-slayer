extends SceneTree
## Animations du Contremaître (retour de Juan David, 2026-12-10) : moulinet avec la vraie chaîne, Coulée (double coup
## de poings, fonte en étoile, essoufflement), marche. Boss invoqué depuis le panneau F1 du mode Entraînement.
## Linux : xvfb-run -a -s "-screen 0 1600x900x24" <godot> --path . --rendering-driver opengl3 --resolution 1600x900 \
##   -s res://tools/qa/capture_contremaitre_attaques.gd
## Windows : "<Godot_v4.7.2-stable_win64_console.exe>" --path . -s res://tools/qa/capture_contremaitre_attaques.gd

const OUT := "res://production/qa/evidence/contremaitre-attaques-2026-12-10/"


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
	await _shot("marche.jpg")
	# Ralenti : sous xvfb une image dure plusieurs pas de physique, les poses passeraient entre deux captures
	Engine.max_physics_steps_per_frame = 1
	for attack: String in ["furnace", "chain"]:
		boss.set("phase", 2)
		boss.call("_begin_attack", attack)
		for k in (22 if attack == "furnace" else 10):
			await _wait(4)
			var g: Node = boss.find_child("GrappinChaine", true, false)
			print(attack, " st=", boss.get("state"), " atk=", boss.get("_attack"), " step=", boss.get("_hook_step"), " thrown=", g.call("is_thrown") if g else null, " coulee=", is_instance_valid(boss.get("_coulee")), " clip=", boss.get("anim_clip"))
			await _shot("%s-%d.jpg" % [attack, k])
		await _wait(90)
	quit()
