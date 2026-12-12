extends SceneTree
## Rouages du Grand Recycleur (2026-12-12) : vitesse, flou de vitesse, jet d'étincelles, lueur. Boss invoqué depuis le
## panneau F1 du mode Entraînement, vu par la caméra de jeu derrière le héros, pendant qu'il marche et attaque :
## rafales de 4 images consécutives (pour juger le mouvement) + gros plan recadré sur les épaules.
## Linux : xvfb-run -a -s "-screen 0 1600x900x24" <godot> --path . --rendering-driver opengl3 --resolution 1600x900 \
##   --fixed-fps 60 -s res://tools/qa/capture_rouages.gd -- <suffixe>
## Windows : "<Godot_v4.7.2-stable_win64_console.exe>" --path . --fixed-fps 60 -s res://tools/qa/capture_rouages.gd -- pc

const OUT := "res://production/qa/evidence/rouages-recycleur/"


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
	print("SHOT ", name, " ", img.save_jpg(ProjectSettings.globalize_path(OUT + name), 0.92))


## Gros plan recadré (4/10 de la largeur) autour du milieu des deux scies, vu par la caméra de jeu.
func _crop(boss: Node3D, name: String) -> void:
	var cam := root.get_viewport().get_camera_3d()
	var sk := boss.find_child("Skeleton3D", true, false) as Skeleton3D if is_instance_valid(boss) else null
	if cam == null or sk == null:
		return
	var mid := Vector3.ZERO
	for b in ["saw_L", "saw_R"]:
		mid += (sk.global_transform * sk.get_bone_global_pose(sk.find_bone(b))).origin * 0.5
	var img := root.get_viewport().get_texture().get_image()
	img.convert(Image.FORMAT_RGB8)
	var c := cam.unproject_position(mid)
	var w := int(img.get_width() * 0.4)
	var h := int(w * 0.5625)
	var r := Rect2i(clampi(int(c.x) - w / 2, 0, img.get_width() - w), clampi(int(c.y) - h / 2, 0, img.get_height() - h),
			w, h)
	img.get_region(r).save_jpg(ProjectSettings.globalize_path(OUT + name), 0.92)


func _run() -> void:
	var args := OS.get_cmdline_user_args()
	var tag := str(args[0]) if args.size() > 0 else "apres"
	var settings := root.get_node_or_null("/root/Settings")
	if settings != null and "colorblind_mode" in settings:
		settings.set("colorblind_mode", "none")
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
	(panel.find_child("Summon_grand_recycleur", true, false) as Button).pressed.emit()
	panel.call("toggle")
	var wm := current_scene.get_node("WaveManager")
	var boss: Node3D = wm.get("boss")
	var player := current_scene.get_node("Player") as Node3D
	t = 0
	# Rafales : marche d'approche, combat, plus tard (Scies possibles)
	var bursts := [420, 600, 780, 960]
	for k in bursts.size():
		while t < bursts[k]:
			if is_instance_valid(boss):
				# Héros posé à 9 m devant le boss (rien entre eux), caméra de jeu derrière lui
				var fwd := -boss.global_basis.z
				fwd.y = 0.0
				player.global_position = boss.global_position + fwd.normalized() * 9.0 + Vector3(2.0, 0.0, 0.0)
				var to := boss.global_position - player.global_position
				var pivot := player.get("pivot") as Node3D
				if pivot != null:
					pivot.rotation.y = atan2(-to.x, -to.z)
			await process_frame
			t += 1
		var rv := boss.find_child("RouagesVivants", true, false) if is_instance_valid(boss) else null
		print("BURST ", k, " state ", boss.get("state") if is_instance_valid(boss) else -1, " rpm ",
				rv.call("rpm_of", 0) if rv != null else -1.0)
		for f in 4:
			await _shot("%s-%d-%d.jpg" % [tag, k, f])
			_crop(boss, "%s-%d-%d-gros-plan.jpg" % [tag, k, f])
		t += 4
	quit()
