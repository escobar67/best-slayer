extends SceneTree
## Laser du Crapaud (Mère-Crachat, Jet) : le boss est invoqué par le panneau F1 du mode Entraînement et lance son Jet
## en boucle. Mesure à chaque image l'écart entre le départ du faisceau et la bouche du canon (os `canon` + longueur),
## puis prend des captures depuis la caméra de jeu et de profil. Sortie : `production/qa/evidence/laser-crapaud/<tag>/`.
## Linux : xvfb-run -a -s "-screen 0 1600x900x24" <godot> --path . --rendering-driver opengl3 --resolution 1600x900 \
##   -s res://tools/qa/capture_laser_crapaud.gd -- <tag>
## Windows : "<Godot_v4.7.2-stable_win64_console.exe>" --path . -s res://tools/qa/capture_laser_crapaud.gd -- <tag>

const OUT := "res://production/qa/evidence/laser-crapaud/"
const CHOOSE := 1
const WINDUP := 2
const ACTIVE := 3

var _dir := ""


func _initialize() -> void:
	_run.call_deferred()


func _shot(name: String) -> void:
	await process_frame
	var img := root.get_viewport().get_texture().get_image()
	img.convert(Image.FORMAT_RGB8)
	DirAccess.make_dir_recursive_absolute(ProjectSettings.globalize_path(_dir))
	img.save_jpg(ProjectSettings.globalize_path(_dir + name), 0.9)
	print("SHOT ", name)


## Bouche du canon telle que le modèle l'affiche à cette image (après l'animation).
func _mouth(boss: Node3D) -> Vector3:
	var skel := boss.find_child("Skeleton3D", true, false) as Skeleton3D
	var beam: Dictionary = (boss.get("boss") as Dictionary)["attacks"]["jet"]["beam"]
	var pose := skel.get_bone_global_pose(skel.find_bone(str(beam.get("muzzle_bone", "canon"))))
	return skel.global_transform * (pose.origin + pose.basis.y.normalized() * float(beam.get("muzzle_bone_length", 1.0)))


func _beam_start(boss: Node3D) -> Variant:
	var beam: Node3D = boss.get("_beam")
	if not is_instance_valid(beam):
		return null
	if beam.has_method("start_point"):
		return beam.call("start_point")
	var n := beam.get_node_or_null("Bouche") as Node3D
	return n.global_position if n else null


func _run() -> void:
	var args := OS.get_cmdline_user_args()
	_dir = OUT + (str(args[0]) if args.size() > 0 else "avant") + "/"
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
	(panel.find_child("Summon_mere_crachat", true, false) as Button).pressed.emit()
	panel.call("toggle")
	var boss: Node3D = current_scene.get_node("WaveManager").get("boss")
	var player := current_scene.get_node("Player") as Node3D
	var side := Camera3D.new()
	current_scene.add_child(side)
	var game_cam := root.get_viewport().get_camera_3d()
	var worst := 0.0
	var sum := 0.0
	var n := 0
	# Prises par cycle d'attaque : [cycle, état, secondes dans l'état, nom].
	var shots := [
		[0, WINDUP, 0.8, "visee-1"], [0, WINDUP, 1.9, "chauffe-1"], [0, WINDUP, 2.6, "verrou-1"],
		[0, ACTIVE, 0.08, "tir-1"], [0, ACTIVE, 1.0, "tir-2"],
		[1, WINDUP, 2.0, "profil-chauffe"], [1, ACTIVE, 0.5, "profil-tir"],
		[2, ACTIVE, 0.6, "large-tir"],
	]
	var cycle := -1
	var last_state := -1
	var state_frames := 0
	t = 0
	while t < 3000 and cycle < 3:
		t += 1
		# Le boss choisit seul entre deux images : on remplace toute autre attaque par le laser.
		if is_instance_valid(boss) and int(boss.get("state")) in [CHOOSE, WINDUP] and str(boss.get("_attack")) != "jet":
			boss.call("_begin_attack", "jet")
		var to := boss.global_position - player.global_position
		var pivot := player.get("pivot") as Node3D
		if pivot != null:
			pivot.rotation.y = atan2(-to.x, -to.z)
		await process_frame
		var st := int(boss.get("state"))
		if st != last_state:
			if st == WINDUP:
				cycle += 1
			last_state = st
			state_frames = 0
		state_frames += 1
		if st != WINDUP and st != ACTIVE:
			continue
		var start: Variant = _beam_start(boss)
		var bouche: Node3D = null
		if is_instance_valid(boss.get("_beam")):
			bouche = (boss.get("_beam") as Node3D).get_node_or_null("Bouche")
		if start != null and (st == ACTIVE or (bouche != null and bouche.visible)):
			var gap := (start as Vector3).distance_to(_mouth(boss))
			worst = maxf(worst, gap)
			sum += gap
			n += 1
		var name := ""
		var st_time := float(boss.get("_state_time"))
		for shot in shots:
			if shot[0] == cycle and shot[1] == st and st_time >= float(shot[2]):
				name = shot[3]
				shots.erase(shot)
				break
		if name != "":
			if name.begins_with("large"):
				var dir: Vector3 = boss.get("_jet_dir")
				var right2 := dir.cross(Vector3.UP).normalized()
				side.global_position = boss.global_position + dir * 10.0 + right2 * 16.0 + Vector3.UP * 14.0
				side.look_at(boss.global_position + dir * 14.0)
				side.make_current()
				await _shot(name + ".jpg")
				game_cam.make_current()
			elif name.begins_with("profil"):
				var fwd := -(boss.get_node("Body") as Node3D).global_transform.basis.z
				var right := fwd.cross(Vector3.UP).normalized()
				side.global_position = boss.global_position + right * 10.0 + fwd * 4.0 + Vector3.UP * 4.0
				side.look_at(boss.global_position + fwd * 7.0 + Vector3.UP * 1.0)
				side.make_current()
				await _shot(name + ".jpg")
				game_cam.make_current()
			else:
				await _shot(name + ".jpg")
	print("GAP frames=", n, " mean=", sum / maxf(n, 1), " worst=", worst)
	quit()
